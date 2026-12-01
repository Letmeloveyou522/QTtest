#include "MainWindow.h"
#include "AccountDialog.h"
#include "PinDialog.h"

#include <QAbstractButton>
#include <QFormLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QRegularExpressionValidator>
#include <QSpinBox>
#include <QSplitter>
#include <QStatusBar>
#include <QTableWidget>
#include <QVBoxLayout>

// 참고: 다이얼로그는 exec() 대신 open() + 시그널로 띄운다.
// WebAssembly 빌드에서는 exec()처럼 이벤트 루프를 멈추는 호출이 제대로 동작하지 않기 때문.

namespace {

QTableWidgetItem *cell(const QString &text, Qt::Alignment align = Qt::AlignLeft | Qt::AlignVCenter)
{
    auto *item = new QTableWidgetItem(text);
    item->setTextAlignment(align);
    return item;
}

const Qt::Alignment kRight = Qt::AlignRight | Qt::AlignVCenter;

} // namespace

MainWindow::MainWindow(BankService &service, const QString &storageInfo, QWidget *parent)
    : QMainWindow(parent)
    , m_service(service)
{
    setWindowTitle(tr("간편 계좌 관리"));
    resize(1150, 800);
    buildUi();
    statusBar()->addPermanentWidget(new QLabel(tr("저장소: %1").arg(storageInfo)));
    reloadAccounts();
}

void MainWindow::showBanner(const QString &text)
{
    m_banner->setText(text);
    m_banner->setVisible(!text.isEmpty());
}

// ============================== UI 구성 ==============================

