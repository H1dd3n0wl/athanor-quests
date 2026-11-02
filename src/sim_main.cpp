#include "Config.hpp"
#include "ArtifactService.hpp"
#include "CharacterService.hpp"
#include "ClassRules.hpp"
#include "CommandBus.hpp"
#include "EquipmentService.hpp"
#include "SessionStore.hpp"
#include "TrainingService.hpp"
#include "TravelService.hpp"
#include "artifacts.hpp"
#include "assets.hpp"
#include "character.hpp"
#include "help_text.hpp"
#include "init_db.hpp"
#include "inventory.hpp"
#include "keyboards.hpp"
#include "portals.hpp"
#include "text_router.hpp"
#include "training.hpp"
#include "utils/logger.hpp"
#include "wiki.hpp"

#include <pqxx/pqxx>
#include <tgbot/tgbot.h>

#include <algorithm>
#include <cstdint>
#include <iostream>
#include <nlohmann/json.hpp>
#include <optional>
#include <span>
#include <string>
#include <variant>
#include <vector>

namespace {

// ------------------------------------------------------------------------------
// Фейковый Telegram: вместо HTTP-запросов к api.telegram.org протоколирует
// отправленное в журнал и отвечает боту валидным JSON. Бот не отличает
// ответ от настоящего, исключения и клавиатуры проверяются без токена и сети.
// ------------------------------------------------------------------------------
struct Reply {
    std::string method;  // sendMessage / answerCallbackQuery / …
    std::string text;    // поле «text» (пусто для прочих методов)
    std::string markup;  // поле «reply_markup» (JSON-строка)
};

class FakeTelegram final : public TgBot::HttpClient {
public:
    std::string makeRequest(const std::string& url,
                            std::span<const TgBot::HttpFormField> fields)
        const override {
        // Путь «.../bot<token>/<method>» — метод после последнего «/».
        const std::string method = url.substr(url.find_last_of('/') + 1);
        Reply reply;
        reply.method = method;
        for (const TgBot::HttpFormField& field : fields) {
            const std::string* value =
                std::get_if<std::string>(&field.value);
            if (value == nullptr) continue;
            if (field.name == "text") reply.text = *value;
            if (field.name == "reply_markup") reply.markup = *value;
        }
        log_.push_back(std::move(reply));
        return responseFor(method);
    }

    const std::vector<Reply>& log() const { return log_; }

private:
    // mutable: makeRequest() const обязан писать журнал.
    mutable std::vector<Reply> log_;

