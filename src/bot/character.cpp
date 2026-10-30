#include "character.hpp"

#include "ClassRules.hpp"
#include "keyboards.hpp"
#include "views/catalog_views.hpp"
#include "views/sheet_view.hpp"
#include "wiki.hpp"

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

}  // namespace

// ------------------- Публичные экраны (reply-меню) ------------------------

// Список персонажей игрока: выбор активного, удаление (с подтверждением,
// cdel:/cdgo:) и «Добавить персонажа» — кнопка штатного диалога создания
// (как /newchar). Публичная точка входа: её же вызывают команда /characters
// и кнопка «Персонаж» главного меню.
void showCharacterList(TgBot::Bot& tg, repository::CharacterDao& dao,
                       game::CharacterService& chars,
                       const repository::Catalog& cat, std::int64_t chatId,
                       const std::string& displayName) {
    const int playerId = dao.findOrCreatePlayer(chatId, displayName);
    const std::vector<model::Character> list = chars.charactersOf(playerId);
    const std::optional<model::Player> player = dao.findPlayer(chatId);
    const int activeId =
        player && player->activeCharacterId ? *player->activeCharacterId : 0;

    if (list.empty()) {
        auto keyboard = std::make_shared<TgBot::InlineKeyboardMarkup>();
        keyboard->inlineKeyboard.push_back(
            {cbButton("nc:add", "➕ Добавить персонажа")});
        tg.getApi().sendMessage(chatId, "Персонажей нет.", nullptr, nullptr,
                                keyboard);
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
    // Диалог создания — штатный (имя → мир → класс → круги Мага).
    keyboard->inlineKeyboard.push_back(
        {cbButton("nc:add", "➕ Добавить персонажа")});
    tg.getApi().sendMessage(chatId, text.str(), nullptr, nullptr, keyboard);
}

namespace {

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
    // Диалог создания открыт ровно пока в сессии есть имя (вводится в
    // Input::CharName, чистится в завершении создания). Кнопки nc:class:
    // остаются в чате навсегда: после завершения диалога или рестарта
    // бота нажатие по ним больше не должно создавать персонаж с пустым
    // именем/миров (раньше падало на FK character_world_id_fkey).
    if (session.newCharName.empty()) {
        CommandBus::reply(
            tg, chatId,
            "Диалог создания завершён (устаревшая кнопка). Создать нового "
            "персонажа: /newchar или [Персонаж] → «➕ Добавить персонажа».");
        return;
    }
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
    // Создание завершено: персонаж уже активный — сразу его reply-меню.
    session.screen = Screen::CharacterMenu;
    CommandBus::reply(tg, chatId,
                      "Персонаж «" + sheet.character.name + "» создан.\n" +
                          views::sheetCard(cat, sheet),
                      characterMenuKeyboard());
}

// Экран заклинаний: полный список по мирам с кругом, стихиями и ценой в
// мане (на листе — только имена).
void sendSpells(TgBot::Bot& tg, game::CharacterService& chars,
                const repository::Catalog& cat, std::int64_t chatId) {
    const auto sheet = chars.activeSheet(chatId);
    if (!sheet) {
        CommandBus::reply(tg, chatId,
                          "Активный персонаж не выбран. Список: /characters.");
        return;
    }
    auto keyboard = std::make_shared<TgBot::InlineKeyboardMarkup>();
    keyboard->inlineKeyboard.push_back({cbButton("sh:sheet", "← К листу")});
    tg.getApi().sendMessage(chatId, views::spellsScreen(cat, *sheet), nullptr,
                            nullptr, keyboard);
}

// Экран армии: лошади текущего мира с описанием (скорость живёт там).
void sendArmy(TgBot::Bot& tg, game::CharacterService& chars,
              const repository::Catalog& cat, std::int64_t chatId) {
    const auto sheet = chars.activeSheet(chatId);
    if (!sheet) {
        CommandBus::reply(tg, chatId,
                          "Активный персонаж не выбран. Список: /characters.");
        return;
    }
    auto keyboard = std::make_shared<TgBot::InlineKeyboardMarkup>();
    keyboard->inlineKeyboard.push_back({cbButton("sh:sheet", "← К листу")});
    tg.getApi().sendMessage(chatId, views::armyScreen(cat, *sheet), nullptr,
                            nullptr, keyboard);
}

// Экран «что осталось в другом мире»: вещи, экипировка, артефакты и
// лошади, оставленные за порталом. Только чтение.
void sendElsewhere(TgBot::Bot& tg, game::CharacterService& chars,
                   const repository::Catalog& cat, std::int64_t chatId,
                   int worldId) {
    const auto sheet = chars.activeSheet(chatId);
    if (!sheet) {
        CommandBus::reply(tg, chatId,
                          "Активный персонаж не выбран. Список: /characters.");
        return;
    }
    auto keyboard = std::make_shared<TgBot::InlineKeyboardMarkup>();
    keyboard->inlineKeyboard.push_back({cbButton("sh:sheet", "← К листу")});
    tg.getApi().sendMessage(chatId,
                            views::elsewhereScreen(cat, *sheet, worldId),
                            nullptr, nullptr, keyboard);
}

// Экран «Все навыки»: свёрнутый по ступеням список листа, постранично. Из
// него открывается карточка навыка (лестница ступеней и требования) — сам лист
// остаётся компактным и показывает только высшую ступень каждого семейства.
constexpr std::size_t kSkillsPerPage = 8;

void sendSkillList(TgBot::Bot& tg, game::CharacterService& chars,
                   const repository::Catalog& cat, std::int64_t chatId,
                   std::size_t page) {
    const auto sheet = chars.activeSheet(chatId);
    if (!sheet) {
        CommandBus::reply(tg, chatId,
                          "Активный персонаж не выбран. Список: /characters.");
        return;
    }

    const game::SkillFamilies families(cat);
    const std::vector<int> ids = views::collapsedSkills(cat, *sheet, families);

    std::vector<std::string> lines;
    lines.reserve(ids.size());
    for (const int id : ids) {
        const model::Skill* skill =
            repository::byId(cat.skills, cat.skillIdx, id);
        lines.push_back(skill ? "· " + skill->name : std::string("· ?"));
    }

    const std::size_t pages =
        ids.empty() ? 1 : (ids.size() + kSkillsPerPage - 1) / kSkillsPerPage;
    const std::size_t current = std::min(page, pages - 1);

    auto keyboard = std::make_shared<TgBot::InlineKeyboardMarkup>();
    // Кнопка на каждый навык страницы — открывает карточку с лестницей.
    for (std::size_t i = current * kSkillsPerPage;
         i < ids.size() && i < (current + 1) * kSkillsPerPage; ++i) {
        const model::Skill* skill =
            repository::byId(cat.skills, cat.skillIdx, ids[i]);
        keyboard->inlineKeyboard.push_back(
            {cbButton("sk:card:" + std::to_string(ids[i]),
                      skill ? skill->name : std::string("?"))});
    }
    if (pages > 1) {
        std::vector<TgBot::InlineKeyboardButton::Ptr> nav;
        if (current > 0)
            nav.push_back(cbButton("sk:list:" + std::to_string(current - 1),
                                   "← Назад"));
        if (current + 1 < pages)
            nav.push_back(
                cbButton("sk:list:" + std::to_string(current + 1), "Далее →"));
        keyboard->inlineKeyboard.push_back(nav);
    }
    keyboard->inlineKeyboard.push_back({cbButton("sh:sheet", "← К листу")});

    tg.getApi().sendMessage(
        chatId,
        views::listPage("📚 Все навыки (ступени схлопнуты)", lines, current,
                        kSkillsPerPage),
        nullptr, nullptr, keyboard);
}

// Карточка навыка: статус, лестница ступеней, требования; кнопки — обучение
// (общая проверка /train) и возврат к списку/листу.
void sendSkillCard(TgBot::Bot& tg, game::CharacterService& chars,
                   const repository::Catalog& cat, std::int64_t chatId,
                   int skillId) {
    const auto sheet = chars.activeSheet(chatId);
    if (!sheet) {
        CommandBus::reply(tg, chatId,
                          "Активный персонаж не выбран. Список: /characters.");
        return;
    }
    const game::SkillFamilies families(cat);
    auto keyboard = std::make_shared<TgBot::InlineKeyboardMarkup>();
    // Обучение открывает общий экран проверки (tr:pick:s:<id>) — цена и
    // предпосылки считаются там же, без дублирования правил.
    keyboard->inlineKeyboard.push_back(
        {cbButton("tr:pick:s:" + std::to_string(skillId), "🎓 Обучение"),
         cbButton("sk:list:0", "← Все навыки"),
         cbButton("sh:sheet", "← К листу")});
    tg.getApi().sendMessage(chatId,
                            views::skillCard(cat, *sheet, families, skillId),
                            nullptr, nullptr, keyboard);
}

}  // namespace

