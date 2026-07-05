#include "registry.hpp"
#include <stdexcept>

void ParserRegistry::registerCreator(const std::string& name, Creator creator) {
    registry_[name] = std::move(creator);
}

CsvParser::RowHandler ParserRegistry::create(const std::string& name) const {
    auto it = registry_.find(name);
    if (it == registry_.end())
        throw std::runtime_error("Unknown parser: " + name);
    return it->second(); // вызывает зарегистрированную фабричную функцию
}