// Реализация главного окна: экраны, обработка сообщений сервера и все диалоги.
// Интерфейс поднимается из mainwindow.ui, диалоги — из dialogs/*.ui.

#include "mainwindow.h"

#include <QDialog>
#include <QDialogButtonBox>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QPixmap>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QStyle>

#include <cstddef>

#include "connection.h"
#include "gamecore/gamecore.h"
#include "protocol.h"
#include "ui_mainwindow.h"
#include "ui_pickitemdialog.h"
#include "ui_tabledialog.h"

namespace {
constexpr int kConnectPage = 0;
constexpr int kSecretPage = 1;
constexpr int kGamePage = 2;
constexpr int kStateImageSide = 264;
constexpr int kConnectImageSide = 190;
constexpr int kSecretImageSide = 132;
// Загружает и масштабирует PNG-состояние из ресурсов.
QPixmap loadStatePixmap(const QString& name, int side)
{
    return QPixmap(QStringLiteral(":/assets/state_%1.png").arg(name))
        .scaled(side, side, Qt::KeepAspectRatio, Qt::SmoothTransformation);
}
// Включает/выключает «красный» стиль метки (пересчёт QSS).
void setErrorStyle(QLabel* label, bool error)
{
    if (label->property("error").toBool() == error) {
        return;
    }
    label->setProperty("error", error);
    label->style()->unpolish(label);
    label->style()->polish(label);
}
// Переводит сырой текст ошибки сокета в понятное сообщение.
QString connectionErrorMessage(const QString& raw, const QString& endpoint)
{
    if (raw.contains(QStringLiteral("refused"), Qt::CaseInsensitive)) {
        return QStringLiteral("Невозможно подключиться к %1 — сервер не принимает подключения. "
                              "Проверьте, что сервер запущен, и что BOGDAN_IP верный.")
            .arg(endpoint);
    }
    if (raw.contains(QStringLiteral("timed out"), Qt::CaseInsensitive)
        || raw.contains(QStringLiteral("unreachable"), Qt::CaseInsensitive)) {
        return QStringLiteral("Невозможно подключиться к %1 — нет ответа. "
                              "Проверьте сеть, ZeroTier и BOGDAN_IP.")
            .arg(endpoint);
    }
    return raw;
}
// Прячет строки списка, не содержащие подстроку поиска.
void filterList(QListWidget* list, const QString& text)
{
    const QString needle = text.trimmed();
    for (int row = 0; row < list->count(); ++row) {
        QListWidgetItem* item = list->item(row);
        item->setHidden(!needle.isEmpty() && !item->text().contains(needle, Qt::CaseInsensitive));
    }
}
// Возвращает страницу выбора персонажа в исходное (разблокированное) состояние.
void resetSecretPage(QLineEdit* search, QListWidget* list, QPushButton* confirm)
{
    search->clear();
    search->setEnabled(true);
    list->setEnabled(true);
    confirm->setEnabled(true);
}
// Считает количество видимых (не скрытых) строк списка.
int visibleItemCount(QListWidget* list)
{
    int visible = 0;
    for (int row = 0; row < list->count(); ++row) {
        visible += list->item(row)->isHidden() ? 0 : 1;
    }
    return visible;
}
} // namespace
// Конструктор: поднимает .ui, подключает сигналы Connection, задаёт адрес/порт.
MainWindow::MainWindow(Connection* connection, const QString& host, int port,
                       const QString& envWarning, QWidget* parent)
    : QMainWindow(parent)
    , ui(new Ui::MainWindow)
    , connection_(connection)
    , host_(host)
    , port_(port)
{
    ui->setupUi(this);
    applyStyleRoles();
    setupStaticImages();

    const QString target = host_.isEmpty()
        ? QStringLiteral("Адрес сервера не задан (переменная BOGDAN_IP)")
        : QStringLiteral("Сервер: %1:%2").arg(host_).arg(port_);
    ui->targetLabel->setText(target);
    if (!envWarning.isEmpty()) {
        ui->connectStatusLabel->setText(envWarning);
    }

    // Заполняем список персонажей (только данные для отображения).
    for (int id = 0; id < gamecore::kCharacterCount; ++id) {
        auto* item = new QListWidgetItem(characterName(id), ui->characterList);
        item->setData(Qt::UserRole, id);
    }

    connect(connection_, &Connection::connected, this, [this]() {
        ui->connectButton->setEnabled(false);
        ui->connectStatusLabel->setText(QStringLiteral("Подключение установлено, ждём приветствия…"));
    });
    connect(connection_, &Connection::messageReceived, this, &MainWindow::onMessage);
    connect(connection_, &Connection::errorOccurred, this, &MainWindow::onServerError);
    connect(connection_, &Connection::connectionClosed, this, &MainWindow::onConnectionClosed);

    connect(ui->connectButton, &QPushButton::clicked, this, &MainWindow::onConnectClicked);
    connect(ui->searchField, &QLineEdit::textChanged, this,
            [this](const QString& text) { filterList(ui->characterList, text); });
    connect(ui->characterList, &QListWidget::itemDoubleClicked, this,
            [this](QListWidgetItem*) { onConfirmSecretClicked(); });
    connect(ui->confirmSecretButton, &QPushButton::clicked, this,
            &MainWindow::onConfirmSecretClicked);
    connect(ui->askButton, &QPushButton::clicked, this, &MainWindow::onAskClicked);
    connect(ui->hintVarianceButton, &QPushButton::clicked, this,
            [this] { requestHint(QStringLiteral("variance")); });
    connect(ui->hintRandomForestButton, &QPushButton::clicked, this,
            [this] { requestHint(QStringLiteral("randomforest")); });
    connect(ui->hintCatBoostButton, &QPushButton::clicked, this,
            [this] { requestHint(QStringLiteral("catboost")); });
    connect(ui->tableButton, &QPushButton::clicked, this,
            [this] { requestCandidates(PendingRequest::Table); });
    connect(ui->guessButton, &QPushButton::clicked, this,
            [this] { requestCandidates(PendingRequest::Guess); });
    connect(ui->rematchButton, &QPushButton::clicked, this, &MainWindow::onRematchClicked);
    connect(ui->leaveButton, &QPushButton::clicked, this, &MainWindow::onLeaveClicked);

    resetGameData();
    applyState(UiState::Disconnected);
}

