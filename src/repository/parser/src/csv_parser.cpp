#include "csv_parser.hpp"
#include <iostream>
#include <rapidcsv.h>

CsvParser::CsvParser(const ParserConfig& cfg, const std::string& fileName,
                     RowHandler handler)
    : filePath_(cfg.base_path + fileName), delim_(cfg.delimiter),
      handler_(std::move(handler)) {}

void CsvParser::parse() {

    rapidcsv::Document doc(filePath_, rapidcsv::LabelParams(0, -1),
                           rapidcsv::SeparatorParams(delim_[0]));
    for (size_t r = 0; r < doc.GetRowCount(); ++r) {
        auto row = doc.GetRow<std::string>(r);
        handler_(row);
    }
}
