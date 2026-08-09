#include "handlers/PseudonorHorseParser.hpp"
#include "utils/string_utils.hpp"
#include <iostream>

PseudonorHorseParser::PseudonorHorseParser(
    std::shared_ptr<CsvTable> pseudonor_horse_table,
    std::shared_ptr<CsvTable> resultTable,
    std::shared_ptr<CsvTable> rarityTable,
    std::shared_ptr<CsvTable> horseToElementTable,
    std::shared_ptr<CsvTable> elementsTable)
    : CsvParser(std::move(pseudonor_horse_table)),
      resultTable_(std::move(resultTable)),
      rarityTable_(std::move(rarityTable)),
      horseToElementTable_(std::move(horseToElementTable)),
      elementsTable_(std::move(elementsTable)) {}

enum RowFields { NAME = 0, COST = 1, ELEMENTS = 2, RARITY = 3, DESC = 4 };

const std::string PSEUDONOR_WORLD_ID = "2";
const std::string COST_STATUS_NORMAL = "normal";

void PseudonorHorseParser::parseRow(const std::vector<std::string>& row) {
    int cur_id = resultTable_->getLastId() + 1;

    std::string name = row[NAME];
    std::string cost = row[COST];
    std::string rarity_name = row[RARITY];
    std::string desc = row[DESC];
    std::string cost_number = utils::extract_number(cost);

    std::string cost_status = cost_number.empty() ? cost : COST_STATUS_NORMAL;

    auto elements = utils::split(row[ELEMENTS], "/");
    for (const auto& element : elements) {
        if (element == "Нет") {
            continue;
        }
        int element_id = elementsTable_->getOrCreateIdByName(element);
        horseToElementTable_->appendRow(
            {std::to_string(cur_id), std::to_string(element_id)});
    }

    int rarity_idx = rarityTable_->getRowIdx("name", rarity_name);
    int rarity_id = rarityTable_->getOrCreateIdByName(rarity_name);

    std::vector<std::string> result_row = {std::to_string(cur_id),
                                           PSEUDONOR_WORLD_ID,
                                           name,
                                           cost_number,
                                           cost_status,
                                           std::to_string(rarity_id),
                                           desc};
    resultTable_->appendRow(result_row);
}