MainWindow::~MainWindow() { delete ui; }
// QSS-стили выбираются по objectName, но в .ui имена должны быть уникальны,
// поэтому «стилевые роли» (совпадающие с селекторами style.qss) ставим здесь.
void MainWindow::applyStyleRoles()
{
    for (QWidget* page : {ui->connectPage, ui->secretPage, ui->gamePage}) {
        page->setObjectName(QStringLiteral("page"));
    }
    ui->connectCard->setObjectName(QStringLiteral("cardHighlight"));
    ui->avatarCard->setObjectName(QStringLiteral("cardHighlight"));
    ui->secretCard->setObjectName(QStringLiteral("card"));
    ui->actionsCard->setObjectName(QStringLiteral("card"));

    for (QPushButton* button : {ui->connectButton, ui->confirmSecretButton,
                                ui->askButton, ui->rematchButton}) {
        button->setObjectName(QStringLiteral("primaryButton"));
    }
    for (QPushButton* button : {ui->hintVarianceButton, ui->hintRandomForestButton,
                                ui->hintCatBoostButton}) {
        button->setObjectName(QStringLiteral("hintButton"));
    }
    ui->leaveButton->setObjectName(QStringLiteral("dangerButton"));

    for (QLabel* label : {ui->targetLabel, ui->connectStatusLabel, ui->secretStatusLabel}) {
        label->setObjectName(QStringLiteral("mutedLabel"));
    }
    ui->candidatesLabel->setObjectName(QStringLiteral("statLabel"));
    ui->hintsLabel->setObjectName(QStringLiteral("hintStat"));
    ui->logTitle->setObjectName(QStringLiteral("pageSubtitle"));
}

// Загружает статичные картинки-состояния (динамическая ставится в applyState).
void MainWindow::setupStaticImages()
{
    ui->connectImage->setPixmap(loadStatePixmap(QStringLiteral("idle"), kConnectImageSide));
    ui->secretImage->setPixmap(loadStatePixmap(QStringLiteral("think"), kSecretImageSide));
    ui->stateImage->setPixmap(loadStatePixmap(QStringLiteral("idle"), kStateImageSide));
}

