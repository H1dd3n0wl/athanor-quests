#pragma once

#include "dao/Catalog.hpp"
#include "dao/CharacterDao.hpp"
#include "instances/CharacterSheet.hpp"

#include <optional>
#include <string>
#include <vector>

namespace game {

// Итог проверки возможности обучения.
enum class TrainingStatus {
    Ok,                   // требования выполнены, средств достаточно
    AlreadyKnown,         // навык/заклинание уже есть у персонажа
    MissingPrerequisite,  // не выучены обязательные навыки-предпосылки
    NotEnoughMoney,       // цена выше баланса активной мировой валюты
    Unknown,              // записи нет в справочнике
};

// Результат проверки требований (состояние не меняется).
struct TrainingCheck {
    TrainingStatus status = TrainingStatus::Unknown;
    std::optional<int> cost;                // цена обучения (NULL = бесплатно)
    std::vector<int> missingSkillIds;       // невыученные навыки-предпосылки
    std::vector<std::string> customRequirements;  // текстовые требования

    bool allowed() const { return status == TrainingStatus::Ok; }
    // Есть требования, которые нельзя проверить автоматически, — решение
    // остаётся за гейммастером.
    bool needsGmApproval() const { return !customRequirements.empty(); }
};

// Тренировка: проверка требований + списание цены. Кубы и решения о ходе
// игры — за гейммастером; сервис фиксирует только факт обучения и стоимость.
// Мутации листа идут через CharacterDao, бот в БД напрямую не пишет.
class TrainingService {
public:
    TrainingService(repository::CharacterDao& dao, const repository::Catalog& cat);

    // Проверяет, можно ли выучить навык (состояние не меняется).
    TrainingCheck checkSkill(const model::CharacterSheet& sheet,
                             int skillId) const;

    // Обучает навыку, если checkSkill().allowed(): списывает цену, пишет
    // навык в БД и обновляет лист. При отказе состояние не меняется.
    TrainingCheck trainSkill(model::CharacterSheet& sheet, int skillId);

    // Заклинания требований и цены не имеют: проверяется лишь факт обучения.
    TrainingCheck checkSpell(const model::CharacterSheet& sheet,
                             int spellId) const;
    TrainingCheck learnSpell(model::CharacterSheet& sheet, int spellId);

private:
    repository::CharacterDao& dao_;
    const repository::Catalog& cat_;

    // id мира, где ходовая валюта — рр (Атанор).
    int athanorWorldId() const;
    // Кошелёк, из которого платится навык этого мира: атанорский — из рр,
    // псевдонорский — из Легендариума (L).
    // TODO(этап 3.2): атанорские цены возьмутся из training_price,
    // псевдонорское поле cost переименуется в legendarium_cost; курс
    // 1 сс = 2 рр — при обучении атанорского навыка из Псевдонора.
    int balanceFor(const model::CharacterSheet& sheet, int worldId) const;
    int& balanceFor(model::CharacterSheet& sheet, int worldId);
};

}  // namespace game
