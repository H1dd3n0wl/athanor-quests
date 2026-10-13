#include "handlers/AthanorCreatureParser.hpp"
#include "utils/string_utils.hpp"

AthanorCreatureParser::AthanorCreatureParser(
    std::shared_ptr<CsvTable> athanorCreatureTable,
    std::shared_ptr<CsvTable> resultTable,
    std::shared_ptr<CsvTable> fractionTable,
    std::shared_ptr<CsvTable> creatureHabitationTable)
    : CsvParser(std::move(athanorCreatureTable)),
      resultTable_(std::move(resultTable)),
      fractionTable_(std::move(fractionTable)),
      creatureHabitationTable_(std::move(creatureHabitationTable)) {}

enum RowFields { NAME = 0, LEVEL = 1, DROP = 2, COUNTRY = 3, DESC = 4 };

// id мира в database/prepared_data/world.csv: 1 = Атанор.
const std::string ATHANOR_WORLD_ID = "1";

void AthanorCreatureParser::parseRow(const std::vector<std::string>& row) {
    int cur_id = resultTable_->getLastId() + 1;

    std::string name = row[NAME];
    std::string level = row[LEVEL];
    std::string drop = row[DROP];
    std::string desc = row[DESC];

    auto fractions = utils::split(row[COUNTRY], ", ");
    for (const auto& fraction : fractions) {
        if (fraction == "Нейтрал") continue;
        int fraction_id = fractionTable_->getOrCreateIdByName(fraction);
        creatureHabitationTable_->appendRow(
            {std::to_string(cur_id), std::to_string(fraction_id)});
    }

    resultTable_->appendRow(
        {std::to_string(cur_id), ATHANOR_WORLD_ID, name, level, drop, desc});
}
