// Реализация главного окна: экраны, обработка сообщений сервера и диалоги.
// Интерфейс поднимается из mainwindow.ui, диалоги — из pickitemdialog.ui и tabledialog.ui.

#include "mainwindow.h"

#include <QCoreApplication>
#include <QDebug>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFileInfo>
#include <QHash>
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
#include "ui_mainwindow.h"
#include "ui_pickitemdialog.h"
#include "ui_tabledialog.h"

#if defined(_WIN32)
#  ifndef NOMINMAX
#    define NOMINMAX
#  endif
#  include <windows.h>
#  define DYNHELPER_CALL __cdecl
#else
#  include <dlfcn.h>
#  define DYNHELPER_CALL
#endif

namespace {
constexpr int kConnectPage = 0;
constexpr int kSecretPage = 1;
constexpr int kGamePage = 2;
constexpr int kStateImageSide = 200;
constexpr int kConnectImageSide = 340;
constexpr int kSecretImageSide = 96;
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
// Возвращает страницу выбора персонажа в исходное (разблокированное) состояние.
void resetSecretPage(QLineEdit* search, QListWidget* list, QPushButton* confirm)
{
    search->clear();
    search->setEnabled(true);
    list->setEnabled(true);
    confirm->setEnabled(true);
}
// «yes» → «Да», иначе «Нет».
using DynHelperAnswerTextFn = const char* (DYNHELPER_CALL *)(int);

bool callHelperAnswerText(bool isYes, QString* result)
{
#if defined(Q_OS_WIN)
    QString path = QCoreApplication::applicationDirPath() + QStringLiteral("/dynhelper.dll");
#elif defined(Q_OS_MACOS)
    QString path = QCoreApplication::applicationDirPath() + QStringLiteral("/libdynhelper.dylib");
#else
    QString path = QCoreApplication::applicationDirPath() + QStringLiteral("/libdynhelper.so");
    if (!QFileInfo::exists(path)) {
        path = QCoreApplication::applicationDirPath() + QStringLiteral("/libdynhelper.so.1");
    }
#endif
    if (!QFileInfo::exists(path)) {
        qWarning().noquote() << QStringLiteral("Не найдена библиотека dynhelper: %1").arg(path);
        return false;
    }

#if defined(_WIN32)
    HMODULE library = LoadLibraryW(reinterpret_cast<LPCWSTR>(path.utf16()));
    if (!library) {
        qWarning().noquote() << QStringLiteral("Не удалось загрузить dynhelper: %1").arg(path);
        return false;
    }
    DynHelperAnswerTextFn function = reinterpret_cast<DynHelperAnswerTextFn>(
        GetProcAddress(library, "helper_answer_text"));
    bool ok = function != nullptr;
    if (ok) {
        const char* text = function(isYes ? 1 : 0);
        if (text) {
            *result = QString::fromUtf8(text);
        } else {
            ok = false;
        }
    } else {
        qWarning().noquote() << QStringLiteral("В dynhelper нет символа helper_answer_text");
    }
    FreeLibrary(library);
    return ok;
#else
    void* library = dlopen(path.toUtf8().constData(), RTLD_NOW | RTLD_LOCAL);
    if (!library) {
        qWarning().noquote() << QString::fromUtf8(dlerror());
        return false;
    }
    dlerror();
    DynHelperAnswerTextFn function =
        reinterpret_cast<DynHelperAnswerTextFn>(dlsym(library, "helper_answer_text"));
    const char* error = dlerror();
    bool ok = error == nullptr && function != nullptr;
    if (ok) {
        const char* text = function(isYes ? 1 : 0);
        if (text) {
            *result = QString::fromUtf8(text);
        } else {
            ok = false;
        }
    } else {
        qWarning().noquote() << QString::fromUtf8(error ? error : "Символ helper_answer_text не найден");
    }
    dlclose(library);
    return ok;
#endif
}

QString answerText(const QString& answer)
{
    const bool isYes = answer == QStringLiteral("yes");
    QString result;
    if (callHelperAnswerText(isYes, &result)) {
        return result;
    }
    return isYes ? QStringLiteral("Да") : QStringLiteral("Нет");
}

// Имя персонажа по id.
QString characterName(int id)
{
    return QString::fromStdString(gamecore::characterNames()[static_cast<std::size_t>(id)]);
}

// Текст вопроса по id.
QString questionText(int id)
{
    return QString::fromStdString(gamecore::questionTexts()[static_cast<std::size_t>(id)]);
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

// Считает количество видимых (не скрытых) строк списка.
int visibleItemCount(QListWidget* list)
{
    int visible = 0;
    for (int row = 0; row < list->count(); ++row) {
        visible += list->item(row)->isHidden() ? 0 : 1;
    }
    return visible;
}

// Универсальный диалог выбора элемента из списка с поиском (диалог из .ui).
int pickItem(const QString& title, const QString& okText,
             const QList<QPair<QString, int>>& items, QWidget* parent)
{
    if (items.isEmpty()) {
        return -1;
    }
    QDialog dialog(parent);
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
    QObject::connect(ui.search, &QLineEdit::textChanged, &dialog,
            [list = ui.list](const QString& text) { filterList(list, text); });
    QObject::connect(ui.buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
    QObject::connect(ui.buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    QObject::connect(ui.list, &QListWidget::itemDoubleClicked, &dialog,
            [&dialog](QListWidgetItem*) { dialog.accept(); });
    ui.list->setCurrentRow(0);
    if (dialog.exec() != QDialog::Accepted) {
        return -1;
    }
    QListWidgetItem* item = ui.list->currentItem();
    return item ? item->data(Qt::UserRole).toInt() : -1;
}

// Диалог выбора вопроса (исключая уже заданные).
int pickQuestion(const QSet<int>& asked, QWidget* parent)
{
    QList<QPair<QString, int>> items;
    for (int id = 0; id < gamecore::kQuestionCount; ++id) {
        if (!asked.contains(id)) {
            items.append({questionText(id), id});
        }
    }
    return pickItem(QStringLiteral("Задать вопрос"), QStringLiteral("Спросить"), items, parent);
}

// Диалог выбора персонажа для догадки.
int guessCharacter(const QList<int>& characterIds, QWidget* parent)
{
    QList<QPair<QString, int>> items;
    for (int id : characterIds) {
        items.append({characterName(id), id});
    }
    return pickItem(QStringLiteral("Угадать персонажа"), QStringLiteral("Угадать"), items, parent);
}

// Диалог таблицы кандидатов с поиском и ручным удалением (диалог из .ui).
void candidateTable(const QList<int>& characterIds, Connection* connection, QWidget* parent)
{
    QDialog dialog(parent);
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
    QObject::connect(ui.search, &QLineEdit::textChanged, &dialog,
            [list = ui.list, refresh](const QString& text) {
                filterList(list, text);
                refresh();
            });
    QObject::connect(ui.closeButton, &QPushButton::clicked, &dialog, &QDialog::accept);
    QObject::connect(ui.removeButton, &QPushButton::clicked, &dialog, [connection, list = ui.list, refresh] {
        const auto selected = list->selectedItems();
        if (selected.isEmpty()) {
            return;
        }
        QStringList ids;
        for (const QListWidgetItem* item : selected) {
            ids << QString::number(item->data(Qt::UserRole).toInt());
        }
        connection->send(QStringLiteral("REMOVE"), ids);
        for (QListWidgetItem* item : selected) {
            delete list->takeItem(list->row(item));
        }
        refresh();
    });
    dialog.exec();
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

// Загружает статичные картинки-состояния (динамическая ставится в applyState).
void MainWindow::setupStaticImages()
{
    ui->connectImage->setPixmap(loadStatePixmap(QStringLiteral("idle"), kConnectImageSide));
    ui->secretImage->setPixmap(loadStatePixmap(QStringLiteral("think"), kSecretImageSide));
    ui->stateImage->setPixmap(loadStatePixmap(QStringLiteral("idle"), kStateImageSide));
}

// Диспетчер сообщений сервера: по имени команды вызывает нужный обработчик.
void MainWindow::onMessage(const QStringList& parts)
{
    using Handler = void (MainWindow::*)(const QStringList&);
    static const QHash<QString, Handler> handlers{
        {QStringLiteral("WELCOME"), &MainWindow::onWelcome},
        {QStringLiteral("START"), &MainWindow::onStart},
        {QStringLiteral("TURN"), &MainWindow::onTurnChanged},
        {QStringLiteral("ANSWER"), &MainWindow::onAnswer},
        {QStringLiteral("HINTS"), &MainWindow::onHintStatus},
        {QStringLiteral("OPPONENT"), &MainWindow::onOpponentAsked},
        {QStringLiteral("CANDIDATES"), &MainWindow::onCandidates},
        {QStringLiteral("REMOVED"), &MainWindow::onRemoveOk},
        {QStringLiteral("WRONG"), &MainWindow::onGuessResult},
        {QStringLiteral("OVER"), &MainWindow::onMatchOver},
        {QStringLiteral("ERROR"), &MainWindow::onError},
        {QStringLiteral("OPPONENT_LEFT"), &MainWindow::onOpponentDisconnected},
    };
    const auto it = handlers.constFind(parts.value(0));
    if (it != handlers.constEnd()) {
        (this->*it.value())(parts);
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
void MainWindow::onWelcome(const QStringList& parts)
{
    const int player = parts.value(1).toInt();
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
void MainWindow::onStart(const QStringList&)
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
void MainWindow::onTurnChanged(const QStringList& parts)
{
    const int player = parts.value(1).toInt();
    appendLog(player == localPlayer_ ? QStringLiteral("— Ваш ход —")
                                     : QStringLiteral("— Ход соперника —"));
    applyState(player == localPlayer_ ? UiState::MyTurn : UiState::OpponentTurn);
}

// ANSWER: обновляет кандидатов и пишет ответ в журнал.
void MainWindow::onAnswer(const QStringList& parts)
{
    const int questionId = parts.value(1).toInt();
    const QString answer = parts.value(2);
    const int remaining = parts.value(3).toInt();
    const QString hintKind = parts.value(4);
    const double hintMetric = parts.value(5).toDouble();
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
void MainWindow::onHintStatus(const QStringList& parts)
{
    hintsLeftVariance_ = parts.value(1).toInt();
    hintsLeftRandomForest_ = parts.value(2).toInt();
    hintsLeftCatBoost_ = parts.value(3).toInt();
    applyState(state_);
}

// OPPONENT: пишет в журнал вопрос соперника.
void MainWindow::onOpponentAsked(const QStringList& parts)
{
    appendLog(QStringLiteral("Соперник спросил «%1» → %2")
                  .arg(questionText(parts.value(1).toInt()),
                       answerText(parts.value(2))));
}
// CANDIDATES: открывает таблицу или диалог догадки.
void MainWindow::onCandidates(const QStringList& parts)
{
    QList<int> characterIds;
    for (int i = 1; i < parts.size(); ++i) {
        characterIds << parts.value(i).toInt();
    }
    candidatesCount_ = characterIds.size();
    updateCandidatesLabel();
    const PendingRequest pending = pending_;
    pending_ = PendingRequest::None;
    if (pending == PendingRequest::Table) {
        candidateTable(characterIds, connection_, this);
    } else if (pending == PendingRequest::Guess) {
        if (characterIds.isEmpty()) {
            appendLog(QStringLiteral("Список кандидатов пуст — угадывать некого."));
            return;
        }
        const int chosen = guessCharacter(characterIds, this);
        if (chosen >= 0) {
            connection_->send(QStringLiteral("GUESS"), {QString::number(chosen)});
            applyState(UiState::WaitResult);
        }
    }
}

// REMOVED: обновляет счётчик после ручного удаления.
void MainWindow::onRemoveOk(const QStringList& parts)
{
    const int remaining = parts.value(1).toInt();
    candidatesCount_ = remaining;
    updateCandidatesLabel();
    appendLog(QStringLiteral("Убрано вручную, осталось %1 кандидатов").arg(remaining));
}

// WRONG: промах — ход переходит сопернику.
void MainWindow::onGuessResult(const QStringList&)
{
    hintUsedLastTurn_ = false;
    appendLog(QStringLiteral("Неверная догадка — ход переходит к сопернику."));
    applyState(UiState::OpponentTurn);
}

// OVER: объявляет победителя и итог.
void MainWindow::onMatchOver(const QStringList& parts)
{
    const int winner = parts.value(1).toInt();
    const int characterId = parts.value(2).toInt();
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

// ERROR из сообщения сервера: передаёт текст в общий обработчик ошибок.
void MainWindow::onError(const QStringList& parts)
{
    onServerError(parts.mid(1).join(QLatin1Char(' ')));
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
void MainWindow::onOpponentDisconnected(const QStringList& parts)
{
    const QString text = parts.mid(1).join(QLatin1Char(' '));
    appendLog(QStringLiteral("Соперник отключился: %1").arg(text));
    ui->connectStatusLabel->setText(text);
    applyState(UiState::WaitResult);
    ui->statusLabel->setText(QStringLiteral("Противник отключился"));
}
// «Задать вопрос»: выбирает вопрос и отправляет ASK.
void MainWindow::onAskClicked()
{
    if (state_ != UiState::MyTurn) {
        return;
    }
    const int questionId = pickQuestion(askedQuestions_, this);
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

