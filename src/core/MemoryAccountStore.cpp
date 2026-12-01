#include "MemoryAccountStore.h"

#include <algorithm>

bool MemoryAccountStore::open(QString *)
{
    return true;
}

bool MemoryAccountStore::insertAccount(Account &account)
{
    if (findByNumber(account.accountNumber))
        return false;  // 계좌번호 중복
    account.id = m_nextAccountId++;
    m_accounts.insert(account.id, account);
    return true;
}

bool MemoryAccountStore::updateAccount(const Account &account)
{
    if (!m_accounts.contains(account.id))
        return false;
    m_accounts[account.id] = account;
    return true;
}

bool MemoryAccountStore::removeAccount(int id)
{
    if (!m_accounts.remove(id))
        return false;
    m_transactions.erase(std::remove_if(m_transactions.begin(), m_transactions.end(),
                                        [id](const Transaction &t) { return t.accountId == id; }),
                         m_transactions.end());
    return true;
}

std::optional<Account> MemoryAccountStore::findById(int id) const
{
    auto it = m_accounts.constFind(id);
    if (it == m_accounts.constEnd())
        return std::nullopt;
    return *it;
}

std::optional<Account> MemoryAccountStore::findByNumber(const QString &accountNumber) const
{
    for (const Account &a : m_accounts) {
        if (a.accountNumber == accountNumber)
            return a;
    }
    return std::nullopt;
}

QList<Account> MemoryAccountStore::search(const QString &keyword) const
{
    QList<Account> result;
    const QString k = keyword.trimmed();
    for (const Account &a : m_accounts) {
        if (k.isEmpty()
            || a.ownerName.contains(k, Qt::CaseInsensitive)
            || a.accountNumber.contains(k)
            || a.phone.contains(k)) {
            result.append(a);
        }
    }
    std::sort(result.begin(), result.end(),
              [](const Account &x, const Account &y) { return x.id < y.id; });
    return result;
}

bool MemoryAccountStore::insertTransaction(Transaction &tx)
{
    if (!m_accounts.contains(tx.accountId))
        return false;
    tx.id = m_nextTxId++;
    m_transactions.append(tx);
    return true;
}

QList<Transaction> MemoryAccountStore::transactionsOf(int accountId) const
{
    QList<Transaction> result;
    for (const Transaction &t : m_transactions) {
        if (t.accountId == accountId)
            result.append(t);
    }
    // 최신순 (id가 클수록 나중)
    std::sort(result.begin(), result.end(),
              [](const Transaction &x, const Transaction &y) { return x.id > y.id; });
    return result;
}

bool MemoryAccountStore::runAtomically(const std::function<bool()> &work)
{
    // 실패하면 스냅샷으로 되돌린다
    const auto accountsBackup = m_accounts;
    const auto txBackup = m_transactions;
    const int nextAccountBackup = m_nextAccountId;
    const int nextTxBackup = m_nextTxId;

    if (work())
        return true;

    m_accounts = accountsBackup;
    m_transactions = txBackup;
    m_nextAccountId = nextAccountBackup;
    m_nextTxId = nextTxBackup;
    return false;
}