    // Минимально валидные ответы: Api::sendRequest ждёт {"ok":true,"result":…},
    // при отказе (ok=false) бросает TgException.
    static std::string responseFor(const std::string& method) {
        if (method == "answerCallbackQuery")
            return R"({"ok":true,"result":true})";
        if (method.rfind("send", 0) == 0 ||
            method == "editMessageText" ||
            method == "editMessageReplyMarkup") {
            static int id = 0;
            nlohmann::json result = {{"message_id", ++id},
                                     {"date", 1735689600},
                                     {"text", ""},
                                     {"chat", {{"id", 1},
                                               {"type", "private"}}}};
            return nlohmann::json({{"ok", true}, {"result", result}}).dump();
        }
        return R"({"ok":true,"result":true})";
    }
};

// ------------------------------------------------------------------------------
// Простая проверочная обвязка
// ------------------------------------------------------------------------------
int failures = 0;

void check(bool ok, const std::string& name) {
    std::cout << (ok ? "  ✓ " : "  ✗ ") << name << "\n";
    if (!ok) ++failures;
}

using Callbacks = std::vector<std::string>;  // callback_data кнопок экрана
using KbTexts = std::vector<std::string>;    // тексты кнопок reply-клавиатуры

// Первая (последняя по журналу отправки) inline-клавиатура: callback_data всех
// её кнопок. Листаем журнал с конца — важно после нескольких sendMessage.
Callbacks inlineCallbacksOf(const FakeTelegram& tg) {
    Callbacks out;
    for (auto it = tg.log().rbegin(); it != tg.log().rend(); ++it) {
        if (it->markup.empty()) continue;
        const nlohmann::json markup = nlohmann::json::parse(it->markup);
        const auto kb = markup.find("inline_keyboard");
        if (kb == markup.end()) continue;
        for (const auto& row : *kb)
            for (const auto& button : row)
                if (const auto data = button.find("callback_data");
                    data != button.end())
                    out.push_back(*data);
        if (out.empty()) continue;
        return out;  // первый экран с кнопками — последний по отправке
    }
    return out;
}

// Тексты кнопок первой (последней по отправке) reply-клавиатуры.
KbTexts replyKeyboardOf(const FakeTelegram& tg) {
    for (auto it = tg.log().rbegin(); it != tg.log().rend(); ++it) {
        if (it->markup.empty()) continue;
        const nlohmann::json markup = nlohmann::json::parse(it->markup);
        const auto kb = markup.find("keyboard");
        if (kb == markup.end()) continue;
        KbTexts up;
        for (const auto& row : *kb)
            for (const auto& button : row)
                if (const auto text = button.find("text");
                    text != button.end())
                    up.push_back(*text);
        if (up.empty()) continue;
        return up;
    }
    return {};
}

// Текст последнего отправленного сообщения.
std::optional<std::string> lastText(const FakeTelegram& tg) {
    for (auto it = tg.log().rbegin(); it != tg.log().rend(); ++it)
        if (!it->text.empty()) return it->text;
    return std::nullopt;
}

bool lastTextContains(const FakeTelegram& tg, const std::string& part) {
    const std::optional<std::string> text = lastText(tg);
    return text && text->find(part) != std::string::npos;
}

// Линейка любых отправленных сообщений (последний экран затёрт ответами).
bool anyTextContains(const FakeTelegram& tg, const std::string& part) {
    for (const Reply& reply : tg.log())
        if (!reply.text.empty() &&
            reply.text.find(part) != std::string::npos)
            return true;
    return false;
}

// Последнее отправленное сообщение вообще без inline-клавиатуры?
bool lastMessageInlineFree(const FakeTelegram& tg) {
    return tg.log().empty() || tg.log().back().markup.empty();
}

// Число вызовов Telegram-метода в журнале после момента before.
std::size_t callsSince(const FakeTelegram& tg, std::size_t before,
                       const std::string& method) {
    std::size_t out = 0;
    for (std::size_t i = before; i < tg.log().size(); ++i)
        if (tg.log()[i].method == method) ++out;
    return out;
}

// Текст в любом сообщении, отправленном после момента before: page-ответы
// шлют список и носитель клавиатуры двумя сообщениями — «Последнее
// сообщение» здесь не подходит.
bool anyTextSince(const FakeTelegram& tg, std::size_t before,
                  const std::string& part) {
    for (std::size_t i = before; i < tg.log().size(); ++i)
        if (!tg.log()[i].text.empty() &&
            tg.log()[i].text.find(part) != std::string::npos)
            return true;
    return false;
}

// Первое callback_data с данным префиксом на последнем экране кнопок.
std::optional<std::string> firstButton(const FakeTelegram& tg,
                                       const std::string& prefix) {
    for (const std::string& data : inlineCallbacksOf(tg))
        if (data.rfind(prefix, 0) == 0) return data;
    return std::nullopt;
}

}  // namespace

