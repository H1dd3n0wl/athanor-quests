#pragma once

#include <functional>
#include <iostream>
#include <rapidcsv.h>
#include <string>

struct ParserConfig {
    std::string base_path;
    std::string delimiter = ";";
    std::string sub_delimiter = ", ";
};

class CsvParser {
public:
    using RowHandler = std::function<void(const std::vector<std::string>&)>;

    CsvParser(const ParserConfig& cfg, const std::string& fileName,
              RowHandler handler);

    void parse();

private:
    std::string filePath_;
    std::string delim_;
    RowHandler handler_;
};
