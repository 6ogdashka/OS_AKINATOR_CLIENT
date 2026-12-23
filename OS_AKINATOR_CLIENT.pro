# Корневой проект клиента «Бой Акинаторов» (qmake).
# Собирает динамическую библиотеку dynhelper, статическую библиотеку данных gamecore и GUI-клиент.

TEMPLATE = subdirs

SUBDIRS = \
    helper \
    gamedata \
    client

# Клиент линкуется с gamecore, поэтому библиотека должна собраться первой.
client.depends = gamedata helper