// ------------------- Разделы reply-меню активного персонажа ----------------
// (diagrams/prompt.txt): вызываются из текстового обработчика BotApp по
// кнопкам reply-клавиатуры.

// [Навыки]: сводка по формату ТЗ (шапка умеет уровень/совершенствование,
// группы оглавлены талантом класса). Reply-клавиатура меняется на
// [Обучение]/[Назад].
void showSkillsSummary(TgBot::Bot& tg, SessionStore& sessions,
                       game::CharacterService& chars,
                       const repository::Catalog& cat, std::int64_t chatId) {
    const auto sheet = chars.activeSheet(chatId);
    if (!sheet) {
        CommandBus::reply(tg, chatId,
                          "Активный персонаж не выбран. Список: /characters.");
        return;
    }
    Session& session = sessions.forUser(chatId);
    session.screen = Screen::SkillsMenu;
    const game::SkillFamilies families(cat);
    tg.getApi().sendMessage(chatId, views::skillsSummary(cat, *sheet, families),
                            nullptr, nullptr, skillsMenuKeyboard());
}

// [Заклинания]: простой список изученных заклинаний, кнопка на каждое
// открывает описание из справочника (desc:spells:<id>).
void showSpellsList(TgBot::Bot& tg, game::CharacterService& chars,
                    const repository::Catalog& cat, std::int64_t chatId) {
    const auto sheet = chars.activeSheet(chatId);
    if (!sheet) {
        CommandBus::reply(tg, chatId,
                          "Активный персонаж не выбран. Список: /characters.");
        return;
    }
    std::ostringstream text;
    text << "✨ Заклинания «" << sheet->character.name
         << "»: " << sheet->spellIds.size() << "\n";
    if (sheet->spellIds.empty()) text << "Список пуст. Обучение — /train.";
    auto keyboard = std::make_shared<TgBot::InlineKeyboardMarkup>();
    std::vector<TgBot::InlineKeyboardButton::Ptr> row;
    for (const int id : sheet->spellIds) {
        const model::Spell* spell =
            repository::byId(cat.spells, cat.spellIdx, id);
        text << "· " << (spell ? spell->name : std::string("?")) << "\n";
        row.push_back(cbButton("desc:spells:" + std::to_string(id),
                               spell ? spell->name : std::string("?")));
        if (row.size() == 2) {
            keyboard->inlineKeyboard.push_back(row);
            row.clear();
        }
    }
    if (!row.empty()) keyboard->inlineKeyboard.push_back(row);
    tg.getApi().sendMessage(chatId, text.str(), nullptr, nullptr, keyboard);
}

