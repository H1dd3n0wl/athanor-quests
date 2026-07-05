#include "handlers/pseudonor_skill.hpp"
#include <iostream>

void PseudonorSkillHandler::operator()(
    const std::vector<std::string>& columns) {
    std::cout << "I'm an Pseudonor skill csv parser!\n";
}