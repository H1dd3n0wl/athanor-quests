#include "handlers/athanor_spell.hpp"
#include <iostream>

AthanorSpellHandler::AthanorSpellHandler() {
    std::string dbPath = "../../database/prepared_data/";

    resultTable_ = CsvTable(dbPath + "athanor_spells.csv",
                            {"id", "name", "type", "lvl", "description"});
    elementsTable_ = CsvTable(dbPath + "elements.csv", {"id", "name"});
    spellTypeTable_ = CsvTable(dbPath + "spell_types.csv", {"id", "name"});
    spellElementTable_ = CsvTable(dbPath + "athanor_spell_elements.csv",
                                  {"spell_id", "element_id"});
}

void AthanorSpellHandler::operator()(const std::vector<std::string>& columns) {
    int cur_id = resultTable_.rowCount() + 1;

    std::string name = columns[0];

    std::stringstream split_elements(columns[1]);
    std::string element;
    while (std::getline(split_elements, element, '+')) {
        size_t first = element.find_first_not_of(" ");
        size_t last = element.find_last_not_of(" ");
        element = element.substr(first, (last - first + 1));

        int element_idx = elementsTable_.findRow("name", element) + 1;
        spellElementTable_.appendRow(
            {std::to_string(cur_id), std::to_string(element_idx)});
    }

    int type_idx = spellTypeTable_.findRow("name", columns[2]);
    if (type_idx == -1) {
        int cnt = spellTypeTable_.rowCount();
        spellTypeTable_.appendRow({std::to_string(cnt + 1), columns[2]});
        type_idx = cnt;
    }

    std::string lvl = columns[3];
    std::string desc = columns[4];
    std::vector<std::string> result_row = {
        std::to_string(cur_id), name, std::to_string(type_idx + 1), lvl, desc};
    resultTable_.appendRow(result_row);
}