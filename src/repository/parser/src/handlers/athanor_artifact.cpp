#include "handlers/athanor_artifact.hpp"
#include <filesystem>
#include <fstream>
#include <iostream>

namespace fs = std::filesystem;

AthanorArtifactHandler::AthanorArtifactHandler() {
    resultTable_ =
        CsvTable("../../database/prepared_data/athanor_artifacts.csv",
                 {"id", "name", "slot", "rarity", "description"});
    artifactSlotTable_ = CsvTable(
        "../../database/prepared_data/artifact_slot.csv", {"id", "name"});
    rarityTable_ =
        CsvTable("../../database/prepared_data/rarity.csv", {"id", "name"});
}

void AthanorArtifactHandler::operator()(
    const std::vector<std::string>& columns) {
    std::string name = columns[0];
    std::string slot = columns[1];
    std::string rarity = columns[2];
    std::string description = columns[3];
    size_t slot_idx = artifactSlotTable_.findRow("name", slot);
    size_t rarity_idx = rarityTable_.findRow("name", rarity);
    if (slot_idx == -1) {
        int cnt = artifactSlotTable_.rowCount();
        artifactSlotTable_.appendRow({std::to_string(cnt), slot});
        slot_idx = cnt;
    }
    if (rarity_idx == -1) {
        int cnt = rarityTable_.rowCount();
        rarityTable_.appendRow({std::to_string(cnt), rarity});
        rarity_idx = cnt;
    }

    int cur_id = resultTable_.rowCount();
    resultTable_.appendRow({std::to_string(cur_id), name,
                            std::to_string(slot_idx),
                            std::to_string(rarity_idx), description});

    // если слот есть то хорошо, если нет то добавляем его в конец
    // то же самое с редкостью
    // остальные значения переписываем
}