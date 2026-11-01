#include "training.hpp"

#include "CatalogQuery.hpp"
#include "keyboards.hpp"
#include "views/catalog_views.hpp"
#include "views/sheet_view.hpp"

#include <cstdint>
#include <cstdlib>
#include <sstream>

namespace bot::train {

namespace {

// Имя валюты для вывода: «рр», «сс», «L» (пусто для Currency::None).
std::string currencyName(game::Currency currency) {
    switch (currency) {
        case game::Currency::Pp: return "рр";
        case game::Currency::Cc: return "сс";
        case game::Currency::Legendarium: return "L";
        case game::Currency::None: return "";
    }
    return "";
}

// Цена проверки одной строкой: «375 сс» (обычная), «2 L», для древних
// навыков — «375 сс + 2 L», бесплатный курс — «бесплатно».
std::string priceLine(const game::TrainingCheck& check) {
    const bool cc = check.cost && *check.cost > 0;
    const bool l = check.legendariumCost && *check.legendariumCost > 0;
    std::string out;
    if (cc)
        out += std::to_string(*check.cost) + " " + currencyName(check.currency);
    if (l) out += std::string(out.empty() ? "" : " + ") +
                   std::to_string(*check.legendariumCost) + " L";
    return out.empty() ? "бесплатно" : out;
}

std::string skillName(const repository::Catalog& cat, int id) {
    const model::Skill* skill =
        repository::byId(cat.skills, cat.skillIdx, id);
    return skill ? skill->name : "?";
}

std::string spellName(const repository::Catalog& cat, int id) {
    const model::Spell* spell =
        repository::byId(cat.spells, cat.spellIdx, id);
    return spell ? spell->name : "?";
}

// Кандидаты для выбора: навыки и заклинания, найденные по запросу.
void sendCandidates(TgBot::Bot& tg, const repository::Catalog& cat,
                    std::int64_t chatId, const std::string& query) {
    constexpr std::size_t kMax = 8;  // кнопок на вид
    const std::vector<const model::Skill*> skills =
        game::findSkills(cat, query);
    const std::vector<const model::Spell*> spells =
        game::findSpells(cat, query);

    if (skills.empty() && spells.empty()) {
        CommandBus::reply(
            tg, chatId,
            "По запросу «" + query + "» навыков и заклинаний не найдено.");
        return;
    }

    std::ostringstream text;
    text << "Что учим по запросу «" << query << "»?\n";
    auto keyboard = std::make_shared<TgBot::InlineKeyboardMarkup>();
    if (!skills.empty()) {
        text << "Навыки:\n";
        for (std::size_t i = 0; i < skills.size() && i < kMax; ++i) {
            text << "  " << views::skillLine(cat, *skills[i]) << "\n";
            keyboard->inlineKeyboard.push_back(
                {cbButton("tr:pick:s:" + std::to_string(skills[i]->id),
                          skills[i]->name)});
        }
        if (skills.size() > kMax)
            text << "  … и ещё " << skills.size() - kMax
                 << " (уточните запрос)\n";
    }
    if (!spells.empty()) {
        text << "Заклинания:\n";
        for (std::size_t i = 0; i < spells.size() && i < kMax; ++i) {
            text << "  " << views::spellLine(cat, *spells[i]) << "\n";
            keyboard->inlineKeyboard.push_back(
                {cbButton("tr:pick:p:" + std::to_string(spells[i]->id),
                          spells[i]->name)});
        }
        if (spells.size() > kMax)
            text << "  … и ещё " << spells.size() - kMax
                 << " (уточните запрос)\n";
    }
    tg.getApi().sendMessage(chatId, text.str(), nullptr, nullptr, keyboard);
}

// Рендер проверки обучения: причина отказа или условия + кнопка «Обучить».
void sendCheck(TgBot::Bot& tg, SessionStore& sessions,
               game::CharacterService& chars, game::TrainingService& training,
               const repository::Catalog& cat, std::int64_t chatId) {
    const Session& session = sessions.forUser(chatId);
    const bool isSpell = session.trainSkillId < 0;
    const int id = std::abs(session.trainSkillId);

    const auto sheet = chars.activeSheet(chatId);
    if (!sheet) {
        CommandBus::reply(tg, chatId,
                          "Активный персонаж не выбран. Список: /characters.");
        return;
    }

    const game::TrainingCheck check =
        isSpell ? training.checkSpell(*sheet, id)
                : training.checkSkill(*sheet, id);
    const std::string title =
        isSpell ? spellName(cat, id) : skillName(cat, id);

    std::ostringstream text;
    text << "«" << title << "» — проверка обучения:\n";
    switch (check.status) {
        case game::TrainingStatus::Ok:
            text << "Требования выполнены."
                 << " Цена: " << priceLine(check) << ".";
            if (check.pointCost && *check.pointCost > 0)
                text << " Очки прокачки: " << *check.pointCost << ".";
            text << "\n";
            break;
        case game::TrainingStatus::AlreadyKnown:
            text << "Уже изучено.\n";
            break;
        case game::TrainingStatus::Superseded:
            // Высшая ступень семейства подразумевает низшую: покупка
            // низшей ничего не добавит.
            text << "Ступень перекрыта: у персонажа уже есть «"
                 << skillName(cat, check.higherSkillId)
                 << "» — она подразумевает эту ступень, покупать её "
                    "незачем.\n";
            break;
        case game::TrainingStatus::MissingPrerequisite:
            text << "Не выучены требования:";
            for (const int missing : check.missingSkillIds)
                text << " «" << skillName(cat, missing) << "»;";
            text << "\n";
            break;
        case game::TrainingStatus::NotEnoughMoney:
            text << "Не хватает средств: цена " << priceLine(check)
                 << " — баланса не хватило. Пополнение — /wallet.\n";
            break;
        case game::TrainingStatus::NotEnoughPoints:
            text << "Исчерпан пул очков прокачки ветки — дальше навыки "
                    "ветки не покупаются.\n";
            break;
        case game::TrainingStatus::Unknown:
            text << "Запись не найдена в справочнике.\n";
            break;
    }
    if (check.needsGmApproval()) {
        text << "Текстовые требования (решает гейммастер):";
        for (const std::string& custom : check.customRequirements)
            text << " «" << custom << "»;";
        text << "\n";
    }

    if (check.allowed() && !isSpell) {
        auto keyboard = std::make_shared<TgBot::InlineKeyboardMarkup>();
        keyboard->inlineKeyboard.push_back(
            {cbButton("tr:go:s:" + std::to_string(id), "🎓 Обучить")});
        tg.getApi().sendMessage(chatId, text.str(), nullptr, nullptr, keyboard);
    } else if (check.allowed()) {
        auto keyboard = std::make_shared<TgBot::InlineKeyboardMarkup>();
        keyboard->inlineKeyboard.push_back(
            {cbButton("tr:go:p:" + std::to_string(id), "🎓 Изучить")});
        tg.getApi().sendMessage(chatId, text.str(), nullptr, nullptr, keyboard);
    } else {
        CommandBus::reply(tg, chatId, text.str());
    }
}

// Само обучение: повторная проверка внутри сервиса (против устаревших
// кнопок), затем итог + обновлённый лист.
void doTrain(TgBot::Bot& tg, SessionStore& sessions,
             game::CharacterService& chars, game::TrainingService& training,
             const repository::Catalog& cat, std::int64_t chatId) {
    const Session& session = sessions.forUser(chatId);
    const bool isSpell = session.trainSkillId < 0;
    const int id = std::abs(session.trainSkillId);

    auto sheet = chars.activeSheet(chatId);
    if (!sheet) {
        CommandBus::reply(tg, chatId,
                          "Активный персонаж не выбран. Список: /characters.");
        return;
    }

    const game::TrainingCheck check =
        isSpell ? training.learnSpell(*sheet, id)
                : training.trainSkill(*sheet, id);
    const std::string title =
        isSpell ? spellName(cat, id) : skillName(cat, id);

    if (check.status == game::TrainingStatus::Ok) {
        CommandBus::reply(tg, chatId,
                          (isSpell ? "Заклинание «" : "Навык «") + title +
                              "» выучен.\n" + views::sheetCard(cat, *sheet));
        return;
    }
    // Отказ по правилам (деньги/очки могли измениться) — показываем причину.
    CommandBus::reply(tg, chatId,
                      "Обучение не прошло (проверка повторена по правилам).");
    sendCheck(tg, sessions, chars, training, cat, chatId);
}

}  // namespace

void startTraining(TgBot::Bot& tg, SessionStore& sessions,
                   std::int64_t chatId) {
    Session& session = sessions.forUser(chatId);
    session.awaiting = Input::TrainQuery;
    CommandBus::reply(tg, chatId, "Введите название навыка или заклинания:");
}

void registerTraining(CommandBus& bus, TgBot::Bot& tg,
                      SessionStore& sessions, game::CharacterService& chars,
                      game::TrainingService& training,
                      const repository::Catalog& cat) {
    bus.command("train",
                [&tg, &sessions, &cat](TgBot::Message::Ptr message) {
                    const std::string& text = message->text.value_or("");
                    const std::size_t space = text.find(' ');
                    if (space != std::string::npos && space + 1 < text.size()) {
                        // С аргументом — сразу кандидаты.
                        sendCandidates(tg, cat, message->chat->id,
                                       text.substr(space + 1));
                        return;
                    }
                    startTraining(tg, sessions, message->chat->id);
                });

    bus.callback("tr:pick:", [&tg, &sessions, &chars, &training,
                              &cat](TgBot::CallbackQuery::Ptr query) {
        const std::int64_t chatId = CommandBus::chatIdOf(query);
        const std::string& data = query->data.value_or("");
        // "tr:pick:s:<id>" — навык, "tr:pick:p:<id>" — заклинание; в
        // Session::trainSkillId заклинание хранится со знаком минус.
        const bool isSpell = data[8] == 'p';
        const int id = std::stoi(data.substr(10));
        Session& session = sessions.forUser(chatId);
        session.trainSkillId = isSpell ? -id : id;
        sendCheck(tg, sessions, chars, training, cat, chatId);
    });

    bus.callback("tr:go:", [&tg, &sessions, &chars, &training,
                            &cat](TgBot::CallbackQuery::Ptr query) {
        const std::int64_t chatId = CommandBus::chatIdOf(query);
        doTrain(tg, sessions, chars, training, cat, chatId);
    });

    // [🎓 Обучение] на своде навыков: тот же флоу ожидания названия, что
    // и /train без аргумента.
    bus.callback("tr:start",
                 [&tg, &sessions](TgBot::CallbackQuery::Ptr query) {
                     startTraining(tg, sessions, CommandBus::chatIdOf(query));
                 });
}

void handleTrainQueryInput(TgBot::Bot& tg, SessionStore& sessions,
                           const repository::Catalog& cat,
                           TgBot::Message::Ptr message) {
    Session& session = sessions.forUser(message->chat->id);
    const std::string query = message->text.value_or("");
    session.awaiting = Input::None;
    if (query.empty()) {
        CommandBus::reply(tg, message->chat->id, "Пустой запрос.");
        return;
    }
    sendCandidates(tg, cat, message->chat->id, query);
}

}  // namespace bot::train
