// Библиотека данных клиента: отдаёт имена персонажей и тексты вопросов из data.h.

#include "gamecore/gamecore.h"

#include "data.h"

namespace gamecore {
// См. gamecore.h: имена персонажей (UTF-8).
const std::vector<std::string>& characterNames() { return data::kCharacterNames; }
// См. gamecore.h: тексты вопросов (UTF-8).
const std::vector<std::string>& questionTexts() { return data::kQuestionTexts; }
}
