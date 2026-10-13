#include "CsvTable.hpp"

#include <algorithm>
#include <fstream>
#include <stdexcept>
#include <unordered_set>

namespace {

// Разделитель значений id-колонок в составном ключе. Управляющий символ,
// который практически не встречается в данных CSV.
constexpr char ID_KEY_SEPARATOR = '\x1F';

} // namespace

CsvTable::CsvTable(const tableConfig& cfg)
    : file_(cfg.filepath + cfg.table_name + ".csv"), delim_(cfg.delimiter),
      columns_(cfg.columns) {
    if (std::ifstream(file_).good()) {
        doc_.Load(file_, rapidcsv::LabelParams(),
                  rapidcsv::SeparatorParams(delim_));
        build_index_();
        init_last_used_id_();
    } else {
        create_empty_table_();
    }
}

int CsvTable::getRowIdx(const std::string& column_name,
                        const std::string& data) const {
    auto col_it = index_.find(column_name);
    if (col_it == index_.end()) {
        throw std::out_of_range("Column does not exist: " + column_name);
    }
    auto data_it = col_it->second.find(data);
    return data_it == col_it->second.end() ? -1 : data_it->second;
}

int CsvTable::getId(int row_idx) const {
    return doc_.GetCell<int>("id", row_idx);
}

int CsvTable::getOrCreateIdByName(const std::string& name) {
    int row_idx = getRowIdx("name", name);
    if (row_idx == -1) {
        std::vector<std::string> create_row;
        int id = last_used_id_ + 1;
        for (const auto& col : columns_) {
            if (col == "id") {
                create_row.push_back(std::to_string(id));
            } else if (col == "name") {
                create_row.push_back(name);
            } else {
                create_row.emplace_back();
            }
        }
        appendRow(create_row);
        return id;
    }

    return getId(row_idx);
}

int CsvTable::getLastId() const { return last_used_id_; }

int CsvTable::rowCount() const { return static_cast<int>(doc_.GetRowCount()); }

bool CsvTable::hasRow(const std::vector<std::string>& row) const {
    return id_keys_.contains(make_id_key_(row));
}

std::vector<std::string> CsvTable::getRow(int row_idx) const {
    return doc_.GetRow<std::string>(row_idx);
}

bool CsvTable::appendRow(const std::vector<std::string>& row) {
    if (row.size() < columns_.size()) {
        throw std::runtime_error(
            "appendRow: row size mismatch for " + file_ + " (expected " +
            std::to_string(columns_.size()) + ", got " +
            std::to_string(row.size()) + ")");
    }

    if (hasRow(row)) {
        return false;
    }

    const int row_idx = static_cast<int>(doc_.GetRowCount());
    last_used_id_++;
    doc_.InsertRow<std::string>(row_idx, row);

    // Поддерживаем индекс колонок и множество id-ключей в актуальном виде.
    for (size_t col = 0; col < columns_.size(); ++col) {
        index_[columns_[col]].emplace(row[col], row_idx);
    }
    id_keys_.insert(make_id_key_(row));
    dirty_ = true;
    return true;
}

void CsvTable::save() {
    if (!dirty_) {
        return;
    }
    doc_.Save(file_);
    dirty_ = false;
}

void CsvTable::clear() {
    last_used_id_ = 0;

    std::ofstream file(file_);
    if (!file.is_open()) {
        throw std::runtime_error("Cannot open file for clearing: " + file_);
    }
    for (size_t i = 0; i < columns_.size(); ++i) {
        file << columns_[i];
        if (i != columns_.size() - 1) {
            file << delim_;
        }
    }
    file << "\n";
    file.close();

    doc_.Load(file_, rapidcsv::LabelParams(),
              rapidcsv::SeparatorParams(delim_));
    // Файл уже перезаписан пустой таблицей, doc_ перезагружен из записанного
    // содержимого; dirty_ не сбрасывается, поэтому save() при залипшем флаге
    // просто перезапишет файл тем же пустым содержимым. Индекс и набор
    // id-ключей перестраиваются под пустую таблицу.
    build_index_();
}

// Ключ дедупликации строки — значения всех колонок, имя которых содержит
// подстроку "id"; для таблиц без таких колонок ключ пуст.
std::vector<size_t> CsvTable::id_columns_() const {
    std::vector<size_t> result;
    for (size_t i = 0; i < columns_.size(); ++i) {
        if (columns_[i].find("id") != std::string::npos) {
            result.push_back(i);
        }
    }
    return result;
}

std::string CsvTable::make_id_key_(const std::vector<std::string>& row) const {
    std::string key;
    for (size_t idx : id_columns_()) {
        // Для seed-таблиц конфиг-колонки могут не совпадать с фактическими;
        // защищаемся от выхода за границы строки документа.
        if (idx < row.size()) {
            key += row[idx];
            key += ID_KEY_SEPARATOR;
        }
    }
    return key;
}

void CsvTable::build_index_() {
    index_.clear();
    id_keys_.clear();

    // Индекс строится только по фактическим колонкам документа: для
    // seed-таблиц заголовки CSV могут отличаться от конфигурационных
    // (например "Название" вместо "name"), и неподходящие пропускаются.
    const auto doc_columns = doc_.GetColumnNames();
    std::unordered_set<std::string> existing_columns(doc_columns.begin(),
                                                     doc_columns.end());

    for (const auto& column_name : columns_) {
        if (!existing_columns.contains(column_name)) {
            continue;
        }
        auto& col_index = index_[column_name];
        auto column_values = doc_.GetColumn<std::string>(column_name);
        for (size_t r = 0; r < column_values.size(); ++r) {
            // emplace хранит только первое вхождение значения.
            col_index.emplace(std::move(column_values[r]), static_cast<int>(r));
        }
    }

    const size_t rows = doc_.GetRowCount();
    for (size_t r = 0; r < rows; ++r) {
        id_keys_.insert(make_id_key_(doc_.GetRow<std::string>(r)));
    }
}

void CsvTable::init_last_used_id_() {
    if (doc_.GetRowCount() == 0) {
        return;
    }

    auto column_names = doc_.GetColumnNames();
    if (std::find(column_names.begin(), column_names.end(), "id") ==
        column_names.end()) {
        return;
    }

    auto ids = doc_.GetColumn<int>("id");
    if (!ids.empty()) {
        last_used_id_ = *std::max_element(ids.begin(), ids.end());
    }
}

void CsvTable::create_empty_table_() {
    std::ofstream file(file_);
    if (!file.is_open()) {
        throw std::runtime_error("Cannot create file: " + file_);
    }
    for (size_t i = 0; i < columns_.size(); ++i) {
        file << columns_[i];
        if (i != columns_.size() - 1) {
            file << delim_;
        }
    }
    file << "\n";
    file.close();
    doc_.Load(file_, rapidcsv::LabelParams(),
              rapidcsv::SeparatorParams(delim_));
    build_index_();
}