void MainWindow::buildUi()
{
    auto *central = new QWidget(this);
    auto *root = new QVBoxLayout(central);

    // ---- 안내 배너 ----
    m_banner = new QLabel(central);
    m_banner->setWordWrap(true);
    m_banner->setStyleSheet(QStringLiteral(
        "background:#fff6d6; color:#5a4500; padding:8px; border-radius:4px;"));
    m_banner->hide();
    root->addWidget(m_banner);

    // ---- 상단: 검색 + 개설 ----
    auto *top = new QHBoxLayout;
    m_searchEdit = new QLineEdit(central);
    m_searchEdit->setPlaceholderText(tr("이름, 계좌번호, 연락처로 검색"));
    m_searchEdit->setClearButtonEnabled(true);
    auto *searchBtn = new QPushButton(tr("검색"), central);
    auto *allBtn = new QPushButton(tr("전체 보기"), central);
    auto *createBtn = new QPushButton(tr("+ 새 계좌 개설"), central);
    createBtn->setDefault(false);
    top->addWidget(m_searchEdit, 1);
    top->addWidget(searchBtn);
    top->addWidget(allBtn);
    top->addSpacing(16);
    top->addWidget(createBtn);
    root->addLayout(top);

    connect(searchBtn, &QPushButton::clicked, this, &MainWindow::onSearch);
    connect(m_searchEdit, &QLineEdit::returnPressed, this, &MainWindow::onSearch);
    connect(allBtn, &QPushButton::clicked, this, &MainWindow::onShowAll);
    connect(createBtn, &QPushButton::clicked, this, &MainWindow::onCreateAccount);

    auto *splitter = new QSplitter(Qt::Horizontal, central);

    // ---- 왼쪽: 계좌 목록 ----
    m_accountTable = new QTableWidget(0, 5, splitter);
    m_accountTable->setHorizontalHeaderLabels({tr("계좌번호"), tr("예금주"), tr("연락처"), tr("잔액"), tr("상태")});
    m_accountTable->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_accountTable->setSelectionMode(QAbstractItemView::SingleSelection);
    m_accountTable->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_accountTable->verticalHeader()->hide();
    m_accountTable->horizontalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
    m_accountTable->horizontalHeader()->setStretchLastSection(true);
    connect(m_accountTable, &QTableWidget::itemSelectionChanged, this, &MainWindow::onSelectionChanged);

    // ---- 오른쪽: 상세 ----
    auto *right = new QWidget(splitter);
    auto *rightLayout = new QVBoxLayout(right);
    rightLayout->setContentsMargins(0, 0, 0, 0);

    // 계좌 정보
    auto *infoBox = new QGroupBox(tr("계좌 정보"), right);
    auto *infoForm = new QFormLayout;
    m_numberLabel = new QLabel(QStringLiteral("-"));
    m_ownerLabel = new QLabel(QStringLiteral("-"));
    m_phoneLabel = new QLabel(QStringLiteral("-"));
    m_balanceLabel = new QLabel(QStringLiteral("-"));
    m_balanceLabel->setStyleSheet(QStringLiteral("font-size:18px; font-weight:bold;"));
    m_statusLabel = new QLabel(QStringLiteral("-"));
    m_createdLabel = new QLabel(QStringLiteral("-"));
    for (QLabel *l : {m_numberLabel, m_ownerLabel, m_phoneLabel, m_createdLabel})
        l->setTextInteractionFlags(Qt::TextSelectableByMouse);
    infoForm->addRow(tr("계좌번호"), m_numberLabel);
    infoForm->addRow(tr("예금주"), m_ownerLabel);
    infoForm->addRow(tr("연락처"), m_phoneLabel);
    infoForm->addRow(tr("잔액"), m_balanceLabel);
    infoForm->addRow(tr("상태"), m_statusLabel);
    infoForm->addRow(tr("개설일"), m_createdLabel);

    auto *infoButtons = new QHBoxLayout;
    m_editBtn = new QPushButton(tr("정보 수정"));
    m_pinBtn = new QPushButton(tr("PIN 변경"));
    m_unlockBtn = new QPushButton(tr("잠금 해제"));
    m_closeBtn = new QPushButton(tr("계좌 해지"));
    m_closeBtn->setStyleSheet(QStringLiteral("QPushButton:enabled { color:#d64545; }"));
    for (QPushButton *b : {m_editBtn, m_pinBtn, m_unlockBtn, m_closeBtn})
        infoButtons->addWidget(b);
    connect(m_editBtn, &QPushButton::clicked, this, &MainWindow::onEditAccount);
    connect(m_pinBtn, &QPushButton::clicked, this, &MainWindow::onChangePin);
    connect(m_unlockBtn, &QPushButton::clicked, this, &MainWindow::onUnlock);
    connect(m_closeBtn, &QPushButton::clicked, this, &MainWindow::onCloseAccount);

    auto *infoLayout = new QVBoxLayout(infoBox);
    infoLayout->addLayout(infoForm);
    infoLayout->addLayout(infoButtons);
    rightLayout->addWidget(infoBox);

    // 거래
    auto *txBox = new QGroupBox(tr("거래"), right);
    auto *txForm = new QFormLayout;
    m_amount = new QSpinBox;
    m_amount->setRange(0, static_cast<int>(BankService::kMaxAmountPerTx));
    m_amount->setSingleStep(10000);
    m_amount->setSuffix(tr(" 원"));
    m_amount->setGroupSeparatorShown(true);
    m_memo = new QLineEdit;
    m_memo->setMaxLength(50);
    m_memo->setPlaceholderText(tr("선택 입력 (50자 이내)"));
    m_target = new QLineEdit;
    m_target->setPlaceholderText(tr("송금할 때만 입력 (예: 110-123-456789)"));
    m_pin = new QLineEdit;
    m_pin->setEchoMode(QLineEdit::Password);
    m_pin->setMaxLength(4);
    m_pin->setPlaceholderText(tr("출금·송금 시 필요"));
    m_pin->setValidator(new QRegularExpressionValidator(QRegularExpression(QStringLiteral("\\d{0,4}")), m_pin));
    txForm->addRow(tr("금액"), m_amount);
    txForm->addRow(tr("메모"), m_memo);
    txForm->addRow(tr("받는 계좌"), m_target);
    txForm->addRow(tr("PIN"), m_pin);

    auto *txButtons = new QHBoxLayout;
    m_depositBtn = new QPushButton(tr("입금"));
    m_withdrawBtn = new QPushButton(tr("출금"));
    m_transferBtn = new QPushButton(tr("송금"));
    for (QPushButton *b : {m_depositBtn, m_withdrawBtn, m_transferBtn})
        txButtons->addWidget(b);
    connect(m_depositBtn, &QPushButton::clicked, this, &MainWindow::onDeposit);
    connect(m_withdrawBtn, &QPushButton::clicked, this, &MainWindow::onWithdraw);
    connect(m_transferBtn, &QPushButton::clicked, this, &MainWindow::onTransfer);

    m_resultLabel = new QLabel;
    m_resultLabel->setWordWrap(true);

    auto *txLayout = new QVBoxLayout(txBox);
    txLayout->addLayout(txForm);
    txLayout->addLayout(txButtons);
    txLayout->addWidget(m_resultLabel);
    rightLayout->addWidget(txBox);

    // 거래 내역
    auto *historyBox = new QGroupBox(tr("거래 내역 (최신순)"), right);
    m_historyTable = new QTableWidget(0, 6);
    m_historyTable->setHorizontalHeaderLabels(
        {tr("일시"), tr("구분"), tr("금액"), tr("거래 후 잔액"), tr("상대 계좌"), tr("메모")});
    m_historyTable->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_historyTable->setSelectionMode(QAbstractItemView::NoSelection);
    m_historyTable->verticalHeader()->hide();
    m_historyTable->horizontalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
    m_historyTable->horizontalHeader()->setStretchLastSection(true);
    auto *historyLayout = new QVBoxLayout(historyBox);
    historyLayout->addWidget(m_historyTable);
    rightLayout->addWidget(historyBox, 1);

    splitter->addWidget(m_accountTable);
    splitter->addWidget(right);
    splitter->setStretchFactor(0, 1);
    splitter->setStretchFactor(1, 1);
    root->addWidget(splitter, 1);

    setCentralWidget(central);
    refreshDetail();
}

