# GUI-клиент «Бой Акинаторов» (Qt Widgets).
# Оформление окна и диалогов задаётся в .ui-файлах (Qt Designer).

QT += core network widgets

TEMPLATE = app
TARGET = akinator-client
CONFIG += c++17

# Рядом с исполняемым файлом кладём статическую библиотеку данных.
DESTDIR = $$OUT_PWD/../bin

INCLUDEPATH += \
    $$PWD \
    $$PWD/../protocol \
    $$PWD/../gamedata/include

FORMS += \
    mainwindow.ui \
    pickitemdialog.ui \
    tabledialog.ui

HEADERS += \
    connection.h \
    mainwindow.h

SOURCES += \
    main.cpp \
    connection.cpp \
    mainwindow.cpp

RESOURCES += resources.qrc

LIBS += -L$$OUT_PWD/../bin -lgamecore

unix:!macx {
    LIBS += -ldl
}