// ------------------------------------------------------------------------------
// Сценарий: полный цикл нажатий — успех, старые кнопки, рестарт бота.
// ------------------------------------------------------------------------------
int main() {
    app::Config cfg = app::configFromEnv();
    requireDataLayout();

    pqxx::connection conn = connect_or_throw(cfg.pgDsn);
    bool schema_present = false;
    {
        pqxx::nontransaction tx(conn);
        schema_present =
            tx.exec("SELECT to_regclass('public.world') IS NOT NULL")[0][0]
                .as<bool>();
    }
    if (!schema_present)
        apply_migration(conn, cfg.migrationsDir + "/V1__initial_schema.sql");
    apply_migration(conn, cfg.migrationsDir + "/V2__game_state.sql");
    apply_migration(conn, cfg.migrationsDir + "/V3__character_ext.sql");
    apply_migration(conn, cfg.migrationsDir + "/V4__skill_training.sql");
    apply_migration(conn, cfg.migrationsDir + "/V5__item_equipment.sql");
    apply_migration(conn, cfg.migrationsDir + "/V6__world_portals.sql");
    apply_migration(conn, cfg.migrationsDir + "/V7__free_notes.sql");
    load_prepared_data(conn, ATHANOR_CONFIG_PATH);
    const repository::Catalog cat = repository::loadCatalog(conn);

    FakeTelegram fake;
    TgBot::Bot tg("SIM", fake);
    repository::CharacterDao dao(conn);
    game::CharacterService chars(dao, cat);
    game::TrainingService training(dao, cat);
    game::EquipmentService equipment(dao, cat);
    game::ArtifactService artifacts(dao, cat);
    game::TravelService travel(dao, cat, chars);
    bot::SessionStore sessions;

    // Wiring ровно как в BotApp.cpp: общая шина и общий маршрутизатор текста.
    bot::CommandBus bus(tg);
    bot::wiki::registerWiki(bus, tg, sessions, cat);
    bot::wiki::registerAliases(bus, tg, sessions, cat);
    bot::chars::registerCharacter(bus, tg, sessions, chars, dao, cat);
    bot::train::registerTraining(bus, tg, sessions, chars, training, cat);
    bot::assets::registerAssets(bus, tg, chars, cat);
    bot::inv::registerInventory(bus, tg, sessions, chars, equipment, cat);
    bot::af::registerArtifacts(bus, tg, chars, artifacts, cat);
    bot::tp::registerPortals(bus, tg, sessions, chars, travel, cat);
    bus.command("start", [&tg, &sessions](TgBot::Message::Ptr message) {
        bot::Session& session = sessions.forUser(message->chat->id);
        session.screen = bot::Screen::Main;
        session.awaiting = bot::Input::None;
        tg.getApi().sendMessage(
            message->chat->id,
            "АтанорКвесты: симуляция, главное меню.\n"
            "Разделы и справка — кнопками ниже.",
            nullptr, nullptr, bot::mainMenuKeyboard());
    });
    bus.command("help",
                [&tg](TgBot::Message::Ptr message) {
                    bot::CommandBus::reply(tg, message->chat->id,
                                           bot::help::text());
                });
    bus.onText([&](TgBot::Message::Ptr message) {
        bot::handleMenuText(tg, sessions, chars, travel, dao, cat, message);
    });

    const std::int64_t chatId = 1;
    auto press = [&](const std::string& data) {
        static int qid = 0;
        TgBot::Message::Ptr message = std::make_shared<TgBot::Message>();
        message->chat = std::make_shared<TgBot::Chat>();
        message->chat->id = chatId;
        auto wrapped = std::make_shared<TgBot::MaybeInaccessibleMessage>();
        wrapped->value = message;

        TgBot::CallbackQuery::Ptr query = std::make_shared<TgBot::CallbackQuery>();
        query->id = "q" + std::to_string(++qid);
        query->from = std::make_shared<TgBot::User>();
        query->from->id = chatId;
        query->message = wrapped;
        query->data = data;
        bus.fireCallback(query);
    };
    auto type = [&](const std::string& text) {
        TgBot::Message::Ptr message = std::make_shared<TgBot::Message>();
        message->chat = std::make_shared<TgBot::Chat>();
        message->chat->id = chatId;
        message->from = std::make_shared<TgBot::User>();
        message->from->id = chatId;
        message->from->firstName = "Симулятор";
        message->text = text;
        bus.fireText(message);
    };
    // Персонажей игрока chatId в БД.
    auto charsInDb = [&]() {
        pqxx::nontransaction tx(conn);
        return tx.exec(
                   "SELECT count(*) FROM character WHERE player_id = "
                   "(SELECT id FROM player WHERE telegram_id = $1)",
                   pqxx::params(chatId))[0][0].as<int>();
    };

    // ----------------- Этап A: полный сценарий создания -------------------
    std::cout << "== Этап A: создание персонажа ==\n";
    type("/start");
    {
        const auto kb = replyKeyboardOf(fake);
        check(std::find(kb.begin(), kb.end(), std::string("Помощь")) != kb.end(),
              "главное меню содержит [Помощь]");
    }
    type("Персонаж");
    check(lastTextContains(fake, "Персонажей нет"),
          "пустой список персонажей");
    check(firstButton(fake, "nc:add").has_value(),
          "кнопка «Добавить персонажа»");

    press("nc:add");
    check(lastTextContains(fake, "Введите имя"), "ожидание имени");

    type("Сим-Персонаж");
    const std::optional<std::string> worldButton = firstButton(fake, "nc:world:");
    check(worldButton.has_value(), "экран выбора мира");
    press(*worldButton);

    const std::optional<std::string> classButton = firstButton(fake, "nc:class:");
    check(classButton.has_value(), "экран выбора класса");
    press(*classButton);

    check(lastTextContains(fake, "создан"),
          "персонаж создан (круг Мага после класса)");
    {
        const auto kb = replyKeyboardOf(fake);
        check(std::find(kb.begin(), kb.end(), std::string("Назад")) != kb.end(),
              "reply-меню персонажа (Навыки…Назад)");
    }
    check(charsInDb() == 1, "в БД ровно один персонаж");

    // ----------------- Этап B: старые кнопки без рестарта -----------------
    std::cout << "== Этап B: устаревшие кнопки создания ==\n";
    // Та же кнопка класса: диалог закрыт — никакого второго персонажа.
    press(*classButton);
    check(lastTextContains(fake, "Диалог создания завершён"),
          "nc:class: после создания — отказ с пояснением");
    check(charsInDb() == 1, "второй персонаж не создан");

    press(*worldButton);
    check(lastTextContains(fake, "Диалог создания завершён"),
          "nc:world: после создания — отказ");

    press("nc:circle:1");
    check(lastTextContains(fake, "Выбор начального круга уже завершён"),
          "nc:circle: устаревшая кнопка безопасна");

    // ----------------- Этап C: навигация и инвентарь -----------------------
    std::cout << "== Этап C: навигация по меню ==\n";

    // Короткий лист (/character): шапка + кошелёк, без inline-клавиатуры.
    std::cout << "  (лист /character)\n";
    type("/character");
    check(lastTextContains(fake, "🎭 «Сим-Персонаж»") &&
              lastTextContains(fake, "Мана") && lastTextContains(fake, "рр"),
          "лист: имя, класс/мир, уровень, мана, кошелёк (Атанор — рр)");
    check(!lastTextContains(fake, "Экипировка") &&
              !lastTextContains(fake, "Вещи") &&
              !lastTextContains(fake, "Заклинания") &&
              !lastTextContains(fake, "Артефакты") &&
              !lastTextContains(fake, "Армия"),
          "лист короткий: без разделов вещей/навыков/… ");
    check(lastMessageInlineFree(fake),
          "лист без inline-клавиатуры при любом способе вывода");
    // Устаревшая inline-кнопка «К листу» из старого чата: колбэк удалён,
    // нажатие лишь снимает «часики» — новых сообщений нет.
    const std::size_t beforeStale = fake.log().size();
    press("sh:sheet");
    check(callsSince(fake, beforeStale, "sendMessage") == 0 &&
              callsSince(fake, beforeStale, "answerCallbackQuery") == 1,
          "sh:sheet (старая кнопка) — тихое снятие «часиков»");
    check(!anyTextContains(fake, "К листу"),
          "новых кнопок «К листу» бот не отправляет вовсе");

    // [Навыки]: ровно одно сообщение — сводка + inline-клавиатура изученных
    // навыков (кнопки — карточки как в справочнике), последним рядом
    // [🎓 Обучение] (tr:start — тот же флоу /train). Reply-меню остаётся
    // меню персонажа: Telegram даёт лишь одну клавиатуру на сообщение и
    // не позволяет редактировать сообщение с reply-клавиатурой.
    const std::size_t beforeSkills = fake.log().size();
    type("Навыки");
    check(anyTextContains(fake, "Сим-Персонаж"), "[Навыки]: сводка");
    check(!anyTextContains(fake, "Все навыки"),
          "[Навыки]: второго экрана «Все навыки» больше нет");
    check(callsSince(fake, beforeSkills, "sendMessage") == 1 &&
              callsSince(fake, beforeSkills, "deleteMessage") == 0,
          "[Навыки]: ровно одно сообщение (сводка + inline-клавиатура)");
    const std::optional<std::string> skillButton =
        firstButton(fake, "sk:card:");
    check(skillButton.has_value(),
          "[Навыки]: inline-клавиатура со всеми изученными навыками");
    check(firstButton(fake, "tr:start").has_value(),
          "[Навыки]: [🎓 Обучение] в конце inline-клавиатуры");
    {
        const auto kb = replyKeyboardOf(fake);
        check(std::find(kb.begin(), kb.end(), std::string("Навыки")) != kb.end(),
              "[Навыки]: reply-меню персонажа не менялось");
    }

    // Карточка навыка — как в справочнике, без inline-кнопок.
    if (skillButton) {
        press(*skillButton);
        check(lastTextContains(fake, "Описание:"),
              "кнопка навыка открывает карточку как в справочнике");
        check(!lastTextContains(fake, "Ступени:") &&
                  lastMessageInlineFree(fake),
              "карточка навыка: без лестницы и без inline-кнопок");
        check(!anyTextContains(fake, "Предпосылки"),
              "«Предпосылки» заменены на «Требования» во всех сообщениях");
    }

    // [🎓 Обучение] (tr:start) на своде навыков — общий флоу /train:
    // ожидание названия, идемпотентно с командой /train. Ожидание снято
    // следующим «Назад».
    press("tr:start");
    check(lastTextContains(fake, "Введите название навыка"),
          "[🎓 Обучение] на своде — ожидание названия (/train)");

    type("Назад");
    check(lastTextContains(fake, "Главное меню") &&
              std::find(replyKeyboardOf(fake).begin(),
                        replyKeyboardOf(fake).end(),
                        std::string("Помощь")) != replyKeyboardOf(fake).end(),
          "[Назад]: всегда главное меню (+ клавиатура главного)");

    // Идемпотентность текстов меню при ожидании ввода: «Обучение» (ярлык
    // флоу /train) повторно — тот же запрос на ввод, а не поиск «Обучение»
    // в справочнике; «Назад» во время ожидания — отмена и назад.
    type("Навыки");
    type("Обучение");
    check(lastTextContains(fake, "Введите название навыка"),
          "[Обучение]: ожидание названия навыка");
    type("Обучение");
    check(lastTextContains(fake, "Введите название навыка") &&
              !lastTextContains(fake, "не найдено"),
          "[Обучение] повторно — идемпотентный запрос, не поиск");
    type("Назад");
    check(lastTextContains(fake, "Главное меню") &&
              !lastTextContains(fake, "не найдено"),
          "[Назад] во время ожидания — отмена и главное меню");
    type("Несуществующий навык");
    check(lastTextContains(fake, "Не понял") &&
              !lastTextContains(fake, "Что-то пошло"),
          "ожидание снято кнопкой: текст больше не считается запросом");

    type("Заклинания");
    check(lastTextContains(fake, "Заклинания"), "[Заклинания]: список");

    type("Инвентарь");
    check(lastTextContains(fake, "Инвентарь «Сим-Персонаж»"),
          "[Инвентарь]: деньги/вещи/записи");
    check(firstButton(fake, "iv:note").has_value(),
          "кнопка «➕ Дописать»");
    press("iv:note");
    type("Корова Джима, заслужил пайку");
    check(lastTextContains(fake, "Записано в инвентарь"),
          "текст уходит в записи мира");
    {
        pqxx::nontransaction tx(conn);
        const int notes = tx.exec(
            "SELECT count(*) FROM character_free_item WHERE note = $1",
            pqxx::params("Корова Джима, заслужил пайку"))[0][0].as<int>();
        check(notes == 1, "запись V7 в БД, привязана к миру персонажа");
    }

    // [Справочник]: меню поиска с уточнением категории (9 inline-кнопок).
    type("Справочник");
    check(lastTextContains(fake,
                           "Введите запрос для поиска по всей "
                           "энциклопедии"),
          "[Справочник]: меню поиска по энциклопедии");
    check(firstButton(fake, "wcat:items").has_value() &&
              firstButton(fake, "wcat:skills").has_value() &&
              firstButton(fake, "wcat:spells").has_value() &&
              firstButton(fake, "wcat:creatures").has_value() &&
              firstButton(fake, "wcat:fractions").has_value() &&
              firstButton(fake, "wcat:horses").has_value() &&
              firstButton(fake, "wcat:stones").has_value() &&
              firstButton(fake, "wcat:potions").has_value() &&
              firstButton(fake, "wcat:artifacts").has_value(),
          "[Справочник]: 9 inline-кнопок категорий");

    // Кнопка категории однозначно задаёт, где ищем: следующий текст —
    // запрос только внутри выбранного раздела.
    press("wcat:items");
    check(lastTextContains(fake, "Поиск по категории «Предметы»"),
          "кнопка категории: ожидание запроса в категории");
    const std::size_t queryMark = fake.log().size();
    type("Меч");
    check(anyTextSince(fake, queryMark, "Меч"),
          "поиск в категории вернул предметы («Меч»)");
    // Карточка предмета — валюта по world_id при cost_status normal.
    const std::optional<std::string> itemCard = firstButton(fake, "wiki:card:items:");
    if (itemCard) {
        press(*itemCard);
        check(lastTextContains(fake, "Цена:") &&
                  !lastTextContains(fake, "normal"),
              "карточка предмета: cost_status normal скрыт, валюта по миру");
    }
    // Возврат в меню поиска: клик по категории без запроса — снова ожидание.
    type("Назад");
    type("Справочник");
    press("wcat:potions");
    check(lastTextContains(fake, "Поиск по категории «Зелья»"),
          "кнопка другой категории: категория поиска переключилась");
    type("Назад");

    // ----------------- Путешествие: измерение → фракция -------------------
    std::cout << "== Путешествие: измерение → фракция ==\n";
    // Мир и фракция персонажа в БД (одна строка — игрок один).
    auto charRow = [&]() {
        pqxx::nontransaction tx(conn);
        return tx.exec("SELECT world_id, fraction_id FROM character "
                       "WHERE player_id = (SELECT id FROM player WHERE "
                       "telegram_id = $1)",
                       pqxx::params(chatId))[0];
    };

    type("Путешествие");
    check(lastTextContains(fake, "выберите измерение"),
          "[Путешествие]: выбор измерения (reply-меню)");
    {
        const auto kb = replyKeyboardOf(fake);
        check(std::find(kb.begin(), kb.end(), std::string("Атанор")) !=
                      kb.end() &&
                  std::find(kb.begin(), kb.end(), std::string("Псевдонор")) !=
                      kb.end() &&
                  std::find(kb.begin(), kb.end(), std::string("Назад")) !=
                      kb.end(),
              "reply-меню путешествия: [Атанор]/[Псевдонор]/[Назад]");
    }

    // Свой мир — смена страны, доступна с любого уровня (персонаж в
    // Атаноре, уровень 1).
    type("Атанор");
    check(lastTextContains(fake, "Поиск фракций"),
          "[Атанор]: ожидание запроса по фракциям своего мира");
    type("несуществуе");
    check(lastTextContains(fake, "фракций не найдено"),
          "пустой результат: ожидание запроса сохранено");
    type("ард");
    const std::optional<std::string> homeFrac = firstButton(fake, "tp:frac:");
    check(homeFrac.has_value() && anyTextContains(fake, "Фракции (Атанор)"),
          "результаты: inline-кнопки фракций Атанора");
    press(*homeFrac);
    check(lastTextContains(fake, "внутри мира") &&
              lastTextContains(fake, "остаются с вами") &&
              firstButton(fake, "tp:no").has_value(),
          "подтверждение смены страны: имущество остаётся с вами, есть "
          "[Отмена]");
    const std::optional<std::string> homeGo = firstButton(fake, "tp:yes:");
    check(homeGo.has_value(), "кнопка [🚪 Войти] на подтверждении");
    press(*homeGo);
    check(anyTextContains(fake, "Переход выполнен"),
          "переход к стране выполнен (уровень 1, без портала)");
    check(charRow()[0].as<int>() == 1 && !charRow()[1].is_null(),
          "в БД: мир прежний, фракция записана");

    // Повторный выбор той же фракции — вежливый отказ (SameFraction).
    type("Путешествие");
    type("Атанор");
    type("ард");
    press(*homeFrac);
    check(lastTextContains(fake, "уже во фракции"),
          "повторный выбор фракции — отказ SameFraction");

    // Чужое измерение до 15 уровня: портал закрыт, поиска не будет.
    type("Псевдонор");
    check(lastTextContains(fake, "Портал закрыт"),
          "[Псевдонор] до 15 уровня: портал закрыт");

    // Гейммастер начисляет очки до 15 уровня: уровень — сумма потраченных
    // очков (game::refreshLevel), кэш перезаписывается.
    {
        auto sheet = chars.activeSheet(chatId);
        dao.addBranchPoints(sheet->character.id,
                            sheet->character.classId.value_or(0),
                            game::TravelService::kPortalLevel -
                                sheet->character.level);
        chars.reload(*sheet);
        game::refreshLevel(*sheet);
        dao.updateCharacter(sheet->character);
    }

    type("Псевдонор");
    check(lastTextContains(fake, "Поиск фракций"),
          "[Псевдонор] с 15 уровня: поиск фракций Псевдонора");
    type("Аэн");
    const std::optional<std::string> awayFrac = firstButton(fake, "tp:frac:");
    check(awayFrac.has_value(), "результаты: фракции Псевдонора");
    press(*awayFrac);
    check(lastTextContains(fake, "Здесь останется"),
          "подтверждение портала: что останется в Атаноре");
    const std::optional<std::string> awayGo = firstButton(fake, "tp:yes:");
    check(awayGo.has_value(), "кнопка [🚪 Войти] на подтверждении портала");
    press(*awayGo);
    check(anyTextContains(fake, "Переход выполнен") &&
              anyTextContains(fake, "В прежнем мире («Атанор») осталось"),
          "переход в Псевдонор: сводка «что осталось» и лист");
    check(charRow()[0].as<int>() == 2 && !charRow()[1].is_null(),
          "в БД: мир 2 (Псевдонор), фракция записана");

    // ----------------- Этап D: рестарт бота --------------------------------
    std::cout << "== Этап D: рестарт (сессии сброшены) ==\n";
    // Новый SessionStore: как после перезапуска процесса — кнопки клиента
    // сохранились, «памяти» меню у бота больше нет.
    bot::SessionStore restarted;
    bus.onText([&](TgBot::Message::Ptr message) {
        bot::handleMenuText(tg, restarted, chars, travel, dao, cat, message);
    });
    // Точный сценарий пользователя: старая кнопка класса после рестарта.
    press(*classButton);
    check(lastTextContains(fake, "Диалог создания завершён"),
          "nc:class: после рестарта — отказ без FK-error");
    check(charsInDb() == 1, "ничего не создано");

    type("Навыки");
    check(!lastTextContains(fake, "Не понял"),
          "«Навыки» после рестарта работает (восстановление меню)");
    check(anyTextContains(fake, "Сим-Персонаж"),
          "…и показывает сводку активного персонажа");

    type("Назад");
    type("Назад");
    check(lastTextContains(fake, "Главное меню"),
          "двойной [Назад] безопасен");

    // [Помощь] и /help — один текст: кнопки описаны с точки зрения кнопок,
    // не покрытые кнопками команды — простым описанием.
    type("Помощь");
    check(lastTextContains(fake, "Главное меню (клавиатура после /start)") &&
              lastTextContains(fake, "[Путешествие] — переход к фракции") &&
              lastTextContains(fake, "У команд пока нет кнопок"),
          "[Помощь]: /help описывает кнопки и не покрытые команды");
    type("/help");
    check(lastTextContains(fake, "У команд пока нет кнопок"),
          "/help — тот же текст, что и кнопка [Помощь]");

    type("Ничегос");
    check(lastTextContains(fake, "Не понял") &&
              !lastTextContains(fake, "Что-то пошло"),
          "неизвестный текст — подсказка, без исключения");

    // ----------------- Этап E: удаление и его «призраки» -------------------
    std::cout << "== Этап E: удаление с устаревшими кнопками ==\n";
    type("Персонаж");
    const std::optional<std::string> deleteButton = firstButton(fake, "cdel:");
    check(deleteButton.has_value(), "кнопка удаления в списке");
    press(*deleteButton);
    check(lastTextContains(fake, "Действие необратимо"),
          "подтверждение удаления");
    const std::optional<std::string> confirm = firstButton(fake, "cdgo:");
    check(confirm.has_value(), "кнопка подтверждения на экране");
    press(*confirm);
    // После ответа «…удалён» шлётся и свежий список («Персонажей нет.») —
    // поэтому «удалён» ищем по всему журналу, а в последнем сообщении — список.
    bool removed_broadcast = false;
    for (const Reply& reply : fake.log())
        if (!reply.text.empty() &&
            reply.text.find("удалён") != std::string::npos)
            removed_broadcast = true;
    check(removed_broadcast, "персонаж удалён");
    check(charsInDb() == 0, "в БД персонажей не осталось");
    check(lastTextContains(fake, "Персонажей нет"),
          "после удаления показан пустой список");

    // «Призраки» подтверждающих кнопок в чате: старые id-шники.
    press(*confirm);
    press(*deleteButton);
    press("csel:999999");
    check(!lastTextContains(fake, "Что-то пошло"),
          "тройное нажатие призраков — только внятные ответы");

    // ----------------- Итог ------------------------------------------------
    std::cout << (failures == 0
                      ? "== Симуляция пройдена: нарушений нет ==\n"
                      : "== Симуляция провалена: нарушений " +
                            std::to_string(failures) + " ==\n");
    return failures == 0 ? 0 : 1;
}
