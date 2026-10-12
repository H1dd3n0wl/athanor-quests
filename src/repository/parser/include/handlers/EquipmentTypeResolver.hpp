#pragma once

#include "CsvTable.hpp"

#include <stdexcept>
#include <string>
#include <unordered_map>

// Резолвит «Тип экипировки» из seed-файла (русское имя) в id строки
// справочника equipment_type (prepared-таблица, заполняется вручную —
// см. database/prepared_data/equipment_type.csv). Пустое значение означает,
// что предмет не является экипировкой — в prepared пишется пустая ячейка
// (SQL NULL).
//
// «Броня» — служебное значение строк с ценой-диапазоном «a-b-c-d»: парсер
// брони разбивает такую строку на четыре части и подставляет конкретный тип
// (Шлем/Нагрудник/Поножи/Ботинки) до вызова резолвера, поэтому здесь такое
// значение считается ошибкой данных.
inline std::string resolveEquipmentTypeId(CsvTable& equipmentTypes,
                                          const std::string& seedValue) {
    static const std::unordered_map<std::string, std::string> kBySeed = {
        {"Шлем", "Helmet"},   {"Нагрудник", "Chest"}, {"Поножи", "Legs"},
        {"Ботинки", "Boots"}, {"Оружие", "Weapon"},   {"Щит", "Shield"},
    };

    if (seedValue.empty()) return {};

    const auto it = kBySeed.find(seedValue);
    if (it == kBySeed.end())
        throw std::runtime_error(
            "Неизвестный тип экипировки в seed-файле: " + seedValue);

    const int rowIdx = equipmentTypes.getRowIdx("name", it->second);
    if (rowIdx == -1)
        throw std::runtime_error("equipment_type: отсутствует строка «" +
                                 it->second + "»");

    return std::to_string(equipmentTypes.getId(rowIdx));
}
