#pragma once

#include "SkillFamilies.hpp"
#include "dao/Catalog.hpp"
#include "instances/CharacterSheet.hpp"

#include <cstddef>
#include <string>
#include <vector>

namespace bot::views {

// Лист персонажа в том мире, где он сейчас — короткая шапка: имя, класс,
// мир, уровень, мана (полоской) и кошелёк текущего мира. Экран «Навыки»
// reply-меню показывает полный навыковой экран со своей inline-клавиатурой;
// подробности вещей/заклинаний/армии — свои экраны (kоманда /inventory,
// /artifacts, ниже — их функции).
//
// Длинные списки в листе не выводятся вообще: номер версии листа — без
// inline-клавиатуры (ТЗ: кнопки разделов переехали в reply-меню).
std::string sheetCard(const repository::Catalog& cat,
                      const model::CharacterSheet& sheet);

// Кошелёк мира: в Атаноре — рр, в остальных мирах — сс + Легендариум.
// Вторая строка — баланс другого мира (если он непустой), чтобы переход
// через портал не выглядел потерей денег.
std::string moneyBlock(const repository::Catalog& cat,
                       const model::CharacterSheet& sheet);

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

// Экран «Навыки» reply-меню персонажа (diagrams/prompt.txt): шапка
// «Имя(уровень/уровень совершенствования) · родной класс · текущее
// местоположение», далее группы навыков, оглавленные талантом класса
// (высшая освоенная ступень семейства «Фундаментальный»). Внутри группы —
// атанорские основные, затем псевдонорские основные, затем строка
// «Доп навыки: …». Исключение — дополнительные навыки «Архимагия»: они
// выводятся рядом с талантом Мага («… + Архимагия N»). Навыки Псевдонора
// без ветки («Древнее мастерство», «Древняя подготовка») — отдельной
// группой «Псевдонор»; прочие нестандартные — группой «Прочее».
std::string skillsSummary(const repository::Catalog& cat,
                          const model::CharacterSheet& sheet,
                          const game::SkillFamilies& families);

// Согласование числа с существительным: count(3, "навык", "навыка",
// "навыков") → "3 навыка".
std::string count(int value, const char* one, const char* few,
                  const char* many);

// --- Экраны разделов (кнопки «подробнее» с листа) --------------------

// Заклинания листа по мирам: тип, круг, стихии и стоимость в мане
// (ClassRules::spellManaCost). Полный список, без обрезки.
std::string spellsScreen(const repository::Catalog& cat,
                         const model::CharacterSheet& sheet);

// Армия текущего мира: имя, редкость и описание (скорость лошади живёт
// в описании).
std::string armyScreen(const repository::Catalog& cat,
                       const model::CharacterSheet& sheet);

// Имущество другого мира (после портала): деньги того мира, вещи
// (надетые — по слотам), артефакты и лошади. Только чтение: надеть или
// снять вещь другого мира нельзя, пока персонаж не вернётся.
std::string elsewhereScreen(const repository::Catalog& cat,
                            const model::CharacterSheet& sheet, int worldId);

// --- Утилиты ----------------------------------------------------------

// Группа одинаковых вещей: один шаблон — несколько экземпляров. Порядок —
// по имени шаблона (предсказуемый список), внутри — по id экземпляра.
struct ItemGroup {
    int templateId = 0;
    std::vector<int> instanceIds;
};
std::vector<ItemGroup> groupItems(const repository::Catalog& cat,
                                  const model::CharacterSheet& sheet);

// Имя шаблона предмета («?», если его нет в справочнике).
std::string itemName(const repository::Catalog& cat, int templateId);

// Страница списка: заголовок + строки + подвал «стр. X/Y» (если страниц
// больше одной). Пагинация текстовая; переходы между страницами —
// колбэки-кнопки с префиксом "wiki:" (см. wiki.cpp).
std::string listPage(const std::string& title,
                     const std::vector<std::string>& lines, std::size_t page,
                     std::size_t pageSize);

}  // namespace bot::views