// ============================== 화면 갱신 ==============================

void MainWindow::reloadAccounts(int selectId)
{
    const QList<Account> accounts = m_service.search(m_searchEdit->text());

    m_accountTable->blockSignals(true);
    m_accountTable->setRowCount(0);
    int rowToSelect = -1;
    for (const Account &a : accounts) {
        const int row = m_accountTable->rowCount();
        m_accountTable->insertRow(row);
        auto *numberItem = cell(a.accountNumber);
        numberItem->setData(Qt::UserRole, a.id);  // 행에 계좌 ID를 숨겨서 저장
        m_accountTable->setItem(row, 0, numberItem);
        m_accountTable->setItem(row, 1, cell(a.ownerName));
        m_accountTable->setItem(row, 2, cell(a.phone));
        m_accountTable->setItem(row, 3, cell(BankService::formatWon(a.balance), kRight));
        m_accountTable->setItem(row, 4, cell(a.locked ? tr("잠김") : tr("정상")));
        if (a.locked)
            m_accountTable->item(row, 4)->setForeground(QColor(0xd6, 0x45, 0x45));
        if (a.id == selectId)
            rowToSelect = row;
    }
    // 프로그램이 다시 선택하는 것은 사용자의 선택 변경이 아니므로 시그널을 막은 채로 처리
    if (rowToSelect >= 0)
        m_accountTable->selectRow(rowToSelect);
    else
        m_accountTable->clearSelection();
    m_accountTable->blockSignals(false);

    statusBar()->showMessage(tr("계좌 %1건").arg(accounts.size()));
    refreshDetail();
}

int MainWindow::selectedAccountId() const
{
    const auto rows = m_accountTable->selectionModel()->selectedRows();
    if (rows.isEmpty())
        return -1;
    return m_accountTable->item(rows.first().row(), 0)->data(Qt::UserRole).toInt();
}

