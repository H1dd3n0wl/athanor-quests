#include "handlers/athanor_skill.hpp"
#include <iostream>

void AthanorSkillHandler::operator()(const std::vector<std::string>& columns) {
    std::cout << "I'm an Athanor skill csv parser!\n";
}