// [Экипировка]: что надето, по слотам; кнопка на предмет — описание из
// справочника (desc:items:<templateId>).
void showEquipmentList(TgBot::Bot& tg, game::CharacterService& chars,
                       const repository::Catalog& cat, std::int64_t chatId) {
    const auto sheet = chars.activeSheet(chatId);
    if (!sheet) {
        CommandBus::reply(tg, chatId,
                          "Активный персонаж не выбран. Список: /characters.");
        return;
    }
    std::ostringstream text;
    text << "🎒 Экипировка «" << sheet->character.name << "»\n";
    auto keyboard = std::make_shared<TgBot::InlineKeyboardMarkup>();
    if (sheet->equipment.empty()) {
        text << "Ничего не надето. Надеть — /inventory или /give.";
    } else {
        for (const auto& [slotId, instanceId] : sheet->equipment) {
            const model::ItemInstance* item = sheet->findItem(instanceId);
            const model::ItemTemplate* tpl =
                item ? repository::byId(cat.items, cat.itemIdx,
                                        item->templateId)
                     : nullptr;
            const model::EquipmentSlot* slot = repository::byId(
                cat.equipmentSlots, cat.equipmentSlotIdx, slotId);
            text << (slot ? slot->name : std::string("?")) << ": "
                 << (tpl ? tpl->name : std::string("?")) << "\n";
            if (tpl)
                keyboard->inlineKeyboard.push_back(
                    {cbButton("desc:items:" + std::to_string(tpl->id),
                              tpl->name)});
        }
    }
    tg.getApi().sendMessage(chatId, text.str(), nullptr, nullptr, keyboard);
}

