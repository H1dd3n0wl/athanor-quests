#include "handlers/athanor_skill.hpp"
#include <iostream>

AthanorSkillHandler::AthanorSkillHandler() {
    std::string dbPath = "../../database/prepared_data/";
    resultTable_ =
        CsvTable(dbPath + "athanor_skills.csv",
                 {"id", "name", "class_id", "type_id", "description"});
    characterClassTable_ =
        CsvTable(dbPath + "character_classes.csv", {"id", "name"});
    skillTypeTable_ = CsvTable(dbPath + "skill_types.csv", {"id", "name"});
    skillRequirementsTable_ =
        CsvTable(dbPath + "athanor_skill_requirements.csv",
                 {"skill_id", "required_skill_id"});
    skillCustomRequirementsTable_ =
        CsvTable(dbPath + "athanor_skill_custom_requirements.csv",
                 {"skill_id", "custom_condition"});
}

void AthanorSkillHandler::operator()(const std::vector<std::string>& columns) {
    int cur_id = resultTable_.rowCount() + 1;

    std::string name = columns[0];

    int class_idx = characterClassTable_.findRow("name", columns[1]);
    if (class_idx == -1) {
        int cnt = characterClassTable_.rowCount();
        characterClassTable_.appendRow({std::to_string(cnt + 1), columns[1]});
        class_idx = cnt;
    }

    int type_idx = skillTypeTable_.findRow("name", columns[2]);
    if (type_idx == -1) {
        int cnt = skillTypeTable_.rowCount();
        skillTypeTable_.appendRow({std::to_string(cnt + 1), columns[2]});
        type_idx = cnt;
    }

    std::stringstream split_requirements(columns[3]);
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

    std::string desc = columns[4];
    std::vector<std::string> result_row = {std::to_string(cur_id), name,
                                           std::to_string(class_idx + 1),
                                           std::to_string(type_idx + 1), desc};
    resultTable_.appendRow(result_row);
}