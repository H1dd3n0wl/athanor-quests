#include "handlers/AthanorArtifactParser.hpp"

AthanorArtifactParser::AthanorArtifactParser(
    std::shared_ptr<CsvTable> athanorArtifactTable,
    std::shared_ptr<CsvTable> resultTable,
    std::shared_ptr<CsvTable> artifactSlotTable,
    std::shared_ptr<CsvTable> rarityTable)
    : CsvParser(std::move(athanorArtifactTable)),
      resultTable_(std::move(resultTable)),
      artifactSlotTable_(std::move(artifactSlotTable)),
      rarityTable_(std::move(rarityTable)) {}

enum RowFields { NAME = 0, SLOT = 1, RARITY = 2, DESC = 3 };

// id мира в database/prepared_data/world.csv: 1 = Атанор.
const std::string ATHANOR_WORLD_ID = "1";

void AthanorArtifactParser::parseRow(const std::vector<std::string>& row) {
    int cur_id = resultTable_->getLastId() + 1;

    std::string name = row[NAME];
    std::string slot = row[SLOT];
    std::string rarity = row[RARITY];
    std::string desc = row[DESC];

    int slot_id = artifactSlotTable_->getOrCreateIdByName(slot);

    int rarity_id = rarityTable_->getOrCreateIdByName(rarity);

    // group_id пуст → NULL: у атанорских артефактов группы нет
    // (в seed-файле нет колонки «Группа артефакта»).
    resultTable_->appendRow({std::to_string(cur_id), ATHANOR_WORLD_ID, name,
                             std::to_string(slot_id), std::to_string(rarity_id),
                             "", desc});
}
