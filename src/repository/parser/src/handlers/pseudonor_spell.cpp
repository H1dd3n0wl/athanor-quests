#include "handlers/pseudonor_spell.hpp"
#include <iostream>

PseudonorSpellHandler::PseudonorSpellHandler() {
    std::string dbPath = "../../database/prepared_data/";
    resultTable_ =
        CsvTable(dbPath + "pseudonor_spells.csv",
                 {"id", "name", "element_id", "type_id", "lvl", "description"});
    elementsTable_ = CsvTable(dbPath + "elements.csv", {"id", "name"});
    spellTypeTable_ = CsvTable(dbPath + "spell_types.csv", {"id", "name"});
}

void PseudonorSpellHandler::operator()(
    const std::vector<std::string>& columns) {
    int cur_id = resultTable_.rowCount() + 1;
    std::string name = columns[0];
    int element_idx = elementsTable_.findRow("name", columns[1]) + 1;
    int type_idx = spellTypeTable_.findRow("name", columns[2]) + 1;
    std::string lvl = columns[3];
    std::string desc = columns[4];

    std::vector<std::string> result_row = {
        std::to_string(cur_id),   name, std::to_string(element_idx),
        std::to_string(type_idx), lvl,  desc};
    resultTable_.appendRow(result_row);
}