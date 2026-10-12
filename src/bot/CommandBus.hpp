#pragma once

#include <tgbot/tgbot.h>

#include <functional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace bot {

// Шина команд и колбэков: регистрирует обработчики, единообразно обрабатывает
// исключения (пользователю — «что-то пошло не так», в stdout — подробности).
//
// Колбэко-данные кодируются как "префикс:аргументы" (например
// "wiki:item:123"); регистратор подписывается на префикс, диспетчеризация —
// по самому длинному совпадению.
class CommandBus {
public:
    using MessageHandler = std::function<void(TgBot::Message::Ptr)>;
    using CallbackHandler = std::function<void(TgBot::CallbackQuery::Ptr)>;

    // Подписывает шину на события бота; вызывается один раз при сборке
    // BotApp. Владелец — BotApp, бот должен пережить шину.
    explicit CommandBus(TgBot::Bot& tg);

    // "/name" → обработчик (аргументы команды — в message->text).
    void command(std::string_view name, MessageHandler handler);

    // Текстовые сообщения без команды (в т.ч. ответы на «ожидание ввода»).
    void onText(MessageHandler handler);

    // Колбэки с данными, начинающимися с префикса ("wiki:", "char:" ...).
    void callback(std::string_view prefix, CallbackHandler handler);

    // Отправка сообщения с унифицированной обработкой ошибок API.
    static void reply(TgBot::Bot& tg, std::int64_t chatId,
                      const std::string& text);

    // chat-id сообщения колбэка (может быть недоступным) или 0.
    static std::int64_t chatIdOf(const TgBot::CallbackQuery::Ptr& query);

private:
    TgBot::Bot& tg_;
    std::unordered_map<std::string, MessageHandler> commands_;
    MessageHandler textHandler_;
    // Префиксы — в порядке регистрации; диспетчер выбирает первое совпадение
    // (короткие префиксы не должны срезать длинные, поэтому проверка в цикле).
    std::vector<std::pair<std::string, CallbackHandler>> callbacks_;
};

}  // namespace bot
