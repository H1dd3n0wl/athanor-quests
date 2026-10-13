#pragma once

#include <string_view>

namespace utils {

// Лёгкий логгер консоли: уровень + таймстамп в stderr.
// Единая замена разрозненному std::cerr по всему проекту (бот, демо,
// точка входа). В Telegram пользователю уходят вежливые ответы —
// сюда попадают только диагностика для оператора/разработчика.
// Без внешних зависимостей — в стиле проекта.

void log_info(std::string_view msg);
void log_warn(std::string_view msg);
void log_error(std::string_view msg);

}  // namespace utils
