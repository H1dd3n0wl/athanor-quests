#include "handlers/athanor_fraction.hpp"
#include <iostream>

void AthanorFractionHandler::operator()(
    const std::vector<std::string>& columns) {
    std::cout << "I'm an Athanor fraction csv parser!\n";
}