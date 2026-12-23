#pragma once

// Публичный API библиотеки данных игры (статическая библиотека gamecore).
// В клиенте содержит только данные для отображения: имена персонажей и
// тексты вопросов. Игровая логика (ответы, фильтрация, подсказки) — на сервере.

#include <string>
#include <vector>

namespace gamecore {
constexpr int kCharacterCount = 60;            // количество персонажей
constexpr int kQuestionCount = 139;            // количество вопросов

// Возвращает имена персонажей (UTF-8, 60 штук).
const std::vector<std::string>& characterNames();

// Возвращает тексты вопросов (UTF-8, 139 штук).
const std::vector<std::string>& questionTexts();
}
