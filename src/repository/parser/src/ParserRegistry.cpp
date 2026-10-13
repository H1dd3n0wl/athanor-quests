#include "ParserRegistry.hpp"

#include "handlers/AthanorArtifactParser.hpp"
#include "handlers/AthanorCreatureParser.hpp"
#include "handlers/AthanorFractionParser.hpp"
#include "handlers/AthanorHorseParser.hpp"
#include "handlers/AthanorItemParser.hpp"
#include "handlers/AthanorPotionParser.hpp"
#include "handlers/AthanorSkillParser.hpp"
#include "handlers/AthanorSpellParser.hpp"
#include "handlers/PseudonorArtifactParser.hpp"
#include "handlers/PseudonorFractionParser.hpp"
#include "handlers/PseudonorHorseParser.hpp"
#include "handlers/PseudonorItemParser.hpp"
#include "handlers/PseudonorSkillParser.hpp"
#include "handlers/PseudonorSpellParser.hpp"
#include "handlers/PseudonorStoneParser.hpp"
#include "handlers/TrainingPriceParser.hpp"

ParserRegistry::ParserRegistry() : loader_(json_for_loader_) {
    // Фракции парсятся первыми: парсеры существ и предметов ссылаются
    // на фракции через getOrCreateIdByName и должны переиспользовать
    // уже существующие полные строки, а не добавить строку-заглушку
    // (только id и name, остальные колонки пустые).
    load_athanor_fractions_parser();
    load_pseudonor_fractions_parser();

    load_athanor_artifacts_parser();
    load_athanor_creatures_parser();
    load_athanor_horses_parser();
    load_athanor_items_parser();
    load_athanor_potions_parser();
    load_athanor_skills_parser();
    load_athanor_spells_parser();
    load_pseudonor_artifacts_parser();
    load_pseudonor_horses_parser();
    load_pseudonor_stones_parser();
    load_pseudonor_items_parser();
    load_pseudonor_skills_parser();
    load_pseudonor_spells_parser();

    // Цены обучения не зависят от прочих парсеров — порядок произвольный.
    load_training_prices_parser();
}

void ParserRegistry::load_athanor_artifacts_parser() {
    auto athanor_artifacts_table = loader_.get_table("athanor_artifacts");
    auto result_artifact_table = loader_.get_table("artifact");
    auto artifact_slot_table = loader_.get_table("artifact_slot");
    auto rarity_table = loader_.get_table("rarity");

    parsers_.push_back(std::make_unique<AthanorArtifactParser>(
        athanor_artifacts_table, result_artifact_table, artifact_slot_table,
        rarity_table));
}

void ParserRegistry::load_athanor_creatures_parser() {
    auto athanor_creatures_table = loader_.get_table("athanor_creatures");
    auto result_creature_table = loader_.get_table("creature");
    auto fraction_table = loader_.get_table("fraction");
    auto creature_habitation_table = loader_.get_table("creature_habitation");

    parsers_.push_back(std::make_unique<AthanorCreatureParser>(
        athanor_creatures_table, result_creature_table, fraction_table,
        creature_habitation_table));
}

void ParserRegistry::load_athanor_fractions_parser() {
    auto athanor_fractions_table = loader_.get_table("athanor_fractions");
    auto fraction_table = loader_.get_table("fraction");

    parsers_.push_back(std::make_unique<AthanorFractionParser>(
        athanor_fractions_table, fraction_table));
}

void ParserRegistry::load_athanor_horses_parser() {
    auto athanor_horses_table = loader_.get_table("athanor_horses");
    auto result_horse_table = loader_.get_table("horse");
    auto rarity_table = loader_.get_table("rarity");
    auto horse_element_table = loader_.get_table("horse_element");
    auto element_table = loader_.get_table("element");

    parsers_.push_back(std::make_unique<AthanorHorseParser>(
        athanor_horses_table, result_horse_table, rarity_table,
        horse_element_table, element_table));
}

void ParserRegistry::load_athanor_items_parser() {
    auto athanor_items_table = loader_.get_table("athanor_items");
    auto result_item_table = loader_.get_table("item_template");
    auto element_table = loader_.get_table("element");
    auto rarity_table = loader_.get_table("rarity");
    auto fraction_table = loader_.get_table("fraction");
    auto item_element_table = loader_.get_table("item_element");
    auto item_fraction_table = loader_.get_table("item_fraction");
    auto equipment_type_table = loader_.get_table("equipment_type");

    parsers_.push_back(std::make_unique<AthanorItemParser>(
        athanor_items_table, result_item_table, element_table, rarity_table,
        fraction_table, item_element_table, item_fraction_table,
        equipment_type_table));
}

void ParserRegistry::load_athanor_potions_parser() {
    auto athanor_potion_table = loader_.get_table("athanor_potions");
    auto result_potion_table = loader_.get_table("potion");

    parsers_.push_back(std::make_unique<AthanorPotionParser>(
        athanor_potion_table, result_potion_table));
}

