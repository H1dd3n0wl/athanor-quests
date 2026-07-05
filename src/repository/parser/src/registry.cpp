#include "registry.hpp"
#include <stdexcept>

void ParserRegistry::registerCreator(const std::string& name, Creator creator) {
    registry_[name] = std::move(creator);
}

CsvParser::RowHandler ParserRegistry::create(const std::string& name) const {
    auto it = registry_.find(name);
    if (it == registry_.end())
        throw std::runtime_error("Unknown parser: " + name);
    return it->second(); // вызывает зарегистрированную фабричную функцию
}

ParserRegistry createRegistry() {
    ParserRegistry registry;
    registry.registerCreator("athanor_artifact",
                             []() { return AthanorArtifactHandler(); });
    registry.registerCreator("athanor_creature",
                             []() { return AthanorCreatureHandler(); });
    registry.registerCreator("athanor_fraction",
                             []() { return AthanorFractionHandler(); });
    registry.registerCreator("athanor_horse",
                             []() { return AthanorHorseHandler(); });
    registry.registerCreator("athanor_item",
                             []() { return AthanorItemHandler(); });
    registry.registerCreator("athanor_potion",
                             []() { return AthanorPotionHandler(); });
    registry.registerCreator("athanor_skill",
                             []() { return AthanorSkillHandler(); });
    registry.registerCreator("athanor_spell",
                             []() { return AthanorSpellHandler(); });
    registry.registerCreator("pseudonor_artifact",
                             []() { return PseudonorArtifactHandler(); });
    registry.registerCreator("pseudonor_fraction",
                             []() { return PseudonorFractionHandler(); });
    registry.registerCreator("pseudonor_horse",
                             []() { return PseudonorHorseHandler(); });
    registry.registerCreator("pseudonor_item",
                             []() { return PseudonorItemHandler(); });
    registry.registerCreator("pseudonor_skill",
                             []() { return PseudonorSkillHandler(); });
    registry.registerCreator("pseudonor_spell",
                             []() { return PseudonorSpellHandler(); });
    registry.registerCreator("pseudonor_stone",
                             []() { return PseudonorStoneHandler(); });
    return registry;
}