// Диспетчер сообщений сервера: разбирает команду и вызывает обработчик.
void MainWindow::onMessage(const QStringList& parts)
{
    if (parts.isEmpty()) {
        return;
    }
    const QString& cmd = parts[0];
    if (cmd == QLatin1String("WELCOME")) {
        onWelcome(parts.value(1).toInt());
    } else if (cmd == QLatin1String("START")) {
        onStart();
    } else if (cmd == QLatin1String("TURN")) {
        onTurnChanged(parts.value(1).toInt());
    } else if (cmd == QLatin1String("ANSWER")) {
        if (parts.size() < 4) {
            appendLog(QStringLiteral("Некорректное сообщение ANSWER"));
        } else {
            onAnswer(parts[1].toInt(), parts[2], parts[3].toInt(), parts.value(4),
                     parts.value(5).toDouble());
        }
    } else if (cmd == QLatin1String("HINTS")) {
        onHintStatus(parts.value(1).toInt(), parts.value(2).toInt(), parts.value(3).toInt());
    } else if (cmd == QLatin1String("OPPONENT") && parts.size() >= 3) {
        onOpponentAsked(parts[1].toInt(), parts[2]);
    } else if (cmd == QLatin1String("CANDIDATES")) {
        QList<int> ids;
        for (int i = 1; i < parts.size(); ++i) {
            ids << parts[i].toInt();
        }
        onCandidates(ids);
    } else if (cmd == QLatin1String("REMOVED")) {
        onRemoveOk(parts.value(1).toInt());
    } else if (cmd == QLatin1String("WRONG")) {
        onGuessResult();
    } else if (cmd == QLatin1String("OVER")) {
        onMatchOver(parts.value(1).toInt(), parts.value(2).toInt());
    } else if (cmd == QLatin1String("ERROR")) {
        onServerError(parts.mid(1).join(QLatin1Char(' ')));
    } else if (cmd == QLatin1String("OPPONENT_LEFT")) {
        onOpponentDisconnected(parts.mid(1).join(QLatin1Char(' ')));
    } else {
        appendLog(QStringLiteral("Неизвестное сообщение сервера: %1").arg(cmd));
    }
}
// Применяет состояние: переключает экран, видимость/доступность кнопок, статус.
void MainWindow::applyState(UiState state)
{
    state_ = state;
    const bool canConnect = state == UiState::Disconnected;
    ui->connectButton->setEnabled(canConnect);
    ui->stack->setCurrentIndex(state == UiState::WaitingOpponent ? kSecretPage
                           : (state == UiState::Disconnected || state == UiState::Connecting)
                               ? kConnectPage
                               : kGamePage);
    const bool myTurn = state == UiState::MyTurn;
    const bool inGame = myTurn || state == UiState::WaitResult || state == UiState::OpponentTurn;
    const bool matchOver = state == UiState::MatchOver;
    const bool showCandidates = myTurn || state == UiState::WaitResult;
    for (QPushButton* button :
         {ui->askButton, ui->hintVarianceButton, ui->hintRandomForestButton,
          ui->hintCatBoostButton}) {
        button->setVisible(inGame);
    }
    ui->tableButton->setVisible(showCandidates);
    ui->guessButton->setVisible(showCandidates);
    ui->rematchButton->setVisible(matchOver);
    ui->leaveButton->setVisible(inGame || matchOver);
    ui->askButton->setEnabled(myTurn);
    ui->tableButton->setEnabled(myTurn);
    ui->guessButton->setEnabled(myTurn);
    const bool hints = myTurn && !hintUsedLastTurn_;
    ui->hintVarianceButton->setEnabled(hints && hintsLeftVariance_ > 0);
    ui->hintRandomForestButton->setEnabled(hints && hintsLeftRandomForest_ > 0);
    ui->hintCatBoostButton->setEnabled(hints && hintsLeftCatBoost_ > 0);
    QString image = QStringLiteral("idle");
    switch (state) {
    case UiState::MyTurn:
        ui->statusLabel->setText(QStringLiteral("Ваш ход"));
        image = QStringLiteral("think");
        break;
    case UiState::WaitResult:
        ui->statusLabel->setText(QStringLiteral("Ожидание ответа…"));
        break;
    case UiState::OpponentTurn:
        ui->statusLabel->setText(QStringLiteral("Ход соперника"));
        break;
    case UiState::MatchOver:
        ui->statusLabel->setText(QStringLiteral("Партия завершена"));
        image = lastMatchWon_ ? QStringLiteral("happy") : QStringLiteral("hard");
        break;
    default:
        ui->statusLabel->clear();
        break;
    }
    setErrorStyle(ui->statusLabel, false);
    updateCandidatesLabel();
    updateHintsLabel();
    ui->stateImage->setPixmap(loadStatePixmap(image, kStateImageSide));
}

