#include "utils/logger.hpp"

#include <ctime>
#include <iostream>

namespace utils {
namespace {

// Текущее локальное время в формате YYYY-MM-DD HH:MM:SS.
std::string timestamp() {
    const std::time_t now = std::time(nullptr);
    std::tm tm{};
    // localtime_r, а не localtime: не разделяет статический буфер.
    localtime_r(&now, &tm);
    char buf[20];
    std::strftime(buf, sizeof(buf), "%Y-%m-%d %H:%M:%S", &tm);
    return buf;
}

// Одна строка лога: [время] [УРОВЕНЬ] сообщение.
// Пишем в stderr — stdout отдан «штатному» выводу (сцены demo, ответы бота).
void log_line(const char* level, std::string_view msg) {
    std::cerr << '[' << timestamp() << "] [" << level << "] " << msg << '\n';
}

}  // namespace

void log_info(std::string_view msg) { log_line("INFO", msg); }

void log_warn(std::string_view msg) { log_line("WARN", msg); }

void log_error(std::string_view msg) { log_line("ERROR", msg); }

}  // namespace utils
