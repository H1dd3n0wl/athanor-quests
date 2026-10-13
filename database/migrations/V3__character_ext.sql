-- =====================================================================
-- V3__character_ext.sql
-- Расширение персонажа правилами энциклопедии: родной класс, мировая
-- валюта (рр/сс), Легендариум (L), текущая мана и потраченные очки
-- прокачки по веткам (character_branch_points).
--
-- Валюта в БД не хранится: у персонажа два независимых баланса
-- (money_pp — Атанор, money_cc — Псевдонор), активный выбирается по
-- world_id только при выводе. Курс 1 сс = 2 рр используется лишь при
-- обучении атанорского навыка из Псевдонора (см. TrainingService).
--
-- Миграция повторяема (как V2): ALTER через IF EXISTS / DO-блоки.
-- =====================================================================

-- Баланс money (рр) переименовывается в money_pp: у персонажа два
-- независимых баланса — pp (Атанор) и cc (Псевдонор).
DO $$
BEGIN
    IF EXISTS (SELECT 1 FROM information_schema.columns
               WHERE table_schema = 'public' AND table_name = 'character'
                 AND column_name = 'money') THEN
        ALTER TABLE character RENAME COLUMN money TO money_pp;
    END IF;
END
$$;

-- Родной класс. Колонка добавляется без DEFAULT, поэтому у существующих
-- строк значение NULL (новые персонажи создаются только с ним).
ALTER TABLE character ADD COLUMN IF NOT EXISTS class_id
    INTEGER REFERENCES character_class (id);

ALTER TABLE character ADD COLUMN IF NOT EXISTS money_cc
    INTEGER NOT NULL DEFAULT 0;
ALTER TABLE character ADD COLUMN IF NOT EXISTS legendarium_amount
    INTEGER NOT NULL DEFAULT 0;

-- Текущий запас маны; максимум (10 x число кругов) вычисляется в коде
-- (model/CharacterSheet), в БД хранится только то, что меняет гейммастер.
ALTER TABLE character ADD COLUMN IF NOT EXISTS mana
    INTEGER NOT NULL DEFAULT 0;

-- Потраченные очки прокачки по веткам (ветка = класс навыка). Уровень —
-- кэш суммы spent по всем веткам (создание: 1 очко -> уровень 1;
-- полный набор 10+10+10+15 -> уровень 45). Пул (10/10/10/15) — константа
-- правил в game/ClassRules, в БД не хранится.
CREATE TABLE IF NOT EXISTS character_branch_points (
    character_id INTEGER NOT NULL REFERENCES character (id) ON DELETE CASCADE,
    class_id     INTEGER NOT NULL REFERENCES character_class (id),
    spent        INTEGER NOT NULL DEFAULT 0,
    PRIMARY KEY (character_id, class_id)
);