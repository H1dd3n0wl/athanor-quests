#include "wiki.hpp"

#include "CatalogQuery.hpp"
#include "keyboards.hpp"
#include "views/catalog_views.hpp"
#include "views/sheet_view.hpp"

#include <cstdint>
#include <sstream>
#include <string>
#include <vector>

namespace bot::wiki {

namespace {

// Коды категорий в колбэк-данных ("wiki:cat:<code>:<page>"). label —
// подпись inline-кнопки в меню поиска (строчная, как принято у кнопок
// выбора категории поиска: «предметы», «навыки», …).
struct Category {
    const char* code;   // "items", ...
    const char* title;  // «Предметы»
    const char* label;  // «предметы»
};

constexpr Category kCategories[] = {
    {"items", "Предметы", "предметы"},
    {"skills", "Навыки", "навыки"},
    {"spells", "Заклинания", "заклинания"},
    {"creatures", "Существа", "существа"},
    {"fractions", "Фракции", "фракции"},
    {"horses", "Лошади", "лошади"},
    {"stones", "Камни", "камни"},
    {"potions", "Зелья", "зелья"},
    {"artifacts", "Артефакты", "артефакты"},
};

// Категория по коду (nullptr, если код устарел).
const Category* findCategory(const std::string& code) {
    for (const Category& category : kCategories)
        if (code == category.code) return &category;
    return nullptr;
}

constexpr std::size_t kPageSize = 8;  // строк списка на странице

// Строки списка одной категории из результатов последнего запроса.
std::vector<std::string> categoryLines(const repository::Catalog& cat,
                                       const game::GlobalSearch& found,
                                       const std::string& code) {
    std::vector<std::string> lines;
    if (code == "items")
        for (const auto* item : found.items)
            lines.push_back(views::itemLine(cat, *item));
    else if (code == "skills")
        for (const auto* skill : found.skills)
            lines.push_back(views::skillLine(cat, *skill));
    else if (code == "spells")
        for (const auto* spell : found.spells)
            lines.push_back(views::spellLine(cat, *spell));
    else if (code == "creatures")
        for (const auto* creature : found.creatures)
            lines.push_back(views::creatureLine(cat, *creature));
    else if (code == "fractions")
        for (const auto* fraction : found.fractions)
            lines.push_back(views::fractionLine(cat, *fraction));
    else if (code == "horses")
        for (const auto* horse : found.horses)
            lines.push_back(views::horseLine(cat, *horse));
    else if (code == "stones")
        for (const auto* stone : found.stones)
            lines.push_back(views::stoneLine(cat, *stone));
    else if (code == "potions")
        for (const auto* potion : found.potions)
            lines.push_back(views::potionLine(cat, *potion));
    else if (code == "artifacts")
        for (const auto* artifact : found.artifacts)
            lines.push_back(views::artifactLine(cat, *artifact));
    return lines;
}

// id записей категории (для колбэков карточек) — в том же порядке, что и
// categoryLines.
std::vector<int> categoryIds(const game::GlobalSearch& found,
                             const std::string& code) {
    std::vector<int> ids;
    if (code == "items")
        for (const auto* item : found.items) ids.push_back(item->id);
    else if (code == "skills")
        for (const auto* skill : found.skills) ids.push_back(skill->id);
    else if (code == "spells")
        for (const auto* spell : found.spells) ids.push_back(spell->id);
    else if (code == "creatures")
        for (const auto* creature : found.creatures)
            ids.push_back(creature->id);
    else if (code == "fractions")
        for (const auto* fraction : found.fractions)
            ids.push_back(fraction->id);
    else if (code == "horses")
        for (const auto* horse : found.horses) ids.push_back(horse->id);
    else if (code == "stones")
        for (const auto* stone : found.stones) ids.push_back(stone->id);
    else if (code == "potions")
        for (const auto* potion : found.potions) ids.push_back(potion->id);
    else if (code == "artifacts")
        for (const auto* artifact : found.artifacts)
            ids.push_back(artifact->id);
    return ids;
}

// Сводка: «Найдено N по запросу „...“» + кнопки категорий с результатами.
void sendSummary(TgBot::Bot& tg, SessionStore& sessions,
                 const repository::Catalog& cat, std::int64_t chatId) {
    const Session& session = sessions.forUser(chatId);
    const game::GlobalSearch found = game::searchAll(cat, session.lastQuery);
    std::ostringstream text;
    if (found.total() == 0) {
        text << "По запросу «" << session.lastQuery << "» ничего не найдено.";
        CommandBus::reply(tg, chatId, text.str());
        return;
    }
    text << "Найдено " << found.total() << " по запросу «" << session.lastQuery
         << "»:\n";
    auto keyboard = std::make_shared<TgBot::InlineKeyboardMarkup>();
    std::vector<std::shared_ptr<TgBot::InlineKeyboardButton>> row;
    for (const Category& category : kCategories) {
        const std::vector<std::string> lines =
            categoryLines(cat, found, category.code);
        if (lines.empty()) continue;
        text << "  " << category.title << ": " << lines.size() << "\n";
        row.push_back(cbButton("wiki:cat:" + std::string(category.code) + ":0",
                               std::string(category.title) + " (" +
                                   std::to_string(lines.size()) + ")"));
        if (row.size() == 2) {
            keyboard->inlineKeyboard.push_back(row);
            row.clear();
        }
    }
    if (!row.empty()) keyboard->inlineKeyboard.push_back(row);
    tg.getApi().sendMessage(chatId, text.str(), nullptr, nullptr, keyboard);
}

// Страница списка категории: строки + навигация + кнопки карточек.
void sendCategoryPage(TgBot::Bot& tg, SessionStore& sessions,
                      const repository::Catalog& cat, std::int64_t chatId,
                      const std::string& code, std::size_t page) {
    const Category* category = findCategory(code);
    if (!category) return;
    const Session& session = sessions.forUser(chatId);
    const game::GlobalSearch found = game::searchAll(cat, session.lastQuery);
    const std::vector<std::string> lines = categoryLines(cat, found, code);
    const std::vector<int> ids = categoryIds(found, code);

    CommandBus::reply(tg, chatId,
                      views::listPage(category->title, lines, page, kPageSize));

    const std::size_t total =
        lines.empty() ? 1 : (lines.size() + kPageSize - 1) / kPageSize;
    const std::size_t current = std::min(page, total - 1);

    auto keyboard = std::make_shared<TgBot::InlineKeyboardMarkup>();
    // Кнопки карточек текущей страницы (по строке списка).
    std::vector<std::shared_ptr<TgBot::InlineKeyboardButton>> row;
    for (std::size_t i = current * kPageSize;
         i < std::min(lines.size(), (current + 1) * kPageSize); ++i) {
        row.push_back(cbButton("wiki:card:" + code + ":" +
                                   std::to_string(ids[i]),
                               lines[i]));
        if (row.size() == 2) {
            keyboard->inlineKeyboard.push_back(row);
            row.clear();
        }
    }
    if (!row.empty()) keyboard->inlineKeyboard.push_back(row);
    // Навигация.
    if (total > 1) {
        std::vector<std::shared_ptr<TgBot::InlineKeyboardButton>> nav;
        if (current > 0)
            nav.push_back(cbButton("wiki:cat:" + code + ":" +
                                       std::to_string(current - 1),
                                   "◀️"));
        nav.push_back(cbButton("wnoop:",
                               std::to_string(current + 1) + "/" +
                                   std::to_string(total)));
        if (current + 1 < total)
            nav.push_back(cbButton("wiki:cat:" + code + ":" +
                                       std::to_string(current + 1),
                                   "▶️"));
        keyboard->inlineKeyboard.push_back(nav);
    }
    keyboard->inlineKeyboard.push_back(
        {cbButton("wiki:sum", "↩️ К сводке")});
    tg.getApi().sendMessage(chatId, "Выберите запись для карточки:",
                           nullptr, nullptr, keyboard);
}

// Карточка записи по id (без участия последнего запроса). withBack —
// кнопка «↩️ К списку»: нужна только в браузере справочника, где список —
// страница последнего поиска.
void sendCard(TgBot::Bot& tg, const repository::Catalog& cat,
              std::int64_t chatId, const std::string& code, int id,
              bool withBack = true) {
    // Результаты поиска не пересчитываются: карточка строится по id из
    // callback-данных кнопки, поэтому запись может не входить в результаты
    // последнего запроса (остались кнопки старой выдачи) — на построение
    // карточки это не влияет, Catalog читается напрямую по id.
    std::string text;
    if (code == "items") {
        const model::ItemTemplate* item =
            repository::byId(cat.items, cat.itemIdx, id);
        if (item) text = views::itemCard(cat, *item);
    } else if (code == "skills") {
        const model::Skill* skill =
            repository::byId(cat.skills, cat.skillIdx, id);
        if (skill) text = views::skillCard(cat, *skill);
    } else if (code == "spells") {
        const model::Spell* spell =
            repository::byId(cat.spells, cat.spellIdx, id);
        if (spell) text = views::spellCard(cat, *spell);
    } else if (code == "creatures") {
        const model::Creature* creature =
            repository::byId(cat.creatures, cat.creatureIdx, id);
        if (creature) text = views::creatureCard(cat, *creature);
    } else if (code == "fractions") {
        const model::Fraction* fraction =
            repository::byId(cat.fractions, cat.fractionIdx, id);
        if (fraction) text = views::fractionCard(cat, *fraction);
    } else if (code == "horses") {
        const model::Horse* horse =
            repository::byId(cat.horses, cat.horseIdx, id);
        if (horse) text = views::horseCard(cat, *horse);
    } else if (code == "stones") {
        const model::Stone* stone =
            repository::byId(cat.stones, cat.stoneIdx, id);
        if (stone) text = views::stoneCard(cat, *stone);
    } else if (code == "potions") {
        const model::Potion* potion =
            repository::byId(cat.potions, cat.potionIdx, id);
        if (potion) text = views::potionCard(cat, *potion);
    } else if (code == "artifacts") {
        const model::Artifact* artifact =
            repository::byId(cat.artifacts, cat.artifactIdx, id);
        if (artifact) text = views::artifactCard(cat, *artifact);
    }
    if (text.empty()) {
        CommandBus::reply(tg, chatId, "Запись не найдена (устаревшая кнопка?).");
        return;
    }
    if (!withBack) {
        CommandBus::reply(tg, chatId, views::truncate(text, 4000));
        return;
    }
    auto keyboard = std::make_shared<TgBot::InlineKeyboardMarkup>();
    keyboard->inlineKeyboard.push_back(
        {cbButton("wiki:cat:" + code + ":0", "↩️ К списку")});
    tg.getApi().sendMessage(chatId, views::truncate(text, 4000), nullptr,
                            nullptr, keyboard);
}

// Разбор "code:page" / "code:id" из данных колбэка после префикса.
std::pair<std::string, std::size_t> splitData(const std::string& data,
                                              std::size_t offset) {
    const std::size_t colon = data.find(':', offset);
    if (colon == std::string::npos) return {data.substr(offset), 0};
    return {data.substr(offset, colon - offset),
            std::stoul(data.substr(colon + 1))};
}

}  // namespace

void sendEntityCard(TgBot::Bot& tg, const repository::Catalog& cat,
                    std::int64_t chatId, const std::string& code, int id) {
    // Карточка без кнопки «К списку»: экраны разделов персонажа не
    // привязаны к поисковому запросу.
    sendCard(tg, cat, chatId, code, id, false);
}

void startSearch(TgBot::Bot& tg, SessionStore& sessions,
                 std::int64_t chatId) {
    Session& session = sessions.forUser(chatId);
    session.awaiting = Input::SearchQuery;
    session.searchCategory = "";  // по умолчанию — вся энциклопедия

    // Уточнение категории inline-кнопкой ("wcat:<code>"): нажатие
    // перекидывает ждущий запрос внутрь одного раздела.
    auto keyboard = std::make_shared<TgBot::InlineKeyboardMarkup>();
    std::vector<std::shared_ptr<TgBot::InlineKeyboardButton>> row;
    for (const Category& category : kCategories) {
        row.push_back(cbButton("wcat:" + std::string(category.code),
                               category.label));
        if (row.size() == 3) {
            keyboard->inlineKeyboard.push_back(row);
            row.clear();
        }
    }
    if (!row.empty()) keyboard->inlineKeyboard.push_back(row);
    tg.getApi().sendMessage(
        chatId,
        "Введите запрос для поиска по всей энциклопедии или уточните "
        "категорию поиска.",
        nullptr, nullptr, keyboard);
}

void registerWiki(CommandBus& bus, TgBot::Bot& tg, SessionStore& sessions,
                  const repository::Catalog& cat) {
    bus.command("search", [&tg, &sessions](TgBot::Message::Ptr message) {
        startSearch(tg, sessions, message->chat->id);
    });

    // Выбор категории в меню поиска: следующие запросы ищутся только в
    // выбранном разделе (см. Session::searchCategory).
    bus.callback("wcat:",
                 [&tg, &sessions](TgBot::CallbackQuery::Ptr query) {
                     const std::int64_t chatId = CommandBus::chatIdOf(query);
                     const std::string& data = query->data.value_or("");
                     // "wcat:" — 5 символов, дальше код категории.
                     const Category* category =
                         findCategory(data.substr(5));
                     if (!category) {
                         CommandBus::reply(tg, chatId,
                                           "Категория устарела (старая "
                                           "кнопка).");
                         return;
                     }
                     Session& session = sessions.forUser(chatId);
                     session.searchCategory = category->code;
                     session.awaiting = Input::SearchQuery;
                     CommandBus::reply(
                         tg, chatId,
                         "Поиск по категории «" + std::string(category->title)
                             + "»: введите запрос.");
                 });

    bus.callback("wiki:cat:",
                 [&tg, &sessions, &cat](TgBot::CallbackQuery::Ptr query) {
                     // 9 — длина префикса "wiki:cat:".
                     const auto [code, page] =
                         splitData(query->data.value_or(""), 9);
                     sendCategoryPage(tg, sessions, cat,
                                      CommandBus::chatIdOf(query), code, page);
                 });

    bus.callback("wiki:card:",
                 [&tg, &sessions, &cat](TgBot::CallbackQuery::Ptr query) {
                     // 10 — длина префикса "wiki:card:".
                     const auto [code, id] =
                         splitData(query->data.value_or(""), 10);
                     sendCard(tg, cat, CommandBus::chatIdOf(query),
                              code, static_cast<int>(id));
                 });

    bus.callback("wiki:sum",
                 [&tg, &sessions, &cat](TgBot::CallbackQuery::Ptr query) {
                     sendSummary(tg, sessions, cat, CommandBus::chatIdOf(query));
                 });

    // Кнопка-счётчик страниц («2/5») — пустой обработчик: нужен только чтобы
    // Telegram не показывал ошибку колбэка при нажатии.
    bus.callback("wnoop:", [](TgBot::CallbackQuery::Ptr) {});
}

void registerAliases(CommandBus& bus, TgBot::Bot& tg, SessionStore& sessions,
                     const repository::Catalog& cat) {
    // Имя команды → код категории; аргумент команды — поисковый запрос
    // (без аргумента — все записи категории, с пагинацией).
    struct Alias {
        const char* command;
        const char* code;
    };
    constexpr Alias kAliases[] = {
        {"item", "items"},       {"spell", "spells"},
        {"skill", "skills"},     {"creature", "creatures"},
        {"fraction", "fractions"}, {"horse", "horses"},
        {"stone", "stones"},     {"potion", "potions"},
        {"artifact", "artifacts"},
    };
    for (const Alias& alias : kAliases) {
        bus.command(alias.command,
                    [&tg, &sessions, &cat, alias](TgBot::Message::Ptr message) {
                        // Аргументы команды — всё после первого пробела.
                        const std::string& text = message->text.value_or("");
                        const std::size_t space = text.find(' ');
                        const std::string query =
                            space == std::string::npos
                                ? std::string()
                                : text.substr(space + 1);
                        Session& session = sessions.forUser(message->chat->id);
                        session.lastQuery = query;
                        session.screen = Screen::Main;
                        sendCategoryPage(tg, sessions, cat,
                                         message->chat->id, alias.code, 0);
                    });
    }
}

void showSearchResults(TgBot::Bot& tg, SessionStore& sessions,
                       const repository::Catalog& cat, std::int64_t chatId,
                       const std::string& query) {
    Session& session = sessions.forUser(chatId);
    session.lastQuery = query;
    session.awaiting = Input::None;
    session.screen = Screen::Main;
    // Категория, выбранная кнопкой меню поиска: результаты ищутся только
    // в ней (страница категории уже фильтруется по lastQuery). После
    // выдачи сбрасываем — дальнейшие запросы идут по всей энциклопедии
    // (навигация по категории продолжит работать через wiki:cat по
    // lastQuery).
    if (!session.searchCategory.empty()) {
        const std::string code = session.searchCategory;
        session.searchCategory.clear();
        sendCategoryPage(tg, sessions, cat, chatId, code, 0);
        return;
    }
    sendSummary(tg, sessions, cat, chatId);
}

}  // namespace bot::wiki
