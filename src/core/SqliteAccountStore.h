#pragma once

#include "AccountStore.h"

#include <QSqlDatabase>

// SQLite 저장소 (Qt SQL 모듈 사용).
// 모든 쿼리는 prepare + bindValue로 실행해서 SQL 인젝션을 막는다.
class SqliteAccountStore : public AccountStore
{
public:
    // dbPath에 ":memory:"를 넘기면 파일 없이 메모리 DB로 동작
    explicit SqliteAccountStore(const QString &dbPath);
    ~SqliteAccountStore() override;

    static bool isDriverAvailable();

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

    QString backendName() const override { return QStringLiteral("SQLite"); }

private:
    QSqlDatabase db() const;
    bool createSchema(QString *error);

    QString m_path;
    QString m_connectionName;
};
