#include "Config.hpp"
#include "ArtifactService.hpp"
#include "CatalogQuery.hpp"
#include "CharacterService.hpp"
#include "ClassRules.hpp"
#include "EquipmentService.hpp"
#include "TrainingService.hpp"
#include "TravelService.hpp"
#include "dao/Catalog.hpp"
#include "dao/CharacterDao.hpp"
#include "init_db.hpp"
#include "utils/logger.hpp"

#include <iostream>
#include <string>

// Демо-сцена (цель demo): миграции → COPY prepared-данных → кэш справочника →
// игровые сервисы. Сцена состоит из пяти разделов («Этап 1» … «Этап 5»);
// комментарии с этими номерами метят разделы сцены, а заголовки «=== Этап 4 …»
// и «=== Этап 5 …» печатаются в выводе (у разделов 4 и 5).
int main() {
    try {
        // Конфигурация: conn-строка и каталог миграций — из env
        // (ATHANOR_PG_DSN, ATHANOR_MIGRATIONS_DIR); путь к tables_config.json
        // задаёт макрос ATHANOR_CONFIG_PATH (CMake).
        const app::Config cfg = app::configFromEnv();

        // Запуск из build/src обязателен: пути prepared/seed_data в
        // tables_config.json относительные (см. init_db.hpp).
        requireDataLayout();

        // Соединение с понятной ошибкой при недоступной БД (см. init_db.hpp).
        pqxx::connection conn = connect_or_throw(cfg.pgDsn);

        // Этап 1: схема (справочники + игровое состояние) → данные.
        // V1 не идемпотентна (CREATE TABLE без IF NOT EXISTS), поэтому
        // применяем её только на пустой базе; V2–V7 повторяемы.
        // Применение вынесено за пределы nontransaction: pqxx не разрешает
        // открывать work, пока живёт другой объект транзакции.
        bool schema_present = false;
        {
            pqxx::nontransaction tx(conn);
            schema_present =
                tx.exec("SELECT to_regclass('public.world') IS NOT NULL")[0][0]
                    .as<bool>();
        }
        if (!schema_present)
            apply_migration(conn,
                            cfg.migrationsDir + "/V1__initial_schema.sql");
        apply_migration(conn, cfg.migrationsDir + "/V2__game_state.sql");
        apply_migration(conn, cfg.migrationsDir + "/V3__character_ext.sql");
        apply_migration(conn, cfg.migrationsDir + "/V4__skill_training.sql");
        apply_migration(conn, cfg.migrationsDir + "/V5__item_equipment.sql");
        apply_migration(conn, cfg.migrationsDir + "/V6__world_portals.sql");
        apply_migration(conn, cfg.migrationsDir + "/V7__free_notes.sql");
        load_prepared_data(conn, ATHANOR_CONFIG_PATH);

        // Этап 2: справочники полностью кэшируются в память.
        const repository::Catalog cat = repository::loadCatalog(conn);

        // DAO игрового состояния: им создают и удаляют демонстрационных
        // персонажей и их предметы.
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

        // Невыученная требование — обучение отклоняется.
        const auto gated = game::findSkills(cat, "Развитое владение мечом");
        if (!gated.empty()) {
            const game::TrainingCheck check =
                training.checkSkill(warriorSheet, gated.front()->id);
            std::cout << "Проверка «" << gated.front()->name
                      << "»: не хватает требований — "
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

        // Экипировка и Древнее мастерство. Слот берётся из типа
        // шаблона; воин уже выучил «Древнее мастерство 1», поэтому
        // Псевдонорские предметы Эпической редкости надеваются «с
        // ограничениями», а Легендарные запрещены (нужно Древнее
        // мастерство 2).
        game::EquipmentService equipment(dao, cat);

        const auto slotName = [&cat](int slotId) {
            const model::EquipmentSlot* slot = repository::byId(
                cat.equipmentSlots, cat.equipmentSlotIdx, slotId);
            return slot ? slot->name : std::string("?");
        };
        const auto statusName = [](game::EquipStatus status) {
            switch (status) {
                case game::EquipStatus::Ok: return "Ok";
                case game::EquipStatus::UnknownItem: return "UnknownItem";
                case game::EquipStatus::NotEquipment: return "NotEquipment";
                case game::EquipStatus::NoSlot: return "NoSlot";
                case game::EquipStatus::UnknownSlot: return "UnknownSlot";
                case game::EquipStatus::ForbiddenRarity:
                    return "ForbiddenRarity";
                case game::EquipStatus::ForbiddenSkill:
                    return "ForbiddenSkill";
            }
            return "?";
        };

        // Первый мир справочника — Атанор; его id используем как «домашний».
        const int athanorId = cat.worlds.front().id;
        // Псевдонор ищем по имени; если его нет в данных, поиск ниже не
        // найдёт псевдонорские предметы и шаги сцены с ними пропустятся.
        int pseudonorId = athanorId;
        for (const auto& world : cat.worlds)
            if (world.name == "Псевдонор") pseudonorId = world.id;

        // Экземпляры создаются в БД напрямую через DAO (addItemInstance),
        // затем лист перечитывается целиком (loadSheet) — агрегат
        // с инвентарём обновляется только из БД.
        int swordInstanceId = 0;
        int sword2InstanceId = 0;
        int potionInstanceId = 0;
        int epicInstanceId = 0;
        int legendInstanceId = 0;
        int weaponSlotId = 0;

        // Атанорский меч: слот Weapon определяется по типу шаблона.
        const auto sword = game::findItems(cat, "Меч (закаленный)",
                                           {athanorId, 0});
        if (!sword.empty())
            swordInstanceId = dao.addItemInstance(warriorSheet.character.id,
                                                  sword.front()->id);
        const auto sword2 = game::findItems(cat, "Меч (серебряный)",
                                            {athanorId, 0});
        if (!sword2.empty())
            sword2InstanceId = dao.addItemInstance(warriorSheet.character.id,
                                                   sword2.front()->id);
        // Зелье не является экипировкой (equipment_type_id NULL).
        const auto potion = game::findItems(cat, "Зелье Невидимости",
                                            {athanorId, 0});
        if (!potion.empty())
            potionInstanceId = dao.addItemInstance(warriorSheet.character.id,
                                                   potion.front()->id);
        // Псевдонорские мечи для гейтинга по редкости.
        const auto epicSword = game::findItems(cat, "Меч (из зачарованного "
                                                     "золота)",
                                               {pseudonorId, 0});
        if (!epicSword.empty())
            epicInstanceId = dao.addItemInstance(warriorSheet.character.id,
                                                 epicSword.front()->id);
        const auto legendSword = game::findItems(cat, "Меч (из метеоритной "
                                                      "стали)",
                                                 {pseudonorId, 0});
        if (!legendSword.empty())
            legendInstanceId = dao.addItemInstance(warriorSheet.character.id,
                                                   legendSword.front()->id);

        warriorSheet = *characters.loadSheet(warriorSheet.character.id);

        if (swordInstanceId != 0) {
            const game::EquipResult r =
                equipment.equip(warriorSheet, swordInstanceId);
            weaponSlotId = r.slotId;
            std::cout << "Надеваем «" << sword.front()->name << "»: "
                      << statusName(r.status) << ", слот "
                      << slotName(r.slotId) << ", надето слотов "
                      << warriorSheet.equipment.size() << "\n";
        }

        // Второй меч того же слота заменяет первый; прежний остаётся
        // в инвентаре.
        if (sword2InstanceId != 0) {
            const game::EquipResult r =
                equipment.equip(warriorSheet, sword2InstanceId);
            std::cout << "Надеваем «" << sword2.front()->name
                      << "» (замена): " << statusName(r.status) << ", снят "
                      << (r.replacedInstanceId ? "прежний предмет" : "ничего")
                      << ", меч в инвентаре: "
                      << (warriorSheet.findItem(swordInstanceId) != nullptr)
                      << "\n";
        }

        if (potionInstanceId != 0) {
            const game::EquipResult r =
                equipment.checkEquip(warriorSheet, potionInstanceId);
            std::cout << "Проверка «" << potion.front()->name << "»: "
                      << statusName(r.status) << "\n";
        }

        std::cout << "Древнее мастерство воина: уровень "
                  << equipment.ancientMasteryLevel(warriorSheet) << "\n";

        // Эпическая редкость при DM1 надевается «с ограничениями»,
        // Легендарная запрещена — нужен DM2.
        if (epicInstanceId != 0) {
            const game::EquipResult r =
                equipment.equip(warriorSheet, epicInstanceId);
            std::cout << "Надеваем «" << epicSword.front()->name
                      << "» (Эпическая): " << statusName(r.status)
                      << (r.restricted ? ", с ограничениями" : "") << "\n";
        }

        if (legendInstanceId != 0) {
            const game::EquipResult r =
                equipment.checkEquip(warriorSheet, legendInstanceId);
            std::cout << "Проверка «" << legendSword.front()->name
                      << "» (Легендарная): " << statusName(r.status)
                      << ", нужно Древнее мастерство "
                      << r.requiredMastery.value_or(0) << "\n";
        }

        // Снятие: предмет покидает слот, но остаётся в инвентаре.
        if (weaponSlotId != 0 && equipment.unequip(warriorSheet,
                                                   weaponSlotId)) {
            std::cout << "Снятие из слота " << slotName(weaponSlotId)
                      << ": надето слотов " << warriorSheet.equipment.size()
                      << ", экземпляров в инвентаре "
                      << warriorSheet.items.size() << "\n";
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

        // Этап 4: бот-функции без Telegram — глобальный поиск, кошелёк,
        // выдача предметов и артефакты. Всё работает поверх тех же
        // сервисов, которые вызывает бот.
        std::cout << "=== Этап 4: поиск, кошелёк, артефакты ===\n";

        // Глобальный поиск: имя + описание по всем 9 категориям.
        const game::GlobalSearch found = game::searchAll(cat, "клинок");
        std::cout << "Глобальный поиск «клинок»: " << found.total()
                  << " записей (предметов " << found.items.size()
                  << ", навыков " << found.skills.size() << ", заклинаний "
                  << found.spells.size() << ", существ "
                  << found.creatures.size() << ")\n";

        // Кошелёк: запись валюты без правил, но баланс не уходит в минус.
        game::ArtifactService artifacts(dao, cat);
        {
            using Wallet = game::CharacterService::Wallet;
            const int before = warriorSheet.character.moneyPp;
            const auto plus = characters.adjustMoney(warriorSheet, Wallet::Pp,
                                                     100);
            const auto minus = characters.adjustMoney(
                warriorSheet, Wallet::Pp,
                -(warriorSheet.character.moneyPp + 50));
            std::cout << "Кошелёк: " << before << " рр → +100 ("
                      << (plus == game::CharacterService::WalletStatus::Ok
                              ? "записано"
                              : "отказ")
                      << ") → " << warriorSheet.character.moneyPp
                      << " рр, попытка -" << before + 150 << " ("
                      << (minus ==
                                  game::CharacterService::WalletStatus::Ok
                              ? "записано"
                              : "отказ: уход в минус")
                      << "), итог " << warriorSheet.character.moneyPp
                      << " рр\n";
        }

        // Выдача предмета: без правил, только существование шаблона.
        {
            const int givenId =
                sword.empty() ? 0
                              : characters.giveItem(warriorSheet,
                                                    sword.front()->id);
            const int unknownId = characters.giveItem(warriorSheet, 999999);
            std::cout << "Выдача предмета: экз. #" << givenId
                      << ", несуществующий шаблон → " << unknownId << "\n";
        }

        // Артефакты: выдача (не-дубликат) + правило слотов (слот шаблона,
        // незанятость). Ищем два артефакта одного слота.
        {
            const auto artifactStatus = [](game::ArtifactStatus status) {
                switch (status) {
                    case game::ArtifactStatus::Ok: return "Ok";
                    case game::ArtifactStatus::UnknownArtifact:
                        return "UnknownArtifact";
                    case game::ArtifactStatus::AlreadyOwned:
                        return "AlreadyOwned";
                    case game::ArtifactStatus::NotOwned: return "NotOwned";
                    case game::ArtifactStatus::AlreadyEquipped:
                        return "AlreadyEquipped";
                    case game::ArtifactStatus::SlotTaken: return "SlotTaken";
                    case game::ArtifactStatus::NotEquipped:
                        return "NotEquipped";
                }
                return "?";
            };

            const model::Artifact* first = nullptr;
            const model::Artifact* second = nullptr;
            for (const model::Artifact& artifact : cat.artifacts) {
                if (!first) {
                    first = &artifact;
                } else if (artifact.slotId == first->slotId) {
                    second = &artifact;
                    break;
                }
            }
            if (first && second) {
                std::cout << "Артефакт «" << first->name << "» (слот "
                          << slotName(first->slotId) << "): выдача "
                          << artifactStatus(
                                 artifacts.give(warriorSheet, first->id))
                          << ", повторная выдача "
                          << artifactStatus(
                                 artifacts.give(warriorSheet, first->id))
                          << ", надевание "
                          << artifactStatus(
                                 artifacts.equip(warriorSheet, first->id))
                          << "\n";
                std::cout << "Артефакт «" << second->name << "» (тот же "
                          << "слот): выдача "
                          << artifactStatus(
                                 artifacts.give(warriorSheet, second->id))
                          << ", надевание в занятый слот "
                          << artifactStatus(
                                 artifacts.equip(warriorSheet, second->id))
                          << ", снятие первого "
                          << artifactStatus(
                                 artifacts.unequip(warriorSheet, first->id))
                          << ", надевание второго "
                          << artifactStatus(
                                 artifacts.equip(warriorSheet, second->id))
                          << "\n";
                std::cout << "Надетых артефактов в листе: "
                          << warriorSheet.artifactSlots.size() << "\n";
            }

            // Невыданный артефакт надеть нельзя.
            for (const model::Artifact& artifact : cat.artifacts) {
                if (warriorSheet.hasArtifact(artifact.id)) continue;
                std::cout << "Невыданный артефакт «" << artifact.name
                          << "»: надевание "
                          << artifactStatus(
                                 artifacts.equip(warriorSheet, artifact.id))
                          << "\n";
                break;
            }
        }

        // Этап 5: переходы между странами и измерениями. Внутри своего
        // мира персонаж меняет фракцию; между измерениями — портал: с 15
        // уровня, имущество остаётся там, где лежало (V6__world_portals).
        std::cout << "=== Этап 5: переходы между странами и измерениями ===\n";
        // Фракции-пункты назначения: первые попавшиеся по каждому миру.
        const model::Fraction* pseudonorFraction = nullptr;
        const model::Fraction* athanorFraction = nullptr;
        for (const model::Fraction& fraction : cat.fractions) {
            if (fraction.worldId == pseudonorId && pseudonorFraction == nullptr)
                pseudonorFraction = &fraction;
            if (fraction.worldId == athanorId && athanorFraction == nullptr)
                athanorFraction = &fraction;
        }
        if (pseudonorId == athanorId || pseudonorFraction == nullptr ||
            athanorFraction == nullptr) {
            std::cout << "Псевдонора или его фракций нет в справочнике — "
                         "сцена переходов пропущена.\n";
        } else {
            game::TravelService travel(dao, cat, characters);
            const auto portalStatus = [](game::TravelService::Status status) {
                switch (status) {
                    case game::TravelService::Status::Ok: return "Ok";
                    case game::TravelService::Status::LevelTooLow:
                        return "LevelTooLow";
                    case game::TravelService::Status::SameFraction:
                        return "SameFraction";
                    case game::TravelService::Status::FractionMismatch:
                        return "FractionMismatch";
                    case game::TravelService::Status::UnknownWorld:
                        return "UnknownWorld";
                }
                return "?";
            };
            const auto leftText =
                [](const game::TravelService::LeftBehind& left) {
                    return std::to_string(left.items) + " вещей, " +
                           std::to_string(left.artifacts) + " артефактов, " +
                           std::to_string(left.horses) + " лошадей";
                };

            // 1. Ниже 15 уровня портал в чужое измерение закрыт.
            std::cout << "Портал на уровне " << warriorSheet.character.level
                      << ": "
                      << portalStatus(travel.check(warriorSheet, pseudonorId,
                                                   pseudonorFraction->id))
                      << "\n";

            // 2. Гейммастер начисляет очки ветки до 15 уровня: уровень —
            // сумма потраченных очков (ClassRules::refreshLevel), поэтому
            // пишем очки в character_branch_points и пересчитываем кэш.
            if (warriorSheet.character.level <
                game::TravelService::kPortalLevel) {
                dao.addBranchPoints(warriorSheet.character.id, 1,
                                    game::TravelService::kPortalLevel -
                                        warriorSheet.character.level);
                characters.reload(warriorSheet);
                game::refreshLevel(warriorSheet);
                dao.updateCharacter(warriorSheet.character);
            }
            std::cout << "Очки ветки начислены: уровень "
                      << warriorSheet.character.level << ", портал: "
                      << portalStatus(travel.check(warriorSheet, pseudonorId,
                                                   pseudonorFraction->id))
                      << "\n";

            // 3. Что останется в Атаноре при переходе.
            const game::TravelService::LeftBehind athanorLeft =
                travel.leftBehind(warriorSheet);
            std::cout << "В Атаноре останется: " << leftText(athanorLeft)
                      << "\n";

            // 4. Переход к фракции назначения: меняется мир персонажа и
            // записывается фракция, лист перечитывается — в нём только
            // имущество нового мира.
            std::cout << "Переход: "
                      << portalStatus(travel.travel(warriorSheet, pseudonorId,
                                                    pseudonorFraction->id))
                      << ", мир " << warriorSheet.character.worldId
                      << ", фракция "
                      << warriorSheet.character.fractionId.value_or(0)
                      << ", вещей " << warriorSheet.items.size()
                      << ", артефактов " << warriorSheet.artifactIds.size()
                      << ", лошадей " << warriorSheet.horseIds.size()
                      << ", миров с оставленным имуществом "
                      << warriorSheet.elsewhere.size() << "\n";
            if (const model::ElsewhereWorld* left =
                    warriorSheet.elsewhereFor(athanorId))
                std::cout << "  за порталом в Атаноре: вещей "
                          << left->items.size() << ", артефактов "
                          << left->artifactIds.size() << "\n";

            // 5. Новая вещь выдаётся в текущий мир (Псевдонор).
            const int anyTemplateId =
                cat.items.empty() ? 0 : cat.items.front().id;
            if (anyTemplateId != 0) {
                const int given =
                    characters.giveItem(warriorSheet, anyTemplateId);
                std::cout << "Выдача в Псевдоноре: экземпляр " << given
                          << ", вещей " << warriorSheet.items.size() << "\n";
            }

            // 6. Смена страны внутри Псевдонора — без портала; повторный
            // выбор той же фракции отклоняется (SameFraction).
            const model::Fraction* otherFraction = nullptr;
            for (const model::Fraction& fraction : cat.fractions)
                if (fraction.worldId == pseudonorId &&
                    fraction.id != pseudonorFraction->id) {
                    otherFraction = &fraction;
                    break;
                }
            if (otherFraction != nullptr) {
                std::cout << "Смена страны в Псевдоноре: "
                          << portalStatus(travel.travel(warriorSheet,
                                                        pseudonorId,
                                                        otherFraction->id))
                          << ", мир " << warriorSheet.character.worldId
                          << ", фракция "
                          << warriorSheet.character.fractionId.value_or(0)
                          << "\n";
                std::cout << "Повторный выбор «" << otherFraction->name
                          << "»: "
                          << portalStatus(travel.travel(warriorSheet,
                                                        pseudonorId,
                                                        otherFraction->id))
                          << "\n";
            }

            // 7. Возврат: прежнее имущество на месте, выданное осталось в
            // Псевдоноре.
            std::cout << "Возврат в Атанор: "
                      << portalStatus(travel.travel(warriorSheet, athanorId,
                                                    athanorFraction->id))
                      << ", вещей " << warriorSheet.items.size() << " (было "
                      << athanorLeft.items << "), артефактов "
                      << warriorSheet.artifactIds.size() << " (было "
                      << athanorLeft.artifacts << "), в Псевдоноре "
                      << (warriorSheet.elsewhereFor(pseudonorId)
                              ? "осталось имущество"
                              : "ничего не осталось")
                      << "\n";
        }

        // Очистка за собой через сервис (с проверкой владельца) — тот же
        // путь, что и кнопка удаления персонажа в боте.
        characters.removeCharacter(demoPlayerId, warriorSheet.character.id);
        characters.removeCharacter(demoPlayerId, mageSheet.character.id);

        // Явный сброс буфера: shared libpqxx при выходе процесса падает в
        // __cxa_finalize (double free), поэтому вывод не должен ждать
        // atexit-цепочек.
        std::cout.flush();
    } catch (const std::exception& e) {
        utils::log_error(e.what());
        return 1;
    } catch (...) {
        // Не std-исключение — процесс всё равно завершаем корректно.
        utils::log_error("Не std-исключение (сцена прервана)");
        return 1;
    }
    return 0;
}
