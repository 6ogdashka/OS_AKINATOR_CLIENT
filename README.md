<p align="center">
  <img src="https://upload.wikimedia.org/wikipedia/commons/thumb/1/17/Mangekyou_Sharingan_Itachi.svg/330px-Mangekyou_Sharingan_Itachi.svg.png" alt="Mangekyou Sharingan of Itachi Uchiha" width="330">
</p>

<h1 align="center">Itachi's Mangekyō Sharingan</h1>

<p align="center">Мангекё-шаринган Итачи Учихи.</p>

# Бой Акинаторов — клиент

GUI-клиент для игры «Бой Акинаторов» на Qt Widgets. Оформление окна и диалогов
описано в `.ui`-файлах (Qt Designer), сборка — через qmake и `.pro`.
Сервер и игровая логика — в отдельном репозитории: https://github.com/6ogdashka/OS_AKINATOR_SERVER

Клиент подключается к серверу по ZeroTier и не требует Python, numpy или серверных файлов.

## Что нужно

- Windows, Linux или macOS.
- Qt 6.5+ (модули Core, Network, Widgets) и Qt Creator; для запуска готового клиента — Qt 6 runtime.
- ZeroTier на машине игрока (адрес сервера сообщает хозяин сервера).
- Компилятор C++17 и qmake (входят в комплект Qt).

## Структура проекта (qmake)

- `OS_AKINATOR_CLIENT.pro` — корневой проект (`SUBDIRS`).
- `helper/helper.pro` — динамическая библиотека `dynhelper` с вспомогательной функцией.
- `gamedata/gamedata.pro` — статическая библиотека данных `gamecore` (имена персонажей и вопросы).
- `client/client.pro` — GUI-клиент `akinator-client`.
- `client/mainwindow.ui` — главное окно: три экрана (подключение, выбор персонажа, игра).
- `client/mainwindow.cpp` — логика окна и диалоги (выбор вопроса/персонажа, таблица кандидатов).
- `client/pickitemdialog.ui`, `client/tabledialog.ui` — разметка диалогов.
- `client/style.qss`, `client/assets/*.png` — оформление и картинки (упакованы в `resources.qrc`).

## Сборка в Qt Creator

1. `File → Open File or Project…`
2. Выбрать `OS_AKINATOR_CLIENT.pro` в корне этого репозитория.
3. Выбрать комплект Qt 6 → `Configure Project`.
4. `Build → Build Project` (`Ctrl+B`).
5. `Run` (`Ctrl+R`).

Готовый клиент появится в папке сборки `build/bin`:

- `akinator-client` (`akinator-client.exe` в Windows);
- `libdynhelper.so` / `dynhelper.dll` — динамическая библиотека helper, которую клиент загружает вручную только на время вызова и сразу выгружает.

## Сборка через терминал

```bash
mkdir build && cd build
qmake ../OS_AKINATOR_CLIENT.pro   # или qmake6, если qmake указывает на Qt 5
make -j"$(nproc)"
```

Результат — `build/bin/akinator-client` и `build/bin/libdynhelper.so`.
Запускать нужно всю папку `bin` целиком (клиенту нужна библиотека рядом).

## Подключение

1. Установите ZeroTier и вступите в сеть сервера (network ID и авторизацию выдаёт хозяин сервера).
2. Задайте адрес сервера переменной окружения `BOGDAN_IP` (ZeroTier-IP сервера); порт — `GAME_SERVER_PORT` (по умолчанию `9999`).
3. Запустите клиент и нажмите «Подключиться». Когда подключились оба игрока, выберите персонажа и играйте.

Адрес сервера читается только из переменной `BOGDAN_IP`; порт — из `GAME_SERVER_PORT`.

## Windows: Qt DLL

Если клиент не стартует из-за отсутствующих Qt-библиотек, в папке с `.exe` выполните:

```bat
windeployqt akinator-client.exe
```

## Возможные проблемы

| Симптом | Решение |
|---|---|
| `Connection refused` | сервер не запущен, неверный ZeroTier-IP/порт |
| Соединение сразу закрывается | лобби рассчитано на 2 игроков, лишнее подключение отбрасывается |
| Не найден `Qt6Widgets.dll` | выполнить `windeployqt akinator-client.exe` |
| Не найден `dynhelper.dll` / `libdynhelper.so` | положить библиотеку рядом с клиентом; без неё используется локальный резервный вариант преобразования ответа |
| Машины не видят друг друга | проверить ZeroTier (`OK`) и `Auth` на my.zerotier.com |

## Сервер

Инструкция по сборке и запуску сервера: https://github.com/6ogdashka/OS_AKINATOR_SERVER
