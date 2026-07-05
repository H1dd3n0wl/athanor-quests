#include "handlers/athanor_spell.hpp"
#include <iostream>

void AthanorSpellHandler::operator()(const std::vector<std::string>& columns) {
    std::cout << "I'm an Athanor spell csv parser!\n";
}