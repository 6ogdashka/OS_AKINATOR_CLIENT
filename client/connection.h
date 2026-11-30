#pragma once

// Тонкая обёртка над QTcpSocket: подключение к серверу, отправка команд
// и приём строк протокола. Не знает о правилах игры — только транспорт.

#include <QByteArray>
#include <QObject>
#include <QString>
#include <QStringList>
#include <QTcpSocket>

class Connection : public QObject
{
    Q_OBJECT

public:
    // Конструктор: подписывается на сигналы сокета.
    explicit Connection(QObject* parent = nullptr);

    // Начинает подключение к host:port (предыдущее соединение сбрасывается).
    void connectToServer(const QString& host, quint16 port);
    // Аккуратно закрывает соединение, если оно открыто.
    void disconnectFromServer();
    // true, если сокет в состоянии ConnectedState.
    bool isConnected() const;
    // Отправляет команду с аргументами одной строкой (если подключено).
    void send(const QString& command, const QStringList& args = {});

signals:
    void connected();                                  // соединение установлено
    void messageReceived(const QStringList& parts);    // пришла одна строка-команда (токены)
    void errorOccurred(const QString& text);           // ошибка сокета/протокола
    void connectionClosed();                           // соединение закрыто

private:
    void onConnected();        // сокет подключился — переизлучаем сигнал
    void onReadyRead();        // пришли данные — режем на строки и шлём messageReceived
    void onDisconnected();     // сокет отключился — чистим буфер и шлём connectionClosed
    void onSocketError();      // ошибка сокета при отсутствии соединения — отдаём сообщение

    QTcpSocket socket_;        // TCP-сокет до сервера
    QByteArray buffer_;        // буфер неполных строк приёма
};
