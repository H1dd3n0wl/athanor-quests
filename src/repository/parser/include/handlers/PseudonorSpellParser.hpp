#pragma once

#include "CsvParser.hpp"
#include "CsvTable.hpp"

#include <memory>

class PseudonorSpellParser : public CsvParser {
private:
    std::shared_ptr<CsvTable> resultTable_;
    std::shared_ptr<CsvTable> typeTable_;
    std::shared_ptr<CsvTable> elementTable_;
    std::shared_ptr<CsvTable> spellToElementTable_;

public:
    PseudonorSpellParser(std::shared_ptr<CsvTable> pseudonorSpellTable,
                         std::shared_ptr<CsvTable> resultTable,
                         std::shared_ptr<CsvTable> typeTable,
                         std::shared_ptr<CsvTable> elementTable,
                         std::shared_ptr<CsvTable> spellToElementTable);

protected:
    void parseRow(const std::vector<std::string>& row) override;
};
