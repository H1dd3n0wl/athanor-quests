#include "handlers/PseudonorItemParser.hpp"
#include "handlers/EquipmentTypeResolver.hpp"
#include "utils/string_utils.hpp"

PseudonorItemParser::PseudonorItemParser(
    std::shared_ptr<CsvTable> pseudonorItemTable,
    std::shared_ptr<CsvTable> resultTable,
    std::shared_ptr<CsvTable> elementsTable,
    std::shared_ptr<CsvTable> rarityTable,
    std::shared_ptr<CsvTable> fractionsTable,
    std::shared_ptr<CsvTable> stonesTable,
    std::shared_ptr<CsvTable> itemToElementTable,
    std::shared_ptr<CsvTable> itemToFractionTable,
    std::shared_ptr<CsvTable> itemToStoneTable,
    std::shared_ptr<CsvTable> equipmentTypeTable)
    : CsvParser(std::move(pseudonorItemTable)),
      resultTable_(std::move(resultTable)),
      elementsTable_(std::move(elementsTable)),
      rarityTable_(std::move(rarityTable)),
      fractionsTable_(std::move(fractionsTable)),
      stonesTable_(std::move(stonesTable)),
      itemToElementTable_(std::move(itemToElementTable)),
      itemToFractionTable_(std::move(itemToFractionTable)),
      itemToStoneTable_(std::move(itemToStoneTable)),
      equipmentTypeTable_(std::move(equipmentTypeTable)) {}

enum RowFields {
    NAME = 0,
    COST = 1,
    ELEMENT = 2,
    STONE = 3,
    COUNTRY = 4,
    RARITY = 5,
    DESC = 6,
    EQUIPMENT_TYPE = 7
};

// id мира в database/prepared_data/world.csv: 2 = Псевдонор.
const std::string PSEUDONOR_WORLD_ID = "2";
const std::string COST_STATUS_NORMAL = "normal";

void PseudonorItemParser::parseRow(const std::vector<std::string>& row) {
    int cur_id = resultTable_->getLastId() + 1;

    std::string name = row[NAME];

    if (utils::is_number_range(row[COST], 4)) {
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

    auto stones = utils::split(row[STONE], ",");
    for (const auto& stone : stones) {
        std::string stone_name = stone;
        utils::trim(stone_name);
        if (stone_name.empty() || stone_name == "Нет" || stone_name == "нет") {
            continue;
        }
        std::string base_name = stone_name;
        std::string count_str = "1";
        size_t open_paren = stone_name.find('(');
        if (open_paren != std::string::npos) {
            base_name = stone_name.substr(0, open_paren);
            utils::trim(base_name);
            size_t close_paren = stone_name.find(')', open_paren);
            if (close_paren != std::string::npos) {
                count_str = stone_name.substr(open_paren + 1,
                                              close_paren - open_paren - 1);
            }
        }

        int stone_id = stonesTable_->getOrCreateIdByName(base_name);
        itemToStoneTable_->appendRow(
            {std::to_string(cur_id), std::to_string(stone_id), count_str});
    }

    int rarity_id = rarityTable_->getOrCreateIdByName(rarity);
    const std::string equipment_type_id =
        resolveEquipmentTypeId(*equipmentTypeTable_, row[EQUIPMENT_TYPE]);

    resultTable_->appendRow({std::to_string(cur_id), PSEUDONOR_WORLD_ID, name,
                             cost, cost_status, std::to_string(rarity_id),
                             equipment_type_id, desc});
}

void PseudonorItemParser::parseArmor(const std::vector<std::string>& row) {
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
    helmet_row_copy[EQUIPMENT_TYPE] = "Шлем";
    parseRow(helmet_row_copy);

    chest_row_copy[NAME] += " (Нагрудник)";
    chest_row_copy[COST] = chest_cost;
    chest_row_copy[EQUIPMENT_TYPE] = "Нагрудник";
    parseRow(chest_row_copy);

    legs_row_copy[NAME] += " (Поножи)";
    legs_row_copy[COST] = legs_cost;
    legs_row_copy[EQUIPMENT_TYPE] = "Поножи";
    parseRow(legs_row_copy);

    boots_row_copy[NAME] += " (Ботинки)";
    boots_row_copy[COST] = boots_cost;
    boots_row_copy[EQUIPMENT_TYPE] = "Ботинки";
    parseRow(boots_row_copy);
}