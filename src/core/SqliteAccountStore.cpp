#include "SqliteAccountStore.h"

#include <QSqlError>
#include <QSqlQuery>
#include <QUuid>
#include <QVariant>

namespace {

Account accountFromQuery(const QSqlQuery &q)
{
    Account a;
    a.id = q.value(QStringLiteral("id")).toInt();
    a.accountNumber = q.value(QStringLiteral("account_number")).toString();
    a.ownerName = q.value(QStringLiteral("owner_name")).toString();
    a.phone = q.value(QStringLiteral("phone")).toString();
    a.balance = q.value(QStringLiteral("balance")).toLongLong();
    a.pinHash = q.value(QStringLiteral("pin_hash")).toByteArray();
    a.pinSalt = q.value(QStringLiteral("pin_salt")).toByteArray();
    a.failedPinCount = q.value(QStringLiteral("failed_pin_count")).toInt();
    a.locked = q.value(QStringLiteral("locked")).toBool();
    a.createdAt = QDateTime::fromString(q.value(QStringLiteral("created_at")).toString(), Qt::ISODate);
    return a;
}

// LIKE 검색에서 사용자가 입력한 %, _ 가 와일드카드로 해석되지 않게 이스케이프
QString escapeLike(QString s)
{
    s.replace(QLatin1Char('\\'), QStringLiteral("\\\\"));
    s.replace(QLatin1Char('%'), QStringLiteral("\\%"));
    s.replace(QLatin1Char('_'), QStringLiteral("\\_"));
    return s;
}

} // namespace

SqliteAccountStore::SqliteAccountStore(const QString &dbPath)
    : m_path(dbPath)
    , m_connectionName(QStringLiteral("bank-") + QUuid::createUuid().toString(QUuid::WithoutBraces))
{
}

SqliteAccountStore::~SqliteAccountStore()
{
    {
        QSqlDatabase d = QSqlDatabase::database(m_connectionName, false);
        if (d.isOpen())
            d.close();
    }
    QSqlDatabase::removeDatabase(m_connectionName);
}

bool SqliteAccountStore::isDriverAvailable()
{
    return QSqlDatabase::isDriverAvailable(QStringLiteral("QSQLITE"));
}

QSqlDatabase SqliteAccountStore::db() const
{
    return QSqlDatabase::database(m_connectionName);
}

bool SqliteAccountStore::open(QString *error)
{
    QSqlDatabase d = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), m_connectionName);
    d.setDatabaseName(m_path);
    if (!d.open()) {
        if (error)
            *error = d.lastError().text();
        return false;
    }
    QSqlQuery pragma(d);
    pragma.exec(QStringLiteral("PRAGMA foreign_keys = ON"));
    return createSchema(error);
}

bool SqliteAccountStore::createSchema(QString *error)
{
    QSqlQuery q(db());
    const QStringList statements = {
        QStringLiteral(
            "CREATE TABLE IF NOT EXISTS accounts ("
            " id INTEGER PRIMARY KEY AUTOINCREMENT,"
            " account_number TEXT NOT NULL UNIQUE,"
            " owner_name TEXT NOT NULL,"
            " phone TEXT NOT NULL,"
            " balance INTEGER NOT NULL DEFAULT 0 CHECK (balance >= 0),"
            " pin_hash BLOB NOT NULL,"
            " pin_salt BLOB NOT NULL,"
            " failed_pin_count INTEGER NOT NULL DEFAULT 0,"
            " locked INTEGER NOT NULL DEFAULT 0,"
            " created_at TEXT NOT NULL)"),
        QStringLiteral(
            "CREATE TABLE IF NOT EXISTS transactions ("
            " id INTEGER PRIMARY KEY AUTOINCREMENT,"
            " account_id INTEGER NOT NULL REFERENCES accounts(id) ON DELETE CASCADE,"
            " type TEXT NOT NULL,"
            " amount INTEGER NOT NULL CHECK (amount > 0),"
            " balance_after INTEGER NOT NULL,"
            " counterparty TEXT,"
            " memo TEXT,"
            " timestamp TEXT NOT NULL)"),
        QStringLiteral("CREATE INDEX IF NOT EXISTS idx_tx_account ON transactions(account_id)"),
    };
    for (const QString &sql : statements) {
        if (!q.exec(sql)) {
            if (error)
                *error = q.lastError().text();
            return false;
        }
    }
    return true;
}

bool SqliteAccountStore::insertAccount(Account &account)
{
    QSqlQuery q(db());
    q.prepare(QStringLiteral(
        "INSERT INTO accounts (account_number, owner_name, phone, balance, pin_hash, pin_salt,"
        " failed_pin_count, locked, created_at)"
        " VALUES (:num, :name, :phone, :balance, :hash, :salt, :failed, :locked, :created)"));
    q.bindValue(QStringLiteral(":num"), account.accountNumber);
    q.bindValue(QStringLiteral(":name"), account.ownerName);
    q.bindValue(QStringLiteral(":phone"), account.phone);
    q.bindValue(QStringLiteral(":balance"), account.balance);
    q.bindValue(QStringLiteral(":hash"), account.pinHash);
    q.bindValue(QStringLiteral(":salt"), account.pinSalt);
    q.bindValue(QStringLiteral(":failed"), account.failedPinCount);
    q.bindValue(QStringLiteral(":locked"), account.locked ? 1 : 0);
    q.bindValue(QStringLiteral(":created"), account.createdAt.toString(Qt::ISODate));
    if (!q.exec())
        return false;
    account.id = q.lastInsertId().toInt();
    return true;
}

