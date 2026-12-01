#pragma once

#include "AccountStore.h"

#include <QList>
#include <QString>

// 작업 결과: 성공 여부 + 사용자에게 보여줄 메시지
struct Result {
    bool ok = false;
    QString message;

    static Result success(const QString &msg = {}) { return {true, msg}; }
    static Result fail(const QString &msg) { return {false, msg}; }
};

// 화면(UI)과 저장소 사이의 비즈니스 로직.
// UI는 이 클래스만 호출하고, 검증·규칙은 전부 여기서 처리한다.
// 그래서 UI 없이도 단위 테스트가 가능하다.
class BankService
{
public:
    static constexpr qint64 kMaxAmountPerTx = 10'000'000;   // 1회 거래 한도 1,000만 원
    static constexpr int kMaxPinFailures = 5;                // 5회 실패 시 계좌 잠금

    explicit BankService(AccountStore &store);

    // ---- 계좌(고객) 관리: 입력 / 수정 / 삭제 / 검색 ----
    Result openAccount(const QString &ownerName, const QString &phone, const QString &pin,
                       qint64 initialDeposit, Account *created = nullptr);
    Result updateCustomer(int accountId, const QString &ownerName, const QString &phone);
    Result closeAccount(int accountId, const QString &pin);
    QList<Account> search(const QString &keyword) const;
    std::optional<Account> account(int accountId) const;

    // ---- 거래 ----
    Result deposit(int accountId, qint64 amount, const QString &memo = {});
    Result withdraw(int accountId, qint64 amount, const QString &pin, const QString &memo = {});
    Result transfer(int fromAccountId, const QString &toAccountNumber, qint64 amount,
                    const QString &pin, const QString &memo = {});
    QList<Transaction> history(int accountId) const;

    // ---- 관리자 ----
    Result unlock(int accountId);
    Result changePin(int accountId, const QString &currentPin, const QString &newPin);

    // ---- 입력값 검증 (UI에서도 미리 검사할 때 사용) ----
    static QString validateName(const QString &name);       // 문제없으면 빈 문자열
    static QString validatePhone(const QString &phone);
    static QString validatePin(const QString &pin);
    static QString validateAmount(qint64 amount);
    static QString normalizePhone(const QString &phone);    // 01012345678 -> 010-1234-5678

    static QString formatWon(qint64 amount);                // 1234567 -> "1,234,567원"

private:
    Result checkPin(Account &account, const QString &pin);  // 실패 횟수 갱신 포함
    QString generateAccountNumber() const;
    bool record(Account &account, TxType type, qint64 amount,
                const QString &counterparty, const QString &memo);

    AccountStore &m_store;
};
