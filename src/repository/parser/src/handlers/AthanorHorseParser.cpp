#include "handlers/AthanorHorseParser.hpp"
#include "utils/string_utils.hpp"
#include <iostream>

AthanorHorseParser::AthanorHorseParser(
    std::shared_ptr<CsvTable> athanor_horse_table,
    std::shared_ptr<CsvTable> resultTable,
    std::shared_ptr<CsvTable> rarityTable,
    std::shared_ptr<CsvTable> horseToElementTable,
    std::shared_ptr<CsvTable> elementsTable)
    : CsvParser(std::move(athanor_horse_table)),
      resultTable_(std::move(resultTable)),
      rarityTable_(std::move(rarityTable)),
      horseToElementTable_(std::move(horseToElementTable)),
      elementsTable_(std::move(elementsTable)) {}

//               init
// row[0] row[1] row[2]  row[3] row[4]
// name   cost   element rarity description
//               result
// id world_id name cost cost_status rarity_id description
// Athanor is world_id == 1

enum RowFields { NAME = 0, COST = 1, ELEMENTS = 2, RARITY = 3, DESC = 4 };

const std::string ATHANOR_WORLD_ID = "1";
const std::string COST_STATUS_NORMAL = "normal";

void AthanorHorseParser::parseRow(const std::vector<std::string>& row) {
    int cur_id = resultTable_->getLastId() + 1;

    std::string name = row[NAME];
    std::string cost = row[COST];
    std::string rarity_name = row[RARITY];
    std::string desc = row[DESC];
    std::string cost_number;

    std::copy_if(cost.begin(), cost.end(), std::back_inserter(cost_number),
                 [](char c) { return std::isdigit(c); });

    std::string cost_status = cost_number.empty() ? cost : COST_STATUS_NORMAL;

    auto elements = utils::split(row[ELEMENTS], "/");
    for (const auto& element : elements) {
        int element_idx = elementsTable_->getRowIdx("name", element);
        int element_id =
            elementsTable_->getOrCreateIdByName(element_idx, element);
        horseToElementTable_->appendRow(
            {std::to_string(cur_id), std::to_string(element_id)});
    }

    int rarity_idx = rarityTable_->getRowIdx("name", rarity_name);
    int rarity_id = rarityTable_->getOrCreateIdByName(rarity_idx, rarity_name);

    std::vector<std::string> result_row = {std::to_string(cur_id),
                                           ATHANOR_WORLD_ID,
                                           name,
                                           cost_number,
                                           cost_status,
                                           std::to_string(rarity_id),
                                           desc};
    resultTable_->appendRow(result_row);
}