# План: упрощение структуры OS_AKINATOR_CLIENT (функциональные файлы)

Репозиторий: `/home/Rvi/OS_AKINATOR_CLIENT`. Сервер (`OS_AKINATOR_SERVER`) — отдельный
репозиторий, здесь не трогается. Исполнитель плана работает только с исходниками и
организацией файлов; сборочная система не перестраивается.

## Подтверждённые ограничения

- `build/` не правим руками: после переименований выполняется чистая пересборка,
  дерево генерируется заново само.
- `.pro`-файлы: разрешены **только точечные правки списков** `HEADERS`/`SOURCES`/`FORMS`
  (подтверждено пользователем). `SUBDIRS`, `TARGET`, `DESTDIR`, флаги, `INCLUDEPATH`,
  rpath — без изменений.
- UI полностью неизменен: содержимое `.ui`, `style.qss`, `resources.qrc`, `assets/*.png`
  не трогаем. Перемещение `.ui`-файла между папками не меняет его содержимое и выход
  uic. Тексты, поведение, навигация, внешний вид — без изменений.
- Сетевой протокол «на проводе» (SECRET/ASK/HINT/TABLE/REMOVE/GUESS/REMATCH/LEAVE и
  ответы WELCOME/START/… ) не меняется — совместимость с сервером сохраняется.

## Точка входа и зависимости (текущее состояние)

- `client/main.cpp` — вход: создаёт `Connection` + `MainWindow`, грузит `:/style.qss`.
- `MainWindow` → `connection.h` (сигналы/команды), `dialogs.h` (единственный потребитель
  всех 8 функций namespace `dialogs` — проверено grep'ом: 10 вызовов, все в
  `mainwindow.cpp`), `gamecore/gamecore.h` (только тексты для отображения),
  `ui_mainwindow.h` + `ui_pickitemdialog.h`/`ui_tabledialog.h` (из `.ui`).
- `Connection` → `protocol.h` (разбор/сборка строк протокола).
- `gamedata`: `gamecore.h` включает `export.h` (больше никто); `gamecore.cpp` включает
  `data.h` (больше никто).
- Выявленная мелочь: `#include "protocol.h"` в `mainwindow.cpp` **не используется**
  (ни одного `proto::` в файле) — лишний include.
- Тестов в клиентском репозитории нет → валидация: чистая сборка + ручной смоук.

## Целевая структура функциональных файлов

```
ДО (12 файлов C++):                      ПОСЛЕ (8 файлов C++):
client/                                   client/
  main.cpp                                  main.cpp
  connection.h / connection.cpp             connection.h / connection.cpp        (без изменений)
  mainwindow.h / mainwindow.cpp             mainwindow.h / mainwindow.cpp       (+ диалоги внутри)
  dialogs.h / dialogs.cpp                   mainwindow.ui / pickitemdialog.ui / tabledialog.ui
  mainwindow.ui                             resources.qrc, style.qss, assets/    (без изменений)
  dialogs/pickitemdialog.ui, tabledialog.ui
gamedata/                                 gamedata/
  include/gamecore/export.h                 include/gamecore/gamecore.h          (самодостаточный)
  include/gamecore/gamecore.h               src/gamecore.cpp                     (+ данные внутри)
  src/data.h, src/gamecore.cpp
protocol/protocol.h                       protocol/protocol.h                    (без изменений)
```

Папка `client/dialogs/` исчезает; namespace-индирекция `dialogs::` удаляется;
неиспользуемые include-и заголовки-прослойки ликвидируются.

---

## Изменения (каждый шаг оставляет проект собираемым)

### Шаг 1. gamedata: влить `export.h` в `gamecore.h`

- **Цель:** убрать файл-прослойку из 15 строк, включаемый ровно одним местом.
- **Действия:**
  - перенести блок `#if defined(_WIN32) … #define GAMECORE_EXPORT …` из
    `gamedata/include/gamecore/export.h` в `gamedata/include/gamecore/gamecore.h`
    (после `#pragma once`, до `#include <string>`); удалить строку
    `#include "gamecore/export.h"`;
  - удалить `gamedata/include/gamecore/export.h`;
  - `gamedata.pro`: убрать `include/gamecore/export.h` из `HEADERS`.
