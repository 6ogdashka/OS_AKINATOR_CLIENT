#pragma once

// Общие хелперы текстового сетевого протокола (используются сервером и клиентом).
// Формат: одна команда — одна строка UTF-8, аргументы через пробел,
// сообщения разделены '\n'. Здесь нет знания о конкретных командах —
// только разбор и сборка строк.

#include <QByteArray>
#include <QString>
#include <QStringList>

namespace proto {
// Верхняя граница буфера приёма (защита от слишком длинных сообщений).
constexpr int kMaxLineBytes = 64 * 1024;

// Извлекает из накопительного буфера все завершённые строки (по '\n').
// Непустые строки возвращаются, «хвост» без '\n' остаётся в буфере
// для склейки со следующим куском данных.
inline QStringList takeLines(QByteArray* buffer)
{
    QStringList lines;
    if (!buffer) {
        return lines;
    }
    int start = 0;
    for (int index; (index = buffer->indexOf('\n', start)) >= 0; start = index + 1) {
        const QString line = QString::fromUtf8(buffer->mid(start, index - start)).trimmed();
        if (!line.isEmpty()) {
            lines << line;
        }
    }
    buffer->remove(0, start);
    return lines;
}

// Разбивает строку на токены по пробелам, отбрасывая пустые токены.
inline QStringList parseLine(const QString& line)
{
    return line.split(QLatin1Char(' '), Qt::SkipEmptyParts);
}

// Читает целое число из токена parts[index].
// Возвращает false, если токена нет или это не число; результат — в *out.
inline bool readInt(const QStringList& parts, int index, int* out)
{
    bool ok = false;
    const int value = (index >= 0 && index < parts.size()) ? parts.at(index).toInt(&ok) : 0;
    if (ok && out) {
        *out = value;
    }
    return ok;
}

// Собирает сообщение из токенов: "a b c\n" в UTF-8.
inline QByteArray makeLine(const QStringList& parts)
{
    return (parts.join(QLatin1Char(' ')) + QLatin1Char('\n')).toUtf8();
}
}
