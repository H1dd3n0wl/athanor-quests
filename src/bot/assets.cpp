#include "assets.hpp"

#include "views/sheet_view.hpp"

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

// Разбор записи вида «+100 рр» / «-50 сс» / «+3 L» (знак необязателен —
// по умолчанию пополнение). nullopt — формат не распознан.
std::optional<std::pair<Wallet, int>> parseAmount(const std::string& arg) {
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
    const int amount = std::stoi(arg.substr(digitsBegin, i - digitsBegin));
    while (i < arg.size() && std::isspace(static_cast<unsigned char>(arg[i])))
        ++i;
    // Валюта — остаток строки в нижнем регистре (русские и латинские
    // написания: рр/rr, сс/cc, L/л).
    std::string currency = arg.substr(i);
    for (char& c : currency)
        c = static_cast<char>(
            std::tolower(static_cast<unsigned char>(c)));
    if (currency == "рр" || currency == "rr")
        return std::pair{Wallet::Pp, sign * amount};
    if (currency == "сс" || currency == "cc" || currency == "c")
        return std::pair{Wallet::Cc, sign * amount};
    if (currency == "l" || currency == "л" || currency == "легендариум")
        return std::pair{Wallet::L, sign * amount};
    return std::nullopt;
}

}  // namespace

void registerAssets(CommandBus& bus, TgBot::Bot& tg, SessionStore& sessions,
                    game::CharacterService& chars,
                    const repository::Catalog& cat) {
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

                    const auto amount = parseAmount(text.substr(space + 1));
                    if (!amount) {
                        CommandBus::reply(
                            tg, chatId,
                            "Формат: /wallet +100 рр | /wallet -50 сс | "
                            "/wallet +3 L (валюты: рр, сс, L).");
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
                                "минус.\n" +
                                    balanceLine(*sheet));
                            break;
                        case game::CharacterService::WalletStatus::Unknown:
                            CommandBus::reply(tg, chatId,
                                              "Не удалось записать изменение.");
                            break;
                    }
                });
}

}  // namespace bot::assets
