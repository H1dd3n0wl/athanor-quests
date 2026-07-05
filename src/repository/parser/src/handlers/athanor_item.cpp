#include "handlers/athanor_item.hpp"
#include <iostream>

void AthanorItemHandler::operator()(const std::vector<std::string>& columns) {
    std::cout << "I'm an Athanor item csv parser!\n";
}