- **Влияние:** публичный API не меняется; клиент включает только
  `gamecore/gamecore.h` — клиентский код не трогаем. `DEFINES += GAMECORE_BUILD`
  продолжает работать как раньше (макрос в том же TU, где применяется).
- **Риск:** минимальный; ошибка переноса ловится компиляцией библиотеки.

### Шаг 2. gamedata: влить `data.h` в `gamecore.cpp`

- **Цель:** спрятать большие данные (60 имён, 139 вопросов, `splitLines`) внутрь
  единственного .cpp; убрать заголовок, торчащий наружу с inline-векторами.
- **Действия:**
  - перенести содержимое `gamedata/src/data.h` в `gamedata/src/gamecore.cpp`
    (namespace `gamecore::data`, функции/векторы выше определений API);
    ключевые слова `inline` убрать (в .cpp они не нужны);
  - удалить `#include "data.h"` (`gamecore.h` уже тянет `<string>`/`<vector>`);
  - удалить `gamedata/src/data.h`;
  - `gamedata.pro`: убрать `src/data.h` из `HEADERS`.
- **Влияние:** экспортируемый API и содержимое `.so` те же; `data.h` больше никем
  не включался (проверено).
- **Риск:** минимальный; ловится компиляцией. Примечание: `INCLUDEPATH += $$PWD/src`
  в `gamedata.pro` после этого станет неиспользуемым, но **остаётся** — правки
  `INCLUDEPATH` вне согласованного объёма.

### Шаг 3. client: влить `dialogs.h/.cpp` в `mainwindow.cpp`

- **Цель:** устранить модуль с единственным потребителем: все 8 функций namespace
  `dialogs` (`characterName`, `questionText`, `filterList`, `visibleItemCount`,
  `pickItem`, `pickQuestion`, `guessCharacter`, `candidateTable`) используются
  только `MainWindow`. Убираем 2 файла, namespace-индирекцию и дубли includes.
- **Действия:**
  - перенести тела функций из `dialogs.cpp` в безымянный namespace
    `mainwindow.cpp` (дословно, имена сохранить); убрать префиксы `dialogs::`
    в 10 местах вызова;
  - добавить в `mainwindow.cpp` недостающие include: `<QDialog>`,
    `<QDialogButtonBox>`, `<cstddef>`, `"ui_pickitemdialog.h"`,
    `"ui_tabledialog.h"` (остальные — `QLabel/QLineEdit/QListWidget/QPushButton/
    connection.h/gamecore` — уже есть, дубли не создавать);
  - удалить из `mainwindow.cpp` ставшие лишними `#include "dialogs.h"` и
    **неиспользуемый** `#include "protocol.h"` (см. анализ зависимостей);
  - удалить `client/dialogs.h` и `client/dialogs.cpp`;
  - `client.pro`: убрать `dialogs.h` из `HEADERS`, `dialogs.cpp` из `SOURCES`;
  - поправить комментарии-заголовки в `mainwindow.h/.cpp`, ссылавшиеся на
    `dialogs.cpp` (правка только комментариев).
- **Влияние:** `mainwindow.cpp` вырастает примерно до 640 строк, но весь UI-код
  окна и его диалогов — в одном месте; −2 файла, ~−35 суммарных строк,
  −1 межфайловая граница. Поведение идентично: код переносится дословно,
  `.ui`-разметка диалогов та же.
- **Риск:** пропущенный вызов/include → мгновенная ошибка компиляции; логика не
  меняется, поэтому рантайм-регрессий не ожидается.

### Шаг 4. client: поднять `.ui` диалогов из `dialogs/` в `client/`

- **Цель:** убрать лишнюю вложенность и коллизию имён «`dialogs.h` vs папка
  `dialogs/`»; вся Designer-разметка (`mainwindow.ui` + 2 диалога) — в одном месте.
