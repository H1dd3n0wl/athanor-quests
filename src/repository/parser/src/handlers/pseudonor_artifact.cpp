#include "handlers/pseudonor_artifact.hpp"
#include <iostream>

PseudonorArtifactHandler::PseudonorArtifactHandler() {
    std::string dbPath = "../../database/prepared_data/";

    resultTable_ =
        CsvTable(dbPath + "pseudonor_artifacts.csv",
                 {"id", "name", "slot_id", "group_id", "description"});
    artifactSlotTable_ = CsvTable(dbPath + "artifact_slot.csv", {"id", "name"});
    artifactGroupTable_ =
        CsvTable(dbPath + "artifact_group.csv", {"id", "name"});
}

void PseudonorArtifactHandler::operator()(
    const std::vector<std::string>& columns) {
    int cur_id = resultTable_.rowCount() + 1;

    std::string name = columns[0];

    int slot_idx = artifactSlotTable_.findRow("name", columns[1]);
    if (slot_idx == -1) {
        int cnt = artifactSlotTable_.rowCount();
        artifactSlotTable_.appendRow({std::to_string(cnt + 1), columns[1]});
        slot_idx = cnt;
    }

    int group_idx = artifactGroupTable_.findRow("name", columns[2]);
    if (group_idx == -1) {
        int cnt = artifactGroupTable_.rowCount();
        artifactGroupTable_.appendRow({std::to_string(cnt + 1), columns[2]});
        group_idx = cnt;
    }

    std::string desc = columns[3];
    std::vector<std::string> result_row = {std::to_string(cur_id), name,
                                           std::to_string(slot_idx + 1),
                                           std::to_string(group_idx + 1), desc};
    resultTable_.appendRow(result_row);
}