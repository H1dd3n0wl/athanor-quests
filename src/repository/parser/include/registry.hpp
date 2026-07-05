#pragma once
#include <unordered_map>
#include <functional>
#include <string>
#include "csv_parser.hpp"

class ParserRegistry {
public:
    using Creator = std::function<CsvParser::RowHandler()>;

    void registerCreator(const std::string& name, Creator creator);
    CsvParser::RowHandler create(const std::string& name) const;

private:
    std::unordered_map<std::string, Creator> registry_;
};