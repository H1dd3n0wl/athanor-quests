#pragma once

#include "CommandBus.hpp"
#include "SessionStore.hpp"
#include "CharacterService.hpp"
#include "dao/Catalog.hpp"
#include "dao/CharacterDao.hpp"

#include <tgbot/tgbot.h>

namespace bot::assets {

// Активы персонажа в боте: /wallet (запись ±рр/±сс/±L без игровых правил —
// решения ГМ за столом; баланс не уходит в минус) и /give (выдача предмета
// в инвентарь без проверок: только наличие шаблона). Мутации — только через
// game-сервисы.

// Регистрирует команду /wallet и /give.
void registerAssets(CommandBus& bus, TgBot::Bot& tg,
                    game::CharacterService& chars,
                    const repository::Catalog& cat);

}  // namespace bot::assets
