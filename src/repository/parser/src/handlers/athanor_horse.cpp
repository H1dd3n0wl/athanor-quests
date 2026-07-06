#include "handlers/athanor_horse.hpp"
#include <sstream>

AthanorHorseHandler::AthanorHorseHandler() {
    resultTable_ = CsvTable(
        "../../database/prepared_data/athanor_horses.csv",
        {"id", "name", "cost", "cost_status", "rarity", "description"});
    rarityTable_ =
        CsvTable("../../database/prepared_data/rarity.csv", {"id", "name"});
    elementsTable_ =
        CsvTable("../../database/prepared_data/elements.csv", {"id", "name"});
    horseToElementTable_ =
        CsvTable("../../database/prepared_data/athanor_horse_elements.csv",
                 {"horse_id", "element_id"});
}

void AthanorHorseHandler::operator()(const std::vector<std::string>& columns) {
    int cur_id = resultTable_.rowCount() + 1;
    std::string cost_number;
    for (int i = 0; isdigit(columns[1][i]); ++i) {
        cost_number += columns[1][i];
    }
    std::string cost_status = "normal";
    if (cost_number.empty()) {
        cost_status = columns[1];
    }

    std::string element;
    std::stringstream element_split(columns[2]);
    while (std::getline(element_split, element, '/')) {
        int element_idx = elementsTable_.findRow("name", element);
        if (element_idx == -1) {
            continue;
        }
        horseToElementTable_.appendRow(
            {std::to_string(cur_id), std::to_string(element_idx + 1)});
    }

    int rarity_idx = rarityTable_.findRow("name", columns[3]);
    if (rarity_idx == -1) {
        int cnt = rarityTable_.rowCount();
        rarityTable_.appendRow({std::to_string(cnt + 1), columns[3]});
        rarity_idx = cnt;
    }

    std::vector<std::string> result_row = {
        std::to_string(cur_id),         columns[0], cost_number, cost_status,
        std::to_string(rarity_idx + 1), columns[4]};
    resultTable_.appendRow(result_row);
}