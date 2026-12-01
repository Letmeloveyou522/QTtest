#include "BankService.h"
#include "PinHasher.h"

#include <QLocale>
#include <QRandomGenerator>
#include <QRegularExpression>

BankService::BankService(AccountStore &store)
    : m_store(store)
{
}

// ===================== 검증 =====================

QString BankService::validateName(const QString &name)
{
    const QString n = name.trimmed();
    if (n.isEmpty())
        return QStringLiteral("이름을 입력하세요.");
    if (n.size() > 20)
        return QStringLiteral("이름은 20자 이하로 입력하세요.");
    static const QRegularExpression allowed(QStringLiteral("^[가-힣a-zA-Z ]+$"));
    if (!allowed.match(n).hasMatch())
        return QStringLiteral("이름은 한글, 영문, 공백만 사용할 수 있습니다.");
    return {};
}

QString BankService::normalizePhone(const QString &phone)
{
    QString digits = phone;
    digits.remove(QRegularExpression(QStringLiteral("[^0-9]")));
    if (digits.size() == 11)
        return digits.left(3) + '-' + digits.mid(3, 4) + '-' + digits.right(4);
    if (digits.size() == 10)
        return digits.left(3) + '-' + digits.mid(3, 3) + '-' + digits.right(4);
    return phone.trimmed();
}

QString BankService::validatePhone(const QString &phone)
{
    static const QRegularExpression re(QStringLiteral("^01[016789]-\\d{3,4}-\\d{4}$"));
    if (!re.match(normalizePhone(phone)).hasMatch())
        return QStringLiteral("연락처 형식이 올바르지 않습니다. (예: 010-1234-5678)");
    return {};
}

QString BankService::validatePin(const QString &pin)
{
    static const QRegularExpression fourDigits(QStringLiteral("^\\d{4}$"));
    if (!fourDigits.match(pin).hasMatch())
        return QStringLiteral("PIN은 숫자 4자리여야 합니다.");

    // 추측하기 쉬운 PIN 거부: 같은 숫자 반복(1111), 연속 숫자(1234, 4321)
    bool allSame = true, ascending = true, descending = true;
    for (int i = 1; i < 4; ++i) {
        const int prev = pin[i - 1].digitValue();
        const int cur = pin[i].digitValue();
        allSame &= (cur == prev);
        ascending &= (cur == prev + 1);
        descending &= (cur == prev - 1);
    }
    if (allSame || ascending || descending)
        return QStringLiteral("같은 숫자 반복이나 연속된 숫자는 PIN으로 쓸 수 없습니다.");
    return {};
}

QString BankService::validateAmount(qint64 amount)
{
    if (amount <= 0)
        return QStringLiteral("금액은 0원보다 커야 합니다.");
    if (amount > kMaxAmountPerTx)
        return QStringLiteral("1회 거래 한도(%1)를 넘었습니다.").arg(formatWon(kMaxAmountPerTx));
    return {};
}

QString BankService::formatWon(qint64 amount)
{
    return QLocale(QLocale::Korean, QLocale::SouthKorea).toString(amount) + QStringLiteral("원");
}

// ===================== 내부 도우미 =====================

QString BankService::generateAccountNumber() const
{
    auto *rng = QRandomGenerator::global();
    for (int attempt = 0; attempt < 100; ++attempt) {
        const QString number = QStringLiteral("110-%1-%2")
                                   .arg(rng->bounded(1000), 3, 10, QLatin1Char('0'))
                                   .arg(rng->bounded(1000000), 6, 10, QLatin1Char('0'));
        if (!m_store.findByNumber(number))
            return number;
    }
    return {};
}

Result BankService::checkPin(Account &account, const QString &pin)
{
    if (account.locked)
        return Result::fail(QStringLiteral("PIN %1회 오류로 잠긴 계좌입니다. 관리자에게 잠금 해제를 요청하세요.")
                                .arg(kMaxPinFailures));

    if (PinHasher::verify(pin, account.pinSalt, account.pinHash)) {
        if (account.failedPinCount != 0) {
            account.failedPinCount = 0;
            m_store.updateAccount(account);
        }
        return Result::success();
    }

    // 실패 횟수는 거래 성공 여부와 상관없이 바로 저장해야 한다
    account.failedPinCount += 1;
    if (account.failedPinCount >= kMaxPinFailures)
        account.locked = true;
    m_store.updateAccount(account);

    if (account.locked)
        return Result::fail(QStringLiteral("PIN이 %1회 틀려 계좌가 잠겼습니다.").arg(kMaxPinFailures));
    return Result::fail(QStringLiteral("PIN이 올바르지 않습니다. (%1/%2회)")
                            .arg(account.failedPinCount)
                            .arg(kMaxPinFailures));
}

