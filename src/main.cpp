#include "Config.hpp"
#include "CatalogQuery.hpp"
#include "CharacterService.hpp"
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
        // применяем её только на пустой базе; V2 повторяема.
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
        // идёт на временном персонаже: создаём, обучаем, затем удаляем, чтобы
        // не засорять игровое состояние (остаётся лишь демо-игрок, он
        // создаётся идемпотентно).
        game::CharacterService characters(dao);
        game::TrainingService training(dao, cat);

        const int demoPlayerId = dao.findOrCreatePlayer(0, "Демо");
        model::Character demo;
        demo.playerId = demoPlayerId;
        demo.worldId = cat.worlds.front().id;
        demo.name = "Демо-персонаж";
        demo.money = 100;

        model::CharacterSheet sheet = characters.createCharacter(demo);
        std::cout << "Лист «" << sheet.character.name << "»: деньги "
                  << sheet.character.money << ", навыков "
                  << sheet.skillIds.size() << "\n";

        // Навык с непройденной предпосылкой — обучение отклоняется.
        const auto gated = game::findSkills(cat, "Развитое владение мечом");
        if (!gated.empty()) {
            const game::TrainingCheck check =
                training.checkSkill(sheet, gated.front()->id);
            std::cout << "Проверка «" << gated.front()->name
                      << "»: не хватает предпосылок — "
                      << check.missingSkillIds.size() << "\n";
        }

        // Платный навык без предпосылок: цена списывается с листа.
        const auto paid = game::findSkills(cat, "Физическая сила 1");
        if (!paid.empty()) {
            const game::TrainingCheck check =
                training.trainSkill(sheet, paid.front()->id);
            std::cout << "Обучение «" << paid.front()->name << "»: "
                      << (check.allowed() ? "успешно" : "отказ")
                      << ", осталось денег " << sheet.character.money << "\n";
        }

        // Заклинание: требований и цены нет, проверяется лишь факт обучения.
        const auto spells = game::findSpells(cat, "Ударная волна");
        if (!spells.empty()) {
            const game::TrainingCheck check =
                training.learnSpell(sheet, spells.front()->id);
            std::cout << "Изучение «" << spells.front()->name << "»: "
                      << (check.allowed() ? "успешно" : "отказ")
                      << ", навыков " << sheet.skillIds.size() << ", заклинаний "
                      << sheet.spellIds.size() << "\n";
        }

        dao.removeCharacter(sheet.character.id);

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
