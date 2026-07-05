#include "handlers/athanor_creature.hpp"
#include <iostream>
#include <sstream>

AthanorCreatureHandler::AthanorCreatureHandler() {
    resultTable_ =
        CsvTable("../../database/prepared_data/athanor_creatures.csv",
                 {"id", "name", "lvl", "drop", "description"});
    fractionsTable_ = CsvTable(
        "../../database/prepared_data/athanor_fractions.csv",
        {"id", "name", "race", "money", "power", "magic", "tech", "friendship",
         "resources", "place", "capital", "description"});
    creatureToFractionTable_ = CsvTable(
        "../../database/prepared_data/athanor_creature_habitations.csv",
        {"creature_id", "fraction_id"});
}

void AthanorCreatureHandler::operator()(
    const std::vector<std::string>& columns) {
    int cur_id = resultTable_.rowCount() + 1;
    std::vector<std::string> result_row = {std::to_string(cur_id), columns[0],
                                           columns[1], columns[2], columns[4]};
    resultTable_.appendRow(result_row);
    std::stringstream split_countries(columns[3]);
    std::string country;
    while (std::getline(split_countries, country, ',')) {
        country.erase(std::begin(country),
                      std::find_if(std::begin(country), std::end(country),
                                   [](char ch) { return !std::isspace(ch); }));
        int idx = fractionsTable_.findRow("name", country);
        if (idx == -1) {
            continue;
        }
        creatureToFractionTable_.appendRow(
            {std::to_string(cur_id), std::to_string(idx + 1)});
    }
}