#pragma once

#include "CsvParser.hpp"
#include "CsvTable.hpp"

#include <memory>

// Копирует сетку цен обучения из seed (training_prices) в подготовленную
// таблицу training_price, добавляя суррогатный id. Цена зависит от мира,
// группы навыка (basic/mage), категории и ступени (см. V4).
class TrainingPriceParser : public CsvParser {
private:
    std::shared_ptr<CsvTable> resultTable_;

public:
    TrainingPriceParser(std::shared_ptr<CsvTable> trainingPricesTable,
                        std::shared_ptr<CsvTable> resultTable);

protected:
    void parseRow(const std::vector<std::string>& row) override;
};
