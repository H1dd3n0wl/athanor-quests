#pragma once

#include <string_view>

namespace utils {

// Логгер приложения: уровни INFO/WARN/ERROR, формат строки
// [YYYY-MM-DD HH:MM:SS] [LEVEL] сообщение, запись в файл —
// ATHANOR_LOG_FILE (по умолчанию <проект>/log/bot.log); строка
// дублируется в stderr (stdout отдан выводу приложения: сцены demo,
// ответы бота). В Telegram пользователю уходят вежливые ответы — в лог
// попадает только диагностика для оператора/разработчика.
// Только стандартная библиотека (без pqxx/TgBot/логфреймворков).

void log_info(std::string_view msg);
void log_warn(std::string_view msg);
void log_error(std::string_view msg);

}  // namespace utils
