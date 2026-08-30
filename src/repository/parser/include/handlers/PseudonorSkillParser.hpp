#pragma once

#include "CsvParser.hpp"
#include "CsvTable.hpp"

#include <memory>

class PseudonorSkillParser : public CsvParser {
private:
    std::shared_ptr<CsvTable> resultTable_;
    std::shared_ptr<CsvTable> classTable_;
    std::shared_ptr<CsvTable> typeTable_;
    std::shared_ptr<CsvTable> skillRequirementTable_;
    std::shared_ptr<CsvTable> customSkillRequirementTable_;

public:
    PseudonorSkillParser(std::shared_ptr<CsvTable> pseudonorSkillTable,
                         std::shared_ptr<CsvTable> resultTable,
                         std::shared_ptr<CsvTable> classTable,
                         std::shared_ptr<CsvTable> typeTable,
                         std::shared_ptr<CsvTable> skillRequirementTable,
                         std::shared_ptr<CsvTable> customSkillRequirementTable);

protected:
    void parseRow(const std::vector<std::string>& row) override;
};
