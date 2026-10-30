#!/usr/bin/env bash
# Валидация схемы и prepared-данных на ЧИСТОЙ базе: скрипт создаёт
# временную базу, прогоняет на ней ./demo и выполняет пост-проверки.
#
# Исполняемая проверка — ./demo: он применяет миграции V1–V7 на пустой базе,
# делает COPY database/prepared_data/*.csv, кэширует каталог и прогоняет
# демо-сцены (включая временных персонажей, которых он потом удаляет).
# Скрипт создает временную базу, запускает demo на ней и выполняет
# пост-проверки:
#   1. счётчик каждой prepared-таблицы в БД == числу строк данных в CSV;
#   2. ключевые справочники непусты (ловит регрессию «парсер/CSV опустошены»);
#   3. все внешние ключи целостны (динамический перебор pg_constraint);
#   4. identity-последовательности не отстают от max(id) (иначе вставка
#      упадёт с конфликтом);
#   5. demo не оставила игровое состояние (character/item_instance == 0).
#
# Запуск:  ./database/validate.sh
# DSN:     ATHANOR_PG_DSN (дефолт совпадает с app::Config — aq_db).
# Требования: собранный build/src/demo; psql в PATH; PostgreSQL 13+
# (DROP DATABASE ... WITH (FORCE)); права CREATE/DROP DATABASE у
# пользователя из DSN. Остальные переменные окружения (например
# ATHANOR_MIGRATIONS_DIR) передаются в demo из текущего окружения.
# Временная база удаляется всегда (trap), включая случай падения.
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
DSN="${ATHANOR_PG_DSN:-host=localhost dbname=aq_db user=postgres}"
DB_NAME="aq_validate_$$"  # уникально для параллельных запусков

fail() {
    echo "ОШИБКА: $*" >&2
    exit 1
}

# DSN для подключения к служебной базе (создание/удаление БД нельзя делать
# из самой удаляемой базы). Поддерживаем и keyword-форму, и URI.
if [[ "$DSN" == *"://"* ]]; then
    MAINT_DSN="$(sed -E 's#(postgres(ql)?://[^/]+)(/[^?]*)?#\1/postgres#' <<<"$DSN")"
else
    if [[ "$DSN" == *"dbname="* ]]; then
        MAINT_DSN="$(sed -E 's/dbname=[^ ]+/dbname=postgres/' <<<"$DSN")"
    else
        MAINT_DSN="$DSN dbname=postgres"
    fi
fi
# DSN валидационной базы.
if [[ "$DSN" == *"://"* ]]; then
    VAL_DSN="$(sed -E "s#(postgres(ql)?://[^/]+)(/[^?]*)?#\1/$DB_NAME#" <<<"$DSN")"
else
    if [[ "$DSN" == *"dbname="* ]]; then
        VAL_DSN="$(sed -E "s/dbname=[^ ]+/dbname=$DB_NAME/" <<<"$DSN")"
    else
        VAL_DSN="$DSN dbname=$DB_NAME"
    fi
fi

# Удаление временной базы — всегда, даже при ошибке (WITH (FORCE) снимает
# активные подключения, PG 13+).
cleanup() {
    psql "$MAINT_DSN" -X -q -c "DROP DATABASE IF EXISTS \"$DB_NAME\" WITH (FORCE)" \
        >/dev/null 2>&1 || true
}
trap cleanup EXIT

DEMO="$ROOT/build/src/demo"
[[ -x "$DEMO" ]] || fail "не найден $DEMO — соберите проект: cmake --build build -j"

echo "== Временная база: $DB_NAME =="
psql "$MAINT_DSN" -X -q -v ON_ERROR_STOP=1 -c "CREATE DATABASE \"$DB_NAME\"" \
    || fail "не удалось создать базу (проверьте ATHANOR_PG_DSN и права пользователя)"

echo "== Прогон demo (миграции V1–V7 + COPY prepared + демо-сцены) =="
# CWD build/src: пути внутри tables_config.json относительные и
# разрешаются от рабочего каталога demo (см. AGENTS.md).
(cd "$ROOT/build/src" && ATHANOR_PG_DSN="$VAL_DSN" ./demo) \
    || fail "demo завершился с ошибкой — см. вывод выше"

echo "== Пост-проверки =="

