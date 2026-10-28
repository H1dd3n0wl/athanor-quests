#pragma once

#include "SkillFamilies.hpp"
#include "dao/Catalog.hpp"
#include "instances/CharacterSheet.hpp"

#include <cstddef>
#include <string>
#include <vector>

namespace bot::views {

// Лист персонажа: уровень, совершенствование, мана, деньги (рр, сс,
// Легендариум), потраченные очки прокачки по веткам, экипировка одной
// строкой, навыки (по одной строке на семейство-ступень), заклинания,
// артефакты и лошади. Ид-списки разворачиваются в имена через Catalog.
//
// Двухаргументная версия строит индекс семейств на месте — удобно для
// одноразового вывода (демо, ответы модулей); если индекс уже есть, лучше
// передать его, чтобы не пересобирать.
std::string sheetCard(const repository::Catalog& cat,
                      const model::CharacterSheet& sheet);
std::string sheetCard(const repository::Catalog& cat,
                      const model::CharacterSheet& sheet,
                      const game::SkillFamilies& families);

// Блок навыков листа: по строке на изученное семейство (высшая ступень) и
// одиночные навыки — строкой «· имя». Группировка по ветке класса, у
// безклассовых — по миру. Порядок групп: родная ветка, прочие ветки,
// безклассовые, Псевдонор.
std::string skillsSection(const repository::Catalog& cat,
                          const model::CharacterSheet& sheet,
                          const game::SkillFamilies& families);

// Навыки листа, свёрнутые по ступеням, в порядке показа: родная ветка →
// прочие ветки → безклассовые → Псевдонор, внутри — по имени. Используется
// и блоком листа, и экраном «Все навыки» (пагинация).
std::vector<int> collapsedSkills(const repository::Catalog& cat,
                                 const model::CharacterSheet& sheet,
                                 const game::SkillFamilies& families);

// Карточка навыка: ветка, тип, статус, лестница ступеней, требования.
// Ступень словами не нумеруется — видно только, какие ступени освоены.
std::string skillCard(const repository::Catalog& cat,
                      const model::CharacterSheet& sheet,
                      const game::SkillFamilies& families, int skillId);

// Лестница ступеней семейства: «1 ✓ · 2 ✓ · 3 ✗» — по ней видно, что
// показанная в листе ступень подразумевает предыдущие. Для одиночного
// навыка — «ступеней нет».
std::string skillLadder(const model::CharacterSheet& sheet,
                        const game::SkillFamilies& families, int skillId);

// Согласование числа с существительным: count(3, "навык", "навыка",
// "навыков") → "3 навыка".
std::string count(int value, const char* one, const char* few,
                  const char* many);

// Экипировка одной строкой: «предмет (слот)» через «·»; пустые слоты не
// выводятся (экипировка пустого персонажа — «ничего не надето»). Редкость
// здесь не дублируется — она видна в /inventory, где происходит надевание.
std::string equipmentBlock(const repository::Catalog& cat,
                           const model::CharacterSheet& sheet);

// Страница списка: заголовок + строки + подвал «стр. X/Y» (если страниц
// больше одной). Пагинация текстовая; переходы между страницами —
// колбэки-кнопки с префиксом "wiki:" (см. wiki.cpp).
std::string listPage(const std::string& title,
                     const std::vector<std::string>& lines, std::size_t page,
                     std::size_t pageSize);

}  // namespace bot::views