// [Артефакты]: все артефакты персонажа текущего мира (у надетых — слот);
// кнопка на артефакт — описание из справочника (desc:artifacts:<id>).
void showArtifactsList(TgBot::Bot& tg, game::CharacterService& chars,
                       const repository::Catalog& cat, std::int64_t chatId) {
    const auto sheet = chars.activeSheet(chatId);
    if (!sheet) {
        CommandBus::reply(tg, chatId,
                          "Активный персонаж не выбран. Список: /characters.");
        return;
    }
    std::map<int, int> wornByArtifact;  // artifact_id -> слот
    for (const auto& [slotId, artifactId] : sheet->artifactSlots)
        wornByArtifact[artifactId] = slotId;

    std::ostringstream text;
    text << "💎 Артефакты «" << sheet->character.name
         << "»: " << sheet->artifactIds.size() << "\n";
    if (sheet->artifactIds.empty()) text << "Список пуст. Выдача: /artifacts.";
    auto keyboard = std::make_shared<TgBot::InlineKeyboardMarkup>();
    for (const int id : sheet->artifactIds) {
        const model::Artifact* artifact =
            repository::byId(cat.artifacts, cat.artifactIdx, id);
        const std::string name = artifact ? artifact->name : std::string("?");
        text << "· " << name;
        if (const auto worn = wornByArtifact.find(id);
            worn != wornByArtifact.end()) {
            const model::ArtifactSlot* slot = repository::byId(
                cat.artifactSlots, cat.artifactSlotIdx, worn->second);
            text << " (" << (slot ? slot->name : std::string("?")) << ")";
        }
        text << "\n";
        keyboard->inlineKeyboard.push_back(
            {cbButton("desc:artifacts:" + std::to_string(id), name)});
    }
    tg.getApi().sendMessage(chatId, text.str(), nullptr, nullptr, keyboard);
}

// Лист персонажа с кнопками разделов — единая точка отрисовки для
// /character и возврата из вложенных экранов (sh:sheet). Структура повторяет
// учёт геймсмастера: короткие блоки на экране, полные списки — за кнопками.
// Публичная, чтобы портал мог перерисовать лист после перехода (см.
// portals.cpp).
void sendSheet(TgBot::Bot& tg, game::CharacterService& chars,
               const repository::Catalog& cat, std::int64_t chatId) {
    const auto sheet = chars.activeSheet(chatId);
    if (!sheet) {
        CommandBus::reply(
            tg, chatId,
            "Активный персонаж не выбран. Список: /characters, создание: "
            "/newchar.");
        return;
    }
    auto keyboard = std::make_shared<TgBot::InlineKeyboardMarkup>();
    keyboard->inlineKeyboard.push_back(
        {cbButton("sh:inv", "🎒 Вещи"), cbButton("sk:list:0", "📚 Навыки")});
    keyboard->inlineKeyboard.push_back(
        {cbButton("sh:spells", "✨ Заклинания"),
         cbButton("sh:artifacts", "💎 Артефакты")});
    keyboard->inlineKeyboard.push_back(
        {cbButton("sh:army", "🐎 Армия"), cbButton("tp:list", "🚪 Портал")});
    // Что осталось в других мирах — отдельная кнопка на каждый мир.
    if (!sheet->elsewhere.empty()) {
        std::vector<TgBot::InlineKeyboardButton::Ptr> nav;
        for (const model::ElsewhereWorld& entry : sheet->elsewhere)
            nav.push_back(cbButton(
                "sh:else:" + std::to_string(entry.worldId),
                "🌍 " + (entry.worldId == 0
                             ? std::string("вне мира")
                             : views::worldName(cat, entry.worldId))));
        keyboard->inlineKeyboard.push_back(nav);
    }
    tg.getApi().sendMessage(chatId, views::sheetCard(cat, *sheet), nullptr,
                            nullptr, keyboard);
}

