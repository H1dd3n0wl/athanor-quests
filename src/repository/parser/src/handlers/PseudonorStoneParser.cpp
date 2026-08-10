#include "handlers/PseudonorStoneParser.hpp"

PseudonorStoneParser::PseudonorStoneParser(
    std::shared_ptr<CsvTable> pseudonorStoneTable,
    std::shared_ptr<CsvTable> resultTable,
    std::shared_ptr<CsvTable> rarityTable)
    : CsvParser(std::move(pseudonorStoneTable)),
      resultTable_(std::move(resultTable)),
      rarityTable_(std::move(rarityTable)) {}

enum RowFields { NAME = 0, RARITY = 1, DESC = 2 };

void PseudonorStoneParser::parseRow(const std::vector<std::string>& row) {
    int cur_id = resultTable_->getLastId() + 1;

    std::string name = row[NAME];
    std::string rarity_name = row[RARITY];
    std::string desc = row[DESC];

    int rarity_id = rarityTable_->getOrCreateIdByName(rarity_name);

    resultTable_->appendRow(
        {std::to_string(cur_id), name, std::to_string(rarity_id), desc});
}