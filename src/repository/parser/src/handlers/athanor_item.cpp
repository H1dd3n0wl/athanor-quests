#include "handlers/athanor_item.hpp"
#include <iostream>

AthanorItemHandler::AthanorItemHandler() {
    resultTable_ = CsvTable(
        "../../database/prepared_data/athanor_items.csv",
        {"id", "name", "cost", "cost_status", "rarity", "description"});
    rarityTable_ =
        CsvTable("../../database/prepared_data/rarity.csv", {"id", "name"});
    elementsTable_ =
        CsvTable("../../database/prepared_data/elements.csv", {"id", "name"});
    fractionsTable_ = CsvTable(
        "../../database/prepared_data/athanor_fractions.csv",
        {"id", "name", "race", "money", "power", "magic", "tech", "friendship",
         "resources", "place", "capital", "description"});
    itemToElementTable_ =
        CsvTable("../../database/prepared_data/athanor_item_elements.csv",
                 {"item_id", "element_id"});
    itemToFractionTable_ =
        CsvTable("../../database/prepared_data/athanor_item_fractions.csv",
                 {"item_id", "fraction_id"});
}

void AthanorItemHandler::operator()(const std::vector<std::string>& columns) {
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
        itemToFractionTable_.appendRow(
            {std::to_string(cur_id), std::to_string(idx + 1)});
    }

    int rarity_idx = rarityTable_.findRow("name", columns[4]);
    if (rarity_idx == -1) {
        int cnt = rarityTable_.rowCount();
        rarityTable_.appendRow({std::to_string(cnt + 1), columns[4]});
        rarity_idx = cnt;
    }

    std::vector<std::string> result_row = {
        std::to_string(cur_id),         name,      cost_number, cost_status,
        std::to_string(rarity_idx + 1), columns[5]};
    resultTable_.appendRow(result_row);
}