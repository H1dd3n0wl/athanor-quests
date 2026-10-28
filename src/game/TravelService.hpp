#pragma once

#include "CharacterService.hpp"
#include "dao/Catalog.hpp"
#include "dao/CharacterDao.hpp"
#include "instances/CharacterSheet.hpp"

#include <string>
#include <vector>

namespace game {

// Портал между измерениями: с 15 уровня персонаж может перейти в другой
// мир. Переход переносит только самого персонажа — вещи, экипировка,
// артефакты и лошади остаются в мире, где лежали (V6__world_portals.sql),
// деньги и так раздельные (money_pp/money_cc/Легендариум, V3).
// Знания и сила (навыки, заклинания, мана, очки прокачки) путешествуют
// вместе с персонажем: это свойства личности, а не имущества.
//
// Мир персонажа — character.world_id; в каждом мире у него свой набор
// вещей, своя экипировка по слотам и свои артефакты. Вернувшись, персонаж
// находит прежний комплект на месте.
class TravelService {
public:
    // Уровень, с которого открываются порталы (правило энциклопедии).
    static constexpr int kPortalLevel = 15;

    // Итог проверки/перехода.
    enum class Status {
        Ok,           // переход возможен / выполнен
        LevelTooLow,  // уровень персонажа ниже kPortalLevel
        SameWorld,    // персонаж уже в этом мире
        UnknownWorld  // такого мира нет в справочнике
    };

    TravelService(repository::CharacterDao& dao, const repository::Catalog& cat,
                  const CharacterService& chars);

    // Проверка без изменения состояния.
    Status check(const model::CharacterSheet& sheet, int worldId) const;

    // Куда ведут порталы из текущего мира: все прочие миры справочника.
    struct Destination {
        int worldId = 0;
        std::string name;
    };
    std::vector<Destination> destinations(
        const model::CharacterSheet& sheet) const;

    // Что останется в текущем мире при переходе (предупреждение перед
    // переходом: «вещи и экипировка не переносятся»).
    struct LeftBehind {
        int items = 0;  // экземпляры вещей
        int artifacts = 0;
        int horses = 0;
        bool any() const { return items + artifacts + horses > 0; }
    };
    LeftBehind leftBehind(const model::CharacterSheet& sheet) const;

    // Переход: меняет мир персонажа, сбрасывает фракцию (она относится к
    // прежнему миру) и перечитывает лист — в нём остаётся только то, что
    // уже лежало в новом мире. Имущество не перемещается. При отказе лист
    // не меняется.
    Status travel(model::CharacterSheet& sheet, int worldId);

private:
    repository::CharacterDao& dao_;
    const repository::Catalog& cat_;
    const CharacterService& chars_;
};

}  // namespace game
