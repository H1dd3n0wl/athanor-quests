#include "handlers/athanor_creature.hpp"
#include <iostream>

void AthanorCreatureHandler::operator()(
    const std::vector<std::string>& columns) {
    std::cout << "I'm an Athanor creature csv parser!\n";
}