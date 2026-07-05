#include "handlers/athanor_potion.hpp"
#include <iostream>

AthanorPotionHandler::AthanorPotionHandler() {
    resultTable_ = CsvTable("../../database/prepared_data/athanor_potions.csv",
                            {"id", "name", "count", "recipy", "description"});
}

void AthanorPotionHandler::operator()(const std::vector<std::string>& columns) {
    int cur_id = resultTable_.rowCount() + 1;

    std::string raw_name = columns[0];

    size_t openPos = raw_name.find_last_of('(');
    size_t closePos = raw_name.find_last_of(')');
    std::string count = raw_name.substr(openPos + 1, closePos - openPos - 1);
    std::string name = raw_name.substr(0, openPos);
    while (!name.empty() &&
           std::isspace(static_cast<unsigned char>(name.back()))) {
        name.pop_back();
    }

    std::vector<std::string> result_row = {std::to_string(cur_id), name, count,
                                           columns[1], columns[2]};
    resultTable_.appendRow(result_row);
}