// Сбрасывает данные матча (кандидаты, подсказки, журнал).
void MainWindow::resetGameData(bool keepSecret)
{
    askedQuestions_.clear();
    pending_ = PendingRequest::None;
    hintUsedLastTurn_ = false;
    candidatesCount_ = gamecore::kCharacterCount;
    hintsLeftVariance_ = hintsLeftRandomForest_ = hintsLeftCatBoost_ = 1;
    if (!keepSecret) {
        mySecretId_ = -1;
    }
    ui->logText->clear();
    updateMySecretLabel();
}

// Добавляет строку в журнал партии.
void MainWindow::appendLog(const QString& text) { ui->logText->appendPlainText(text); }

// Обновляет счётчик кандидатов.
void MainWindow::updateCandidatesLabel()
{
    ui->candidatesLabel->setText(QStringLiteral("Кандидатов: %1").arg(candidatesCount_));
}

// Обновляет текст остатка подсказок.
void MainWindow::updateHintsLabel()
{
    QString text = QStringLiteral("Подсказки — дисперсия: %1, Random Forest: %2, CatBoost: %3")
                       .arg(hintsLeftVariance_)
                       .arg(hintsLeftRandomForest_)
                       .arg(hintsLeftCatBoost_);
    if (hintUsedLastTurn_) {
        text += QStringLiteral(" · подсказка была в прошлый ход: сначала обычный вопрос");
    }
    ui->hintsLabel->setText(text);
}

// Обновляет подпись «Ваш персонаж».
void MainWindow::updateMySecretLabel()
{
    if (mySecretId_ < 0) {
        ui->mySecretLabel->setText(QStringLiteral("Ваш персонаж: не выбран"));
        return;
    }
    const QString name = characterName(mySecretId_);
    ui->mySecretLabel->setText(QStringLiteral("Ваш персонаж: %1").arg(name));
    ui->mySecretLabel->setToolTip(QStringLiteral("Вы загадали «%1» — соперник задаёт вопросы "
                                                 "про него.").arg(name));
}
// Кнопка «Подключиться»: старт соединения.
void MainWindow::onConnectClicked()
{
    if (host_.isEmpty()) {
        ui->connectStatusLabel->setText(
            QStringLiteral("Невозможно подключиться: не задан BOGDAN_IP. "
                           "Задайте IP сервера в переменной окружения BOGDAN_IP и перезапустите клиент."));
        setErrorStyle(ui->connectStatusLabel, true);
        return;
    }
    ui->connectStatusLabel->setText(QStringLiteral("Подключение к %1:%2…").arg(host_).arg(port_));
    setErrorStyle(ui->connectStatusLabel, false);
    applyState(UiState::Connecting);
    connection_->connectToServer(host_, static_cast<quint16>(port_));
}

// Соединение закрыто: возврат к экрану подключения.
void MainWindow::onConnectionClosed()
{
    if (state_ != UiState::Connecting && state_ != UiState::Disconnected) {
        ui->connectStatusLabel->setText(QStringLiteral("Соединение с сервером закрыто"));
    }
    ui->secretStatusLabel->clear();
    applyState(UiState::Disconnected);
}

// WELCOME: запоминает номер игрока и показывает выбор персонажа.
void MainWindow::onWelcome(int player)
{
    localPlayer_ = player;
    resetGameData();
    resetSecretPage(ui->searchField, ui->characterList, ui->confirmSecretButton);
    ui->characterList->setCurrentRow(0);
    ui->secretStatusLabel->setText(
        QStringLiteral("Вы — игрок %1. Загадайте персонажа для соперника.").arg(player));
    ui->connectStatusLabel->setText(QStringLiteral("Вы — игрок %1").arg(player));
    applyState(UiState::WaitingOpponent);
}

