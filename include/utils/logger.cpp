#include "utils/logger.hpp"

#include <ctime>
#include <filesystem>
#include <iostream>
#include <fstream>
#include <mutex>
#include <string>

#include <cstdlib>

namespace utils {
namespace {

// Путь лог-файла: ATHANOR_LOG_FILE, по умолчанию
// <проект>/log/bot.log (ATHANOR_PROJECT_ROOT задаётся CMake).
std::string logPath() {
    if (const char* env = std::getenv("ATHANOR_LOG_FILE"); env && *env)
        return env;
    const char* root = std::getenv("ATHANOR_PROJECT_ROOT");
    if (root && *root) return std::string(root) + "/log/bot.log";
    return "bot.log";  // от текущей рабочей директории
}

// Единый лог-поток: append, создаётся вместе с каталогом при первом логе.
// Ошибки открытия не роняют процесс — диагностика дублируется в stderr.
std::ofstream& logFile() {
    static std::ofstream file = [] {
        const std::string path = logPath();
        std::error_code ec;
        const auto dir = std::filesystem::path(path).parent_path();
        if (!dir.empty()) std::filesystem::create_directories(dir, ec);
        return std::ofstream(path, std::ios::app);
    }();
    return file;
}

// Логи пишет один поток long polling, но мьютекс не помешает при
// вытеснении из обработчиков другого потока.
std::mutex& logMutex() {
    static std::mutex m;
    return m;
}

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

// Одна строка лога: [время] [УРОВЕНЬ] сообщение. Пишется в файл
// (ATHANOR_LOG_FILE, по умолчанию <проект>/log/bot.log) и дублируется в
// stderr — stdout отдан «штатному» выводу (сцены demo, ответы бота).
void log_line(const char* level, std::string_view msg) {
    const std::lock_guard lock(logMutex());
    std::cerr << '[' << timestamp() << "] [" << level << "] " << msg << '\n';
    std::ofstream& file = logFile();
    if (file.is_open()) {
        file << '[' << timestamp() << "] [" << level << "] " << msg << '\n';
        file.flush();
    }
}

}  // namespace

void log_info(std::string_view msg) { log_line("INFO", msg); }

void log_warn(std::string_view msg) { log_line("WARN", msg); }

void log_error(std::string_view msg) { log_line("ERROR", msg); }

}  // namespace utils
