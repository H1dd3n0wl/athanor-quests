#include "handlers/PseudonorSpellParser.hpp"
#include "utils/string_utils.hpp"

PseudonorSpellParser::PseudonorSpellParser(
    std::shared_ptr<CsvTable> pseudonorSpellTable,
    std::shared_ptr<CsvTable> resultTable, std::shared_ptr<CsvTable> typeTable,
    std::shared_ptr<CsvTable> elementTable,
    std::shared_ptr<CsvTable> spellToElementTable)
    : CsvParser(std::move(pseudonorSpellTable)),
      resultTable_(std::move(resultTable)), typeTable_(std::move(typeTable)),
      elementTable_(std::move(elementTable)),
      spellToElementTable_(std::move(spellToElementTable)) {}

enum RowFields { NAME = 0, ELEMENTS = 1, TYPE = 2, LEVEL = 3, DESC = 4 };

// id мира в database/prepared_data/world.csv: 2 = Псевдонор.
const std::string PSEUDONOR_WORLD_ID = "2";
const std::string ELEMENT_DELIMITER = " + ";

void PseudonorSpellParser::parseRow(const std::vector<std::string>& row) {
    int cur_id = resultTable_->getLastId() + 1;

    std::string name = row[NAME];
    std::string type_name = row[TYPE];
    std::string level = row[LEVEL];
    std::string desc = row[DESC];

    int type_id = typeTable_->getOrCreateIdByName(type_name);

    auto elements = utils::split(row[ELEMENTS], ELEMENT_DELIMITER);
    for (auto& element : elements) {
        utils::trim(element);
        if (element.empty() || element == "Нет") {
            continue;
        }
        int element_id = elementTable_->getOrCreateIdByName(element);
        spellToElementTable_->appendRow(
            {std::to_string(cur_id), std::to_string(element_id)});
    }

    resultTable_->appendRow({std::to_string(cur_id), PSEUDONOR_WORLD_ID, name,
                             std::to_string(type_id), level, desc});
}