void ParserRegistry::load_athanor_skills_parser() {
    auto athanor_skills_table = loader_.get_table("athanor_skills");
    auto result_skill_table = loader_.get_table("skill");
    auto class_table = loader_.get_table("character_class");
    auto type_table = loader_.get_table("skill_type");
    auto skill_requirement_table = loader_.get_table("skill_requirement");
    auto custom_skill_requirement_table =
        loader_.get_table("custom_skill_requirement");

    parsers_.push_back(std::make_unique<AthanorSkillParser>(
        athanor_skills_table, result_skill_table, class_table, type_table,
        skill_requirement_table, custom_skill_requirement_table));
}

void ParserRegistry::load_athanor_spells_parser() {
    auto athanor_spells_table = loader_.get_table("athanor_spells");
    auto result_spell_table = loader_.get_table("spell");
    auto type_table = loader_.get_table("spell_type");
    auto element_table = loader_.get_table("element");
    auto spell_element_table = loader_.get_table("spell_element");

    parsers_.push_back(std::make_unique<AthanorSpellParser>(
        athanor_spells_table, result_spell_table, type_table, element_table,
        spell_element_table));
}

void ParserRegistry::load_pseudonor_artifacts_parser() {
    auto pseudonor_artifacts_table = loader_.get_table("pseudonor_artifacts");
    auto result_artifact_table = loader_.get_table("artifact");
    auto artifact_slot_table = loader_.get_table("artifact_slot");
    auto artifact_group_table = loader_.get_table("artifact_group");

    parsers_.push_back(std::make_unique<PseudonorArtifactParser>(
        pseudonor_artifacts_table, result_artifact_table, artifact_slot_table,
        artifact_group_table));
}

void ParserRegistry::load_pseudonor_fractions_parser() {
    auto pseudonor_fractions_table = loader_.get_table("pseudonor_fractions");
    auto fraction_table = loader_.get_table("fraction");

    parsers_.push_back(std::make_unique<PseudonorFractionParser>(
        pseudonor_fractions_table, fraction_table));
}

void ParserRegistry::load_pseudonor_horses_parser() {
    auto pseudonor_horses_table = loader_.get_table("pseudonor_horses");
    auto result_horse_table = loader_.get_table("horse");
    auto rarity_table = loader_.get_table("rarity");
    auto horse_element_table = loader_.get_table("horse_element");
    auto element_table = loader_.get_table("element");

    parsers_.push_back(std::make_unique<PseudonorHorseParser>(
        pseudonor_horses_table, result_horse_table, rarity_table,
        horse_element_table, element_table));
}

void ParserRegistry::load_pseudonor_items_parser() {
    auto pseudonor_items_table = loader_.get_table("pseudonor_items");
    auto result_item_table = loader_.get_table("item_template");
    auto element_table = loader_.get_table("element");
    auto rarity_table = loader_.get_table("rarity");
    auto fraction_table = loader_.get_table("fraction");
    auto stone_table = loader_.get_table("stone");
    auto item_element_table = loader_.get_table("item_element");
    auto item_fraction_table = loader_.get_table("item_fraction");
    auto item_stone_table = loader_.get_table("item_stone");
    auto equipment_type_table = loader_.get_table("equipment_type");

    parsers_.push_back(std::make_unique<PseudonorItemParser>(
        pseudonor_items_table, result_item_table, element_table, rarity_table,
        fraction_table, stone_table, item_element_table, item_fraction_table,
        item_stone_table, equipment_type_table));
}

void ParserRegistry::load_pseudonor_skills_parser() {
    auto pseudonor_skills_table = loader_.get_table("pseudonor_skills");
    auto result_skill_table = loader_.get_table("skill");
    auto class_table = loader_.get_table("character_class");
    auto type_table = loader_.get_table("skill_type");
    auto skill_requirement_table = loader_.get_table("skill_requirement");
    auto custom_skill_requirement_table =
        loader_.get_table("custom_skill_requirement");

    parsers_.push_back(std::make_unique<PseudonorSkillParser>(
        pseudonor_skills_table, result_skill_table, class_table, type_table,
        skill_requirement_table, custom_skill_requirement_table));
}

void ParserRegistry::load_pseudonor_spells_parser() {
    auto pseudonor_spells_table = loader_.get_table("pseudonor_spells");
    auto result_spell_table = loader_.get_table("spell");
    auto type_table = loader_.get_table("spell_type");
    auto element_table = loader_.get_table("element");
    auto spell_element_table = loader_.get_table("spell_element");

    parsers_.push_back(std::make_unique<PseudonorSpellParser>(
        pseudonor_spells_table, result_spell_table, type_table, element_table,
        spell_element_table));
}

void ParserRegistry::load_training_prices_parser() {
    auto training_prices_table = loader_.get_table("training_prices");
    auto result_training_price_table = loader_.get_table("training_price");

    parsers_.push_back(std::make_unique<TrainingPriceParser>(
        training_prices_table, result_training_price_table));
}

void ParserRegistry::load_pseudonor_stones_parser() {
    auto pseudonor_stones_table = loader_.get_table("pseudonor_stones");
    auto result_stone_table = loader_.get_table("stone");
    auto rarity_table = loader_.get_table("rarity");

    parsers_.push_back(std::make_unique<PseudonorStoneParser>(
        pseudonor_stones_table, result_stone_table, rarity_table));
}

void ParserRegistry::parse_all() {
    for (auto& parser : parsers_) {
        parser->parse();
    }
    // Все накопленные изменения записываются на диск один раз.
    loader_.save_all();
}