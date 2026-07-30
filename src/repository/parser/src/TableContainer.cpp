#include "TableContainer.hpp"

void TableContainer::registerTable(
    const std::string& name,
    std::function<std::shared_ptr<CsvTable>()> builder) {
    builders[name] = std::move(builder);
}

std::shared_ptr<CsvTable> TableContainer::getTable(const std::string& name) {
    std::lock_guard<std::mutex> lock(mtx);

    auto it = cache.find(name);
    if (it != cache.end()) {
        return it->second;
    }

    auto builderIt = builders.find(name);

    auto table = builderIt->second(); // СОЗДАЁМ ТОЛЬКО СЕЙЧАС
    cache[name] = table;
    return table;
}
