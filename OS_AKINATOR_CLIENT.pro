# Корневой проект клиента «Бой Акинаторов» (qmake).
# Собирает динамическую библиотеку данных gamecore и GUI-клиент akinator-client.

TEMPLATE = subdirs

SUBDIRS = \
    gamedata \
    client

# Клиент линкуется с gamecore, поэтому библиотека должна собраться первой.
client.depends = gamedata
