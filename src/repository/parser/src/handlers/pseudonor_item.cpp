#include "handlers/pseudonor_item.hpp"
#include <iostream>

PseudonorItemHandler::PseudonorItemHandler() {
    std::string dbPath = "../../database/prepared_data/";
    resultTable_ = CsvTable(
        dbPath + "pseudonor_items.csv",
        {"id", "name", "cost", "cost_status", "rarity_id", "description"});
    elementsTable_ = CsvTable(dbPath + "elements.csv", {"id", "name"});
    rarityTable_ = CsvTable(dbPath + "rarity.csv", {"id", "name"});
    fractionsTable_ = CsvTable(dbPath + "pseudonor_fractions.csv",
                               {"id", "name", "race", "money", "power", "magic",
                                "tech", "friendship", "resources", "place",
                                "capital", "description"});
    stonesTable_ = CsvTable(dbPath + "pseudonor_stones.csv",
                            {"id", "name", "rarity_id", "description"});
    itemToElementTable_ = CsvTable(dbPath + "pseudonor_item_elements.csv",
                                   {"item_id", "element_id"});
    itemToFractionTable_ = CsvTable(dbPath + "pseudonor_item_fractions.csv",
                                    {"item_id", "fraction_id"});
    itemToStoneTable_ = CsvTable(dbPath + "pseudonor_item_stones.csv",
                                 {"item_id", "stone_id", "count"});
}

void PseudonorItemHandler::operator()(const std::vector<std::string>& columns) {
    int cur_id = resultTable_.rowCount() + 1;

    std::string name = columns[0];

    std::string cost_number;
    for (int i = 0; isdigit(columns[1][i]); ++i) {
        cost_number += columns[1][i];
    }
    std::string cost_status = cost_number.empty() ? columns[1] : "normal";
    if (name.starts_with("Броня")) {
        cost_number = "";
        cost_status = columns[1];
    }

    std::string element;
    std::stringstream element_split(columns[2]);
    while (std::getline(element_split, element, '/')) {
        int element_idx = elementsTable_.findRow("name", element);
        if (element_idx == -1) {
            continue;
        }
        itemToElementTable_.appendRow(
            {std::to_string(cur_id), std::to_string(element_idx + 1)});
    }

    std::stringstream split_stones(columns[3]);
    std::string stone;
    while (std::getline(split_stones, stone, ',')) {
        std::string raw_name = stone;

        size_t openPos = raw_name.find_last_of('(');
        size_t closePos = raw_name.find_last_of(')');
        std::string count =
            openPos == std::string::npos
                ? "1"
                : raw_name.substr(openPos + 1, closePos - openPos - 1);
        std::string name = raw_name.substr(0, openPos);
        int stone_idx = stonesTable_.findRow("name", name);
        if (stone_idx == -1) {
            continue;
        }
        itemToStoneTable_.appendRow(
            {std::to_string(cur_id), std::to_string(stone_idx + 1), count});
    }

    std::string country = columns[4];
    int fraction_idx = fractionsTable_.findRow("name", country);
    if (fraction_idx != -1) {
        itemToFractionTable_.appendRow(
            {std::to_string(cur_id), std::to_string(fraction_idx + 1)});
    }

    int rarity_idx = rarityTable_.findRow("name", columns[5]);
    if (rarity_idx == -1) {
        int cnt = rarityTable_.rowCount();
        rarityTable_.appendRow({std::to_string(cnt + 1), columns[5]});
        rarity_idx = cnt;
    }

    std::string desc = columns[6];
    std::vector<std::string> result_row = {
        std::to_string(cur_id),         name, cost_number, cost_status,
        std::to_string(rarity_idx + 1), desc};
    resultTable_.appendRow(result_row);
}