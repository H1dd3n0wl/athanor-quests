
#pragma once

#include "CsvTable.hpp"
#include <functional>
#include <memory>
#include <mutex>
#include <string>
#include <unordered_map>

class CsvTable;

class TableContainer {
public:
    // Регистрируем фабрику создания таблицы по имени
    void registerTable(const std::string& name,
                       std::function<std::shared_ptr<CsvTable>()> builder);

    // Получить таблицу (ленивое создание)
    std::shared_ptr<CsvTable> getTable(const std::string& name);

private:
    std::unordered_map<std::string, std::function<std::shared_ptr<CsvTable>()>>
        builders;
    std::unordered_map<std::string, std::shared_ptr<CsvTable>> cache;
    std::mutex mtx;
};