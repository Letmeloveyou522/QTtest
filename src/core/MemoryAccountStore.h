#pragma once

#include "AccountStore.h"

#include <QHash>

// 메모리 저장소: 프로그램을 끄면 데이터가 사라진다.
// 단위 테스트, 그리고 SQLite 드라이버가 없는 환경의 대체용.
class MemoryAccountStore : public AccountStore
{
public:
    bool open(QString *error) override;

    bool insertAccount(Account &account) override;
    bool updateAccount(const Account &account) override;
    bool removeAccount(int id) override;
    std::optional<Account> findById(int id) const override;
    std::optional<Account> findByNumber(const QString &accountNumber) const override;
    QList<Account> search(const QString &keyword) const override;

    bool insertTransaction(Transaction &tx) override;
    QList<Transaction> transactionsOf(int accountId) const override;

    bool runAtomically(const std::function<bool()> &work) override;

    QString backendName() const override { return QStringLiteral("Memory"); }

private:
    QHash<int, Account> m_accounts;
    QList<Transaction> m_transactions;
    int m_nextAccountId = 1;
    int m_nextTxId = 1;
};