// «Загадать»: отправляет SECRET и блокирует выбор.
void MainWindow::onConfirmSecretClicked()
{
    if (state_ != UiState::WaitingOpponent) {
        return;
    }
    QListWidgetItem* item = ui->characterList->currentItem();
    if (!item || item->isHidden()) {
        ui->secretStatusLabel->setText(QStringLiteral("Выберите персонажа из списка"));
        return;
    }
    const int id = item->data(Qt::UserRole).toInt();
    connection_->send(QStringLiteral("SECRET"), {QString::number(id)});
    mySecretId_ = id;
    updateMySecretLabel();
    ui->confirmSecretButton->setEnabled(false);
    ui->characterList->setEnabled(false);
    ui->searchField->setEnabled(false);
    ui->secretStatusLabel->setText(
        QStringLiteral("Загадан «%1». Ожидание второго игрока…").arg(item->text()));
}

// START: сбрасывает данные, пишет в лог и ждёт хода.
void MainWindow::onStart()
{
    resetGameData(true);
    appendLog(QStringLiteral("Партия начинается."));
    appendLog(QStringLiteral("Вы — игрок %1.").arg(localPlayer_));
    if (mySecretId_ >= 0) {
        appendLog(QStringLiteral("Вы загадали «%1» — соперник угадывает именно его.")
                      .arg(characterName(mySecretId_)));
    }
    applyState(UiState::OpponentTurn);
}

// TURN: переключает состояние «ваш ход»/«ход соперника».
void MainWindow::onTurnChanged(int player)
{
    appendLog(player == localPlayer_ ? QStringLiteral("— Ваш ход —")
                                     : QStringLiteral("— Ход соперника —"));
    applyState(player == localPlayer_ ? UiState::MyTurn : UiState::OpponentTurn);
}

// ANSWER: обновляет кандидатов и пишет ответ в журнал.
void MainWindow::onAnswer(int questionId, const QString& answer, int remaining,
                          const QString& hintKind, double hintMetric)
{
    askedQuestions_.insert(questionId);
    candidatesCount_ = remaining;
    hintUsedLastTurn_ = !hintKind.isEmpty();
    const QString question = questionText(questionId);
    const QString answerValue = answerText(answer);
    if (hintKind.isEmpty()) {
        appendLog(QStringLiteral("Вы спросили «%1» → %2. Осталось %3 кандидатов.")
                      .arg(question, answerValue)
                      .arg(remaining));
    } else {
        appendLog(QStringLiteral("Подсказка «%1» (metric %2): «%3» → %4. Осталось %5. "
                                 "Следующая подсказка — после обычного вопроса.")
                      .arg(hintKind)
                      .arg(hintMetric, 0, 'f', 3)
                      .arg(question, answerValue)
                      .arg(remaining));
    }
    applyState(UiState::OpponentTurn);
}

// HINTS: запоминает остаток подсказок и обновляет кнопки.
void MainWindow::onHintStatus(int variance, int randomForest, int catBoost)
{
    hintsLeftVariance_ = variance;
    hintsLeftRandomForest_ = randomForest;
    hintsLeftCatBoost_ = catBoost;
    applyState(state_);
}

// OPPONENT: пишет в журнал вопрос соперника.
void MainWindow::onOpponentAsked(int questionId, const QString& answer)
{
    appendLog(QStringLiteral("Соперник спросил «%1» → %2")
                  .arg(questionText(questionId), answerText(answer)));
}
// CANDIDATES: открывает таблицу или диалог догадки.
void MainWindow::onCandidates(const QList<int>& characterIds)
{
    candidatesCount_ = characterIds.size();
    updateCandidatesLabel();
    const PendingRequest pending = pending_;
    pending_ = PendingRequest::None;
    if (pending == PendingRequest::Table) {
        openTableDialog(characterIds);
    } else if (pending == PendingRequest::Guess) {
        const int chosen = guessDialog(characterIds);
        if (chosen >= 0) {
            connection_->send(QStringLiteral("GUESS"), {QString::number(chosen)});
            applyState(UiState::WaitResult);
        }
    }
}

// REMOVED: обновляет счётчик после ручного удаления.
void MainWindow::onRemoveOk(int remaining)
{
    candidatesCount_ = remaining;
    updateCandidatesLabel();
    appendLog(QStringLiteral("Убрано вручную, осталось %1 кандидатов").arg(remaining));
}

