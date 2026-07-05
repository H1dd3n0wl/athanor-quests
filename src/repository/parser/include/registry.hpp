#pragma once

#include "csv_parser.hpp"
#include <functional>
#include <memory>
#include <string>
#include <unordered_map>
#include <unordered_set>

#include "handlers/athanor_artifact.hpp"
#include "handlers/athanor_creature.hpp"
#include "handlers/athanor_fraction.hpp"
#include "handlers/athanor_horse.hpp"
#include "handlers/athanor_item.hpp"
#include "handlers/athanor_potion.hpp"
#include "handlers/athanor_skill.hpp"
#include "handlers/athanor_spell.hpp"
#include "handlers/pseudonor_artifact.hpp"
#include "handlers/pseudonor_fraction.hpp"
#include "handlers/pseudonor_horse.hpp"
#include "handlers/pseudonor_item.hpp"
#include "handlers/pseudonor_skill.hpp"
#include "handlers/pseudonor_spell.hpp"
#include "handlers/pseudonor_stone.hpp"

class ParserRegistry {
public:
    using Creator = std::function<CsvParser::RowHandler()>;

    void registerCreator(const std::string& name, Creator creator);
    CsvParser::RowHandler create(const std::string& name) const;

private:
    std::unordered_map<std::string, Creator> registry_;
};

ParserRegistry createRegistry();
