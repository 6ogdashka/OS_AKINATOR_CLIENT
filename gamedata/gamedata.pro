# Динамическая библиотека данных клиента (имена персонажей и тексты вопросов).
# Как и в прежней CMake-сборке — отдельная SHARED-библиотека gamecore.

TEMPLATE = lib
TARGET = gamecore
CONFIG += shared c++17
CONFIG -= qt

# Общая папка результата: рядом с бинарником клиента.
DESTDIR = $$OUT_PWD/../bin

# Признак «собираем саму библиотеку» для экспорта символов (см. export.h).
DEFINES += GAMECORE_BUILD

INCLUDEPATH += \
    $$PWD/include \
    $$PWD/src

HEADERS += \
    include/gamecore/export.h \
    include/gamecore/gamecore.h \
    src/data.h

SOURCES += \
    src/gamecore.cpp
