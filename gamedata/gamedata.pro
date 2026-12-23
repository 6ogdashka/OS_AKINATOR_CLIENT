# Статическая библиотека данных клиента (имена персонажей и тексты вопросов).

TEMPLATE = lib
TARGET = gamecore
CONFIG += staticlib c++17
CONFIG -= qt

# Общая папка результата: рядом с бинарником клиента.
DESTDIR = $$OUT_PWD/../bin

INCLUDEPATH += \
    $$PWD/include \
    $$PWD/src

HEADERS += \
    include/gamecore/gamecore.h

SOURCES += \
    src/gamecore.cpp
