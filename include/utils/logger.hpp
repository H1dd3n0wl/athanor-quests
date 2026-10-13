#pragma once

#include <string_view>

namespace utils {

// Логгер приложения: уровни INFO/WARN/ERROR, формат строки
// [YYYY-MM-DD HH:MM:SS] [LEVEL] сообщение, запись в stderr (std::cerr) —
// stdout отдан выводу приложения (сцены demo, ответы бота). В Telegram
// пользователю уходят вежливые ответы — сюда попадает только диагностика
// для оператора/разработчика.
// Только стандартная библиотека (без pqxx/TgBot/логфреймворков).

void log_info(std::string_view msg);
void log_warn(std::string_view msg);
void log_error(std::string_view msg);

}  // namespace utils
