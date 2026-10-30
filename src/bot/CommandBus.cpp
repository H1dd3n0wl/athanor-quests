#include "CommandBus.hpp"

#include "utils/logger.hpp"

#include <pqxx/pqxx>

#include <cstdint>
#include <exception>
#include <string>
#include <variant>

namespace bot {

namespace {

// "/item аргументы" → "item" (убирает @ботнейм); не команда → пустая строка.
std::string commandName(const std::string& text) {
    if (text.empty() || text[0] != '/') return {};
    std::size_t end = text.find(' ');
    std::string name = text.substr(1, end == std::string::npos
                                          ? std::string::npos
                                          : end - 1);
    const std::size_t at = name.find('@');
    if (at != std::string::npos) name.resize(at);
    return name;
}

// Приводит строку к валидному UTF-8: некорректные последовательности
// (обрыв многобайтового символа, сиротский continuation-байт, недопустимый
// lead-байт) вырезаются. nlohmann/json внутри TgBot отклоняет невалидный
// UTF-8 целиком (type_error.316) — без этого любое «кривое» сообщение
// пользователю могло бы не уйти.
std::string sanitizeUtf8(const std::string& text) {
    std::string out;
    out.reserve(text.size());
    for (std::size_t i = 0; i < text.size();) {
        const auto lead = static_cast<unsigned char>(text[i]);
        std::size_t width = 0;
        if (lead < 0x80) width = 1;
        else if ((lead & 0xE0) == 0xC0) width = 2;
        else if ((lead & 0xF0) == 0xE0) width = 3;
        else if ((lead & 0xF8) == 0xF0) width = 4;
        bool ok = width >= 1 && i + width <= text.size();
        for (std::size_t k = 1; ok && k < width; ++k)
            if ((static_cast<unsigned char>(text[i + k]) & 0xC0) != 0x80)
                ok = false;
        if (ok) out.append(text, i, width);
        i += width > 0 ? width : 1;  // кривой байт пропускаем по одному
    }
    return out;
}

}  // namespace

// chat-id сообщения, до которого дотянулся колбэк (может быть недоступным).
std::int64_t CommandBus::chatIdOf(const TgBot::CallbackQuery::Ptr& query) {
    if (!query->message) return 0;
    return std::visit(
        [](const auto& msg) -> std::int64_t {
            return msg ? msg->chat->id : 0;
        },
        query->message->value);
}

CommandBus::CommandBus(TgBot::Bot& tg) : tg_(tg) {
    tg_.getEvents().onAnyMessage([this](TgBot::Message::Ptr message) {
        dispatchText(message);
    });

    tg_.getEvents().onCallbackQuery([this](TgBot::CallbackQuery::Ptr query) {
        dispatchCallback(query);
    });
}

void CommandBus::fireText(TgBot::Message::Ptr message) {
    dispatchText(message);
}

void CommandBus::fireCallback(TgBot::CallbackQuery::Ptr query) {
    dispatchCallback(query);
}

void CommandBus::dispatchText(TgBot::Message::Ptr message) {
    const std::string& text = message->text.value_or("");
    if (!text.empty()) {
        const std::string name = commandName(text);
        if (!name.empty()) {
            const auto it = commands_.find(name);
            if (it != commands_.end()) {
                try {
                    it->second(message);
                } catch (const std::exception& e) {
                    handleFailure("Команда /" + name + " упала",
                                  message->chat->id, &e);
                } catch (...) {
                    handleFailure("Команда /" + name + " упала",
                                  message->chat->id, nullptr);
                }
                return;  // команды не попадают в текстовый обработчик
            }
        }
        if (textHandler_) {
            try {
                textHandler_(message);
            } catch (const std::exception& e) {
                handleFailure("Текстовый обработчик упал",
                              message->chat->id, &e);
            } catch (...) {
                handleFailure("Текстовый обработчик упал",
                              message->chat->id, nullptr);
            }
        }
    }
}

void CommandBus::dispatchCallback(TgBot::CallbackQuery::Ptr query) {
    // Убираем «часики» на кнопке в любом случае.
    try {
        tg_.getApi().answerCallbackQuery(query->id);
    } catch (const std::exception& e) {
        utils::log_error(std::string("answerCallbackQuery упал: ") +
                         e.what());
    }
    const std::string& data = query->data.value_or("");
    for (const auto& [prefix, handler] : callbacks_) {
        if (data.rfind(prefix, 0) == 0) {  // starts_with
            try {
                handler(query);
            } catch (const std::exception& e) {
                handleFailure("Колбэк " + prefix + " упал", chatIdOf(query),
                              &e);
            } catch (...) {
                handleFailure("Колбэк " + prefix + " упал", chatIdOf(query),
                              nullptr);
            }
            return;
        }
    }
}

void CommandBus::command(std::string_view name, MessageHandler handler) {
    commands_.emplace(std::string(name), std::move(handler));
}

void CommandBus::onText(MessageHandler handler) {
    textHandler_ = std::move(handler);
}

void CommandBus::callback(std::string_view prefix, CallbackHandler handler) {
    callbacks_.emplace_back(std::string(prefix), std::move(handler));
}

void CommandBus::onBrokenConnection(RecoverHandler handler) {
    recover_ = std::move(handler);
}

void CommandBus::handleFailure(std::string_view context,
                               std::int64_t chatId, const std::exception* e) {
    const bool broken =
        e && dynamic_cast<const pqxx::broken_connection*>(e) != nullptr;
    if (e) {
        utils::log_error(std::string(context) + ": " + e->what());
    } else {
        // Не std-исключение — пользователю всё равно даём понятный ответ,
        // бот не падает.
        utils::log_error(std::string(context) + " (не std-исключение)");
    }
    std::string userReply = "Что-то пошло не так. Попробуйте ещё раз.";
    if (broken && recover_) {
        // Оборванное соединение БД: одна попытка восстановления на сбой.
        userReply = recover_()
                        ? "Соединение с базой сбоило, но восстановлено. "
                          "Повторите команду."
                        : "База данных временно недоступна. Попробуйте позже.";
    }
    if (chatId) reply(tg_, chatId, userReply);
}

void CommandBus::reply(TgBot::Bot& tg, std::int64_t chatId,
                       const std::string& text) {
    try {
        tg.getApi().sendMessage(chatId, sanitizeUtf8(text));
    } catch (const std::exception& e) {
        // Ответ пользователю не ушёл (сеть/лимиты) — фиксируем и не падаем.
        utils::log_error("sendMessage упал (chat " + std::to_string(chatId) +
                         "): " + e.what());
    }
}

void CommandBus::reply(TgBot::Bot& tg, std::int64_t chatId,
                       const std::string& text,
                       std::shared_ptr<TgBot::ReplyKeyboardMarkup> markup) {
    try {
        tg.getApi().sendMessage(chatId, sanitizeUtf8(text), nullptr, nullptr,
                                std::move(markup));
    } catch (const std::exception& e) {
        utils::log_error("sendMessage упал (chat " + std::to_string(chatId) +
                         "): " + e.what());
    }
}

}  // namespace bot
