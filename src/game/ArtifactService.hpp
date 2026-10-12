#pragma once

#include "dao/Catalog.hpp"
#include "dao/CharacterDao.hpp"
#include "instances/CharacterSheet.hpp"

namespace game {

// Итог выдачи/экипировки артефакта.
enum class ArtifactStatus {
    Ok,               // выдано/надето/снято
    UnknownArtifact,  // шаблона артефакта нет в справочнике
    AlreadyOwned,     // выдача: артефакт уже у персонажа (не-дубликат)
    NotOwned,         // надевание: артефакт не выдан персонажу
    AlreadyEquipped,  // уже надет
    SlotTaken,        // слот шаблона занят другим артефактом
    NotEquipped,      // снятие: артефакт не надет
};

// Артефакты: выдача без игровых правил (решение ГМ; только «шаблон
// существует» и не-дубликат) и экипировка строго по правилу слотов —
// артефакт встаёт в слот своего шаблона (character_artifact.slot_id),
// слот не может быть занят другим артефактом. Надетый слот нельзя менять:
// только снять и надеть заново. Доступность артефакта в мире
// (world_artifact) — справочное правило карточки, здесь не проверяется.
class ArtifactService {
public:
    ArtifactService(repository::CharacterDao& dao,
                    const repository::Catalog& cat);

    // Выдача артефакта в владение (слот не занят — артефакт «не надет»).
    ArtifactStatus give(model::CharacterSheet& sheet, int artifactId);

    // Надевание в слот шаблона; слот должен быть свободен.
    ArtifactStatus equip(model::CharacterSheet& sheet, int artifactId);

    // Снятие из слота (артефакт остаётся у персонажа).
    ArtifactStatus unequip(model::CharacterSheet& sheet, int artifactId);

private:
    repository::CharacterDao& dao_;
    const repository::Catalog& cat_;
};

}  // namespace game