bool BankService::record(Account &account, TxType type, qint64 amount,
                         const QString &counterparty, const QString &memo)
{
    if (!m_store.updateAccount(account))
        return false;
    Transaction tx;
    tx.accountId = account.id;
    tx.type = type;
    tx.amount = amount;
    tx.balanceAfter = account.balance;
    tx.counterparty = counterparty;
    tx.memo = memo.trimmed().left(50);
    tx.timestamp = QDateTime::currentDateTime();
    return m_store.insertTransaction(tx);
}

// ===================== 계좌 관리 =====================

Result BankService::openAccount(const QString &ownerName, const QString &phone, const QString &pin,
                                qint64 initialDeposit, Account *created)
{
    for (const QString &err : {validateName(ownerName), validatePhone(phone), validatePin(pin)}) {
        if (!err.isEmpty())
            return Result::fail(err);
    }
    if (initialDeposit < 0)
        return Result::fail(QStringLiteral("첫 입금액은 0원 이상이어야 합니다."));
    if (initialDeposit > 0) {
        const QString err = validateAmount(initialDeposit);
        if (!err.isEmpty())
            return Result::fail(err);
    }

    Account a;
    a.accountNumber = generateAccountNumber();
    if (a.accountNumber.isEmpty())
        return Result::fail(QStringLiteral("계좌번호를 만들지 못했습니다. 다시 시도하세요."));
    a.ownerName = ownerName.trimmed();
    a.phone = normalizePhone(phone);
    a.pinSalt = PinHasher::generateSalt();
    a.pinHash = PinHasher::hash(pin, a.pinSalt);
    a.createdAt = QDateTime::currentDateTime();

    const bool ok = m_store.runAtomically([&] {
        if (!m_store.insertAccount(a))
            return false;
        if (initialDeposit > 0) {
            a.balance = initialDeposit;
            return record(a, TxType::Deposit, initialDeposit, {}, QStringLiteral("개설 입금"));
        }
        return true;
    });
    if (!ok)
        return Result::fail(QStringLiteral("계좌를 저장하지 못했습니다."));

    if (created)
        *created = a;
    return Result::success(QStringLiteral("계좌가 개설되었습니다. 계좌번호: %1").arg(a.accountNumber));
}

Result BankService::updateCustomer(int accountId, const QString &ownerName, const QString &phone)
{
    for (const QString &err : {validateName(ownerName), validatePhone(phone)}) {
        if (!err.isEmpty())
            return Result::fail(err);
    }
    auto acc = m_store.findById(accountId);
    if (!acc)
        return Result::fail(QStringLiteral("계좌를 찾을 수 없습니다."));
    acc->ownerName = ownerName.trimmed();
    acc->phone = normalizePhone(phone);
    if (!m_store.updateAccount(*acc))
        return Result::fail(QStringLiteral("수정 내용을 저장하지 못했습니다."));
    return Result::success(QStringLiteral("고객 정보가 수정되었습니다."));
}

Result BankService::closeAccount(int accountId, const QString &pin)
{
    auto acc = m_store.findById(accountId);
    if (!acc)
        return Result::fail(QStringLiteral("계좌를 찾을 수 없습니다."));
    const Result pinCheck = checkPin(*acc, pin);
    if (!pinCheck.ok)
        return pinCheck;
    if (acc->balance != 0)
        return Result::fail(QStringLiteral("잔액(%1)이 남아 있어 해지할 수 없습니다. 먼저 출금하세요.")
                                .arg(formatWon(acc->balance)));
    if (!m_store.removeAccount(accountId))
        return Result::fail(QStringLiteral("계좌를 삭제하지 못했습니다."));
    return Result::success(QStringLiteral("계좌 %1이(가) 해지되었습니다.").arg(acc->accountNumber));
}

QList<Account> BankService::search(const QString &keyword) const
{
    return m_store.search(keyword);
}

std::optional<Account> BankService::account(int accountId) const
{
    return m_store.findById(accountId);
}

// ===================== 거래 =====================

Result BankService::deposit(int accountId, qint64 amount, const QString &memo)
{
    const QString err = validateAmount(amount);
    if (!err.isEmpty())
        return Result::fail(err);
    auto acc = m_store.findById(accountId);
    if (!acc)
        return Result::fail(QStringLiteral("계좌를 찾을 수 없습니다."));
    if (acc->locked)
        return Result::fail(QStringLiteral("잠긴 계좌입니다."));

    acc->balance += amount;
    if (!m_store.runAtomically([&] { return record(*acc, TxType::Deposit, amount, {}, memo); }))
        return Result::fail(QStringLiteral("입금 처리 중 오류가 발생했습니다."));
    return Result::success(QStringLiteral("%1 입금 완료. 잔액 %2")
                               .arg(formatWon(amount), formatWon(acc->balance)));
}

