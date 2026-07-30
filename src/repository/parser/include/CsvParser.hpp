#pragma once

class CsvParser {
public:
    virtual ~CsvParser() = default;
    virtual void parse() = 0;
};