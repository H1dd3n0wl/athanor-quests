#include "artifacts.hpp"

#include "CatalogQuery.hpp"
#include "keyboards.hpp"
#include "views/catalog_views.hpp"

#include <algorithm>
#include <cctype>
#include <cstdint>
#include <sstream>

namespace bot::af {

namespace {

std::string slotName(const repository::Catalog& cat, int slotId) {
    const model::ArtifactSlot* slot =
        repository::byId(cat.artifactSlots, cat.artifactSlotIdx, slotId);
    return slot ? slot->name : "?";
}

std::string artifactName(const repository::Catalog& cat, int artifactId) {
    const model::Artifact* artifact =
        repository::byId(cat.artifacts, cat.artifactIdx, artifactId);
    return artifact ? artifact->name : "?";
}

// Экран артефактов: надетые (по слотам) + свободные с кнопками.
void sendArtifacts(TgBot::Bot& tg, const repository::Catalog& cat,
                   const model::CharacterSheet& sheet, std::int64_t chatId) {
    std::ostringstream text;
    text << "💎 «" << sheet.character.name << "» — артефакты ("
         << views::worldName(cat, sheet.character.worldId) << "):\n";
    auto keyboard = std::make_shared<TgBot::InlineKeyboardMarkup>();

    text << "Надетые:\n";
    bool hasEquipped = false;
    for (const auto& [slotId, artifactId] : sheet.artifactSlots) {
        hasEquipped = true;
        const model::Artifact* artifact =
            repository::byId(cat.artifacts, cat.artifactIdx, artifactId);
        text << "  " << slotName(cat, slotId) << ": "
             << (artifact ? artifact->name : std::string("?"));
        if (artifact && artifact->rarityId) {
            const model::Rarity* rarity = repository::byId(
                cat.rarities, cat.rarityIdx, *artifact->rarityId);
            text << " [" << (rarity ? rarity->name : std::string("?")) << "]";
        }
        text << "\n";
        keyboard->inlineKeyboard.push_back(
            {cbButton("af:off:" + std::to_string(artifactId), "Снять")});
    }
    if (!hasEquipped) text << "  ничего не надето\n";

    text << "Свободные:\n";
    bool hasFree = false;
    for (const int artifactId : sheet.artifactIds) {
        const model::Artifact* artifact =
            repository::byId(cat.artifacts, cat.artifactIdx, artifactId);
        if (!artifact) continue;
        // Надет ли уже — смотрим по значениям artifactSlots.
        bool equipped = false;
        for (const auto& [slotId, holderId] : sheet.artifactSlots)
            if (holderId == artifactId) equipped = true;
        if (equipped) continue;
        hasFree = true;
        text << "  " << views::artifactLine(cat, *artifact);
        // Слот шаблона занят другим артефактом — кнопки нет.
        const bool slotFree =
            sheet.artifactSlots.find(artifact->slotId) ==
            sheet.artifactSlots.end();
        if (slotFree) {
            text << " — можно надеть\n";
            keyboard->inlineKeyboard.push_back(
                {cbButton("af:on:" + std::to_string(artifactId), "Надеть")});
        } else {
            text << " — слот «" << slotName(cat, artifact->slotId)
                 << "» занят\n";
        }
    }
    if (!hasFree)
        text << "  нет (выдача ГМ: /artifacts <id или название>)\n";

    keyboard->inlineKeyboard.push_back(
        {cbButton("sh:inv", "🎒 Вещи"), cbButton("sh:sheet", "← К листу")});
    tg.getApi().sendMessage(chatId, text.str(), nullptr, nullptr, keyboard);
}

// Текст результата статуса (выдача/экипировка/снятие).
std::string statusText(game::ArtifactStatus status,
                       const repository::Catalog& cat, int artifactId) {
    switch (status) {
        case game::ArtifactStatus::Ok:
            return "Готово: «" + artifactName(cat, artifactId) + "».";
        case game::ArtifactStatus::UnknownArtifact:
            return "Артефакта нет в справочнике.";
        case game::ArtifactStatus::AlreadyOwned:
            return "«" + artifactName(cat, artifactId) +
                   "» уже у персонажа (не-дубликат).";
        case game::ArtifactStatus::NotOwned:
            return "Артефакт не выдан персонажу (выдача: /artifacts <id>).";
        case game::ArtifactStatus::AlreadyEquipped:
            return "Уже надет.";
        case game::ArtifactStatus::SlotTaken:
            return "Слот шаблона занят другим артефактом — сначала снимите "
                   "его.";
        case game::ArtifactStatus::NotEquipped:
            return "Артефакт не надет.";
    }
    return "";
}

}  // namespace

void registerArtifacts(CommandBus& bus, TgBot::Bot& tg,
                       game::CharacterService& chars,
                       game::ArtifactService& artifacts,
                       const repository::Catalog& cat) {
    bus.command("artifacts",
                [&tg, &chars, &artifacts,
                 &cat](TgBot::Message::Ptr message) {
                    const std::int64_t chatId = message->chat->id;
                    const std::string& text = message->text.value_or("");
                    const std::size_t space = text.find(' ');
                    auto sheet = chars.activeSheet(chatId);
                    if (!sheet) {
                        CommandBus::reply(
                            tg, chatId,
                            "Активный персонаж не выбран. Список: "
                            "/characters.");
                        return;
                    }

                    // Без аргумента — экран; с аргументом — выдача (ГМ).
                    if (space == std::string::npos || space + 1 >= text.size()) {
                        sendArtifacts(tg, cat, *sheet, chatId);
                        return;
                    }

                    const std::string arg = text.substr(space + 1);
                    const bool numeric =
                        !arg.empty() &&
                        std::all_of(arg.begin(), arg.end(),
                                    [](unsigned char c) {
                                        return std::isdigit(c);
                                    });
                    int artifactId = 0;
                    if (numeric) {
                        artifactId = std::stoi(arg);
                    } else {
                        const std::vector<const model::Artifact*> found =
                            game::findArtifacts(cat, arg);
                        if (found.empty()) {
                            CommandBus::reply(
                                tg, chatId,
                                "Артефакт «" + arg + "» не найден.");
                            return;
                        }
                        if (found.size() > 1) {
                            std::ostringstream out;
                            out << "Найдено несколько — уточните id:\n";
                            for (std::size_t i = 0;
                                 i < found.size() && i < 8; ++i)
                                out << "  " << views::artifactLine(cat, *found[i])
                                    << "\n";
                            CommandBus::reply(tg, chatId, out.str());
                            return;
                        }
                        artifactId = found.front()->id;
                    }

                    const game::ArtifactStatus status =
                        artifacts.give(*sheet, artifactId);
                    CommandBus::reply(tg, chatId,
                                      statusText(status, cat, artifactId));
                    if (status == game::ArtifactStatus::Ok)
                        sendArtifacts(tg, cat, *sheet, chatId);
                });

    // Кнопка «💎 Артефакты» на листе персонажа и в инвентаре.
    bus.callback("sh:artifacts",
                 [&tg, &chars, &cat](TgBot::CallbackQuery::Ptr query) {
                     const std::int64_t chatId = CommandBus::chatIdOf(query);
                     const auto sheet = chars.activeSheet(chatId);
                     if (!sheet) {
                         CommandBus::reply(
                             tg, chatId,
                             "Активный персонаж не выбран. Список: "
                             "/characters.");
                         return;
                     }
                     sendArtifacts(tg, cat, *sheet, chatId);
                 });

    // Надеть в слот шаблона (правило незанятости слота).
    bus.callback("af:on:", [&tg, &chars, &artifacts,
                            &cat](TgBot::CallbackQuery::Ptr query) {
        const std::int64_t chatId = CommandBus::chatIdOf(query);
        const std::string& data = query->data.value_or("");
        const int artifactId = std::stoi(data.substr(6));  // "af:on:"
        auto sheet = chars.activeSheet(chatId);
        if (!sheet) {
            CommandBus::reply(tg, chatId,
                              "Активный персонаж не выбран. Список: "
                              "/characters.");
            return;
        }
        const game::ArtifactStatus status = artifacts.equip(*sheet, artifactId);
        CommandBus::reply(tg, chatId, statusText(status, cat, artifactId));
        if (status == game::ArtifactStatus::Ok)
            sendArtifacts(tg, cat, *sheet, chatId);
    });

    // Снять из слота.
    bus.callback("af:off:", [&tg, &chars, &artifacts,
                             &cat](TgBot::CallbackQuery::Ptr query) {
        const std::int64_t chatId = CommandBus::chatIdOf(query);
        const std::string& data = query->data.value_or("");
        const int artifactId = std::stoi(data.substr(7));  // "af:off:"
        auto sheet = chars.activeSheet(chatId);
        if (!sheet) {
            CommandBus::reply(tg, chatId,
                              "Активный персонаж не выбран. Список: "
                              "/characters.");
            return;
        }
        const game::ArtifactStatus status =
            artifacts.unequip(*sheet, artifactId);
        CommandBus::reply(tg, chatId, statusText(status, cat, artifactId));
        if (status == game::ArtifactStatus::Ok)
            sendArtifacts(tg, cat, *sheet, chatId);
    });
}

}  // namespace bot::af
