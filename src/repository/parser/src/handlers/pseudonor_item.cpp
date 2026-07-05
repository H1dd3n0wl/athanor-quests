#include "handlers/pseudonor_item.hpp"
#include <iostream>

void PseudonorItemHandler::operator()(const std::vector<std::string>& columns) {
    std::cout << "I'm an Pseudonor item csv parser!\n";
}