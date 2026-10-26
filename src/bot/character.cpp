#include "character.hpp"

#include "ClassRules.hpp"
#include "keyboards.hpp"
#include "views/catalog_views.hpp"
#include "views/sheet_view.hpp"

#include <algorithm>
#include <cstdint>
#include <sstream>

namespace bot::chars {

namespace {

// Подпись игрока для записи в player (первый запуск).
std::string displayNameOf(const TgBot::Message::Ptr& message) {
    if (!message->from) return "";
    return message->from->username.value_or(message->from->firstName);
}

std::string className(const repository::Catalog& cat,
                      const std::optional<int>& classId) {
    if (!classId) return "—";
    const model::CharacterClass* cls =
        repository::byId(cat.classes, cat.classIdx, *classId);
    return cls ? cls->name : "—";
}

// Список персонажей игрока с кнопками выбора активного.
void sendCharacters(TgBot::Bot& tg, repository::CharacterDao& dao,
                    game::CharacterService& chars,
                    const repository::Catalog& cat, std::int64_t chatId,
                    const std::string& displayName) {
    const int playerId = dao.findOrCreatePlayer(chatId, displayName);
    const std::vector<model::Character> list = chars.charactersOf(playerId);
    const std::optional<model::Player> player = dao.findPlayer(chatId);
    const int activeId =
        player && player->activeCharacterId ? *player->activeCharacterId : 0;

    if (list.empty()) {
        CommandBus::reply(
            tg, chatId,
            "Персонажей нет. Создайте первого: /newchar.");
        return;
    }

    std::ostringstream text;
    text << "Ваши персонажи (активный помечен ✓):\n";
    auto keyboard = std::make_shared<TgBot::InlineKeyboardMarkup>();
    for (const model::Character& ch : list) {
        const bool active = ch.id == activeId;
        text << (active ? "✓ " : "  ") << "«" << ch.name << "» [" << ch.id
             << "] " << views::worldName(cat, ch.worldId) << ", "
             << className(cat, ch.classId) << ", ур. " << ch.level << "\n";
        // Выбор активного + удаление (с подтверждением, см. cdel:/cdgo:).
        keyboard->inlineKeyboard.push_back(
            {cbButton("csel:" + std::to_string(ch.id),
                      (active ? "✓ " : "") + ch.name),
             cbButton("cdel:" + std::to_string(ch.id), "🗑")});
    }
    tg.getApi().sendMessage(chatId, text.str(), nullptr, nullptr, keyboard);
}

// Мировой выбор: кнопки всех миров из справочника.
void sendWorlds(TgBot::Bot& tg, const repository::Catalog& cat,
                std::int64_t chatId) {
    auto keyboard = std::make_shared<TgBot::InlineKeyboardMarkup>();
    for (const model::World& world : cat.worlds)
        keyboard->inlineKeyboard.push_back(
            {cbButton("nc:world:" + std::to_string(world.id), world.name)});
    tg.getApi().sendMessage(chatId, "Выберите мир:", nullptr, nullptr,
                           keyboard);
}

// Кнопки классов.
void sendClasses(TgBot::Bot& tg, const repository::Catalog& cat,
                 std::int64_t chatId) {
    auto keyboard = std::make_shared<TgBot::InlineKeyboardMarkup>();
    for (const model::CharacterClass& cls : cat.classes)
        keyboard->inlineKeyboard.push_back(
            {cbButton("nc:class:" + std::to_string(cls.id), cls.name)});
    tg.getApi().sendMessage(chatId, "Выберите класс:", nullptr, nullptr,
                           keyboard);
}

// Кандидаты начального круга: круги магии первого уровня (без
// ссылок-предпосылок-кругов). По правилам выбора начальных кругов это
// всегда Атанорские «N-ый круг магии <стихия>» — независимо от мира
// рождения Мага: выбор «Познание X N» (Псевдонор) доступен через обучение.
std::vector<const model::Skill*> initialCircles(
    const repository::Catalog& cat) {
    auto isAthanorCircle = [&cat](int skillId) {
        const model::Skill* skill =
            repository::byId(cat.skills, cat.skillIdx, skillId);
        return skill && game::isCircleSkill(*skill, cat) &&
               skill->name.find("круг магии") != std::string::npos;
    };
    std::vector<const model::Skill*> out;
    for (const model::Skill& skill : cat.skills) {
        if (!game::isCircleSkill(skill, cat) ||
            skill.name.find("круг магии") == std::string::npos)
            continue;
        // У предпосылок-кругов есть «следующий» уровень — это не
        // начальный выбор.
        const bool hasCirclePrereq =
            std::any_of(skill.requiredSkillIds.begin(),
                        skill.requiredSkillIds.end(), isAthanorCircle);
        if (!hasCirclePrereq) out.push_back(&skill);
    }
    return out;
}

// Приглашение выбрать начальный круг. Выбор повторяется, пока не выданы
// kInitialCircles круга первого уровня; уже выданные из меню убраны.
void sendCircleChoice(TgBot::Bot& tg, const repository::Catalog& cat,
                      std::int64_t chatId, const model::CharacterSheet& sheet,
                      int chosen) {
    if (chosen >= game::ClassRules::kInitialCircles) return;

    std::vector<const model::Skill*> circles;
    for (const model::Skill* skill : initialCircles(cat))
        if (!sheet.hasSkill(skill->id)) circles.push_back(skill);
    if (circles.empty()) {
        CommandBus::reply(
            tg, chatId,
            "Начальные круги для этого мира в справочнике не найдены — "
            "дальнейшие круги выдаются обучением (/train) или гейммастером.");
        return;
    }
    auto keyboard = std::make_shared<TgBot::InlineKeyboardMarkup>();
    for (const model::Skill* skill : circles)
        keyboard->inlineKeyboard.push_back(
            {cbButton("nc:circle:" + std::to_string(skill->id), skill->name)});
    tg.getApi().sendMessage(
        chatId, "Выберите начальный круг магии (" +
                    std::to_string(chosen + 1) + " из " +
                    std::to_string(game::ClassRules::kInitialCircles) +
                    ", бесплатно, шаг создания):",
        nullptr, nullptr, keyboard);
}

// Создание персонажа из черновика сессии + шаг выбора круга или итог.
void createFromDraft(TgBot::Bot& tg, SessionStore& sessions,
                     repository::CharacterDao& dao,
                     game::CharacterService& chars,
                     const repository::Catalog& cat,
                     std::int64_t chatId, int classId) {
    Session& session = sessions.forUser(chatId);
    // Подпись игрока при первом заходе запоминается в /characters; здесь
    // имя может быть неизвестно — создаём игрока с пустой подписью.
    const int playerId = dao.findOrCreatePlayer(chatId, "");

    model::Character character;
    character.playerId = playerId;
    character.worldId = session.newCharWorldId;
    character.classId = classId;
    character.name = session.newCharName;
    // Деньги — всегда с нуля: пополнение игрок записывает сам (/wallet).

    model::CharacterSheet sheet = chars.createCharacter(character);
    // Новый персонаж сразу становится активным.
    if (const auto selected = chars.selectActive(playerId, sheet.character.id))
        sheet = *selected;

    session.awaiting = Input::None;
    session.newCharName.clear();

    if (sheet.pendingCircleChoice) {
        // Маг: по правилам при создании он получает «возможность изучить
        // три круга магии первого уровня» — выбор идёт тремя шагами.
        session.newCharCircles = 0;
        CommandBus::reply(
            tg, chatId,
            "Персонаж «" + sheet.character.name + "» создан.\nВыберите " +
                std::to_string(game::ClassRules::kInitialCircles) +
                " начальных круга магии (бесплатно, шаг создания).\n" +
                views::sheetCard(cat, sheet));
        sendCircleChoice(tg, cat, chatId, sheet, 0);
        return;
    }
    CommandBus::reply(tg, chatId,
                      "Персонаж «" + sheet.character.name + "» создан.\n" +
                          views::sheetCard(cat, sheet));
}

}  // namespace

void registerCharacter(CommandBus& bus, TgBot::Bot& tg,
                       SessionStore& sessions, game::CharacterService& chars,
                       repository::CharacterDao& dao,
                       const repository::Catalog& cat) {
    bus.command("characters",
                [&tg, &chars, &dao, &cat](TgBot::Message::Ptr message) {
                    sendCharacters(tg, dao, chars, cat, message->chat->id,
                                   displayNameOf(message));
                });

    bus.command("newchar", [&tg, &sessions](TgBot::Message::Ptr message) {
        Session& session = sessions.forUser(message->chat->id);
        session.awaiting = Input::CharName;
        CommandBus::reply(tg, message->chat->id,
                          "Введите имя нового персонажа:");
    });

    // Лист активного персонажа (/character).
    bus.command("character",
                [&tg, &chars, &cat](TgBot::Message::Ptr message) {
                    const std::int64_t chatId = message->chat->id;
                    const auto sheet = chars.activeSheet(chatId);
                    if (!sheet) {
                        CommandBus::reply(
                            tg, chatId,
                            "Активный персонаж не выбран. Список: "
                            "/characters, создание: /newchar.");
                        return;
                    }
                    CommandBus::reply(tg, chatId,
                                      views::sheetCard(cat, *sheet));
                });

    // Выбор активного персонажа из списка /characters.
    bus.callback("csel:", [&tg, &sessions, &chars, &dao,
                           &cat](TgBot::CallbackQuery::Ptr query) {
        const std::int64_t chatId = CommandBus::chatIdOf(query);
        const std::string& data = query->data.value_or("");
        // "csel:" — 5 символов, дальше id персонажа.
        const int characterId = std::stoi(data.substr(5));
        const int playerId = dao.findOrCreatePlayer(chatId, "");
        const auto sheet = chars.selectActive(playerId, characterId);
        if (!sheet) {
            CommandBus::reply(tg, chatId,
                              "Персонаж не найден (устаревшая кнопка?).");
            return;
        }
        CommandBus::reply(tg, chatId,
                          "Активный персонаж: «" + sheet->character.name +
                              "».\n" + views::sheetCard(cat, *sheet));
    });

    // Удаление персонажа: запрос → подтверждение → удаление. Префиксы
    // cdgo:/cdno: не пересекаются с cdel: (шаблонный матчинг — по первому
    // совпадающему префиксу), поэтому подтверждение не спутать с запросом.
    bus.callback("cdel:", [&tg, &dao](TgBot::CallbackQuery::Ptr query) {
        const std::int64_t chatId = CommandBus::chatIdOf(query);
        const std::string& data = query->data.value_or("");
        // "cdel:" — 5 символов, дальше id персонажа.
        const int characterId = std::stoi(data.substr(5));
        const std::optional<model::Character> ch = dao.getCharacter(characterId);
        const int playerId = dao.findOrCreatePlayer(chatId, "");
        if (!ch || ch->playerId != playerId) {
            CommandBus::reply(tg, chatId,
                              "Персонаж не найден (устаревшая кнопка?).");
            return;
        }
        auto keyboard = std::make_shared<TgBot::InlineKeyboardMarkup>();
        keyboard->inlineKeyboard.push_back(
            {cbButton("cdgo:" + data.substr(5), "🗑 Да, удалить"),
             cbButton("cdno:1", "Отмена")});
        tg.getApi().sendMessage(
            chatId,
            "Удалить персонажа «" + ch->name +
                "»? Инвентарь, навыки, экипировка и артефакты будут "
                "утеряны. Действие необратимо.",
            nullptr, nullptr, keyboard);
    });

    bus.callback("cdno:", [&tg](TgBot::CallbackQuery::Ptr query) {
        CommandBus::reply(tg, CommandBus::chatIdOf(query),
                          "Удаление отменено.");
    });

    // Подтверждение удаления: проверка владельца — в CharacterService.
    bus.callback("cdgo:", [&tg, &dao, &chars,
                           &cat](TgBot::CallbackQuery::Ptr query) {
        const std::int64_t chatId = CommandBus::chatIdOf(query);
        const std::string& data = query->data.value_or("");
        // "cdgo:" — 5 символов, дальше id персонажа.
        const int characterId = std::stoi(data.substr(5));
        const std::optional<model::Character> ch = dao.getCharacter(characterId);
        const int playerId = dao.findOrCreatePlayer(chatId, "");
        const bool removed = chars.removeCharacter(playerId, characterId);
        if (!removed) {
            CommandBus::reply(tg, chatId,
                              "Персонаж не найден (устаревшая кнопка?).");
            return;
        }
        CommandBus::reply(tg, chatId,
                          "Персонаж «" +
                              (ch ? ch->name : std::string("?")) +
                              "» удалён.");
        // Свежий список — чтобы пользователь сразу видел результат.
        sendCharacters(tg, dao, chars, cat, chatId, "");
    });

    // Шаг диалога: мир → класс.
    bus.callback("nc:world:", [&tg, &sessions, &cat](TgBot::CallbackQuery::Ptr query) {
        const std::int64_t chatId = CommandBus::chatIdOf(query);
        const std::string& data = query->data.value_or("");
        Session& session = sessions.forUser(chatId);
        // "nc:world:" — 9 символов, дальше id мира.
        session.newCharWorldId = std::stoi(data.substr(9));
        sendClasses(tg, cat, chatId);
    });

    bus.callback("nc:class:", [&tg, &sessions, &dao, &chars,
                               &cat](TgBot::CallbackQuery::Ptr query) {
        const std::int64_t chatId = CommandBus::chatIdOf(query);
        const std::string& data = query->data.value_or("");
        createFromDraft(tg, sessions, dao, chars, cat, chatId,
                        std::stoi(data.substr(9)));  // "nc:class:"
    });

    // Шаг диалога: начальный круг Мага (три круга первого уровня; состояние
    // диалога — session.newCharCircles, выдача бесплатна и без очков).
    bus.callback("nc:circle:", [&tg, &sessions, &chars,
                                &cat](TgBot::CallbackQuery::Ptr query) {
        const std::int64_t chatId = CommandBus::chatIdOf(query);
        const std::string& data = query->data.value_or("");
        // "nc:circle:" — 10 символов, дальше id начального круга.
        const int skillId = std::stoi(data.substr(10));
        Session& session = sessions.forUser(chatId);
        auto sheet = chars.activeSheet(chatId);
        // Шаг активен: до старта выбора — pendingCircleChoice (кругов ноль),
        // в процессе — счётчик выданных кругов; иначе кнопка устарела.
        if (!sheet || session.newCharCircles >= game::ClassRules::kInitialCircles ||
            (session.newCharCircles == 0 && !sheet->pendingCircleChoice)) {
            CommandBus::reply(
                tg, chatId,
                "Выбор начального круга уже завершён (устаревшая кнопка?). "
                "Недоданные при создании круги выдаёт гейммастер.");
            return;
        }
        if (!chars.grantSkillGm(*sheet, skillId)) {
            CommandBus::reply(tg, chatId,
                              "Круг не выдан: уже изучен или неизвестен "
                              "(устаревшая кнопка?).");
            return;
        }
        ++session.newCharCircles;
        const int chosen = session.newCharCircles;
        if (chosen < game::ClassRules::kInitialCircles) {
            CommandBus::reply(
                tg, chatId,
                "Круг " + std::to_string(chosen) + " из " +
                    std::to_string(game::ClassRules::kInitialCircles) +
                    " выбран.\n" + views::sheetCard(cat, *sheet));
            sendCircleChoice(tg, cat, chatId, *sheet, chosen);
            return;
        }
        session.newCharCircles = 0;  // диалог создания завершён
        CommandBus::reply(tg, chatId,
                          "Начальные круги выбраны — персонаж «" +
                              sheet->character.name + "» готов.\n" +
                              views::sheetCard(cat, *sheet));
    });
}

void handleNameInput(TgBot::Bot& tg, SessionStore& sessions,
                     const repository::Catalog& cat,
                     TgBot::Message::Ptr message) {
    Session& session = sessions.forUser(message->chat->id);
    const std::string name = message->text.value_or("");
    if (name.empty()) {
        CommandBus::reply(tg, message->chat->id, "Имя не может быть пустым.");
        return;
    }
    session.newCharName = name;
    session.awaiting = Input::None;
    sendWorlds(tg, cat, message->chat->id);
}

}  // namespace bot::chars