Result BankService::withdraw(int accountId, qint64 amount, const QString &pin, const QString &memo)
{
    const QString err = validateAmount(amount);
    if (!err.isEmpty())
        return Result::fail(err);
    auto acc = m_store.findById(accountId);
    if (!acc)
        return Result::fail(QStringLiteral("계좌를 찾을 수 없습니다."));
    const Result pinCheck = checkPin(*acc, pin);
    if (!pinCheck.ok)
        return pinCheck;
    if (acc->balance < amount)
        return Result::fail(QStringLiteral("잔액이 부족합니다. (잔액 %1)").arg(formatWon(acc->balance)));

    acc->balance -= amount;
    if (!m_store.runAtomically([&] { return record(*acc, TxType::Withdraw, amount, {}, memo); }))
        return Result::fail(QStringLiteral("출금 처리 중 오류가 발생했습니다."));
    return Result::success(QStringLiteral("%1 출금 완료. 잔액 %2")
                               .arg(formatWon(amount), formatWon(acc->balance)));
}

Result BankService::transfer(int fromAccountId, const QString &toAccountNumber, qint64 amount,
                             const QString &pin, const QString &memo)
{
    const QString err = validateAmount(amount);
    if (!err.isEmpty())
        return Result::fail(err);
    auto from = m_store.findById(fromAccountId);
    if (!from)
        return Result::fail(QStringLiteral("보내는 계좌를 찾을 수 없습니다."));
    auto to = m_store.findByNumber(toAccountNumber.trimmed());
    if (!to)
        return Result::fail(QStringLiteral("받는 계좌번호가 존재하지 않습니다."));
    if (to->id == from->id)
        return Result::fail(QStringLiteral("같은 계좌로는 송금할 수 없습니다."));
    if (to->locked)
        return Result::fail(QStringLiteral("받는 계좌가 잠겨 있어 송금할 수 없습니다."));

    const Result pinCheck = checkPin(*from, pin);
    if (!pinCheck.ok)
        return pinCheck;
    if (from->balance < amount)
        return Result::fail(QStringLiteral("잔액이 부족합니다. (잔액 %1)").arg(formatWon(from->balance)));

    from->balance -= amount;
    to->balance += amount;
    // 출금과 입금을 하나로 묶는다: 둘 중 하나라도 실패하면 둘 다 취소
    const bool ok = m_store.runAtomically([&] {
        return record(*from, TxType::TransferOut, amount, to->accountNumber, memo)
            && record(*to, TxType::TransferIn, amount, from->accountNumber, memo);
    });
    if (!ok)
        return Result::fail(QStringLiteral("송금 처리 중 오류가 발생해 취소되었습니다."));
    return Result::success(QStringLiteral("%1님(%2)에게 %3 송금 완료. 잔액 %4")
                               .arg(to->ownerName, to->accountNumber,
                                    formatWon(amount), formatWon(from->balance)));
}

QList<Transaction> BankService::history(int accountId) const
{
    return m_store.transactionsOf(accountId);
}

// ===================== 관리자 =====================

Result BankService::unlock(int accountId)
{
    auto acc = m_store.findById(accountId);
    if (!acc)
        return Result::fail(QStringLiteral("계좌를 찾을 수 없습니다."));
    if (!acc->locked)
        return Result::fail(QStringLiteral("잠긴 계좌가 아닙니다."));
    acc->locked = false;
    acc->failedPinCount = 0;
    if (!m_store.updateAccount(*acc))
        return Result::fail(QStringLiteral("저장하지 못했습니다."));
    return Result::success(QStringLiteral("계좌 잠금이 해제되었습니다."));
}

Result BankService::changePin(int accountId, const QString &currentPin, const QString &newPin)
{
    auto acc = m_store.findById(accountId);
    if (!acc)
        return Result::fail(QStringLiteral("계좌를 찾을 수 없습니다."));
    const Result pinCheck = checkPin(*acc, currentPin);
    if (!pinCheck.ok)
        return pinCheck;
    const QString err = validatePin(newPin);
    if (!err.isEmpty())
        return Result::fail(err);
    acc->pinSalt = PinHasher::generateSalt();
    acc->pinHash = PinHasher::hash(newPin, acc->pinSalt);
    if (!m_store.updateAccount(*acc))
        return Result::fail(QStringLiteral("저장하지 못했습니다."));
    return Result::success(QStringLiteral("PIN이 변경되었습니다."));
}
