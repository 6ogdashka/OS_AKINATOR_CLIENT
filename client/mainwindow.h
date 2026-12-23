#pragma once

// Главное окно клиента: три экрана (подключение, выбор персонажа, игра)
// и обработка сообщений сервера.
// Оформление окна задаётся в mainwindow.ui, диалоги — в mainwindow.cpp и pickitemdialog.ui/tabledialog.ui.
// Логика игры — на сервере; окно лишь отображает состояние и шлёт команды.

#include <QMainWindow>
#include <QSet>
#include <QString>
#include <QStringList>

class Connection;

namespace Ui {
class MainWindow;
}

class MainWindow : public QMainWindow
{
    Q_OBJECT
public:
    // Создаёт окно: поднимает .ui, подписывается на сигналы Connection,
    // берёт адрес/порт из окружения и показывает предупреждение, если не заданы.
    explicit MainWindow(Connection* connection, const QString& host, int port,
                        const QString& envWarning, QWidget* parent = nullptr);
    ~MainWindow() override;
private slots:
    void onConnectClicked();                   // кнопка «Подключиться»: старт соединения
    void onConnectionClosed();                 // соединение закрыто: возврат к экрану подключения
    void onMessage(const QStringList& parts);  // диспетчер сообщений сервера
    void onConfirmSecretClicked();             // «Загадать»: отправить SECRET
    void onAskClicked();                       // «Задать вопрос»: диалог вопроса + ASK
    void onRematchClicked();                   // «Реванш»: REMATCH и возврат к выбору персонажа
    void onLeaveClicked();                     // «Выход»: LEAVE и отключение

private:
    // Экран/фаза интерфейса.
    enum class UiState { Disconnected, Connecting, WaitingOpponent, MyTurn, WaitResult,
                         OpponentTurn, MatchOver };
    // Какой диалог открыть, когда придёт ответ на TABLE.
    enum class PendingRequest { None, Table, Guess };
    void setupStaticImages();                  // загрузить статичные картинки-состояния
    void applyState(UiState state);            // переключить экран и доступность кнопок
    void resetGameData(bool keepSecret = false); // очистить состояние матча
    void appendLog(const QString& text);       // дописать строку в журнал партии
    void updateCandidatesLabel();              // обновить счётчик кандидатов
    void updateHintsLabel();                   // обновить остаток подсказок
    void updateMySecretLabel();                // обновить подпись «Ваш персонаж»
    void onWelcome(const QStringList& parts);      // WELCOME: запомнить номер игрока
    void onStart(const QStringList& parts);        // START: старт партии, сброс и запись в лог
    void onTurnChanged(const QStringList& parts);  // TURN: чей ход — переключить состояние
    void onAnswer(const QStringList& parts);       // ANSWER: лог ответа
    void onHintStatus(const QStringList& parts);   // HINTS: остаток подсказок
    void onOpponentAsked(const QStringList& parts); // OPPONENT: лог вопроса соперника
    void onCandidates(const QStringList& parts);   // CANDIDATES: таблица или диалог догадки
    void onRemoveOk(const QStringList& parts);     // REMOVED: обновить счётчик и лог
    void onGuessResult(const QStringList& parts);  // WRONG: промах, ход перешёл сопернику
    void onMatchOver(const QStringList& parts);    // OVER: итог партии
    void onError(const QStringList& parts);        // ERROR: показать ошибку из сообщения
    void onServerError(const QString& text);       // ошибка соединения или сервера
    void onOpponentDisconnected(const QStringList& parts); // OPPONENT_LEFT: соперник ушёл
    void requestCandidates(PendingRequest pending);   // запросить список кандидатов (TABLE)
    void requestHint(const QString& kind);            // запросить подсказку (HINT)

    Ui::MainWindow* ui = nullptr;              // сгенерированный из mainwindow.ui интерфейс

    // --- Подключение ---
    Connection* connection_ = nullptr;            // сетевой слой (сигналы/команды)
    QString host_;                                // адрес сервера из BOGDAN_IP
    int port_ = 9999;                             // порт сервера (из GAME_SERVER_PORT)

    // --- Состояние ---
    UiState state_ = UiState::Disconnected;       // текущий экран/фаза
    PendingRequest pending_ = PendingRequest::None; // ожидаемый ответ на TABLE
    int localPlayer_ = 0;                         // номер игрока (1 или 2)
    int mySecretId_ = -1;                         // загаданный персонаж (-1 = не выбран)
    bool hintUsedLastTurn_ = false;               // была ли подсказка в прошлый ход
    bool lastMatchWon_ = false;                   // выиграна ли последняя партия
    int candidatesCount_ = 0;                     // сколько кандидатов осталось
    QSet<int> askedQuestions_;                    // уже заданные вопросы (для диалога)
    int hintsLeftVariance_ = 0;                   // остаток подсказок «дисперсия»
    int hintsLeftRandomForest_ = 0;               // остаток подсказок Random Forest
    int hintsLeftCatBoost_ = 0;                   // остаток подсказок CatBoost
};
