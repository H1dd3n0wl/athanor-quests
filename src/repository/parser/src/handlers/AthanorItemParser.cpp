#include "handlers/AthanorItemParser.hpp"
#include "utils/string_utils.hpp"
#include <regex>

AthanorItemParser::AthanorItemParser(
    std::shared_ptr<CsvTable> athanorItemTable,
    std::shared_ptr<CsvTable> resultTable,
    std::shared_ptr<CsvTable> elementsTable,
    std::shared_ptr<CsvTable> rarityTable,
    std::shared_ptr<CsvTable> fractionsTable,
    std::shared_ptr<CsvTable> itemToElementTable,
    std::shared_ptr<CsvTable> itemToFractionTable)
    : CsvParser(std::move(athanorItemTable)),
      resultTable_(std::move(resultTable)),
      elementsTable_(std::move(elementsTable)),
      rarityTable_(std::move(rarityTable)),
      fractionsTable_(std::move(fractionsTable)),
      itemToElementTable_(std::move(itemToElementTable)),
      itemToFractionTable_(std::move(itemToFractionTable)) {}

enum RowFields {
    NAME = 0,
    COST = 1,
    ELEMENT = 2,
    COUNTRY = 3,
    RARITY = 4,
    DESC = 5
};

const std::string ATHANOR_WORLD_ID = "1";
const std::string COST_STATUS_NORMAL = "normal";

void AthanorItemParser::parseRow(const std::vector<std::string>& row) {
    int cur_id = resultTable_->getLastId() + 1;

    std::string name = row[NAME];

    static const std::regex pattern(R"(^\d+-\d+-\d+-\d+$)");
    if (std::regex_match(row[COST], pattern)) {
        parseArmor(row);
        return;
    }
    std::string rarity = row[RARITY];
    std::string desc = row[DESC];

    std::string cost = utils::extract_number(row[COST]);
    std::string cost_status = cost.empty() ? row[COST] : COST_STATUS_NORMAL;

    auto elements = utils::split(row[ELEMENT], "/");
    for (const auto& element : elements) {
        if (element == "Нет") {
            continue;
        } else if (element == "Любая") {
            for (int id = 1; id <= elementsTable_->getLastId(); ++id) {
                itemToElementTable_->appendRow(
                    {std::to_string(cur_id), std::to_string(id)});
            }
        } else {
            itemToElementTable_->appendRow(
                {std::to_string(cur_id),
                 std::to_string(elementsTable_->getOrCreateIdByName(element))});
        }
    }

    auto fractions = utils::split(row[COUNTRY], ", ");
    for (const auto& fraction : fractions) {
        if (fraction == "Нет" || fraction == "Можно найти") continue;
        int fraction_id = fractionsTable_->getOrCreateIdByName(fraction);
        itemToFractionTable_->appendRow(
            {std::to_string(cur_id), std::to_string(fraction_id)});
    }

    int rarity_id = rarityTable_->getOrCreateIdByName(rarity);

    resultTable_->appendRow({std::to_string(cur_id), ATHANOR_WORLD_ID, name,
                             cost, cost_status, std::to_string(rarity_id),
                             desc});
}

void AthanorItemParser::parseArmor(const std::vector<std::string>& row) {
    std::vector<std::string> helmet_row_copy = row;
    std::vector<std::string> chest_row_copy = row;
    std::vector<std::string> legs_row_copy = row;
    std::vector<std::string> boots_row_copy = row;

    std::string cost = row[COST];
    auto split_cost = utils::split(cost, "-");

    std::string helmet_cost = split_cost.size() > 0 ? split_cost[0] : cost;
    std::string chest_cost = split_cost.size() > 1 ? split_cost[1] : cost;
    std::string legs_cost = split_cost.size() > 2 ? split_cost[2] : cost;
    std::string boots_cost = split_cost.size() > 3 ? split_cost[3] : cost;

    helmet_row_copy[NAME] += " (Шлем)";
    helmet_row_copy[COST] = helmet_cost;
    parseRow(helmet_row_copy);

    chest_row_copy[NAME] += " (Нагрудник)";
    chest_row_copy[COST] = chest_cost;
    parseRow(chest_row_copy);

    legs_row_copy[NAME] += " (Поножи)";
    legs_row_copy[COST] = legs_cost;
    parseRow(legs_row_copy);

    boots_row_copy[NAME] += " (Ботинки)";
    boots_row_copy[COST] = boots_cost;
    parseRow(boots_row_copy);
}
