#include "handlers/AthanorSkillParser.hpp"
#include "utils/string_utils.hpp"

#include <cctype>
#include <map>
#include <optional>
#include <string>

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

enum RowFields {
    NAME = 0,
    CLASS = 1,
    TYPE = 2,
    REQUIREMENT = 3,
    DESC = 4,
    CATEGORY = 5
};

// id мира в database/prepared_data/world.csv: 1 = Атанор.
const std::string ATHANOR_WORLD_ID = "1";
const std::string NO_REQUIREMENT = "--";
const std::string EMPTY = "";

namespace {

// Родная категория навыка (римская цифра из seed -> число).
std::optional<int> romanToInt(const std::string& s) {
    static const std::map<std::string, int> kRoman = {
        {"I", 1},    {"II", 2}, {"III", 3},
        {"IV", 4},   {"V", 5},  {"VI", 6}};
    const auto it = kRoman.find(s);
    return it == kRoman.end() ? std::nullopt
                              : std::optional<int>(it->second);
}

// Ступень внутри семейства навыка (0 — Основы, 3 — Абсолютный). У Мага
// ступень задаёт ведущее число: «N-ый круг/магический навык» -> N-1.
// Для прочих навыков (в т.ч. дополнительных) ступени нет.
std::optional<int> stepFromName(const std::string& name) {
    if (name.rfind("Основы ", 0) == 0) return 0;
    if (name.rfind("Развит", 0) == 0) return 1;
    if (name.rfind("Искусн", 0) == 0) return 2;
    if (name.rfind("Абсолютн", 0) == 0) return 3;
    if (!name.empty() && std::isdigit(static_cast<unsigned char>(name[0]))) {
        const int level = name[0] - '0';
        if (level >= 1 && level <= 5) return level - 1;
    }
    return std::nullopt;
}

std::string optToString(const std::optional<int>& value) {
    return value ? std::to_string(*value) : std::string();
}

}  // namespace

void AthanorSkillParser::parseRow(const std::vector<std::string>& row) {
    int cur_id = resultTable_->getLastId() + 1;

    std::string name = row[NAME];
    std::string class_name = row[CLASS];
    std::string type_name = row[TYPE];
    std::string requirement = row[REQUIREMENT];
    std::string desc = row[DESC];
    std::string category = row.size() > CATEGORY ? row[CATEGORY] : EMPTY;

    int class_id = classTable_->getOrCreateIdByName(class_name);
    int type_id = typeTable_->getOrCreateIdByName(type_name);

    const std::string category_str = optToString(romanToInt(category));
    const std::string step_str = optToString(stepFromName(name));

    resultTable_->appendRow({std::to_string(cur_id), ATHANOR_WORLD_ID, name,
                             std::to_string(class_id), std::to_string(type_id),
                             EMPTY /* legendarium_cost */, category_str,
                             step_str, desc});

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
