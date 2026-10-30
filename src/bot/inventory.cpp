#include "inventory.hpp"

#include "keyboards.hpp"
#include "views/catalog_views.hpp"
#include "views/sheet_view.hpp"

#include <cstdint>
#include <map>
#include <sstream>
#include <string>
#include <vector>

namespace bot::inv {

namespace {

std::string slotName(const repository::Catalog& cat, int slotId) {
    const model::EquipmentSlot* slot =
        repository::byId(cat.equipmentSlots, cat.equipmentSlotIdx, slotId);
    return slot ? slot->name : "?";
}

std::string rarityName(const repository::Catalog& cat, int rarityId) {
    const model::Rarity* rarity =
        repository::byId(cat.rarities, cat.rarityIdx, rarityId);
    return rarity ? rarity->name : "?";
}

// ------------------- [Инвентарь] главного меню ----------------------------
// Простой текстовый список (diagrams/prompt.txt): всё имущество текущего
// мира, деньги с валютой мира и произвольные текстовые записи игрока
// (V7__free_notes). Inline-кнопка одна — «➕ Дописать» (ввод текстовых
// строк). Старый экран /inventory (надеть/снять) ниже — без изменений.

// Деньги текущего мира: Атанор — рр, прочие миры — сс (+ Легендариум).
// Дублирует конвенцию CharacterService::worldWallet / views::moneyBlock.
std::string moneyText(const repository::Catalog& cat,
                      const model::CharacterSheet& sheet) {
    const model::Character& ch = sheet.character;
    if (views::worldName(cat, ch.worldId) == "Атанор")
        return std::to_string(ch.moneyPp) + " рр";
    std::string out = std::to_string(ch.moneyCc) + " сс";
    if (ch.legendariumAmount != 0)
        out += " · " + std::to_string(ch.legendariumAmount) + " L";
    return out;
}

void sendFreeInventory(TgBot::Bot& tg, repository::CharacterDao& dao,
                       const model::CharacterSheet& sheet,
                       const repository::Catalog& cat, std::int64_t chatId) {
    const model::Character& ch = sheet.character;
    std::ostringstream text;
    text << "🎒 Инвентарь «" << ch.name << "» ("
         << views::worldName(cat, ch.worldId) << ")\n";
    text << "💰 " << moneyText(cat, sheet) << "\n";

    // Надетые вещи — одной строкой по слотам.
    if (!sheet.equipment.empty()) {
        text << "Надето: ";
        bool first = true;
        for (const auto& [slotId, instanceId] : sheet.equipment) {
            const model::ItemInstance* item = sheet.findItem(instanceId);
            if (!first) text << ", ";
            first = false;
            text << views::itemName(cat, item ? item->templateId : 0) << " ("
                 << slotName(cat, slotId) << ")";
        }
        text << "\n";
    }

    // Ненадетые экземпляры, свёрнутые по шаблону (как в блоке вещей листа).
    text << "Вещи:\n";
    bool anyItems = false;
    for (const views::ItemGroup& group : views::groupItems(cat, sheet)) {
        std::size_t loose = 0;
        for (const int instanceId : group.instanceIds)
            if (!sheet.isEquipped(instanceId)) ++loose;
        if (loose == 0) continue;
        anyItems = true;
        text << "  · " << views::itemName(cat, group.templateId);
        if (loose > 1) text << " ×" << loose;
        text << "\n";
    }
    if (!anyItems) text << "  (нет; выдать: /give)\n";

    // Произвольные записи текущего мира (V7).
    const std::vector<std::string> notes = dao.freeNotes(ch.id, ch.worldId);
    text << "Записи: " << notes.size() << "\n";
    for (const std::string& note : notes) text << "  · " << note << "\n";

    auto keyboard = std::make_shared<TgBot::InlineKeyboardMarkup>();
    keyboard->inlineKeyboard.push_back({cbButton("iv:note", "➕ Дописать")});
    tg.getApi().sendMessage(chatId, text.str(), nullptr, nullptr, keyboard);
}

// ------------------- Старый экран /inventory ------------------------------

// Короткая причина по статусу проверки (для строки списка). Пустая строка —
// предмет не экипировка: в списке вещей такие строки не шумят пометками.
std::string equipStatusLine(const game::EquipResult& result) {
    switch (result.status) {
        case game::EquipStatus::Ok:
            return result.restricted
                       ? "⚠ надевается с ограничениями (решение ГМ)"
                       : "можно надеть";
        case game::EquipStatus::UnknownItem:
            return "✗ нет в инвентаре";
        case game::EquipStatus::NotEquipment:
            return "";
        case game::EquipStatus::NoSlot:
            return "✗ нет слота (тип Other)";
        case game::EquipStatus::UnknownSlot:
            return "✗ ошибка данных (слот не найден)";
        case game::EquipStatus::ForbiddenRarity: {
            std::string out = "✗ нужно Древнее мастерство";
            if (result.requiredMastery)
                out += " " + std::to_string(*result.requiredMastery);
            return out;
        }
        case game::EquipStatus::ForbiddenSkill: {
            std::string out = "✗ нужны навыки:";
            for (const std::string& skill : result.missingSkills)
                out += " " + skill + ",";
            if (!out.empty() && out.back() == ',') out.pop_back();
            return out;
        }
    }
    return "";
}

// Полный экран вещей: экипировка по слотам + ненадетые экземпляры с
// результатом checkEquip и кнопками действия. Одинаковые вещи (один шаблон)
// собраны в строку «×N», действия — на каждый экземпляр.
void sendInventory(TgBot::Bot& tg, const repository::Catalog& cat,
                   game::EquipmentService& equipment,
                   const model::CharacterSheet& sheet, std::int64_t chatId) {
    std::ostringstream text;
    text << "🎒 «" << sheet.character.name << "» — вещи ("
         << views::worldName(cat, sheet.character.worldId) << ")\n";
    auto keyboard = std::make_shared<TgBot::InlineKeyboardMarkup>();

    // Слоты экипировки (только занятые).
    text << "Экипировка\n";
    if (sheet.equipment.empty()) text << "  ничего не надето\n";
    for (const auto& [slotId, instanceId] : sheet.equipment) {
        const model::ItemInstance* instance = sheet.findItem(instanceId);
        const model::ItemTemplate* tpl =
            instance ? repository::byId(cat.items, cat.itemIdx,
                                        instance->templateId)
                     : nullptr;
        text << "  " << slotName(cat, slotId) << ": "
             << (tpl ? tpl->name : std::string("?"));
        if (tpl) text << " [" << rarityName(cat, tpl->rarityId) << "]";
        text << "\n";
        keyboard->inlineKeyboard.push_back(
            {cbButton("iv:off:" + std::to_string(slotId),
                      "Снять: " + slotName(cat, slotId))});
    }

    // Ненадетые экземпляры, свёрнутые по шаблону.
    text << "Инвентарь\n";
    bool hasLoose = false;
    for (const views::ItemGroup& group : views::groupItems(cat, sheet)) {
        std::vector<int> loose;
        for (const int instanceId : group.instanceIds)
            if (!sheet.isEquipped(instanceId)) loose.push_back(instanceId);
        if (loose.empty()) continue;
        hasLoose = true;

        const model::ItemTemplate* tpl =
            repository::byId(cat.items, cat.itemIdx, group.templateId);
        // Проверка зависит от шаблона и листа, а не от экземпляра.
        const game::EquipResult check =
            equipment.checkEquip(sheet, loose.front());

        text << "  " << (tpl ? tpl->name : std::string("?"));
        if (loose.size() > 1) text << " ×" << loose.size();
        // Редкость — только у экипировки: у прочих вещей это шум.
        if (tpl && check.status != game::EquipStatus::NotEquipment)
            text << " [" << rarityName(cat, tpl->rarityId) << "]";
        if (const std::string status = equipStatusLine(check); !status.empty())
            text << " — " << status;
        text << "\n";

        if (!check.allowed()) continue;
        for (const int instanceId : loose) {
            std::string label = "Надеть";
            // Несколько одинаковых вещей — уточняем экземпляр.
            if (loose.size() > 1)
                label += " #" + std::to_string(instanceId);
            keyboard->inlineKeyboard.push_back(
                {cbButton("iv:on:" + std::to_string(instanceId), label)});
        }
    }
    if (!hasLoose) text << "  пусто (выдать: /give)\n";

    keyboard->inlineKeyboard.push_back(
        {cbButton("sh:artifacts", "💎 Артефакты"),
         cbButton("sh:sheet", "← К листу")});
    tg.getApi().sendMessage(chatId, text.str(), nullptr, nullptr, keyboard);
}

}  // namespace

void showInventoryText(TgBot::Bot& tg, repository::CharacterDao& dao,
                       game::CharacterService& chars,
                       const repository::Catalog& cat, std::int64_t chatId) {
    const auto sheet = chars.activeSheet(chatId);
    if (!sheet) {
        CommandBus::reply(
            tg, chatId,
            "Активный персонаж не выбран. Список: /characters, создание: "
            "/newchar.");
        return;
    }
    sendFreeInventory(tg, dao, *sheet, cat, chatId);
}

void handleNoteInput(TgBot::Bot& tg, SessionStore& sessions,
                     repository::CharacterDao& dao,
                     game::CharacterService& chars,
                     const repository::Catalog& cat,
                     TgBot::Message::Ptr message) {
    const std::int64_t chatId = message->chat->id;
    Session& session = sessions.forUser(chatId);
    session.awaiting = Input::None;
    const std::string note = message->text.value_or("");
    if (note.empty()) {
        CommandBus::reply(tg, chatId, "Пустая строка — ничего не записано.");
        return;
    }
    const auto sheet = chars.activeSheet(chatId);
    if (!sheet) {
        CommandBus::reply(tg, chatId,
                          "Активный персонаж не выбран. Список: /characters.");
        return;
    }
    // Запись привязывается к миру, где персонаж сейчас: инвентарь
    // каждого мира ведётся отдельно (как вещи, V6__world_portals).
    dao.addFreeNote(sheet->character.id, sheet->character.worldId, note);
    CommandBus::reply(tg, chatId, "Записано в инвентарь: «" + note + "»");
}

void registerInventory(CommandBus& bus, TgBot::Bot& tg, SessionStore& sessions,
                       game::CharacterService& chars,
                       game::EquipmentService& equipment,
                       const repository::Catalog& cat) {
    bus.command("inventory",
                [&tg, &chars, &equipment, &cat](TgBot::Message::Ptr message) {
                    const std::int64_t chatId = message->chat->id;
                    const auto sheet = chars.activeSheet(chatId);
                    if (!sheet) {
                        CommandBus::reply(
                            tg, chatId,
                            "Активный персонаж не выбран. Список: "
                            "/characters.");
                        return;
                    }
                    sendInventory(tg, cat, equipment, *sheet, chatId);
                });

    // Кнопка «🎒 Вещи» на листе персонажа.
    bus.callback("sh:inv", [&tg, &chars, &equipment,
                            &cat](TgBot::CallbackQuery::Ptr query) {
        const std::int64_t chatId = CommandBus::chatIdOf(query);
        const auto sheet = chars.activeSheet(chatId);
        if (!sheet) {
            CommandBus::reply(tg, chatId,
                              "Активный персонаж не выбран. Список: "
                              "/characters.");
            return;
        }
        sendInventory(tg, cat, equipment, *sheet, chatId);
    });

    // Надеть: полные правила EquipmentService (слот, замена, редкость по
    // «Древнему мастерству», обязательные навыки); причина отказа
    // показывается как есть.
    bus.callback("iv:on:", [&tg, &chars, &equipment,
                            &cat](TgBot::CallbackQuery::Ptr query) {
        const std::int64_t chatId = CommandBus::chatIdOf(query);
        const std::string& data = query->data.value_or("");
        const int instanceId = std::stoi(data.substr(6));
        auto sheet = chars.activeSheet(chatId);
        if (!sheet) {
            CommandBus::reply(tg, chatId,
                              "Активный персонаж не выбран. Список: "
                              "/characters.");
            return;
        }
        const game::EquipResult result = equipment.equip(*sheet, instanceId);
        if (result.allowed()) {
            std::string reply = "Надето.";
            if (result.replacedInstanceId) {
                const model::ItemInstance* replaced =
                    sheet->findItem(*result.replacedInstanceId);
                const model::ItemTemplate* tpl =
                    replaced ? repository::byId(cat.items, cat.itemIdx,
                                                replaced->templateId)
                             : nullptr;
                reply = "Надето (прежний предмет снят: " +
                        std::string(tpl ? tpl->name : "?") + ").";
            }
            if (result.restricted)
                reply += " ⚠ С ограничениями — эффективность решает ГМ.";
            CommandBus::reply(tg, chatId, reply);
            sendInventory(tg, cat, equipment, *sheet, chatId);
            return;
        }
        const game::EquipResult check =
            equipment.checkEquip(*sheet, instanceId);
        CommandBus::reply(tg, chatId,
                          "Не надето: " + equipStatusLine(check));
    });

    // Снять из слота.
    bus.callback("iv:off:", [&tg, &chars, &equipment,
                             &cat](TgBot::CallbackQuery::Ptr query) {
        const std::int64_t chatId = CommandBus::chatIdOf(query);
        const std::string& data = query->data.value_or("");
        const int slotId = std::stoi(data.substr(7));  // "iv:off:"
        auto sheet = chars.activeSheet(chatId);
        if (!sheet) {
            CommandBus::reply(tg, chatId,
                              "Активный персонаж не выбран. Список: "
                              "/characters.");
            return;
        }
        if (equipment.unequip(*sheet, slotId))
            CommandBus::reply(tg, chatId, "Снято.");
        else
            CommandBus::reply(tg, chatId, "Слот уже пуст.");
        sendInventory(tg, cat, equipment, *sheet, chatId);
    });

    // «➕ Дописать» на экране [Инвентарь]: следующее текстовое сообщение
    // игрока дописывается строкой (маршрутизация — BotApp,
    // Input::InventoryNote).
    bus.callback("iv:note",
                 [&tg, &sessions](TgBot::CallbackQuery::Ptr query) {
                     const std::int64_t chatId = CommandBus::chatIdOf(query);
                     Session& session = sessions.forUser(chatId);
                     session.awaiting = Input::InventoryNote;
                     CommandBus::reply(tg, chatId,
                                       "Напишите строку — она допишется в "
                                       "инвентарь текущего мира.");
                 });
}

}  // namespace bot::inv
