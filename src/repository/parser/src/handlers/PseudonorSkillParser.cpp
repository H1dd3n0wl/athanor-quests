#include "handlers/PseudonorSkillParser.hpp"
#include "utils/string_utils.hpp"

#include <unordered_map>

PseudonorSkillParser::PseudonorSkillParser(
    std::shared_ptr<CsvTable> pseudonorSkillTable,
    std::shared_ptr<CsvTable> resultTable, std::shared_ptr<CsvTable> classTable,
    std::shared_ptr<CsvTable> typeTable,
    std::shared_ptr<CsvTable> skillRequirementTable,
    std::shared_ptr<CsvTable> customSkillRequirementTable)
    : CsvParser(std::move(pseudonorSkillTable)),
      resultTable_(std::move(resultTable)), classTable_(std::move(classTable)),
      typeTable_(std::move(typeTable)),
      skillRequirementTable_(std::move(skillRequirementTable)),
      customSkillRequirementTable_(std::move(customSkillRequirementTable)) {}

enum RowFields {
    NAME = 0,
    CLASS = 1,
    TYPE = 2,
    COST = 3,
    REQUIREMENT = 4,
    DESC = 5
};

// id мира в database/prepared_data/world.csv: 2 = Псевдонор.
const std::string PSEUDONOR_WORLD_ID = "2";
const std::string NO_REQUIREMENT = "--";
const std::string EMPTY_COST = "";

void PseudonorSkillParser::parseRow(const std::vector<std::string>& row) {
    int cur_id = resultTable_->getLastId() + 1;

    std::string name = row[NAME];
    std::string class_name = row[CLASS];
    std::string type_name = row[TYPE];
    std::string cost = row[COST];
    std::string requirement = row[REQUIREMENT];
    std::string desc = row[DESC];

    std::string class_result;
    if (class_name != "--") {
        int class_id = classTable_->getOrCreateIdByName(class_name);
        class_result = std::to_string(class_id);
    }

    int type_id = typeTable_->getOrCreateIdByName(type_name);

    std::string cost_number = utils::extract_number(cost);

    // У псевдонорских навыков нет категории и ступени (category/step
    // остаются пустыми → NULL); цена — Легендариум (legendarium_cost).
    const std::string EMPTY;
    resultTable_->appendRow({std::to_string(cur_id), PSEUDONOR_WORLD_ID, name,
                             class_result, std::to_string(type_id), cost_number,
                             EMPTY /* category */, EMPTY /* step */, desc});

    if (requirement == NO_REQUIREMENT) {
        return;
    }

    auto reqs = utils::split(requirement, ", ");
    for (auto& req : reqs) {
        utils::trim(req);
        if (req.empty() || req == NO_REQUIREMENT) {
            continue;
        }

        int required_skill_row = resultTable_->getRowIdx("name", req);
        if (required_skill_row != -1) {
            int required_skill_id = resultTable_->getId(required_skill_row);
            skillRequirementTable_->appendRow(
                {std::to_string(cur_id), std::to_string(required_skill_id)});
        } else {
            int custom_id = customSkillRequirementTable_->getLastId() + 1;
            customSkillRequirementTable_->appendRow(
                {std::to_string(custom_id), std::to_string(cur_id), req});
        }
    }
}
