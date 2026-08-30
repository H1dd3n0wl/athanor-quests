#pragma once

#include "CsvParser.hpp"
#include "CsvTable.hpp"

#include <memory>

class AthanorSpellParser : public CsvParser {
private:
    std::shared_ptr<CsvTable> resultTable_;
    std::shared_ptr<CsvTable> typeTable_;
    std::shared_ptr<CsvTable> elementTable_;
    std::shared_ptr<CsvTable> spellToElementTable_;

public:
    AthanorSpellParser(std::shared_ptr<CsvTable> athanorSpellTable,
                       std::shared_ptr<CsvTable> resultTable,
                       std::shared_ptr<CsvTable> typeTable,
                       std::shared_ptr<CsvTable> elementTable,
                       std::shared_ptr<CsvTable> spellToElementTable);

protected:
    void parseRow(const std::vector<std::string>& row) override;
};