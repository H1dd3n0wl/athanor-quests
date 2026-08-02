#pragma once

#include "CsvParser.hpp"
#include "CsvTable.hpp"

#include <memory>

class AthanorPotionParser : public CsvParser {
private:
    std::shared_ptr<CsvTable> athanorPotionTable_;
    std::shared_ptr<CsvTable> resultTable_;

public:
    AthanorPotionParser(std::shared_ptr<CsvTable> athanorPotionTable,
                        std::shared_ptr<CsvTable> resultTable);

protected:
    void parseRow(const std::vector<std::string>& row) override;
};
