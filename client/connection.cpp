// Реализация сетевого слоя клиента: подключение, отправка команд и приём строк.

#include "connection.h"

#include "protocol.h"

// Конструктор: подписывается на сигналы сокета.
Connection::Connection(QObject* parent)
    : QObject(parent)
{
    connect(&socket_, &QTcpSocket::connected, this, &Connection::onConnected);
    connect(&socket_, &QTcpSocket::readyRead, this, &Connection::onReadyRead);
    connect(&socket_, &QTcpSocket::disconnected, this, &Connection::onDisconnected);
    connect(&socket_, &QTcpSocket::errorOccurred, this, &Connection::onSocketError);
}

// Сбрасывает прошлое соединение и подключается к host:port.
void Connection::connectToServer(const QString& host, quint16 port)
{
    buffer_.clear();
    socket_.abort();
    socket_.connectToHost(host, port);
}

// Закрывает соединение, если оно открыто.
void Connection::disconnectFromServer()
{
    if (socket_.state() != QAbstractSocket::UnconnectedState) socket_.disconnectFromHost();
}

// true, если сокет в состоянии ConnectedState.
bool Connection::isConnected() const { return socket_.state() == QAbstractSocket::ConnectedState; }

// Отправляет команду с аргументами одной строкой (если подключено).
void Connection::send(const QString& command, const QStringList& args)
{
    if (!isConnected()) return;
    QStringList parts{command};
    parts += args;
    socket_.write(proto::makeLine(parts));
    socket_.flush();
}

// Переизлучает сигнал connected().
void Connection::onConnected() { emit connected(); }

// Читает данные, режет на строки и шлёт messageReceived.
void Connection::onReadyRead()
{
    buffer_.append(socket_.readAll());
    if (buffer_.size() > proto::kMaxLineBytes) {
        buffer_.clear();
        emit errorOccurred(QStringLiteral("Сервер прислал слишком длинное сообщение"));
        socket_.abort();
        return;
    }
    for (const QString& line : proto::takeLines(&buffer_)) {
        emit messageReceived(proto::parseLine(line));
    }
}

// Чистит буфер и шлёт connectionClosed.
void Connection::onDisconnected()
{
    buffer_.clear();
    emit connectionClosed();
}

// При отсутствии соединения шлёт ошибку и connectionClosed.
void Connection::onSocketError()
{
    if (socket_.state() != QAbstractSocket::ConnectedState) {
        emit errorOccurred(socket_.errorString());
        emit connectionClosed();
    }
}