void MainWindow::refreshDetail()
{
    const int id = selectedAccountId();
    const auto acc = id >= 0 ? m_service.account(id) : std::nullopt;
    const bool has = acc.has_value();

    for (QWidget *w : std::initializer_list<QWidget *>{
             m_editBtn, m_pinBtn, m_closeBtn, m_amount, m_memo, m_target, m_pin,
             m_depositBtn, m_withdrawBtn, m_transferBtn})
        w->setEnabled(has);
    m_unlockBtn->setEnabled(has && acc->locked);

    m_historyTable->setRowCount(0);
    if (!has) {
        for (QLabel *l : {m_numberLabel, m_ownerLabel, m_phoneLabel, m_balanceLabel, m_statusLabel, m_createdLabel})
            l->setText(QStringLiteral("-"));
        return;
    }

    m_numberLabel->setText(acc->accountNumber);
    m_ownerLabel->setText(acc->ownerName);
    m_phoneLabel->setText(acc->phone);
    m_balanceLabel->setText(BankService::formatWon(acc->balance));
    m_statusLabel->setText(acc->locked
                               ? tr("<span style='color:#d64545'>잠김 (PIN %1회 오류)</span>").arg(acc->failedPinCount)
                               : tr("정상"));
    m_createdLabel->setText(acc->createdAt.toString(QStringLiteral("yyyy-MM-dd HH:mm")));

    for (const Transaction &t : m_service.history(id)) {
        const int row = m_historyTable->rowCount();
        m_historyTable->insertRow(row);
        const bool incoming = (t.type == TxType::Deposit || t.type == TxType::TransferIn);
        m_historyTable->setItem(row, 0, cell(t.timestamp.toString(QStringLiteral("yyyy-MM-dd HH:mm:ss"))));
        m_historyTable->setItem(row, 1, cell(txTypeLabel(t.type)));
        auto *amountItem = cell((incoming ? QStringLiteral("+") : QStringLiteral("-")) + BankService::formatWon(t.amount), kRight);
        amountItem->setForeground(incoming ? QColor(0x1f, 0x8a, 0x4c) : QColor(0xd6, 0x45, 0x45));
        m_historyTable->setItem(row, 2, amountItem);
        m_historyTable->setItem(row, 3, cell(BankService::formatWon(t.balanceAfter), kRight));
        m_historyTable->setItem(row, 4, cell(t.counterparty));
        m_historyTable->setItem(row, 5, cell(t.memo));
    }
}

void MainWindow::showResult(const Result &r)
{
    m_resultLabel->setStyleSheet(r.ok ? QStringLiteral("color:#1f8a4c;") : QStringLiteral("color:#d64545;"));
    m_resultLabel->setText(r.message);
    statusBar()->showMessage(r.message, 5000);
}

void MainWindow::clearTransactionInputs()
{
    m_amount->setValue(0);
    m_memo->clear();
    m_target->clear();
    m_pin->clear();
}

// ============================== 계좌 관리 ==============================

void MainWindow::onSearch()
{
    reloadAccounts(selectedAccountId());
}

void MainWindow::onShowAll()
{
    m_searchEdit->clear();
    reloadAccounts(selectedAccountId());
}

void MainWindow::onSelectionChanged()
{
    m_resultLabel->clear();
    clearTransactionInputs();
    refreshDetail();
}

void MainWindow::onCreateAccount()
{
    auto *dlg = new AccountDialog(AccountDialog::Mode::Create, this);
    connect(dlg, &QDialog::accepted, this, [this, dlg] {
        Account created;
        const Result r = m_service.openAccount(dlg->name(), dlg->phone(), dlg->pin(),
                                               dlg->initialDeposit(), &created);
        m_searchEdit->clear();
        reloadAccounts(r.ok ? created.id : -1);
        showResult(r);
    });
    connect(dlg, &QDialog::finished, dlg, &QObject::deleteLater);
    dlg->open();
}

