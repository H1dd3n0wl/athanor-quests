#include "handlers/pseudonor_stone.hpp"
#include <iostream>

void PseudonorStoneHandler::operator()(
    const std::vector<std::string>& columns) {
    std::cout << "I'm an Pseudonor stone csv parser!\n";
}