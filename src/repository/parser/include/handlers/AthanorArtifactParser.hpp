#pragma once

#include "CsvParser.hpp"
#include "CsvTable.hpp"

#include <memory>

class AthanorArtifactParser : public CsvParser {
private:
    std::shared_ptr<CsvTable> athanorArtifactTable_;
    std::shared_ptr<CsvTable> resultTable_;
    std::shared_ptr<CsvTable> artifactSlotTable_;
    std::shared_ptr<CsvTable> rarityTable_;

public:
    AthanorArtifactParser(std::shared_ptr<CsvTable> athanorArtifactTable,
                          std::shared_ptr<CsvTable> resultTable,
                          std::shared_ptr<CsvTable> artifactSlotTable,
                          std::shared_ptr<CsvTable> rarityTable);

protected:
    void parseRow(const std::vector<std::string>& row) override;
};