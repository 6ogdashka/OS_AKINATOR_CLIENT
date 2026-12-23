# Контекст: структура проекта «Бой Акинаторов» (сервер)

Цель этого этапа — зафиксировать понимание серверной части (`/home/Rvi/OS_AKINATOR_SERVER`)
как основу для дальнейшей работы над клиентом (`/home/Rvi/OS_AKINATOR_CLIENT`).

## Назначение

Авторитетный консольный TCP-сервер на Qt Core/Network (Qt 6.5+, C++17, qmake).
Хранит секреты, сам считает ответы, рассылает состояние. Один процесс = один матч = 2 игрока.
Три ML-подсказки считаются Python-воркером (`ml_hints.py` + numpy).
Игроки подключаются по ZeroTier; порт/адрес — из `GAME_SERVER_PORT` (по умолч. 9999) и `BOGDAN_IP`.

## Структура сервера

```
OS_AKINATOR_SERVER/
├── OS_AKINATOR_SERVER.pro        # TEMPLATE = subdirs: engine → server, tests (depends)
├── protocol/
│   └── protocol.h                # общий хелпер текстового протокола (namespace proto):
│                                 #   kMaxLineBytes = 64 KiB, takeLines(), parseLine(),
│                                 #   readInt(), makeLine() — без знания команд
├── engine/                       # динамическая библиотека gamecore (TEMPLATE = lib, QT core)
│   ├── engine.pro                # DESTDIR = build/bin; DEFINES: GAMECORE_BUILD, AKINATOR_ML_SCRIPT_PATH
│   ├── include/gamecore/
│   │   ├── export.h              # GAMECORE_EXPORT (dllexport/dlimport)
│   │   └── gamecore.h            # публичный API: kCharacterCount=60, kQuestionCount=139,
│   │                             #   Answer = -1/+1; characterNames(), questionTexts(),
│   │                             #   matrix(), value(), filterCandidates(),
│   │                             #   HintResult{question,score}, hintVariance/RandomForest/CatBoost
│   ├── src/
│   │   ├── data.h                # данные: 60 имён, 139 вопросов (UTF-8), матрица 60×139 hex-упакованная
│   │   └── gamecore.cpp          # фильтрация + HintEngine: persistent QProcess-python3,
│   │                             #   JSON over stdin/stdout (cmd: init/hint), ищет скрипт:
│   │                             #   AKINATOR_ML_SCRIPT → рядом с бинарником → исходники
│   ├── ml_hints.py               # Python-воркер: variance (4p(1-p)), randomforest (100 деревьев,
│   │                             #   Gini importance), catboost (градиентный бустинг, oblivious trees)
│   └── requirements.txt          # numpy
├── server/                       # приложение akinator-server (консольное)
│   ├── server.pro
│   ├── main.cpp                  # env: GAME_SERVER_PORT (по умолч. 9999), BOGDAN_IP (адрес слушания)
│   ├── server.h / server.cpp     # класс Server (445 строк): см. ниже
└── tests/                        # tst_gamecore (фильтрация + 3 подсказки), tst_protocol (QtTest)
```

## Класс Server (`server/server.h/.cpp`)

- `struct Player` (слот 0/1): socket, buffer, id (1/2), hasSecret, secret,
  candidates (gamecore), asked (вопросы), hints[3] (по 1 шт. на вид), lastTurnWasHint, wantsRematch.
- `State`: Lobby → WaitingSecrets (оба подключены) → InGame (оба SECRET) → MatchOver; turn_ = 1/2.
- Подключения: занято 2 слота → `ERROR «Сервер занят»` + disconnect; иначе `WELCOME <id>`.
- Отключение/LEAVE → `dropLobby`: сопернику `OPPONENT_LEFT «Противник отключился»`, полный сброс в Lobby.
- Команды клиента (диспетчер `handleMessage`):
  - `SECRET <charId>` — загадать (только в Lobby/WaitingSecrets, один раз);
  - `ASK <qId>` — обычный вопрос на свой ход (проверки: ход, диапазон, не задан ранее);
  - `HINT <variance|randomforest|catboost>` — подсказка: 1 шт. на вид за матч, нельзя два хода
    подряд, иначе обычный вопрос; сервер сам задаёт лучший вопрос;
  - `TABLE` — прислать `CANDIDATES <ids...>`;
  - `REMOVE <ids...>` — вручную удалить кандидатов → `REMOVED <count>`;
  - `GUESS <charId>` — угадать секрет соперника (только из кандидатов): победа →
    `OVER <winner> <secret>`, промах → `WRONG` + смена хода;
  - `REMATCH` — после MatchOver, при согласии обоих → новая фаза WaitingSecrets;
  - `LEAVE` — выход из матча.
- Ход (`applyQuestion`): ответ по секрету соперника → `ANSWER <qId> <yes|no> <count>`
  (для подсказки добавляются `<kind> <score>`), сопернику `OPPONENT <qId> <yes|no>`, затем
  `TURN <id>` обоим.

## Протокол (текстовый, UTF-8, строки через '\n', аргументы через пробел)

Сервер → клиент: `WELCOME`, `START`, `TURN`, `HINTS <v> <rf> <cb>`, `ANSWER`, `OPPONENT`,
`CANDIDATES`, `REMOVED`, `WRONG`, `OVER`, `OPPONENT_LEFT`, `ERROR <text>`.
Клиент → сервер: `SECRET`, `ASK`, `HINT`, `TABLE`, `REMOVE`, `GUESS`, `REMATCH`, `LEAVE`.

## Зеркальная структура клиента (уже есть)

Клиент повторяет схему сервера:
- `gamedata/` — та же библиотека gamecore (include/gamecore/{export,gamecore}.h, src/{data.h,gamecore.cpp});
- `protocol/protocol.h` — тот же файл-хелпер;
- `client/` — GUI (Qt Widgets): `connection.{h,cpp}` (тонкая обёртка QTcpSocket: подключение,
  send(command,args), сигналы connected/messageReceived/errorOccurred/connectionClosed),
  `mainwindow.{h,cpp,ui}` (экраны: подключение → ожидание/выбор секрета → игра; диспетчер
  сообщений сервера; диалоги `dialogs/{tabledialog,pickitemdialog}.ui`), `style.qss`,
  `assets/state_*.png`; host/port только из env `BOGDAN_IP` / `GAME_SERVER_PORT`.

## Открытый вопрос

Конкретная задача для этого плана пока не сформулирована (изучение сервера выполнено).
Следующий шаг — определить, что требуется от клиента (новая функциональность, исправление,
синхронизация с сервером и т.п.).
