#pragma once

#include "dao/Catalog.hpp"
#include "dao/CharacterDao.hpp"
#include "instances/CharacterSheet.hpp"

#include <cstdint>
#include <optional>
#include <vector>

namespace game {

// Создание и загрузка агрегата персонажа (CharacterSheet) поверх CharacterDao.
// Лист собирается из игрового состояния (V2/V3-таблицы); справочные шаблоны
// (классы, типы навыков) резолвятся из Catalog.
class CharacterService {
public:
    CharacterService(repository::CharacterDao& dao,
                     const repository::Catalog& cat);

    // Создаёт персонажа: стартовый пакет класса (талант-основа + основы
    // базовых навыков; у Мага — магический навык 1), списание 1 очка в
    // родной ветке, уровень = 1. character.classId обязателен: без него
    // createCharacter бросает std::invalid_argument (единственное исключение
    // в слое game).
    // Круг Мага здесь НЕ выдаётся: лист помечается pendingCircleChoice,
    // выбор круга идёт отдельным шагом через grantSkillGm().
    model::CharacterSheet createCharacter(const model::Character& character);

    // Собирает лист по id персонажа; nullopt, если персонажа нет.
    std::optional<model::CharacterSheet> loadSheet(int characterId) const;

    // Перечитывает имущество и производные поля листа из БД, сохраняя
    // самого персонажа (Character). Нужен после смены мира порталом:
    // в листе остаётся только то, что лежит в новом мире.
    void reload(model::CharacterSheet& sheet) const;

    std::vector<model::Character> charactersOf(int playerId) const;

    // Удаляет персонажа (только своего): связанные строки — инвентарь,
    // навыки, заклинания, артефакты, лошади, экипировка — уходят каскадом
    // ON DELETE CASCADE, выбор активного персонажа сбрасывается сам
    // (FK player.active_character_id — ON DELETE SET NULL).
    // false — персонажа нет или он принадлежит другому игроку.
    bool removeCharacter(int playerId, int characterId);

    // Делает персонажа активным у игрока и возвращает его лист.
    std::optional<model::CharacterSheet> selectActive(int playerId,
                                                      int characterId) const;

    // Лист активного персонажа игрока (по telegram_id); nullopt, если
    // активный персонаж не выбран или не существует.
    std::optional<model::CharacterSheet> activeSheet(int64_t telegramId) const;

    // Выдача навыка гейммастером: записывает навык в лист бесплатно и без
    // очков прокачки (дополнительные навыки в любой момент + начальный круг
    // Мага). Уровень не растёт. false — навык неизвестен или уже изучен.
    bool grantSkillGm(model::CharacterSheet& sheet, int skillId);

    // Выбираемая валюта: рр (Pp), сс (Cc) или Легендариум (L).
    // (Объявлен выше секции смерти: Wallet используется в DeathResult.)
    enum class Wallet { Pp, Cc, L };

    // ---------- Смерть и воскрешение (/resurrect) ----------
    // Правило «Экономики АМ» (common.tex): смерть отнимает количество рр,
    // равное уровню, умноженному на 5, и баланс может уйти в минус.
    // Валюта привязана к миру персонажа: умирающий в Псевдоноре платит
    // сс — половину от рр-цены, округление вверх (1 сс = 2 рр).
    // Правило «До первого долга» (повторные смерти в миссии после
    // погашения долга не опускают баланс ниже нуля) отслеживает
    // гейммастер — бот фиксирует только списание и итоговый баланс.
    // Отрицательный баланс возможен только здесь: /wallet по-прежнему
    // отклоняет ручную запись в минус.
    // Стоимость гибели по уровню (pure, для проверок и UI).
    static int deathCost(int level);

    // Результат гибели: списание и флаг «баланс ушёл в минус».
    struct DeathResult {
        int cost = 0;               // списано (в валюте мира; DeathResult::currency)
        Wallet currency = Wallet::Pp;  // валюта списания (рр или сс)
        bool wentNegative = false;  // true — баланс ушёл в минус (долг)
    };

    // Фиксирует гибель: списывает level×5 рр (в Псевдоноре — вдвое меньше сс,
    // округление вверх; в минус разрешено) и пишет персонажа в БД.
    // Сопровождается отыгрышем воскрешения за столом.
    DeathResult resurrect(model::CharacterSheet& sheet);

    // ---------- Кошелёк (/wallet) ----------
    // Результат записи: Ok — записано, WouldGoNegative — баланс ушёл бы в
    // минус. Unknown зарезервирован и сейчас не возвращается
    // (adjustMoney возвращает только Ok/WouldGoNegative).
    enum class WalletStatus { Ok, WouldGoNegative, Unknown };

    // Ходовая валюта мира персонажа: Атанор — рр (Pp), любой другой мир —
    // сс (Cc). Для /wallet без явного суффикса и для цен по миру.
    Wallet worldWallet(const model::CharacterSheet& sheet) const;

    // Запись ±рр/±сс/±L (награды и траты, решённые гейммастером за столом):
    // без игровых правил, кроме запрета ухода баланса в минус. delta может
    // быть отрицательным; пишет изменения в БД через dao_.
    WalletStatus adjustMoney(model::CharacterSheet& sheet, Wallet wallet,
                             int delta);

    // ---------- Выдача предмета (/give) ----------
    // Без игровых правил (решение ГМ): выдаёт экземпляр шаблона в
    // инвентарь, если шаблон существует. Возвращает id экземпляра
    // или 0, если шаблона нет.
    int giveItem(model::CharacterSheet& sheet, int templateId);

private:
    // Дозагружает в лист инвентарь, экипировку, изученные сущности и
    // потраченные очки по веткам.
    void fillSheet(model::CharacterSheet& sheet) const;

    // Начисляет ману за новые круги листа (+10 за круг, не сверх максимума).
    void grantManaForNewCircles(model::CharacterSheet& sheet,
                                std::size_t circlesBefore) const;

    // Выдаёт стартовый пакет класса в БД (внутри чужой транзакции),
    // возвращает id выученных навыков.
    std::vector<int> grantPackage(pqxx::transaction_base& tx, int characterId,
                                  int classId) const;

    repository::CharacterDao& dao_;
    const repository::Catalog& cat_;
};

}  // namespace game
