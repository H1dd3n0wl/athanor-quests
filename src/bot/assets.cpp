#include "assets.hpp"

#include "CatalogQuery.hpp"
#include "views/catalog_views.hpp"
#include "views/sheet_view.hpp"

#include <algorithm>
#include <cctype>
#include <cstdint>
#include <optional>
#include <sstream>
#include <utility>

namespace bot::assets {

namespace {

using Wallet = game::CharacterService::Wallet;

// Баланс активного персонажа одной строкой.
std::string balanceLine(const model::CharacterSheet& sheet) {
    std::ostringstream out;
    out << "Баланс «" << sheet.character.name << "»: "
        << sheet.character.moneyPp << " рр, " << sheet.character.moneyCc
        << " сс, " << sheet.character.legendariumAmount << " L";
    return out.str();
}

// Разбор записи вида «+100» (валюта мира — рр/сс, определяется миром
// активного персонажа) или «+3 l» (Легендариум, латиница).
// Кириллические написания валют сознательно не принимаются: они легко
// спутать между собой (pp против рр), а валюта мира и так определяется
// автоматически. nullopt — формат не распознан.
std::optional<std::pair<Wallet, int>> parseAmount(
    const std::string& arg, Wallet defaultWallet) {
    std::size_t i = 0;
    while (i < arg.size() && std::isspace(static_cast<unsigned char>(arg[i])))
        ++i;
    int sign = 1;
    if (i < arg.size() && (arg[i] == '+' || arg[i] == '-')) {
        sign = arg[i] == '-' ? -1 : 1;
        ++i;
    }
    const std::size_t digitsBegin = i;
    while (i < arg.size() && std::isdigit(static_cast<unsigned char>(arg[i])))
        ++i;
    if (i == digitsBegin) return std::nullopt;
    const std::size_t digitsEnd = i;
    while (i < arg.size() && std::isspace(static_cast<unsigned char>(arg[i])))
        ++i;
    // Валюта — остаток строки латиницей в нижнем регистре; только L.
    std::string currency = arg.substr(i);
    for (char& c : currency)
        c = static_cast<char>(
            std::tolower(static_cast<unsigned char>(c)));
    if (currency == "l")
        return std::pair{Wallet::L, sign * std::stoi(arg.substr(digitsBegin, digitsEnd - digitsBegin))};
    if (currency.empty())
        return std::pair{defaultWallet, sign * std::stoi(arg.substr(digitsBegin, digitsEnd - digitsBegin))};
    return std::nullopt;
}

}  // namespace

void registerAssets(CommandBus& bus, TgBot::Bot& tg,
                    game::CharacterService& chars,
                    const repository::Catalog& cat) {
    // Выдача предмета без игровых проверок (только активный персонаж и
    // существование шаблона; правила экипировки/артефактов сюда не входят).
    bus.command("give", [&tg, &chars, &cat](TgBot::Message::Ptr message) {
        const std::int64_t chatId = message->chat->id;
        const std::string& text = message->text.value_or("");
        const std::size_t space = text.find(' ');
        if (space == std::string::npos || space + 1 >= text.size()) {
            CommandBus::reply(
                tg, chatId,
                "Формат: /give <id или название> — выдать предмет в "
                "инвентарь. Искать id: /item <название>.");
            return;
        }
        auto sheet = chars.activeSheet(chatId);
        if (!sheet) {
            CommandBus::reply(tg, chatId,
                              "Активный персонаж не выбран. Список: "
                              "/characters.");
            return;
        }

        const std::string arg = text.substr(space + 1);
        // Число — id шаблона; иначе — поиск по названию.
        const bool numeric =
            !arg.empty() &&
            std::all_of(arg.begin(), arg.end(), [](unsigned char c) {
                return std::isdigit(c);
            });
        if (numeric) {
            const int templateId = std::stoi(arg);
            const int instanceId = chars.giveItem(*sheet, templateId);
            if (instanceId == 0) {
                CommandBus::reply(tg, chatId,
                                  "Шаблона предмета #" + arg + " нет.");
                return;
            }
            const model::ItemTemplate* item =
                repository::byId(cat.items, cat.itemIdx, templateId);
            CommandBus::reply(tg, chatId,
                              "Выдано: " + item->name + " (экз. #" +
                                  std::to_string(instanceId) +
                                  "). Инвентарь: /inventory.");
            return;
        }

        const std::vector<const model::ItemTemplate*> found =
            game::findItems(cat, arg);
        if (found.empty()) {
            CommandBus::reply(tg, chatId,
                              "Предмет «" + arg + "» не найден.");
            return;
        }
        if (found.size() > 1) {
            std::ostringstream out;
            out << "Найдено несколько — уточните id:\n";
            for (std::size_t i = 0; i < found.size() && i < 8; ++i)
                out << "  " << views::itemLine(cat, *found[i]) << "\n";
            CommandBus::reply(tg, chatId, out.str());
            return;
        }
        const int instanceId =
            chars.giveItem(*sheet, found.front()->id);
        CommandBus::reply(tg, chatId,
                          "Выдано: " + found.front()->name + " (экз. #" +
                              std::to_string(instanceId) +
                              "). Инвентарь: /inventory.");
    });

    bus.command("wallet",
                [&tg, &chars](TgBot::Message::Ptr message) {
                    const std::int64_t chatId = message->chat->id;
                    auto sheet = chars.activeSheet(chatId);
                    if (!sheet) {
                        CommandBus::reply(
                            tg, chatId,
                            "Активный персонаж не выбран. Список: "
                            "/characters.");
                        return;
                    }

                    const std::string& text = message->text.value_or("");
                    const std::size_t space = text.find(' ');
                    if (space == std::string::npos) {
                        // Без аргумента — просто показать баланс.
                        CommandBus::reply(tg, chatId, balanceLine(*sheet));
                        return;
                    }

                    const auto amount =
                        parseAmount(text.substr(space + 1),
                                    chars.worldWallet(*sheet));
                    if (!amount) {
                        CommandBus::reply(
                            tg, chatId,
                            "Формат: /wallet +100 | /wallet -50 | "
                            "/wallet +3 l — без суффикса берётся валюта "
                            "мира персонажа (Атанор — рр, Псевдонор — сс); "
                            "суффикс l — Легендариум (латиница).");
                        return;
                    }
                    const auto [wallet, delta] = *amount;
                    switch (chars.adjustMoney(*sheet, wallet, delta)) {
                        case game::CharacterService::WalletStatus::Ok:
                            CommandBus::reply(
                                tg, chatId,
                                "Записано " +
                                    std::string(delta >= 0 ? "+" : "") +
                                    std::to_string(delta) + ".\n" +
                                    balanceLine(*sheet));
                            break;
                        case game::CharacterService::WalletStatus::
                            WouldGoNegative:
                            CommandBus::reply(
                                tg, chatId,
                                "Запись отклонена: баланс не может уйти в "
                                "минус (правило долга за смерть — "
                                "/resurrect).\n" +
                                    balanceLine(*sheet));
                            break;
                        case game::CharacterService::WalletStatus::Unknown:
                            CommandBus::reply(tg, chatId,
                                              "Не удалось записать изменение.");
                            break;
                    }
                });

    // Правило гибели (common.tex, «Экономика АМ»): воскрешение отнимает
    // рр = уровень × 5, баланс может уйти в минус («До первого долга» —
    // решение гейммастера за столом; бот фиксирует только списание).
    // /wallet ручную запись в минус не даёт — отрицательный баланс
    // появляется только этим правилом.
    bus.command("resurrect", [&tg, &chars](TgBot::Message::Ptr message) {
        const std::int64_t chatId = message->chat->id;
        auto sheet = chars.activeSheet(chatId);
        if (!sheet) {
            CommandBus::reply(tg, chatId,
                              "Активный персонаж не выбран. Список: "
                              "/characters.");
            return;
        }
        const int cost = game::CharacterService::deathCost(
            sheet->character.level);
        const game::CharacterService::DeathResult res =
            chars.resurrect(*sheet);
        const std::string currencyName =
            res.currency == game::CharacterService::Wallet::Pp ? "рр" : "сс";
        std::ostringstream out;
        out << "Гибель «" << sheet->character.name << "»: базовая цена "
            << cost << " рр (уровень " << sheet->character.level << " × 5); "
            << "списано " << res.cost << " " << currencyName
            << " — валюта мира персонажа.\n";
        if (res.wentNegative)
            out << "Баланса не хватило — долг! Правило «До первого долга»: "
                   "погасите его до конца миссии (/wallet +X — валюта мира). "
                   "Дальнейшие "
                   "смерти в миссии учитывает гейммастер — по правилам они "
                   "не опускают баланс ниже нуля.\n";
        out << balanceLine(*sheet);
        CommandBus::reply(tg, chatId, out.str());
    });
}

}  // namespace bot::assets