- **Действия:**
  - `mv client/dialogs/pickitemdialog.ui client/pickitemdialog.ui`;
  - `mv client/dialogs/tabledialog.ui client/tabledialog.ui`;
  - удалить пустую папку `client/dialogs/`;
  - `client.pro`, `FORMS`: `dialogs/pickitemdialog.ui` → `pickitemdialog.ui`,
    `dialogs/tabledialog.ui` → `tabledialog.ui`.
- **Влияние:** содержимое файлов не меняется; uic генерирует те же
  `ui_pickitemdialog.h`/`ui_tabledialog.h` → интерфейс пиксельно идентичен,
  include'ы в коде не меняются.
- **Риск:** опечатка в `FORMS` ловится qmake/uic сразу; устаревшие артефакты в
  `build/` снимаются чистой пересборкой (шаг 6).

### Шаг 5. Синхронизация документации (минимальная, без кода)

- `README.md`, раздел «Структура проекта (qmake)»: убрать пункты про
  `client/dialogs.h`, `client/dialogs.cpp`, `client/dialogs/*.ui`; указать, что
  диалоги реализованы в `mainwindow.cpp`, а разметка лежит рядом
  (`client/*.ui`).
- **Влияние:** документация соответствует фактическому дереву. Шаг можно
  исключить по желанию — на сборку и поведение не влияет.

---

## Что сознательно НЕ меняем (и почему)

- `protocol/protocol.h` — общий контракт, зеркалируемый в репозитории сервера
  (README, комментарий заголовка, `.kilo/plans/…-server-structure-context.md`).
  Вливание в `connection.h` сэкономило бы ~60 строк, но сломало бы симметрию
  клиент/сервер — отклонено.
- `client/connection.h/.cpp` — целостный транспортный модуль (QTcpSocket +
  нарезка строк): смешивать с UI-кодом окна — хуже для поддерживаемости.
- Разделений не предлагаем: после объединений ни один файл не содержит
  несмешиваемых ответственностей (`main` — вход, `connection` — транспорт,
  `mainwindow` — окно и его диалоги, `gamecore` — данные, `protocol` — формат).
- Внутренний код уже плотный (таблица обработчиков, однострочные хелперы,
  используемые по 2–3 раза): дополнительных внутрифайловых сокращений, дающих
  выигрыш без потери читаемости, нет.
- `.kilo/`, `.qtcreator/`, `build/`, `resources.qrc`, `style.qss`, `assets/`,
  содержимое `.ui` — вне правок.

## Валидация

1. **Чистая пересборка** (содержимое `build/` генерируемое — очистить и собрать
   заново по README): `qmake ../OS_AKINATOR_CLIENT.pro && make -j…`;
   либо в Qt Creator: Clean → Run qmake → Build. Оба артефакта
   (`bin/akinator-client`, `bin/libgamecore.so`) должны собраться без предупреждений.
2. **Grep-проверки:** в `client/ gamedata/ protocol/` не осталось
   `dialogs::`, `#include "dialogs.h"`, упоминаний `export.h`/`data.h`.
3. **Смоук-запуск клиента:** окно открывается с прежней темой (style.qss),
   список персонажей — 60 позиций, фильтр поиска работает; без `BOGDAN_IP` —
   прежнее предупреждение на экране подключения.
4. **Опционально (рекомендуется):** короткий e2e с локальным сервером из
   `/home/Rvi/OS_AKINATOR_SERVER`: подключение, выбор персонажа, диалог вопроса,
   таблица кандидатов с удалением, догадка — убедиться, что диалоги и ход партии
   ведут себя как раньше. UI-совместимость по построению: `.ui`/`.qss`/`.qrc`/
   `assets` не менялись ни в одном шаге.

## Итог

12 → 8 функциональных C++ файлов, −1 папка (`client/dialogs/`), −2 заголовка-
прослойки, −namespace-индирекция `dialogs`, −1 неиспользуемый include.
UI, провод-протокол, сборочные настройки и результаты сборки — без изменений.
