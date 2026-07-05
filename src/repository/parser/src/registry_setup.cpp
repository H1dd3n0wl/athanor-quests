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
#include "registry.hpp"

ParserRegistry create_registry() {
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
}
