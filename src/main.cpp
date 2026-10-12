#include "Config.hpp"
#include "CatalogQuery.hpp"
#include "CharacterService.hpp"
#include "ClassRules.hpp"
#include "TrainingService.hpp"
#include "dao/Catalog.hpp"
#include "dao/CharacterDao.hpp"
#include "init_db.hpp"

#include <iostream>
#include <string>

int main() {
    try {
        // Конфигурация: conn-строка и каталог миграций берутся из env
        // (ATHANOR_PG_DSN), путь к tables_config.json инжектится CMake.
        const app::Config cfg = app::configFromEnv();

        pqxx::connection conn(cfg.pgDsn);

        // Этап 1: схема (справочники + игровое состояние) → данные.
        // V1 не идемпотентна (CREATE TABLE без IF NOT EXISTS), поэтому
        // применяем её только на пустой базе; V2/V3/V4 повторяемы.
        {
            pqxx::nontransaction tx(conn);
            const bool schema_present =
                tx.exec("SELECT to_regclass('public.world') IS NOT NULL")[0][0]
                    .as<bool>();
            if (!schema_present)
                apply_migration(conn,
                                cfg.migrationsDir + "/V1__initial_schema.sql");
        }
        apply_migration(conn, cfg.migrationsDir + "/V2__game_state.sql");
        apply_migration(conn, cfg.migrationsDir + "/V3__character_ext.sql");
        apply_migration(conn, cfg.migrationsDir + "/V4__skill_training.sql");
        load_prepared_data(conn, ATHANOR_CONFIG_PATH);

        // Этап 2: справочники полностью кэшируются в память.
        const repository::Catalog cat = repository::loadCatalog(conn);

        // Набор операций DAO для игрового состояния тоже доступен.
        repository::CharacterDao dao(conn);

        std::cout << "Загружено справочников: " << cat.items.size()
                  << " предметов, " << cat.fractions.size() << " фракций, "
                  << cat.skills.size() << " навыков, " << cat.spells.size()
                  << " заклинаний, " << cat.creatures.size()
                  << " существ.\n";

        const auto swords = game::findItems(cat, "меч");
        std::cout << "Поиск «меч»: " << swords.size() << " записей\n";
        for (const auto* item : swords) {
            const model::World* world =
                repository::byId(cat.worlds, cat.worldIdx, item->worldId);
            const model::Rarity* rarity =
                repository::byId(cat.rarities, cat.rarityIdx, item->rarityId);
            std::cout << "  - " << item->name << " [" << world->name << ", "
                      << rarity->name << "]\n";
        }

        // Этап 3: агрегат персонажа (CharacterSheet) и сервисы. Демонстрация
        // идёт на временных персонажах: создаём, обучаем, затем удаляем, чтобы
        // не засорять игровое состояние (остаётся лишь демо-игрок, он
        // создаётся идемпотентно).
        game::CharacterService characters(dao, cat);
        game::TrainingService training(dao, cat);

        const int demoPlayerId = dao.findOrCreatePlayer(0, "Демо");
        const auto className = [&cat](const std::optional<int>& classId) {
            const model::CharacterClass* cls =
                classId ? repository::byId(cat.classes, cat.classIdx, *classId)
                        : nullptr;
            return cls ? cls->name : std::string("—");
        };

        // Воин: стартовый пакет (талант-основа + 3 основы), 1 очко, уровень 1.
        model::Character warrior;
        warrior.playerId = demoPlayerId;
        warrior.worldId = cat.worlds.front().id;
        warrior.classId = 1;  // 1=Воин (database/prepared_data/character_class.csv)
        warrior.name = "Демо-воин";
        warrior.moneyPp = 500;         // рр — атанорские цены
        warrior.moneyCc = 200;         // сс — атанорский навык из Псевдонора
        warrior.legendariumAmount = 5;  // L — оплата псевдонорских навыков

        model::CharacterSheet warriorSheet = characters.createCharacter(warrior);
        std::cout << "Лист «" << warriorSheet.character.name << "»: класс "
                  << className(warriorSheet.character.classId) << ", уровень "
                  << warriorSheet.character.level << ", очков в ветке "
                  << warriorSheet.spentPoints() << ", навыков "
                  << warriorSheet.skillIds.size() << ", деньги "
                  << warriorSheet.character.moneyPp << " рр\n";

        // Невыученная предпосылка — обучение отклоняется.
        const auto gated = game::findSkills(cat, "Развитое владение мечом");
        if (!gated.empty()) {
            const game::TrainingCheck check =
                training.checkSkill(warriorSheet, gated.front()->id);
            std::cout << "Проверка «" << gated.front()->name
                      << "»: не хватает предпосылок — "
                      << check.missingSkillIds.size() << "\n";
        }

        // Родной талант (Фундаментальный): цена по training_price, 0 очков.
        const auto talent = game::findSkills(cat, "Развитое воинство");
        if (!talent.empty()) {
            const game::TrainingCheck check =
                training.trainSkill(warriorSheet, talent.front()->id);
            std::cout << "Обучение «" << talent.front()->name << "»: "
                      << (check.allowed() ? "успешно" : "отказ")
                      << ", категория " << check.effectiveCategory.value_or(0)
                      << ", цена " << check.cost.value_or(0) << " "
                      << (check.currency == game::Currency::Pp ? "рр" : "?")
                      << ", очков " << check.pointCost.value_or(0)
                      << ", денег " << warriorSheet.character.moneyPp << " рр\n";
        }

        // Родной базовый навык: 1 очко прокачки, уровень растёт.
        if (!gated.empty()) {
            const game::TrainingCheck check =
                training.trainSkill(warriorSheet, gated.front()->id);
            std::cout << "Обучение «" << gated.front()->name << "»: "
                      << (check.allowed() ? "успешно" : "отказ")
                      << ", категория " << check.effectiveCategory.value_or(0)
                      << ", цена " << check.cost.value_or(0) << " рр, очков "
                      << check.pointCost.value_or(0) << ", уровень "
                      << warriorSheet.character.level << ", денег "
                      << warriorSheet.character.moneyPp << " рр\n";
        }

        // Псевдонорский платный навык: цена (L) списывается из Легендариума.
        const auto paid = game::findSkills(cat, "Древнее мастерство 1");
        if (!paid.empty()) {
            const game::TrainingCheck check =
                training.trainSkill(warriorSheet, paid.front()->id);
            std::cout << "Обучение «" << paid.front()->name << "»: "
                      << (check.allowed() ? "успешно" : "отказ")
                      << ", цена " << check.cost.value_or(0) << " L, осталось "
                      << warriorSheet.character.legendariumAmount << " L\n";
        }

        // Маг: пакет без круга (ждёт выбора), мана 0; заклинание требует
        // выученного круга соответствующей стихии.
        model::Character mage;
        mage.playerId = demoPlayerId;
        mage.worldId = cat.worlds.front().id;
        mage.classId = 2;  // 2=Маг
        mage.name = "Демо-маг";

        model::CharacterSheet mageSheet = characters.createCharacter(mage);
        std::cout << "Лист «" << mageSheet.character.name << "»: навыков "
                  << mageSheet.skillIds.size() << ", ждёт выбора круга: "
                  << (mageSheet.pendingCircleChoice ? "да" : "нет") << ", мана "
                  << mageSheet.character.mana << "/" << mageSheet.maxMana()
                  << "\n";

        const auto spells = game::findSpells(cat, "Ударная волна");
        if (!spells.empty()) {
            const game::TrainingCheck before =
                training.checkSpell(mageSheet, spells.front()->id);
            std::cout << "Проверка «" << spells.front()->name
                      << "» без круга: не хватает — "
                      << before.missingSkillIds.size() << "\n";
        }

        const auto circle = game::findSkills(cat, "1-ый круг магии Воздуха");
        if (!circle.empty() &&
            characters.grantSkillGm(mageSheet, circle.front()->id)) {
            std::cout << "GM выдал «" << circle.front()->name
                      << "»: ждёт выбора круга: "
                      << (mageSheet.pendingCircleChoice ? "да" : "нет")
                      << ", мана " << mageSheet.character.mana << "/"
                      << mageSheet.maxMana() << "\n";
        }

        if (!spells.empty()) {
            const game::TrainingCheck check =
                training.learnSpell(mageSheet, spells.front()->id);
            std::cout << "Изучение «" << spells.front()->name << "»: "
                      << (check.allowed() ? "успешно" : "отказ")
                      << ", заклинаний " << mageSheet.spellIds.size()
                      << ", мана на каст "
                      << game::ClassRules::spellManaCost(spells.front()->level)
                      << "\n";
        }

        dao.removeCharacter(warriorSheet.character.id);
        dao.removeCharacter(mageSheet.character.id);

        // Явный сброс: буфер не должен зависеть от штатного завершения
        // процесса (на этой системе libpqxx.so падает в __cxa_finalize,
        // см. AGENTS.md).
        std::cout.flush();
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
    return 0;
}
