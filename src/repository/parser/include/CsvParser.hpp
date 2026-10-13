#pragma once

#include "CsvTable.hpp"
#include <memory>

// Базовый класс парсера: обходит строки mainTable и для каждой вызывает
// виртуальный parseRow().
class CsvParser {
protected:
    std::shared_ptr<CsvTable> mainTable;

public:
    explicit CsvParser(std::shared_ptr<CsvTable> table)
        : mainTable(std::move(table)) {}
    virtual ~CsvParser() = default;

    void parse() {
        for (int r = 0; r < mainTable->rowCount(); ++r) {
            auto row = mainTable->getRow(r);
            parseRow(row); // вызываем виртуальный метод для каждой строки
        }
    }

protected:
    virtual void parseRow(const std::vector<std::string>& row) = 0;
};