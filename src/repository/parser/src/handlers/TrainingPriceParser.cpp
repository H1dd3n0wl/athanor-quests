#include "handlers/TrainingPriceParser.hpp"

#include <string>

TrainingPriceParser::TrainingPriceParser(
    std::shared_ptr<CsvTable> trainingPricesTable,
    std::shared_ptr<CsvTable> resultTable)
    : CsvParser(std::move(trainingPricesTable)),
      resultTable_(std::move(resultTable)) {}

enum RowFields {
    WORLD_ID = 0,
    GROUP = 1,
    CATEGORY = 2,
    STEP = 3,
    PRICE = 4
};

void TrainingPriceParser::parseRow(const std::vector<std::string>& row) {
    const int cur_id = resultTable_->getLastId() + 1;
    resultTable_->appendRow({std::to_string(cur_id), row[WORLD_ID], row[GROUP],
                             row[CATEGORY], row[STEP], row[PRICE]});
}
