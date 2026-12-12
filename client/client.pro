# GUI-клиент «Бой Акинаторов» (Qt Widgets).
# Оформление окна и диалогов задаётся в .ui-файлах (Qt Designer).

QT += core network widgets

TEMPLATE = app
TARGET = akinator-client
CONFIG += c++17

# Рядом с исполняемым файлом кладём libgamecore.
DESTDIR = $$OUT_PWD/../bin

INCLUDEPATH += \
    $$PWD \
    $$PWD/../protocol \
    $$PWD/../gamedata/include

FORMS += \
    mainwindow.ui \
    dialogs/pickitemdialog.ui \
    dialogs/tabledialog.ui

HEADERS += \
    connection.h \
    mainwindow.h

SOURCES += \
    main.cpp \
    connection.cpp \
    mainwindow.cpp

RESOURCES += resources.qrc

LIBS += -L$$OUT_PWD/../bin -lgamecore

# Исполняемый файл ищет libgamecore рядом с собой ($ORIGIN / @loader_path).
unix:!macx {
    QMAKE_LFLAGS += -Wl,-rpath,\'\$$ORIGIN\'
}
macx {
    QMAKE_LFLAGS += -Wl,-rpath,\'@loader_path\'
}
