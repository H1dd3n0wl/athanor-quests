#include "handlers/athanor_potion.hpp"
#include <iostream>

void AthanorPotionHandler::operator()(const std::vector<std::string>& columns) {
    std::cout << "I'm an Athanor potion csv parser!\n";
}