#include "handlers/AthanorPotionParser.hpp"
#include "utils/string_utils.hpp"

AthanorPotionParser::AthanorPotionParser(
    std::shared_ptr<CsvTable> athanorPotionTable,
    std::shared_ptr<CsvTable> resultTable)
    : CsvParser(std::move(athanorPotionTable)),
      resultTable_(std::move(resultTable)) {}

enum RowFields { NAME = 0, RECIPY = 1, DESC = 2 };

// id мира в database/prepared_data/world.csv: 1 = Атанор.
const std::string ATHANOR_WORLD_ID = "1";

void AthanorPotionParser::parseRow(const std::vector<std::string>& row) {
    int cur_id = resultTable_->getLastId() + 1;

    std::string raw_name = row[NAME];

    // Имя в исходных данных имеет вид "Зелье Силы (5)": в скобках — количество.
    size_t open_pos = raw_name.find_last_of('(');
    size_t close_pos = raw_name.find_last_of(')');
    if (open_pos == std::string::npos || close_pos == std::string::npos ||
        close_pos < open_pos) {
        // Скобки отсутствуют или повреждены — сохраняем имя как есть.
        resultTable_->appendRow({std::to_string(cur_id), ATHANOR_WORLD_ID,
                                 raw_name, "", row[RECIPY], row[DESC]});
        return;
    }

    std::string count = raw_name.substr(open_pos + 1, close_pos - open_pos - 1);
    std::string name = raw_name.substr(0, open_pos);
    utils::trim(name);

    resultTable_->appendRow({std::to_string(cur_id), ATHANOR_WORLD_ID, name,
                             count, row[RECIPY], row[DESC]});
}
