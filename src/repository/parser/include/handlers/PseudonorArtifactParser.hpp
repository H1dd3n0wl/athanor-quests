#pragma once

#include "CsvParser.hpp"
#include "CsvTable.hpp"

#include <memory>

class PseudonorArtifactParser : public CsvParser {
private:
    std::shared_ptr<CsvTable> pseudonorArtifactTable_;
    std::shared_ptr<CsvTable> resultTable_;
    std::shared_ptr<CsvTable> artifactSlotTable_;
    std::shared_ptr<CsvTable> artifactGroupTable_;

public:
    PseudonorArtifactParser(std::shared_ptr<CsvTable> pseudonorArtifactTable,
                            std::shared_ptr<CsvTable> resultTable,
                            std::shared_ptr<CsvTable> artifactSlotTable,
                            std::shared_ptr<CsvTable> artifactGroupTable);

protected:
    void parseRow(const std::vector<std::string>& row) override;
};