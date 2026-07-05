#include "handlers/pseudonor_horse.hpp"
#include <iostream>

void PseudonorHorseHandler::operator()(
    const std::vector<std::string>& columns) {
    std::cout << "I'm an Pseudonor horse csv parser!\n";
}