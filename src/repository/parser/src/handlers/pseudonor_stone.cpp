#include "handlers/pseudonor_stone.hpp"
#include <iostream>

PseudonorStoneHandler::PseudonorStoneHandler() {
    std::string dbPath = "../../database/prepared_data/";

    resultTable_ = CsvTable(dbPath + "pseudonor_stones.csv",
                            {"id", "name", "rarity_id", "description"});
    rarityTable_ = CsvTable(dbPath + "rarity.csv", {"id", "name"});
}

void PseudonorStoneHandler::operator()(
    const std::vector<std::string>& columns) {
    int cur_id = resultTable_.rowCount() + 1;

    std::string name = columns[0];

    int rarity_idx = rarityTable_.findRow("name", columns[1]);
    if (rarity_idx == -1) {
        int cnt = rarityTable_.rowCount();
        rarityTable_.appendRow({std::to_string(cnt + 1), columns[1]});
        rarity_idx = cnt;
    }

    std::string desc = columns[2];

    std::vector<std::string> result_row = {std::to_string(cur_id), name,
                                           std::to_string(rarity_idx + 1), desc};
    resultTable_.appendRow(result_row);
}