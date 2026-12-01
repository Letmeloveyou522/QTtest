#pragma once

#include "core/BankService.h"

#include <QMainWindow>

class QLabel;
class QLineEdit;
class QPushButton;
class QSpinBox;
class QTableWidget;

class MainWindow : public QMainWindow
{
    Q_OBJECT
public:
    MainWindow(BankService &service, const QString &storageInfo, QWidget *parent = nullptr);

    void showBanner(const QString &text);  // 상단 안내 문구 (데모 모드 등)

private slots:
    // 계좌 관리
    void onSearch();
    void onShowAll();
    void onCreateAccount();
    void onEditAccount();
    void onCloseAccount();
    void onUnlock();
    void onChangePin();
    void onSelectionChanged();

    // 거래
    void onDeposit();
    void onWithdraw();
    void onTransfer();

private:
    void buildUi();
    void reloadAccounts(int selectId = -1);
    void refreshDetail();
    int selectedAccountId() const;
    void showResult(const Result &r);
    void clearTransactionInputs();

    BankService &m_service;

    // 상단
    QLabel *m_banner = nullptr;
    QLineEdit *m_searchEdit = nullptr;

    // 계좌 목록
    QTableWidget *m_accountTable = nullptr;

    // 계좌 상세
    QLabel *m_numberLabel = nullptr;
    QLabel *m_ownerLabel = nullptr;
    QLabel *m_phoneLabel = nullptr;
    QLabel *m_balanceLabel = nullptr;
    QLabel *m_statusLabel = nullptr;
    QLabel *m_createdLabel = nullptr;
    QPushButton *m_editBtn = nullptr;
    QPushButton *m_pinBtn = nullptr;
    QPushButton *m_unlockBtn = nullptr;
    QPushButton *m_closeBtn = nullptr;

    // 거래 입력
    QSpinBox *m_amount = nullptr;
    QLineEdit *m_memo = nullptr;
    QLineEdit *m_target = nullptr;
    QLineEdit *m_pin = nullptr;
    QPushButton *m_depositBtn = nullptr;
    QPushButton *m_withdrawBtn = nullptr;
    QPushButton *m_transferBtn = nullptr;
    QLabel *m_resultLabel = nullptr;

    // 거래 내역
    QTableWidget *m_historyTable = nullptr;
};
