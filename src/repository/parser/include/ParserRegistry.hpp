#pragma once

#include "CsvParser.hpp"
#include "TableLoader.hpp"
#include <memory>
#include <vector>

// Реестр пер-сущностных парсеров с фиксированным порядком: фракции
// парсятся раньше всех остальных (см. CsvTable::getOrCreateIdByName —
// иначе справочники заполняются строками-заглушками). parse_all()
// прогоняет все парсеры и сохраняет накопленные изменения в CSV;
// вызывается бинаром prepare (src/prepare_main.cpp), в рантайме
// (bot/demo) не используется.
class ParserRegistry {
public:
    ParserRegistry();

    void parse_all();

private:
    void load_athanor_artifacts_parser();
    void load_athanor_creatures_parser();
    void load_athanor_fractions_parser();
    void load_athanor_horses_parser();
    void load_athanor_items_parser();
    void load_athanor_potions_parser();
    void load_athanor_skills_parser();
    void load_athanor_spells_parser();
    void load_training_prices_parser();
    void load_pseudonor_artifacts_parser();
    void load_pseudonor_fractions_parser();
    void load_pseudonor_horses_parser();
    void load_pseudonor_items_parser();
    void load_pseudonor_skills_parser();
    void load_pseudonor_spells_parser();
    void load_pseudonor_stones_parser();

    // Путь задаётся в CMake (target_compile_definitions -> ATHANOR_CONFIG_PATH).
    const std::string json_for_loader_ = ATHANOR_CONFIG_PATH;
    std::vector<std::unique_ptr<CsvParser>> parsers_;

    TableLoader loader_;
};