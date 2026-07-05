#include "handlers/athanor_horse.hpp"
#include <iostream>

void AthanorHorseHandler::operator()(const std::vector<std::string>& columns) {
    std::cout << "I'm an Athanor horse csv parser!\n";
}