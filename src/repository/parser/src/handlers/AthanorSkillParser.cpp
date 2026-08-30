#include "handlers/AthanorSkillParser.hpp"
#include "utils/string_utils.hpp"

AthanorSkillParser::AthanorSkillParser(
    std::shared_ptr<CsvTable> athanorSkillTable,
    std::shared_ptr<CsvTable> resultTable, std::shared_ptr<CsvTable> classTable,
    std::shared_ptr<CsvTable> typeTable,
    std::shared_ptr<CsvTable> skillRequirementTable,
    std::shared_ptr<CsvTable> customSkillRequirementTable)
    : CsvParser(std::move(athanorSkillTable)),
      resultTable_(std::move(resultTable)), classTable_(std::move(classTable)),
      typeTable_(std::move(typeTable)),
      skillRequirementTable_(std::move(skillRequirementTable)),
      customSkillRequirementTable_(std::move(customSkillRequirementTable)) {}

enum RowFields { NAME = 0, CLASS = 1, TYPE = 2, REQUIREMENT = 3, DESC = 4 };

const std::string ATHANOR_WORLD_ID = "1";
const std::string NO_REQUIREMENT = "--";
const std::string EMPTY_COST = "";

void AthanorSkillParser::parseRow(const std::vector<std::string>& row) {
    int cur_id = resultTable_->getLastId() + 1;

    std::string name = row[NAME];
    std::string class_name = row[CLASS];
    std::string type_name = row[TYPE];
    std::string requirement = row[REQUIREMENT];
    std::string desc = row[DESC];

    int class_id = classTable_->getOrCreateIdByName(class_name);
    int type_id = typeTable_->getOrCreateIdByName(type_name);

    resultTable_->appendRow({std::to_string(cur_id), ATHANOR_WORLD_ID, name,
                             std::to_string(class_id), std::to_string(type_id),
                             EMPTY_COST, desc});

    if (requirement == NO_REQUIREMENT) {
        return;
    }

    // Требования в CSV разделены ", ". Каждая часть может быть либо
    // ссылкой на ранее определённый навык (skill_requirement), либо
    // произвольным текстовым условием (custom_skill_requirement).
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