# 1. Счётчики prepared-таблиц: БД == строки CSV.
#    (Подсчёт строк: NR-1, т.е. без заголовка; многострочных quoted-полей
#    в текущих данных нет — иначе подсчёт разошёлся бы с CSV-парсером.)
table_mismatches=0
for f in "$ROOT"/database/prepared_data/*.csv; do
    table="$(basename "$f" .csv)"
    csv_rows="$(awk 'END { print NR - 1 }' "$f")"
    db_rows="$(psql "$VAL_DSN" -X -q -tA -v ON_ERROR_STOP=1 -c "SELECT count(*) FROM \"$table\"")"
    if [[ "$csv_rows" != "$db_rows" ]]; then
        echo "  РАСХОЖДЕНИЕ $table: в CSV $csv_rows строк, в БД $db_rows" >&2
        table_mismatches=$((table_mismatches + 1))
    fi
done
[[ "$table_mismatches" -eq 0 ]] \
    || fail "$table_mismatches таблиц(ы) разошлись между CSV и БД"
echo "  prepared-таблицы сверены: OK"

# 2. Ключевые справочники непусты.
for t in world fraction character_class skill spell item_template artifact \
         horse training_price equipment_type rarity; do
    n="$(psql "$VAL_DSN" -X -q -tA -v ON_ERROR_STOP=1 -c "SELECT count(*) FROM \"$t\"")"
    [[ "$n" -gt 0 ]] || fail "справочник $t пуст"
done
echo "  ключевые справочники непусты: OK"

# 3. Внешние ключи: для каждой FK строим LEFT JOIN-проверку «ребёнок без
#    родителя». Динамически, чтобы не вести список вручную.
psql "$VAL_DSN" -X -q -v ON_ERROR_STOP=1 <<'SQL' || fail "нарушение внешних ключей"
DO $$
DECLARE
    r      record;
    cnt    bigint;
    on_c   text;  -- условие JOIN
    wh_c   text;  -- условие WHERE: ребёнок без родителя
    i      int;
BEGIN
    FOR r IN
        SELECT c.conname,
               child.relname  AS child_tbl,
               parent.relname AS parent_tbl,
               array_agg(ca.attname  ORDER BY k.ord) AS child_cols,
               array_agg(pa.attname  ORDER BY k.ord) AS parent_cols
        FROM pg_constraint c
        JOIN pg_class child  ON child.oid  = c.conrelid
        JOIN pg_class parent ON parent.oid = c.confrelid
        JOIN LATERAL unnest(c.conkey) WITH ORDINALITY AS k(attnum, ord) ON true
        JOIN pg_attribute ca ON ca.attrelid = c.conrelid  AND ca.attnum = k.attnum
        -- conkey/confkey параллельны: i-я колонка ребёнка ссылается на i-ю родителя.
        JOIN LATERAL unnest(c.confkey) WITH ORDINALITY AS pk(attnum, ord)
             ON pk.ord = k.ord
        JOIN pg_attribute pa ON pa.attrelid = c.confrelid AND pa.attnum = pk.attnum
        WHERE c.contype = 'f' AND child.relnamespace = 'public'::regnamespace
        GROUP BY c.conname, child.relname, parent.relname
    LOOP
        on_c := '';
        wh_c := '';
        FOR i IN 1 .. array_length(r.child_cols, 1) LOOP
            IF i > 1 THEN
                on_c := on_c || ' AND ';
                wh_c := wh_c || ' AND ';
            END IF;
            on_c := on_c || format('ch.%I = pa.%I',
                                   r.child_cols[i], r.parent_cols[i]);
            -- Сирота = ключ заполнен (все колонки NOT NULL — иначе MATCH
            -- SIMPLE ссылки нет) И родитель не найден (pa.* IS NULL, см. ниже).
            wh_c := wh_c || format('ch.%I IS NOT NULL',
                                   r.child_cols[i]);
        END LOOP;
        -- PK родителя NOT NULL: при отсутствии совпадения он весь NULL.
        wh_c := wh_c || format(' AND pa.%I IS NULL', r.parent_cols[1]);
        EXECUTE format(
            'SELECT count(*) FROM %I ch LEFT JOIN %I pa ON %s WHERE %s',
            r.child_tbl, r.parent_tbl, on_c, wh_c)
        INTO cnt;
        IF cnt > 0 THEN
            RAISE EXCEPTION 'FK % (% → %): % строк-сирот',
                r.conname, r.child_tbl, r.parent_tbl, cnt;
        END IF;
    END LOOP;
END $$;
SQL
echo "  внешние ключи целостны: OK"

# 4. Identity-последовательности >= max(id).
psql "$VAL_DSN" -X -q -v ON_ERROR_STOP=1 <<'SQL' || fail "последовательность отстаёт от max(id)"
DO $$
DECLARE
    r   record;
    mx  bigint;
    lv  bigint;
BEGIN
    FOR r IN
        SELECT table_name, column_name,
               pg_get_serial_sequence(format('%I.%I', table_schema, table_name),
                                      column_name) AS seq
        FROM information_schema.columns
        WHERE table_schema = 'public' AND is_identity = 'YES'
    LOOP
        EXECUTE format('SELECT max(%I) FROM %I',
                       r.column_name, r.table_name) INTO mx;
        CONTINUE WHEN mx IS NULL;  -- пустая таблица — сверять нечего
        EXECUTE format('SELECT last_value FROM %s', r.seq) INTO lv;
        IF lv < mx THEN
            RAISE EXCEPTION 'последовательность % отстаёт: last_value=% < max(%.%)=%',
                r.seq, lv, r.table_name, r.column_name, mx;
        END IF;
    END LOOP;
END $$;
SQL
echo "  последовательности синхронизированы: OK"

# 5. Demo удалила за собой игровое состояние (player-строка «Демо» — штатный
#    остаток, findOrCreatePlayer, и не проверяется).
for t in character item_instance character_skill character_spell \
         character_artifact character_equipment character_branch_points \
         character_free_item; do
    n="$(psql "$VAL_DSN" -X -q -tA -v ON_ERROR_STOP=1 -c "SELECT count(*) FROM \"$t\"")"
    [[ "$n" -eq 0 ]] || fail "после demo в $t осталось строк: $n"
done
echo "  игровое состояние после demo чисто: OK"

echo "== Валидация пройдена =="
