#include "handlers/pseudonor_skill.hpp"
#include <iostream>

PseudonorSkillHandler::PseudonorSkillHandler() {
    std::string dbPath = "../../database/prepared_data/";

    resultTable_ =
        CsvTable(dbPath + "pseudonor_skills.csv",
                 {"id", "name", "class_id", "type_id", "cost", "description"});
    characterClassTable_ =
        CsvTable(dbPath + "character_classes.csv", {"id", "name"});
    skillTypeTable_ = CsvTable(dbPath + "skill_types.csv", {"id", "name"});
    skillRequirementsTable_ =
        CsvTable(dbPath + "pseudonor_skill_requirements.csv",
                 {"skill_id", "required_skill_id"});
    skillCustomRequirementsTable_ =
        CsvTable(dbPath + "pseudonor_skill_custom_requirements.csv",
                 {"skill_id", "custom_condition"});
}

void PseudonorSkillHandler::operator()(
    const std::vector<std::string>& columns) {
    int cur_id = resultTable_.rowCount() + 1;

    std::string name = columns[0];

    int class_idx = characterClassTable_.findRow("name", columns[1]);
    std::string class_id = class_idx == -1 ? "" : std::to_string(class_idx + 1);

    std::string type_id = columns[2] == "О" ? "2" : "3";

    std::string cost_number;
    for (int i = 0; isdigit(columns[3][i]); ++i) {
        cost_number += columns[3][i];
    }
    if (cost_number.empty()) cost_number = "0";

    std::stringstream split_requirements(columns[4]);
    std::string requirement;
    while (std::getline(split_requirements, requirement, ',')) {
        requirement.erase(
            std::begin(requirement),
            std::find_if(std::begin(requirement), std::end(requirement),
                         [](char ch) { return !std::isspace(ch); }));
        int skill_idx = resultTable_.findRow("name", requirement);
        if (skill_idx == -1) {
            if (requirement == "--") {
                continue;
            }
            skillCustomRequirementsTable_.appendRow(
                {std::to_string(cur_id), requirement});
        } else {
            skillRequirementsTable_.appendRow(
                {std::to_string(cur_id), std::to_string(skill_idx + 1)});
        }
    }

    std::string desc = columns[5];
    std::vector<std::string> result_row = {
        std::to_string(cur_id), name, class_id, type_id, cost_number, desc};
    resultTable_.appendRow(result_row);
}