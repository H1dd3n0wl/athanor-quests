#include "handlers/PseudonorArtifactParser.hpp"

PseudonorArtifactParser::PseudonorArtifactParser(
    std::shared_ptr<CsvTable> pseudonorArtifactTable,
    std::shared_ptr<CsvTable> resultTable,
    std::shared_ptr<CsvTable> artifactSlotTable,
    std::shared_ptr<CsvTable> artifactGroupTable)
    : CsvParser(std::move(pseudonorArtifactTable)),
      resultTable_(std::move(resultTable)),
      artifactSlotTable_(std::move(artifactSlotTable)),
      artifactGroupTable_(std::move(artifactGroupTable)) {}

enum RowFields { NAME = 0, SLOT = 1, GROUP = 2, DESC = 3 };

// id мира в database/prepared_data/world.csv: 2 = Псевдонор.
const std::string PSEUDONOR_WORLD_ID = "2";

void PseudonorArtifactParser::parseRow(const std::vector<std::string>& row) {
    int cur_id = resultTable_->getLastId() + 1;

    std::string name = row[NAME];
    std::string slot = row[SLOT];
    std::string group = row[GROUP];
    std::string desc = row[DESC];

    int slot_id = artifactSlotTable_->getOrCreateIdByName(slot);

    int group_id = 0;
    if (!group.empty() && group != "-") {
        group_id = artifactGroupTable_->getOrCreateIdByName(group);
    }

    // rarity_id пуст → NULL: редкость псевдонорских артефактов в seed
    // не задана (колонки «Легендарность» в seed-файле нет).
    resultTable_->appendRow({std::to_string(cur_id), PSEUDONOR_WORLD_ID, name,
                             std::to_string(slot_id), "",
                             group_id == 0 ? "" : std::to_string(group_id),
                             desc});
}