bool SqliteAccountStore::updateAccount(const Account &account)
{
    QSqlQuery q(db());
    q.prepare(QStringLiteral(
        "UPDATE accounts SET owner_name = :name, phone = :phone, balance = :balance,"
        " pin_hash = :hash, pin_salt = :salt, failed_pin_count = :failed, locked = :locked"
        " WHERE id = :id"));
    q.bindValue(QStringLiteral(":name"), account.ownerName);
    q.bindValue(QStringLiteral(":phone"), account.phone);
    q.bindValue(QStringLiteral(":balance"), account.balance);
    q.bindValue(QStringLiteral(":hash"), account.pinHash);
    q.bindValue(QStringLiteral(":salt"), account.pinSalt);
    q.bindValue(QStringLiteral(":failed"), account.failedPinCount);
    q.bindValue(QStringLiteral(":locked"), account.locked ? 1 : 0);
    q.bindValue(QStringLiteral(":id"), account.id);
    return q.exec() && q.numRowsAffected() == 1;
}

bool SqliteAccountStore::removeAccount(int id)
{
    QSqlQuery q(db());
    q.prepare(QStringLiteral("DELETE FROM accounts WHERE id = :id"));
    q.bindValue(QStringLiteral(":id"), id);
    return q.exec() && q.numRowsAffected() == 1;
}

std::optional<Account> SqliteAccountStore::findById(int id) const
{
    QSqlQuery q(db());
    q.prepare(QStringLiteral("SELECT * FROM accounts WHERE id = :id"));
    q.bindValue(QStringLiteral(":id"), id);
    if (q.exec() && q.next())
        return accountFromQuery(q);
    return std::nullopt;
}

std::optional<Account> SqliteAccountStore::findByNumber(const QString &accountNumber) const
{
    QSqlQuery q(db());
    q.prepare(QStringLiteral("SELECT * FROM accounts WHERE account_number = :num"));
    q.bindValue(QStringLiteral(":num"), accountNumber);
    if (q.exec() && q.next())
        return accountFromQuery(q);
    return std::nullopt;
}

QList<Account> SqliteAccountStore::search(const QString &keyword) const
{
    QList<Account> result;
    QSqlQuery q(db());
    const QString k = keyword.trimmed();
    if (k.isEmpty()) {
        q.prepare(QStringLiteral("SELECT * FROM accounts ORDER BY id"));
    } else {
        q.prepare(QStringLiteral(
            "SELECT * FROM accounts"
            " WHERE owner_name LIKE :k ESCAPE '\\'"
            "    OR account_number LIKE :k ESCAPE '\\'"
            "    OR phone LIKE :k ESCAPE '\\'"
            " ORDER BY id"));
        q.bindValue(QStringLiteral(":k"), QLatin1Char('%') + escapeLike(k) + QLatin1Char('%'));
    }
    if (!q.exec())
        return result;
    while (q.next())
        result.append(accountFromQuery(q));
    return result;
}

bool SqliteAccountStore::insertTransaction(Transaction &tx)
{
    QSqlQuery q(db());
    q.prepare(QStringLiteral(
        "INSERT INTO transactions (account_id, type, amount, balance_after, counterparty, memo, timestamp)"
        " VALUES (:acc, :type, :amount, :after, :cp, :memo, :ts)"));
    q.bindValue(QStringLiteral(":acc"), tx.accountId);
    q.bindValue(QStringLiteral(":type"), txTypeToString(tx.type));
    q.bindValue(QStringLiteral(":amount"), tx.amount);
    q.bindValue(QStringLiteral(":after"), tx.balanceAfter);
    q.bindValue(QStringLiteral(":cp"), tx.counterparty);
    q.bindValue(QStringLiteral(":memo"), tx.memo);
    q.bindValue(QStringLiteral(":ts"), tx.timestamp.toString(Qt::ISODateWithMs));
    if (!q.exec())
        return false;
    tx.id = q.lastInsertId().toInt();
    return true;
}

QList<Transaction> SqliteAccountStore::transactionsOf(int accountId) const
{
    QList<Transaction> result;
    QSqlQuery q(db());
    q.prepare(QStringLiteral("SELECT * FROM transactions WHERE account_id = :acc ORDER BY id DESC"));
    q.bindValue(QStringLiteral(":acc"), accountId);
    if (!q.exec())
        return result;
    while (q.next()) {
        Transaction t;
        t.id = q.value(QStringLiteral("id")).toInt();
        t.accountId = q.value(QStringLiteral("account_id")).toInt();
        t.type = txTypeFromString(q.value(QStringLiteral("type")).toString());
        t.amount = q.value(QStringLiteral("amount")).toLongLong();
        t.balanceAfter = q.value(QStringLiteral("balance_after")).toLongLong();
        t.counterparty = q.value(QStringLiteral("counterparty")).toString();
        t.memo = q.value(QStringLiteral("memo")).toString();
        t.timestamp = QDateTime::fromString(q.value(QStringLiteral("timestamp")).toString(), Qt::ISODateWithMs);
        result.append(t);
    }
    return result;
}

bool SqliteAccountStore::runAtomically(const std::function<bool()> &work)
{
    QSqlDatabase d = db();
    if (!d.transaction())
        return false;
    if (work() && d.commit())
        return true;
    d.rollback();
    return false;
}
