// Точка входа клиента: настройка стиля/иконки, адрес сервера из окружения, запуск окна.

#include <QApplication>
#include <QDebug>
#include <QFile>
#include <QIcon>
#include <QString>

#include "connection.h"
#include "mainwindow.h"

// Точка входа: стиль, иконка, адрес из BOGDAN_IP и запуск окна.
int main(int argc, char* argv[])
{
    QApplication app(argc, argv);
    QApplication::setApplicationName(QStringLiteral("akinator-client"));
    QApplication::setStyle(QStringLiteral("Fusion"));
    app.setWindowIcon(QIcon(QStringLiteral(":/assets/state_idle.png")));

    // Адрес сервера — только из переменной окружения BOGDAN_IP (поля ввода нет).
    const QString host = qEnvironmentVariable("BOGDAN_IP").trimmed();
    QString warning;
    if (host.isEmpty()) {
        warning = QStringLiteral("BOGDAN_IP не задан. Невозможно подключиться — "
                                 "задайте IP сервера в переменной окружения BOGDAN_IP.");
        qWarning().noquote() << warning;
    }

    // Порт — из GAME_SERVER_PORT (по умолчанию 9999), поля ввода порта нет.
    const QString rawPort = qEnvironmentVariable("GAME_SERVER_PORT", QStringLiteral("9999"));
    bool ok = false;
    int port = rawPort.toInt(&ok);
    if (!ok || port < 1 || port > 65535) {
        qWarning().noquote()
            << QStringLiteral("Некорректный GAME_SERVER_PORT='%1', используется порт 9999").arg(rawPort);
        port = 9999;
    }

    Connection connection;
    MainWindow window(&connection, host, port, warning);

    // Стиль ставим после создания окна: .ui уже проставил динамические свойства role,
    // по которым style.qss выбирает оформление. Иначе стартовая страница полируется
    // раньше и не получает стили по свойствам.
    QFile style(QStringLiteral(":/style.qss"));
    if (style.open(QIODevice::ReadOnly | QIODevice::Text)) {
        app.setStyleSheet(QString::fromUtf8(style.readAll()));
    }
    window.show();
    return app.exec();
}
