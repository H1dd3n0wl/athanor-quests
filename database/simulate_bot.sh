#!/usr/bin/env bash
# Симуляция нажатий кнопок Telegram-бота на временной базе: скрипт создаёт
# временную базу, прогоняет на ней ./sim и всегда удаляет базу (trap).
#
# Исполняемая проверка — ./sim (src/sim_main.cpp): тот же wiring, что у
# ./bot (общая шина CommandBus и общий text_router), но вместо
# api.telegram.org — фейковый HttpClient, протоколирующий сообщения.
# Сценарий «нажатий»:
#   A. полное создание персонажа (nc:add → имя → nc:world → nc:class);
#   B. повторные нажатия устаревших nc:class:/nc:world:/nc:circle: —
#      раньше падали на FK character_world_id_fkey;
#   C. навигация ([Навыки]/[Назад]/[Заклинания]/[Инвентарь] с записью V7,
#      [Справочник]: 9 категорий поиска + валюта предметов по миру,
#      [Путешествие]) и отсутствие кнопки «К листу» на портале;
#   D. рестарт бота (сессии сброшены, клавиатура у клиента осталась):
#      старая кнопка nc:class: и кнопки вложенных меню до /start;
#   E. удаление персонажа и «призраки» cdel:/cdgo:/csel:<несуществующий>.
# Успех: 0 failures (assert'ы на тексты ответов и счетчики БД), [ERROR] в
# stderr — сбой (вызовы CommandBus::handleFailure).
#
# Запуск:  ./database/simulate_bot.sh
# DSN:     ATHANOR_PG_DSN (дефолт совпадает с app::Config — aq_db).
# Требования: собранный build/src/sim; psql в PATH; PostgreSQL 13+
# (DROP DATABASE ... WITH (FORCE)).
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
DSN="${ATHANOR_PG_DSN:-host=localhost dbname=aq_db user=postgres}"
DB_NAME="aq_sim_$$"  # уникально для параллельных запусков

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
# DSN временной базы.
if [[ "$DSN" == *"://"* ]]; then
    SIM_DSN="$(sed -E "s#(postgres(ql)?://[^/]+)(/[^?]*)?#\1/$DB_NAME#" <<<"$DSN")"
else
    if [[ "$DSN" == *"dbname="* ]]; then
        SIM_DSN="$(sed -E "s/dbname=[^ ]+/dbname=$DB_NAME/" <<<"$DSN")"
    else
        SIM_DSN="$DSN dbname=$DB_NAME"
    fi
fi

# Удаление временной базы — всегда, даже при ошибке (WITH (FORCE) снимает
# активные подключения, PG 13+).
cleanup() {
    psql "$MAINT_DSN" -X -q -c "DROP DATABASE IF EXISTS \"$DB_NAME\" WITH (FORCE)" \
        >/dev/null 2>&1 || true
}
trap cleanup EXIT

SIM="$ROOT/build/src/sim"
[[ -x "$SIM" ]] || fail "не найден $SIM — соберите проект: cmake --build build -j"

echo "== Временная база: $DB_NAME =="
psql "$MAINT_DSN" -X -q -v ON_ERROR_STOP=1 -c "CREATE DATABASE \"$DB_NAME\"" \
    || fail "не удалось создать базу (проверьте ATHANOR_PG_DSN и права пользователя)"

echo "== Прогон sim (миграции V1–V7 + prepared + сценарий нажатий) =="
# CWD build/src: пути внутри tables_config.json относительные и
# разрешаются от рабочего каталога sim (см. AGENTS.md).
(cd "$ROOT/build/src" && ATHANOR_PG_DSN="$SIM_DSN" ./sim)
