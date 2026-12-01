#pragma once

#include "Models.h"

#include <QList>
#include <functional>
#include <optional>

// 저장소 인터페이스.
// 데스크톱에서는 SQLite, SQLite를 못 쓰는 환경(일부 WebAssembly 빌드)이나
// 테스트에서는 메모리 저장소를 같은 인터페이스로 바꿔 끼울 수 있다.
class AccountStore
{
public:
    virtual ~AccountStore() = default;

    virtual bool open(QString *error) = 0;

    // 계좌 CRUD
    virtual bool insertAccount(Account &account) = 0;          // 성공 시 account.id 채움
    virtual bool updateAccount(const Account &account) = 0;
    virtual bool removeAccount(int id) = 0;                     // 거래 내역도 함께 삭제
    virtual std::optional<Account> findById(int id) const = 0;
    virtual std::optional<Account> findByNumber(const QString &accountNumber) const = 0;
    virtual QList<Account> search(const QString &keyword) const = 0;  // 빈 문자열이면 전체

    // 거래 내역
    virtual bool insertTransaction(Transaction &tx) = 0;
    virtual QList<Transaction> transactionsOf(int accountId) const = 0;  // 최신순

    // 여러 작업을 하나로 묶어 실행. work()가 false를 돌려주면 전부 되돌린다.
    // 송금(출금 + 입금)처럼 중간에 실패하면 안 되는 작업에 사용.
    virtual bool runAtomically(const std::function<bool()> &work) = 0;

    virtual QString backendName() const = 0;
};
