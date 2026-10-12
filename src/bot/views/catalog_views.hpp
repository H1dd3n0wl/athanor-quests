#pragma once

#include "dao/Catalog.hpp"

#include <cstddef>
#include <string>

namespace bot::views {

// Форматирование справочников для вывода в Telegram (plain text, без HTML:
// описания из CSV могут содержать спецсимволы). Каждая функция возвращает
// готовое карточку/строку; лимит сообщения (4096) обрезается в views
// truncate.

// Обрезка до limit символов с «…»; вставки newlines не режутся посередине
// слова специально — это просто текстовый предел.
std::string truncate(const std::string& text, std::size_t limit);

// Общая шапка «Название [Мир, Редкость]» для сущностей с миром/редкостью.
// Возвращает заголовок с переводом строки, если поля заполнены.

std::string itemCard(const repository::Catalog& cat,
                     const model::ItemTemplate& item);
std::string skillCard(const repository::Catalog& cat,
                      const model::Skill& skill);
std::string spellCard(const repository::Catalog& cat,
                      const model::Spell& spell);
std::string creatureCard(const repository::Catalog& cat,
                         const model::Creature& creature);
std::string fractionCard(const repository::Catalog& cat,
                         const model::Fraction& fraction);
std::string horseCard(const repository::Catalog& cat, const model::Horse& horse);
std::string stoneCard(const repository::Catalog& cat, const model::Stone& stone);
std::string potionCard(const repository::Catalog& cat,
                       const model::Potion& potion);
std::string artifactCard(const repository::Catalog& cat,
                         const model::Artifact& artifact);

// Строка списка результатов: «id. Название [Мир, Редкость]».
std::string itemLine(const repository::Catalog& cat,
                     const model::ItemTemplate& item);
std::string skillLine(const repository::Catalog& cat, const model::Skill& skill);
std::string spellLine(const repository::Catalog& cat, const model::Spell& spell);
std::string creatureLine(const repository::Catalog& cat,
                         const model::Creature& creature);
std::string fractionLine(const repository::Catalog& cat,
                         const model::Fraction& fraction);
std::string horseLine(const repository::Catalog& cat, const model::Horse& horse);
std::string stoneLine(const repository::Catalog& cat, const model::Stone& stone);
std::string potionLine(const repository::Catalog& cat,
                       const model::Potion& potion);
std::string artifactLine(const repository::Catalog& cat,
                         const model::Artifact& artifact);

// Имя мира/редкости по id («—», если записи нет) — переиспользуется
// другими view.
std::string worldName(const repository::Catalog& cat, int worldId);
std::string rarityName(const repository::Catalog& cat, int rarityId);

}  // namespace bot::views
