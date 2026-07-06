#include "handlers/pseudonor_fraction.hpp"
#include <iostream>

PseudonorFractionHandler::PseudonorFractionHandler() {
    std::string dbPath = "../../database/prepared_data/";

    resultTable_ = CsvTable(dbPath + "pseudonor_fractions.csv",
                            {"id", "name", "race", "money", "power", "magic",
                             "tech", "friendship", "resources", "place",
                             "capital", "description"});
}

void PseudonorFractionHandler::operator()(
    const std::vector<std::string>& columns) {
    std::vector<std::string> result_row(columns.size() + 1);
    result_row[0] = std::to_string(resultTable_.rowCount() + 1);
    result_row[1] = columns[0];
    result_row[2] = columns[1];
    for (int i = 2; i < 8; ++i) {
        std::string cur_number;
        for (auto& c : columns[i]) {
            if (isdigit(c)) {
                cur_number += c;
            } else {
                break;
            }
        }
        result_row[i + 1] = cur_number;
    }
    result_row[9] = columns[8];
    result_row[10] = columns[9];
    result_row[11] = columns[10];
    resultTable_.appendRow(result_row);
}