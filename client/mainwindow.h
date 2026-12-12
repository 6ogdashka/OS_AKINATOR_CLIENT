#pragma once

// Главное окно клиента: три экрана (подключение, выбор персонажа, игра),
// обработка сообщений сервера и диалоги (вопрос, таблица, догадка).
// Оформление окна задаётся в mainwindow.ui, диалоги — в dialogs/*.ui.
// Логика игры — на сервере; окно лишь отображает состояние и шлёт команды.

#include <QList>
#include <QMainWindow>
#include <QPair>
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
    void applyStyleRoles();                    // проставить objectName-«роли» для QSS
    void setupStaticImages();                  // загрузить статичные картинки-состояния
    void applyState(UiState state);            // переключить экран и доступность кнопок
    void resetGameData(bool keepSecret = false); // очистить состояние матча
    void appendLog(const QString& text);       // дописать строку в журнал партии
    void updateCandidatesLabel();              // обновить счётчик кандидатов
    void updateHintsLabel();                   // обновить остаток подсказок
    void updateMySecretLabel();                // обновить подпись «Ваш персонаж»
    void onWelcome(int player);                // WELCOME: запомнить номер игрока
    void onStart();                            // START: старт партии, сброс и запись в лог
    void onTurnChanged(int player);            // TURN: чей ход — переключить состояние
    void onAnswer(int questionId, const QString& answer, int remaining,
                  const QString& hintKind, double hintMetric); // ANSWER: лог ответа
    void onHintStatus(int variance, int randomForest, int catBoost); // HINTS: остаток подсказок
    void onOpponentAsked(int questionId, const QString& answer);     // OPPONENT: лог вопроса соперника
    void onCandidates(const QList<int>& characterIds); // CANDIDATES: таблица или диалог догадки
    void onRemoveOk(int remaining);            // REMOVED: обновить счётчик и лог
    void onGuessResult();                      // WRONG: промах, ход перешёл сопернику
    void onMatchOver(int winner, int characterId);    // OVER: итог партии
    void onServerError(const QString& text);          // ERROR: показать ошибку
    void onOpponentDisconnected(const QString& text); // OPPONENT_LEFT: соперник ушёл
    void requestCandidates(PendingRequest pending);   // запросить список кандидатов (TABLE)
    void requestHint(const QString& kind);            // запросить подсказку (HINT)
    int pickItemDialog(const QString& title, const QString& okText,
                       const QList<QPair<QString, int>>& items); // универсальный выбор из списка
    int askQuestionDialog();                   // диалог выбора вопроса (исключая заданные)
    void openTableDialog(const QList<int>& characterIds); // таблица кандидатов (с ручным удалением)
    int guessDialog(const QList<int>& characterIds);      // выбор персонажа для догадки
    static QString characterName(int id);      // имя персонажа по id (или «#id»)
    static QString questionText(int id);       // текст вопроса по id (или «#id»)
    static QString answerText(const QString& answer); // "yes" → «Да», иначе «Нет»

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