void registerCharacter(CommandBus& bus, TgBot::Bot& tg,
                       SessionStore& sessions, game::CharacterService& chars,
                       repository::CharacterDao& dao,
                       const repository::Catalog& cat) {
    bus.command("characters",
                [&tg, &chars, &dao, &cat](TgBot::Message::Ptr message) {
                    showCharacterList(tg, dao, chars, cat, message->chat->id,
                                      displayNameOf(message));
                });

    bus.command("newchar", [&tg, &sessions](TgBot::Message::Ptr message) {
        Session& session = sessions.forUser(message->chat->id);
        session.awaiting = Input::CharName;
        CommandBus::reply(tg, message->chat->id,
                          "Введите имя нового персонажа:");
    });

    // Лист активного персонажа (/character). Один структурированный экран:
    // ступени навыков схлопнуты, подробности — на отдельных экранах
    // (список навыков и карточка навыка).
    bus.command("character",
                [&tg, &chars, &cat](TgBot::Message::Ptr message) {
                    sendSheet(tg, chars, cat, message->chat->id);
                });

    // Возврат к листу из вложенных экранов (список навыков, карточка навыка).
    bus.callback("sh:sheet",
                 [&tg, &chars, &cat](TgBot::CallbackQuery::Ptr query) {
                     sendSheet(tg, chars, cat,
                               CommandBus::chatIdOf(query));
                 });

    // Экраны разделов листа: заклинания, армия, имущество другого мира.
    // «Вещи» (sh:inv) открывает инвентарь, «Артефакты» (sh:artifacts) —
    // экран артефактов; их колбэки регистрируют свои модули.
    bus.callback("sh:spells",
                 [&tg, &chars, &cat](TgBot::CallbackQuery::Ptr query) {
                     sendSpells(tg, chars, cat, CommandBus::chatIdOf(query));
                 });

    bus.callback("sh:army",
                 [&tg, &chars, &cat](TgBot::CallbackQuery::Ptr query) {
                     sendArmy(tg, chars, cat, CommandBus::chatIdOf(query));
                 });

    bus.callback("sh:else:",
                 [&tg, &chars, &cat](TgBot::CallbackQuery::Ptr query) {
                     const std::string& data = query->data.value_or("");
                     // "sh:else:" — 8 символов, дальше id мира.
                     sendElsewhere(tg, chars, cat,
                                   CommandBus::chatIdOf(query),
                                   std::stoi(data.substr(8)));
                 });

    // Экран «Все навыки» (страница свёрнутого списка) и карточка навыка.
    bus.callback("sk:list:",
                 [&tg, &chars, &cat](TgBot::CallbackQuery::Ptr query) {
                     const std::string& data = query->data.value_or("");
                     // "sk:list:" — 8 символов, дальше номер страницы (с нуля).
                     sendSkillList(tg, chars, cat,
                                   CommandBus::chatIdOf(query),
                                   std::stoul(data.substr(8)));
                 });

    bus.callback("sk:card:",
                 [&tg, &chars, &cat](TgBot::CallbackQuery::Ptr query) {
                     const std::string& data = query->data.value_or("");
                     // "sk:card:" — 8 символов, дальше id навыка.
                     sendSkillCard(tg, chars, cat, CommandBus::chatIdOf(query),
                                   std::stoi(data.substr(8)));
                 });

    // Выбор активного персонажа из списка /characters.
    bus.callback("csel:", [&tg, &sessions, &chars, &dao,
                           &cat](TgBot::CallbackQuery::Ptr query) {
        const std::int64_t chatId = CommandBus::chatIdOf(query);
        const std::string& data = query->data.value_or("");
        // "csel:" — 5 символов, дальше id персонажа.
        const int characterId = std::stoi(data.substr(5));
        const int playerId = dao.findOrCreatePlayer(chatId, "");
        // Существование и владение проверяем ДО selectActive: иначе
        // несуществующий id ушёл бы в player.active_character_id (FK
        // fk_player_active_character) и упал бы вместо внятного ответа.
        const std::optional<model::Character> ch =
            dao.getCharacter(characterId);
        if (!ch || ch->playerId != playerId) {
            CommandBus::reply(tg, chatId,
                              "Персонаж не найден (устаревшая кнопка?).");
            return;
        }
        const auto sheet = chars.selectActive(playerId, characterId);
        if (!sheet) {
            CommandBus::reply(tg, chatId,
                              "Персонаж не найден (устаревшая кнопка?).");
            return;
        }
        // Активный персонаж выбран — показывается reply-меню разделов
        // персонажа (по ТЗ): Навыки/Заклинания/Экипировка/Артефакты/Назад.
        Session& session = sessions.forUser(chatId);
        session.screen = Screen::CharacterMenu;
        CommandBus::reply(tg, chatId,
                          "Активный персонаж: «" + sheet->character.name +
                              "».\n" + views::sheetCard(cat, *sheet),
                          characterMenuKeyboard());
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
    bus.callback("cdgo:", [&tg, &sessions, &dao, &chars,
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
                              "» удалён.", mainMenuKeyboard());
        // Меню сбрасываем в главное: активный персонаж мог быть удалён.
        sessions.forUser(chatId).screen = Screen::Main;
        // Свежий список — чтобы пользователь сразу видел результат.
        showCharacterList(tg, dao, chars, cat, chatId, "");
    });

    // Шаг диалога: мир → класс. Диалог открыт, пока есть имя (ввод
    // завершён, создание нет); после рестарта бота или завершения
    // создания устаревшая кнопка не должна задавать мир.
    bus.callback("nc:world:", [&tg, &sessions,
                               &cat](TgBot::CallbackQuery::Ptr query) {
        const std::int64_t chatId = CommandBus::chatIdOf(query);
        const std::string& data = query->data.value_or("");
        Session& session = sessions.forUser(chatId);
        if (session.newCharName.empty()) {
            CommandBus::reply(
                tg, chatId,
                "Диалог создания завершён (устаревшая кнопка). Создать "
                "нового персонажа: /newchar.");
            return;
        }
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
        const bool exhausted =
            session.newCharCircles >= game::ClassRules::kInitialCircles;
        if (!sheet || exhausted ||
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
        Session& menu = sessions.forUser(chatId);
        menu.screen = Screen::CharacterMenu;
        CommandBus::reply(tg, chatId,
                          "Начальные круги выбраны — персонаж «" +
                              sheet->character.name + "» готов.\n" +
                              views::sheetCard(cat, *sheet),
                          characterMenuKeyboard());
    });

    // Кнопка «➕ Добавить персонажа» из списка персонажей: тот же диалог,
    // что по /newchar (имя → мир → класс → круги Мага).
    bus.callback("nc:add", [&tg, &sessions](TgBot::CallbackQuery::Ptr query) {
        const std::int64_t chatId = CommandBus::chatIdOf(query);
        Session& session = sessions.forUser(chatId);
        session.awaiting = Input::CharName;
        CommandBus::reply(tg, chatId, "Введите имя нового персонажа:");
    });

    // Кнопки описаний на разделах персонажа: карточка справочника по коду
    // категории ("items"/"spells"/"artifacts") и id записи.
    bus.callback("desc:", [&tg, &cat](TgBot::CallbackQuery::Ptr query) {
        const std::string& data = query->data.value_or("");
        // "desc:<code>:<id>" — код после первого ':' (5 символов), id после
        // второго.
        const std::size_t second = data.find(':', 5);
        if (second == std::string::npos) return;
        wiki::sendEntityCard(tg, cat, CommandBus::chatIdOf(query),
                             data.substr(5, second - 5),
                             std::stoi(data.substr(second + 1)));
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
