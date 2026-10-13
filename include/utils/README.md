# include/utils — общие утилиты

Нижний слой проекта: две небольшие библиотеки-помощника без каких-либо
зависимостей от PostgreSQL, Telegram, CSV-библиотек и доменных типов.
Используются всеми остальными слоями.

## Состав

| Файл | Назначение |
|---|---|
| `string_utils.hpp/.cpp` | Разбор «грязных» строк из Excel-выгрузок: `trim`, `split`, `extract_number`, `is_number_range` |
| `logger.hpp/.cpp` | Консольный логгер: `log_info` / `log_warn` / `log_error` |

Обе библиотеки объявлены в namespace `utils` и собираются в статическую
цель `utils` (корневой `CMakeLists.txt`); публичный include-путь — каталог
`include`, поэтому в коде включения выглядят как `"utils/string_utils.hpp"`
и `"utils/logger.hpp"`.

## Технологии

- только стандартная библиотека C++20 (`<ranges>` и `std::views::split` в
  `string_utils`, POSIX `localtime_r` + `strftime` в `logger`);
- свободные функции без классов и состояния; потокобезопасность логгера не
  гарантируется (все вызовы идут из главного потока long polling).

## API

```cpp
namespace utils {
// Обрезка пробельных символов (\t\n\r\f\v) по обоим краям, строка меняется на месте.
void trim(std::string& str);

// Разбиение по разделителю (может быть многосимвольным, например " + ").
// Пустые поля между соседними разделителями сохраняются — их отфильтровывает
// вызывающий код.
std::vector<std::string> split(const std::string& str, const std::string& delim);

// Все цифры строки подряд: «1200-900» -> «1200900», «10 рр» -> «10».
std::string extract_number(const std::string& str);

// Проверяет, что строка — «число-дефис-число-…» из ровно parts чисел
// (например «1200-900-700-500» при parts == 4).
bool is_number_range(const std::string& str, size_t parts);

// Логгер: строка "[YYYY-MM-DD HH:MM:SS] [LEVEL] сообщение" в stderr.
void log_info(std::string_view msg);
void log_warn(std::string_view msg);
void log_error(std::string_view msg);
}
```

Формат строки лога фиксирован (`[время] [УРОВЕНЬ] сообщение`), запись идёт
в `stderr` — `stdout` отдан выводу приложения (сцены `demo`, ответы бота
печатает Telegram-слой).

## Связь с остальным кодом

- **`string_utils`** — только офлайн-конвейер данных: 16 обработчиков в
  `src/repository/parser/src/handlers/` (цены, списки стихий/фракций,
  проверка диапазона цены «a-b-c-d»). В рантайме `bot`/`demo` не вызываются.
- **`logger`** — диагностика рантайма: `src/main.cpp`, `src/demo_main.cpp`,
  `src/bot/BotApp.cpp`, `src/bot/CommandBus.cpp`. `std::cerr` за пределами
  `include/utils/` не используется — логгер является единственным каналом
  диагностики.

Линковка: `utils` → `repo` (PUBLIC) → транзитивно `game`, `botlib` →
исполняемые файлы `bot` и `demo`.

## Файлы

```
include/utils/
  string_utils.hpp   прототипы функций разбора строк
  string_utils.cpp   реализация (обрезка, split, сбор цифр, автомат «число-дефис-число»)
  logger.hpp         прототипы log_info/log_warn/log_error
  logger.cpp         реализация (timestamp, log_line в stderr)
```
