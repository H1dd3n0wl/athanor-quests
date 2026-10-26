#pragma once

#include "dao/Catalog.hpp"
#include "instances/CharacterSheet.hpp"

#include <string>
#include <vector>

namespace bot::views {

// Лист персонажа: уровень, уровень совершенствования, мана, деньги
// (рр, сс, Легендариум), потраченные очки прокачки по веткам, навыки/
// заклинания/артефакты/лошади и экипировка по слотам. Ид-списки
// разворачиваются в имена через Catalog.
std::string sheetCard(const repository::Catalog& cat,
                      const model::CharacterSheet& sheet);

// Экипировка по слотам: «Слот: предмет [редкость]»; пустые слоты не
// выводятся (экипировка пустого персонажа — «ничего не надето»).
std::string equipmentBlock(const repository::Catalog& cat,
                           const model::CharacterSheet& sheet);

// Страница списка: заголовок + строки + подвал «стр. X/Y» (если страниц
// больше одной). Пагинация текстовая; переходы между страницами —
// колбэки-кнопки с префиксом "wiki:" (см. wiki.cpp).
std::string listPage(const std::string& title,
                     const std::vector<std::string>& lines,
                     std::size_t page, std::size_t pageSize);

}  // namespace bot::views
