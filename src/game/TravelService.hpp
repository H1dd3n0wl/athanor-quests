#pragma once

#include "CharacterService.hpp"
#include "dao/Catalog.hpp"
#include "dao/CharacterDao.hpp"
#include "instances/CharacterSheet.hpp"

#include <string>
#include <vector>

namespace game {

// Путешествие — переход к фракции выбранного измерения. Измерение задаёт
// область поиска (кнопки [Атанор]/[Псевдонор] в боте), фракция — точку
// назначения. Переход к стране своего мира (смена фракции) доступен
// всегда; в другое измерение — портал: право прохода с 15 уровня, и
// переход переносит только самого персонажа — вещи, экипировка,
// артефакты и лошади остаются в мире, где лежали (V6__world_portals.sql),
// деньги и так раздельные (money_pp/money_cc/Легендариум, V3).
// Знания и сила (навыки, заклинания, мана, очки прокачки) путешествуют
// вместе с персонажем: это свойства личности, а не имущества.
//
// Мир персонажа — character.world_id; в каждом мире у него свой набор
// вещей, своя экипировка по слотам и свои артефакты. Вернувшись,
// персонаж находит прежний комплект на месте. Выбранная фракция
// записывается персонажу (character.fraction_id) в обоих случаях.
class TravelService {
public:
    // Уровень, с которого открываются порталы между измерениями
    // (правило энциклопедии; на смену страны внутри мира не действует).
    static constexpr int kPortalLevel = 15;

    // Итог проверки/перехода. UnknownWorld и FractionMismatch в нормальном
    // сценарии бота невозможны (поиск ограничен выбранным миром) — это
    // валидация недоверенного входа: callback-данные клиента и прямые
    // вызовы сервиса обязаны проверяться на границе game-слоя (DAO
    // бизнес-ограничений не накладывает).
    enum class Status {
        Ok,               // переход возможен / выполнен
        UnknownWorld,     // такого мира нет в справочнике
        FractionMismatch, // фракция не принадлежит миру назначения
        SameFraction,     // персонаж уже состоит в этой фракции
        LevelTooLow       // чужой мир при уровне ниже kPortalLevel
    };

    TravelService(repository::CharacterDao& dao, const repository::Catalog& cat,
                  const CharacterService& chars);

    // Портальный порог до поиска фракции (после выбора измерения):
    // UnknownWorld / LevelTooLow (только чужой мир) / Ok.
    Status checkPortal(const model::CharacterSheet& sheet, int worldId) const;

    // Полная проверка перехода к фракции без изменения состояния.
    Status check(const model::CharacterSheet& sheet, int worldId,
                 int fractionId) const;

    // Что останется в текущем мире при переходе в другое измерение
    // (предупреждение перед переходом: «вещи и экипировка не переносятся»;
    // при смене страны внутри мира ничего не остаётся — имущество и так
    // этого мира).
    struct LeftBehind {
        int items = 0;  // экземпляры вещей
        int artifacts = 0;
        int horses = 0;
        bool any() const { return items + artifacts + horses > 0; }
    };
    LeftBehind leftBehind(const model::CharacterSheet& sheet) const;

    // Переход к фракции. Свой мир — смена страны: меняется только
    // fraction_id. Чужой мир — портал: меняется мир, сбрасывается
    // прежняя фракция (относилась к прежнему миру) и перечитывается лист —
    // в нём остаётся только то, что уже лежало в новом мире; имущество
    // не перемещается. Выбранная фракция записывается в обоих случаях.
    // При отказе лист не меняется.
    Status travel(model::CharacterSheet& sheet, int worldId, int fractionId);

private:
    repository::CharacterDao& dao_;
    const repository::Catalog& cat_;
    const CharacterService& chars_;
};

}  // namespace game
