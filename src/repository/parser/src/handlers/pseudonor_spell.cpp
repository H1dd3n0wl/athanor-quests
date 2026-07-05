#include "handlers/pseudonor_spell.hpp"
#include <iostream>

void PseudonorSpellHandler::operator()(
    const std::vector<std::string>& columns) {
    std::cout << "I'm an Pseudonor spell csv parser!\n";
}