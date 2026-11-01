#pragma once

#include <cstdint>
#include <string>
#include <unordered_map>

namespace bot {

// Раздел главного меню, выбранный пользователем: определяет, какая
// reply-клавиатура показана, и как маршрутизируются тексты кнопок
// (на обработку ожидания текста — Input — не влияет).
enum class Screen {
    Main,           // главное меню (Персонаж/Инвентарь/Справочник/Путешествие)
    CharacterMenu,  // меню активного персонажа (Навыки/Заклинания/…)
    SkillsMenu,     // экран навыков (ярлыки Обучение/Назад — для старых клавиатур)
};

// Что бот ожидает от следующего текстового сообщения пользователя.
enum class Input {
    None,          // обычный ввод (кнопки/команды)
    SearchQuery,   // текст — поисковый запрос (вики-браузер)
    CharName,      // текст — имя нового персонажа
    TrainQuery,    // текст — навык/заклинание для обучения (/train)
    InventoryNote, // текст — строка для инвентаря (кнопка «Дописать»)
};

// Состояние диалога одного пользователя. Хранится в памяти: при рестарте
// бота сбрасывается (персонажи и инвентарь живут в БД, диалогы — нет).
struct Session {
    Screen screen = Screen::Main;
    Input awaiting = Input::None;

    // Черновик создания персонажа: имя и мир заполняются по шагам диалога;
    // класс приходит в callback-данных кнопки "nc:class:" и в сессии
    // не хранится (поле newCharClassId не читается).
    std::string newCharName;
    int newCharWorldId = 0;
    int newCharClassId = 0;

    // Сколько начальных кругов Мага уже выдано в текущем диалоге создания
    // (правило: три круга первого уровня, game::ClassRules::kInitialCircles).
    // Нулевое значение = шаг выбора круга ещё не начат.
    int newCharCircles = 0;

    // Последний поисковый запрос вики-браузера: состояние колбэков
    // «показать страницу/карточку» пересчитывается из него, а не хранит
    // указатели на Catalog.
    std::string lastQuery;

    // Выбранное в /train обучение (вид + id) для кнопки «Обучить».
    int trainSkillId = 0;   // >0 навык, <0 заклинание (id со знаком)
};

// Хранилище сессий по telegram_id. Один бот — один процесс, mutex не нужен
// (обработчики синхронные, в потоке long polling).
class SessionStore {
public:
    Session& forUser(int64_t telegramId) { return sessions_[telegramId]; }

private:
    std::unordered_map<int64_t, Session> sessions_;
};

}  // namespace bot