// WRONG: промах — ход переходит сопернику.
void MainWindow::onGuessResult()
{
    hintUsedLastTurn_ = false;
    appendLog(QStringLiteral("Неверная догадка — ход переходит к сопернику."));
    applyState(UiState::OpponentTurn);
}

// OVER: объявляет победителя и итог.
void MainWindow::onMatchOver(int winner, int characterId)
{
    const bool won = winner == localPlayer_;
    lastMatchWon_ = won;
    const QString character = characterName(characterId);
    appendLog(won ? QStringLiteral("Победа! Соперник загадал «%1».").arg(character)
                  : QStringLiteral("Поражение: соперник угадал «%1».").arg(character));
    applyState(UiState::MatchOver);
    ui->statusLabel->setText(
        won ? QStringLiteral("Вы победили! Соперник загадал «%1»").arg(character)
            : QStringLiteral("Вы проиграли. Соперник угадал «%1»").arg(character));
}

// ERROR: показывает ошибку (соединения или игровую).
void MainWindow::onServerError(const QString& text)
{
    appendLog(QStringLiteral("Ошибка: %1").arg(text));
    if (state_ == UiState::Disconnected || state_ == UiState::Connecting) {
        const QString endpoint = QStringLiteral("%1:%2").arg(host_).arg(port_);
        ui->connectStatusLabel->setText(connectionErrorMessage(text, endpoint));
        setErrorStyle(ui->connectStatusLabel, true);
        return;
    }
    pending_ = PendingRequest::None;
    if (state_ == UiState::WaitResult) {
        applyState(UiState::MyTurn);
    }
    ui->statusLabel->setText(QStringLiteral("Ошибка: %1").arg(text));
    setErrorStyle(ui->statusLabel, true);
}

