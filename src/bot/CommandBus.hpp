#pragma once

#include <tgbot/tgbot.h>

#include <cstdint>
#include <exception>
#include <functional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace bot {

// Шина команд и колбэков: регистрирует обработчики, единообразно обрабатывает
// исключения (пользователю — ответ-заглушка, в лог (stderr) — подробности).
// Если исключение — обрыв соединения с БД (pqxx::broken_connection) и задан
// обработчик onBrokenConnection, шина сначала пытается восстановить соединение
// и сообщает пользователю результат попытки.
//
// Колбэко-данные кодируются как "префикс:аргументы" (например
// "wiki:item:123"); регистратор подписывается на префикс, диспетчер вызывает
// первого совпавшего в порядке регистрации.
class CommandBus {
public:
    using MessageHandler = std::function<void(TgBot::Message::Ptr)>;
    using CallbackHandler = std::function<void(TgBot::CallbackQuery::Ptr)>;
    // Попытка восстановления после обрыва БД: true — соединение живо.
    using RecoverHandler = std::function<bool()>;

    // Подписывает шину на события бота; вызывается один раз при сборке
    // BotApp. Владелец — BotApp, бот должен пережить шину.
    explicit CommandBus(TgBot::Bot& tg);

    // "/name" → обработчик (аргументы команды — в message->text).
    void command(std::string_view name, MessageHandler handler);

    // Текстовые сообщения без команды (в т.ч. ответы на «ожидание ввода»).
    void onText(MessageHandler handler);

    // Колбэки с данными, начинающимися с префикса ("wiki:", "char:" ...).
    void callback(std::string_view prefix, CallbackHandler handler);

    // Реакция на pqxx::broken_connection: вызывается перед ответом
    // пользователю; true — соединение восстановлено.
    void onBrokenConnection(RecoverHandler handler);

    // Ручной запуск зарегистрированных обработчиков. Telegram не обязателен:
    // так работают симулятор нажатий (src/sim_main.cpp) и автотесты — те же
    // пути кода, включая указание команд, ожидание текста и try/catch.
    void fireText(TgBot::Message::Ptr message);
    void fireCallback(TgBot::CallbackQuery::Ptr query);

    // Отправка сообщения с унифицированной обработкой ошибок API.
    static void reply(TgBot::Bot& tg, std::int64_t chatId,
                      const std::string& text);

    // То же с reply-клавиатурой — переключение меню (ReplyKeyboardMarkup,
    // см. keyboards.hpp: главное меню, меню персонажа, экран навыков).
    static void reply(TgBot::Bot& tg, std::int64_t chatId,
                      const std::string& text,
                      std::shared_ptr<TgBot::ReplyKeyboardMarkup> markup);

    // chat-id сообщения колбэка (может быть недоступным) или 0.
    static std::int64_t chatIdOf(const TgBot::CallbackQuery::Ptr& query);

private:
    // Общая обработка падения обработчика: лог, попытка восстановления БД при
    // обрыве соединения (если задан recover_), ответ пользователю.
    // e == nullptr — не std-исключение.
    void handleFailure(std::string_view context, std::int64_t chatId,
                       const std::exception* e);

    TgBot::Bot& tg_;
    std::unordered_map<std::string, MessageHandler> commands_;
    MessageHandler textHandler_;
    RecoverHandler recover_;
    // Префиксы — в порядке регистрации; диспетчер вызывает первое совпадение,
    // поэтому более короткий префикс-покрыватель должен регистрироваться
    // позже накрываемого.
    std::vector<std::pair<std::string, CallbackHandler>> callbacks_;

    // Общая диспетчеризация (события Telegram и fire* идут одним путём).
    void dispatchText(TgBot::Message::Ptr message);
    void dispatchCallback(TgBot::CallbackQuery::Ptr query);
};

}  // namespace bot
