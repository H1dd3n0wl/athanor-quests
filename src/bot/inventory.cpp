#include "inventory.hpp"

#include "keyboards.hpp"
#include "views/catalog_views.hpp"

#include <cstdint>
#include <map>
#include <set>
#include <sstream>

namespace bot::inv {

namespace {

// Короткая причина по статусу проверки (для строки списка).
std::string equipStatusLine(const game::EquipResult& result) {
    switch (result.status) {
        case game::EquipStatus::Ok:
            return result.restricted
                       ? "⚠ надевается с ограничениями (решение ГМ)"
                       : "можно надеть";
        case game::EquipStatus::UnknownItem:
            return "✗ нет в инвентаре";
        case game::EquipStatus::NotEquipment:
            return "✗ не экипировка";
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

// Полный экран инвентаря: экипировка по слотам + ненадетые экземпляры с
// результатом checkEquip и кнопками действия.
void sendInventory(TgBot::Bot& tg, const repository::Catalog& cat,
                   game::EquipmentService& equipment,
                   const model::CharacterSheet& sheet, std::int64_t chatId) {
    std::ostringstream text;
    text << "«" << sheet.character.name << "» — инвентарь:\n";

    auto keyboard = std::make_shared<TgBot::InlineKeyboardMarkup>();

    // Слоты экипировки (только занятые).
    text << "Экипировка:\n";
    bool hasEquipped = false;
    std::set<int> equippedInstances;
    for (const auto& [slotId, instanceId] : sheet.equipment) {
        hasEquipped = true;
        equippedInstances.insert(instanceId);
        const model::EquipmentSlot* slot =
            repository::byId(cat.equipmentSlots, cat.equipmentSlotIdx, slotId);
        const model::ItemInstance* instance = sheet.findItem(instanceId);
        const model::ItemTemplate* tpl =
            instance ? repository::byId(cat.items, cat.itemIdx,
                                        instance->templateId)
                     : nullptr;
        text << "  " << (slot ? slot->name : std::string("?")) << ": "
             << (tpl ? tpl->name : std::string("?"));
        if (tpl) {
            const model::Rarity* rarity = repository::byId(
                cat.rarities, cat.rarityIdx, tpl->rarityId);
            text << " [" << (rarity ? rarity->name : std::string("?")) << "]";
        }
        text << "\n";
        keyboard->inlineKeyboard.push_back(
            {cbButton("iv:off:" + std::to_string(slotId), "Снять")});
    }
    if (!hasEquipped) text << "  ничего не надето\n";

    // Ненадетые экземпляры.
    text << "Инвентарь:\n";
    bool hasLoose = false;
    for (const model::ItemInstance& instance : sheet.items) {
        if (equippedInstances.count(instance.id)) continue;
        hasLoose = true;
        const model::ItemTemplate* tpl =
            repository::byId(cat.items, cat.itemIdx, instance.templateId);
        if (!tpl) continue;
        const model::Rarity* rarity =
            repository::byId(cat.rarities, cat.rarityIdx, tpl->rarityId);
        text << "  #" << instance.id << ". " << tpl->name << " ["
             << (rarity ? rarity->name : std::string("?")) << "] — ";

        const game::EquipResult check = equipment.checkEquip(sheet, instance.id);
        text << equipStatusLine(check) << "\n";
        if (check.allowed())
            keyboard->inlineKeyboard.push_back(
                {cbButton("iv:on:" + std::to_string(instance.id), "Надеть")});
    }
    if (!hasLoose) text << "  пусто (выдать: /give)\n";

    if (keyboard->inlineKeyboard.empty())
        tg.getApi().sendMessage(chatId, text.str());
    else
        tg.getApi().sendMessage(chatId, text.str(), nullptr, nullptr, keyboard);
}

}  // namespace

void registerInventory(CommandBus& bus, TgBot::Bot& tg,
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
}

}  // namespace bot::inv