// OPPONENT_LEFT: сообщает, что соперник отключился.
void MainWindow::onOpponentDisconnected(const QString& text)
{
    appendLog(QStringLiteral("Соперник отключился: %1").arg(text));
    ui->connectStatusLabel->setText(text);
    applyState(UiState::WaitResult);
    ui->statusLabel->setText(QStringLiteral("Противник отключился"));
}
// Универсальный диалог выбора элемента из списка с поиском (диалог из .ui).
int MainWindow::pickItemDialog(const QString& title, const QString& okText,
                               const QList<QPair<QString, int>>& items)
{
    if (items.isEmpty()) {
        return -1;
    }
    QDialog dialog(this);
    Ui::PickItemDialog ui;
    ui.setupUi(&dialog);
    dialog.setWindowTitle(title);
    dialog.resize(440, 520);
    for (const auto& [text, id] : items) {
        auto* item = new QListWidgetItem(text, ui.list);
        item->setData(Qt::UserRole, id);
    }
    ui.buttons->button(QDialogButtonBox::Ok)->setText(okText);
    ui.buttons->button(QDialogButtonBox::Cancel)->setText(QStringLiteral("Отмена"));
    connect(ui.search, &QLineEdit::textChanged, &dialog,
            [list = ui.list](const QString& text) { filterList(list, text); });
    connect(ui.buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
    connect(ui.buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    connect(ui.list, &QListWidget::itemDoubleClicked, &dialog,
            [&dialog](QListWidgetItem*) { dialog.accept(); });
    ui.list->setCurrentRow(0);
    if (dialog.exec() != QDialog::Accepted) {
        return -1;
    }
    QListWidgetItem* item = ui.list->currentItem();
    return item ? item->data(Qt::UserRole).toInt() : -1;
}

// Диалог выбора вопроса (исключая уже заданные).
int MainWindow::askQuestionDialog()
{
    QList<QPair<QString, int>> items;
    for (int id = 0; id < gamecore::kQuestionCount; ++id) {
        if (!askedQuestions_.contains(id)) {
            items.append({questionText(id), id});
        }
    }
    return pickItemDialog(QStringLiteral("Задать вопрос"), QStringLiteral("Спросить"), items);
}

// Диалог выбора персонажа для догадки.
int MainWindow::guessDialog(const QList<int>& characterIds)
{
    QList<QPair<QString, int>> items;
    for (int id : characterIds) {
        items.append({characterName(id), id});
    }
    if (items.isEmpty()) {
        appendLog(QStringLiteral("Список кандидатов пуст — угадывать некого."));
        return -1;
    }
    return pickItemDialog(QStringLiteral("Угадать персонажа"), QStringLiteral("Угадать"), items);
}
// Диалог таблицы кандидатов с поиском и ручным удалением (диалог из .ui).
void MainWindow::openTableDialog(const QList<int>& characterIds)
{
    QDialog dialog(this);
    Ui::TableDialog ui;
    ui.setupUi(&dialog);
    dialog.setWindowTitle(QStringLiteral("Таблица кандидатов"));
    dialog.resize(440, 540);
    ui.countLabel->setText(QStringLiteral("Кандидатов: %1").arg(characterIds.size()));
    for (int id : characterIds) {
        auto* item = new QListWidgetItem(characterName(id), ui.list);
        item->setData(Qt::UserRole, id);
    }
    const auto refresh = [label = ui.countLabel, list = ui.list] {
        label->setText(QStringLiteral("Кандидатов: %1").arg(visibleItemCount(list)));
    };
    connect(ui.search, &QLineEdit::textChanged, &dialog,
            [list = ui.list, refresh](const QString& text) {
                filterList(list, text);
                refresh();
            });
    connect(ui.closeButton, &QPushButton::clicked, &dialog, &QDialog::accept);
    connect(ui.removeButton, &QPushButton::clicked, this, [this, list = ui.list, refresh] {
        const auto selected = list->selectedItems();
        if (selected.isEmpty()) {
            return;
        }
        QStringList ids;
        for (const QListWidgetItem* item : selected) {
            ids << QString::number(item->data(Qt::UserRole).toInt());
        }
        connection_->send(QStringLiteral("REMOVE"), ids);
        for (QListWidgetItem* item : selected) {
            delete list->takeItem(list->row(item));
        }
        refresh();
    });
    dialog.exec();
}

// «Задать вопрос»: выбирает вопрос и отправляет ASK.
void MainWindow::onAskClicked()
{
    if (state_ != UiState::MyTurn) {
        return;
    }
    const int questionId = askQuestionDialog();
    if (questionId < 0) {
        return;
    }
    connection_->send(QStringLiteral("ASK"), {QString::number(questionId)});
    applyState(UiState::WaitResult);
}

// Отправляет HINT и ждёт ответ.
void MainWindow::requestHint(const QString& kind)
{
    if (state_ != UiState::MyTurn) {
        return;
    }
    connection_->send(QStringLiteral("HINT"), {kind});
    applyState(UiState::WaitResult);
}

// Отправляет TABLE и запоминает, что открыть по ответу.
void MainWindow::requestCandidates(PendingRequest pending)
{
    if (state_ != UiState::MyTurn) {
        return;
    }
    pending_ = pending;
    connection_->send(QStringLiteral("TABLE"));
}

// «Реванш»: отправляет REMATCH и возвращает к выбору персонажа.
void MainWindow::onRematchClicked()
{
    connection_->send(QStringLiteral("REMATCH"));
    resetGameData();
    resetSecretPage(ui->searchField, ui->characterList, ui->confirmSecretButton);
    ui->secretStatusLabel->setText(QStringLiteral("Загадайте персонажа для реванша."));
    applyState(UiState::WaitingOpponent);
}

// «Выход»: отправляет LEAVE, отключается, возвращает к экрану подключения.
void MainWindow::onLeaveClicked()
{
    connection_->send(QStringLiteral("LEAVE"));
    connection_->disconnectFromServer();
    ui->connectStatusLabel->setText(QStringLiteral("Вы вышли из игры"));
    applyState(UiState::Disconnected);
}

// Имя персонажа по id (или «#id» при выходе за границы).
QString MainWindow::characterName(int id)
{
    if (id < 0 || id >= gamecore::kCharacterCount) return QStringLiteral("#%1").arg(id);
    return QString::fromStdString(gamecore::characterNames()[static_cast<std::size_t>(id)]);
}

// Текст вопроса по id (или «#id»).
QString MainWindow::questionText(int id)
{
    if (id < 0 || id >= gamecore::kQuestionCount) return QStringLiteral("#%1").arg(id);
    return QString::fromStdString(gamecore::questionTexts()[static_cast<std::size_t>(id)]);
}

// «yes» → «Да», иначе «Нет».
QString MainWindow::answerText(const QString& answer)
{
    return answer == QStringLiteral("yes") ? QStringLiteral("Да") : QStringLiteral("Нет");
}