void MainWindow::onEditAccount()
{
    const int id = selectedAccountId();
    const auto acc = m_service.account(id);
    if (!acc)
        return;
    auto *dlg = new AccountDialog(AccountDialog::Mode::Edit, this);
    dlg->setCustomer(acc->ownerName, acc->phone);
    connect(dlg, &QDialog::accepted, this, [this, dlg, id] {
        const Result r = m_service.updateCustomer(id, dlg->name(), dlg->phone());
        reloadAccounts(id);
        showResult(r);
    });
    connect(dlg, &QDialog::finished, dlg, &QObject::deleteLater);
    dlg->open();
}

void MainWindow::onCloseAccount()
{
    const int id = selectedAccountId();
    const auto acc = m_service.account(id);
    if (!acc)
        return;
    auto *dlg = new PinDialog(PinDialog::Mode::Confirm,
                              tr("계좌 %1 (%2)을(를) 해지합니다.\n해지하면 거래 내역도 함께 삭제되며 되돌릴 수 없습니다.")
                                  .arg(acc->accountNumber, acc->ownerName),
                              this);
    connect(dlg, &QDialog::accepted, this, [this, dlg, id] {
        const Result r = m_service.closeAccount(id, dlg->currentPin());
        reloadAccounts(r.ok ? -1 : id);
        showResult(r);
    });
    connect(dlg, &QDialog::finished, dlg, &QObject::deleteLater);
    dlg->open();
}

void MainWindow::onUnlock()
{
    const int id = selectedAccountId();
    if (id < 0)
        return;
    auto *box = new QMessageBox(QMessageBox::Question, tr("잠금 해제"),
                                tr("본인 확인을 마쳤나요? 잠금을 해제하면 PIN 오류 횟수가 초기화됩니다."),
                                QMessageBox::Yes | QMessageBox::No, this);
    connect(box, &QMessageBox::buttonClicked, this, [this, box, id](QAbstractButton *button) {
        if (box->standardButton(button) == QMessageBox::Yes) {
            const Result r = m_service.unlock(id);
            reloadAccounts(id);
            showResult(r);
        }
    });
    connect(box, &QDialog::finished, box, &QObject::deleteLater);
    box->open();
}

void MainWindow::onChangePin()
{
    const int id = selectedAccountId();
    if (id < 0)
        return;
    auto *dlg = new PinDialog(PinDialog::Mode::Change, tr("현재 PIN과 새 PIN을 입력하세요."), this);
    connect(dlg, &QDialog::accepted, this, [this, dlg, id] {
        const Result r = m_service.changePin(id, dlg->currentPin(), dlg->newPin());
        reloadAccounts(id);
        showResult(r);
    });
    connect(dlg, &QDialog::finished, dlg, &QObject::deleteLater);
    dlg->open();
}

// ============================== 거래 ==============================

void MainWindow::onDeposit()
{
    const int id = selectedAccountId();
    const Result r = m_service.deposit(id, m_amount->value(), m_memo->text());
    if (r.ok)
        clearTransactionInputs();
    reloadAccounts(id);
    showResult(r);
}

void MainWindow::onWithdraw()
{
    const int id = selectedAccountId();
    const Result r = m_service.withdraw(id, m_amount->value(), m_pin->text(), m_memo->text());
    if (r.ok)
        clearTransactionInputs();
    else
        m_pin->clear();  // 실패 시 PIN은 항상 지운다
    reloadAccounts(id);
    showResult(r);
}

void MainWindow::onTransfer()
{
    const int id = selectedAccountId();
    const Result r = m_service.transfer(id, m_target->text(), m_amount->value(), m_pin->text(), m_memo->text());
    if (r.ok)
        clearTransactionInputs();
    else
        m_pin->clear();
    reloadAccounts(id);
    showResult(r);
}
