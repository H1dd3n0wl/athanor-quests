#include "handlers/PseudonorFractionParser.hpp"
#include "utils/string_utils.hpp"

PseudonorFractionParser::PseudonorFractionParser(
    std::shared_ptr<CsvTable> pseudonorFractionTable,
    std::shared_ptr<CsvTable> resultTable)
    : CsvParser(std::move(pseudonorFractionTable)),
      resultTable_(std::move(resultTable)) {}

enum RowFields {
    NAME = 0,
    RACE = 1,
    MONEY = 2,
    POWER = 3,
    MAGIC = 4,
    TECH = 5,
    FRIENDSHIP = 6,
    RESOURCES = 7,
    PLACE = 8,
    CAPITAL = 9,
    DESC = 10
};

// id мира в database/prepared_data/world.csv: 2 = Псевдонор.
const std::string PSEUDONOR_WORLD_ID = "2";

void PseudonorFractionParser::parseRow(const std::vector<std::string>& row) {
    int cur_id = resultTable_->getLastId() + 1;
    std::vector<std::string> result_row(13);
    result_row[0] = std::to_string(cur_id);
    result_row[1] = PSEUDONOR_WORLD_ID;
    result_row[2] = row[NAME];
    result_row[3] = row[RACE];
    result_row[4] = utils::extract_number(row[MONEY]);
    result_row[5] = utils::extract_number(row[POWER]);
    result_row[6] = utils::extract_number(row[MAGIC]);
    result_row[7] = utils::extract_number(row[TECH]);
    result_row[8] = utils::extract_number(row[FRIENDSHIP]);
    result_row[9] = utils::extract_number(row[RESOURCES]);
    result_row[10] = row[PLACE];
    result_row[11] = row[CAPITAL];
    result_row[12] = row[DESC];

    resultTable_->appendRow(result_row);
}