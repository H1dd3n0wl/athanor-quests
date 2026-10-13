#pragma once

#include "CommandBus.hpp"
#include "SessionStore.hpp"
#include "CharacterService.hpp"
#include "TrainingService.hpp"
#include "dao/Catalog.hpp"

#include <tgbot/tgbot.h>

namespace bot::train {

// Обучение (/train): полные правила игры через TrainingService — предпосылки,
// пул очков ветки, цена (рр/сс/L) с отказом при нехватке средств. Обходов
// нет: единственная «бесплатная» выдача — начальный круг Мага при создании
// (см. bot/character.*).

// Регистрирует команду /train и колбэки "tr:*".
void registerTraining(CommandBus& bus, TgBot::Bot& tg, SessionStore& sessions,
                      game::CharacterService& chars,
                      game::TrainingService& training,
                      const repository::Catalog& cat);

// Текст при ожидании названия навыка/заклинания (текстовый обработчик
// BotApp::registerHandlers, Input::TrainQuery).
void handleTrainQueryInput(TgBot::Bot& tg, SessionStore& sessions,
                           const repository::Catalog& cat,
                           TgBot::Message::Ptr message);

}  // namespace bot::train
