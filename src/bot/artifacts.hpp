#pragma once

#include "CommandBus.hpp"
#include "ArtifactService.hpp"
#include "CharacterService.hpp"
#include "dao/Catalog.hpp"

#include <tgbot/tgbot.h>

namespace bot::af {

// Артефакты (/artifacts): экран «надетые по слотам + свободные» с кнопками
// «Надеть/Снять» (правило слотов через game::ArtifactService) и выдача
// артефакта аргументом команды — без правил, только не-дубликат.

// Регистрирует команду /artifacts и колбэки "af:*".
void registerArtifacts(CommandBus& bus, TgBot::Bot& tg,
                       game::CharacterService& chars,
                       game::ArtifactService& artifacts,
                       const repository::Catalog& cat);

}  // namespace bot::af
