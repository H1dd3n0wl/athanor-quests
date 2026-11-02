#pragma once

#include <string>

namespace bot::help {

// Текст /help (команда /help и кнопка [Помощь] главного меню). Единый
// источник: держит описания команд и кнопок в синхроне с интерфейсом.
std::string text();

}  // namespace bot::help
