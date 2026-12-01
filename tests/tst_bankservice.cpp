// BankService 단위 테스트.
// 모든 테스트를 메모리 저장소와 SQLite 저장소에서 각각 한 번씩 실행한다.
// 테스트 이름 앞부분(create_, update_, delete_, search_ ...)이 평가 항목과 대응된다.

#include "core/BankService.h"
#include "core/MemoryAccountStore.h"
#ifdef HAS_QT_SQL
#include "core/SqliteAccountStore.h"
#endif

#include <QtTest>
#include <memory>

class TestBankService : public QObject
{
    Q_OBJECT

private:
    std::unique_ptr<AccountStore> m_store;
    std::unique_ptr<BankService> m_service;

    // 계좌 하나 만들고 돌려주는 도우미
    Account open(const QString &name, qint64 deposit = 0, const QString &pin = QStringLiteral("2580"),
                 const QString &phone = QStringLiteral("010-1234-5678"))
    {
        Account a;
        const Result r = m_service->openAccount(name, phone, pin, deposit, &a);
        if (!r.ok)
            qWarning() << "openAccount 실패:" << r.message;
        return a;
    }

private slots:
    // ---- 저장소 두 종류로 같은 테스트 반복 ----
    void initTestCase_data()
    {
        QTest::addColumn<QString>("backend");
        QTest::newRow("memory") << QStringLiteral("memory");
#ifdef HAS_QT_SQL
        if (SqliteAccountStore::isDriverAvailable())
            QTest::newRow("sqlite") << QStringLiteral("sqlite");
#endif
    }

    void init()
    {
        QFETCH_GLOBAL(QString, backend);
        m_service.reset();
#ifdef HAS_QT_SQL
        if (backend == QLatin1String("sqlite"))
            m_store = std::make_unique<SqliteAccountStore>(QStringLiteral(":memory:"));
        else
#endif
            m_store = std::make_unique<MemoryAccountStore>();
        QString error;
        QVERIFY2(m_store->open(&error), qPrintable(error));
        m_service = std::make_unique<BankService>(*m_store);
    }

    void cleanup()
    {
        m_service.reset();
        m_store.reset();
    }

    // ================= 입력 (계좌 개설) =================
    void create_account()
    {
        Account a;
        const Result r = m_service->openAccount(QStringLiteral("홍길동"), QStringLiteral("01012345678"),
                                                QStringLiteral("2580"), 50000, &a);
        QVERIFY2(r.ok, qPrintable(r.message));
        QVERIFY(a.id > 0);
        QVERIFY(QRegularExpression(QStringLiteral("^110-\\d{3}-\\d{6}$")).match(a.accountNumber).hasMatch());
        QCOMPARE(a.phone, QStringLiteral("010-1234-5678"));  // 하이픈 자동 정리

        const auto saved = m_service->account(a.id);
        QVERIFY(saved.has_value());
        QCOMPARE(saved->balance, qint64(50000));
        QCOMPARE(m_service->history(a.id).size(), 1);  // 개설 입금 1건
    }

    void create_rejectsInvalidInput_data()
    {
        QTest::addColumn<QString>("name");
        QTest::addColumn<QString>("phone");
        QTest::addColumn<QString>("pin");
        QTest::newRow("빈 이름") << QStringLiteral("") << QStringLiteral("010-1234-5678") << QStringLiteral("2580");
        QTest::newRow("특수문자 이름") << QStringLiteral("홍길동'; DROP TABLE accounts;--") << QStringLiteral("010-1234-5678") << QStringLiteral("2580");
        QTest::newRow("잘못된 연락처") << QStringLiteral("홍길동") << QStringLiteral("02-123-4567") << QStringLiteral("2580");
        QTest::newRow("PIN 3자리") << QStringLiteral("홍길동") << QStringLiteral("010-1234-5678") << QStringLiteral("258");
        QTest::newRow("PIN 문자") << QStringLiteral("홍길동") << QStringLiteral("010-1234-5678") << QStringLiteral("12ab");
        QTest::newRow("PIN 반복") << QStringLiteral("홍길동") << QStringLiteral("010-1234-5678") << QStringLiteral("1111");
        QTest::newRow("PIN 연속") << QStringLiteral("홍길동") << QStringLiteral("010-1234-5678") << QStringLiteral("1234");
    }

    void create_rejectsInvalidInput()
    {
        QFETCH(QString, name);
        QFETCH(QString, phone);
        QFETCH(QString, pin);
        QVERIFY(!m_service->openAccount(name, phone, pin, 0).ok);
        QVERIFY(m_service->search(QString()).isEmpty());  // 아무것도 저장되지 않아야 함
    }

    // ================= 수정 =================
    void update_customer()
    {
        const Account a = open(QStringLiteral("홍길동"));
        QVERIFY(m_service->updateCustomer(a.id, QStringLiteral("홍길순"), QStringLiteral("010-9999-8888")).ok);
        const auto saved = m_service->account(a.id);
        QCOMPARE(saved->ownerName, QStringLiteral("홍길순"));
        QCOMPARE(saved->phone, QStringLiteral("010-9999-8888"));
        QCOMPARE(saved->accountNumber, a.accountNumber);  // 계좌번호는 그대로

        QVERIFY(!m_service->updateCustomer(a.id, QString(), QStringLiteral("010-9999-8888")).ok);
        QVERIFY(!m_service->updateCustomer(9999, QStringLiteral("없음"), QStringLiteral("010-9999-8888")).ok);
    }

    // ================= 삭제 (계좌 해지) =================
    void delete_account()
    {
        const Account a = open(QStringLiteral("홍길동"));
        QVERIFY(!m_service->closeAccount(a.id, QStringLiteral("9999")).ok);  // PIN 틀림
        QVERIFY(m_service->closeAccount(a.id, QStringLiteral("2580")).ok);
        QVERIFY(!m_service->account(a.id).has_value());
        QVERIFY(m_service->history(a.id).isEmpty());  // 거래 내역도 삭제
    }

    void delete_rejectsWhenBalanceRemains()
    {
        const Account a = open(QStringLiteral("홍길동"), 1000);
        QVERIFY(!m_service->closeAccount(a.id, QStringLiteral("2580")).ok);
        QVERIFY(m_service->account(a.id).has_value());
    }

    // ================= 검색 =================
    void search_byNameNumberPhone()
    {
        const Account a = open(QStringLiteral("김하나"), 0, QStringLiteral("2580"), QStringLiteral("010-1111-2222"));
        open(QStringLiteral("이두리"), 0, QStringLiteral("2580"), QStringLiteral("010-3333-4444"));
        open(QStringLiteral("김세나"), 0, QStringLiteral("2580"), QStringLiteral("010-5555-6666"));

        QCOMPARE(m_service->search(QString()).size(), 3);                 // 전체
        QCOMPARE(m_service->search(QStringLiteral("김")).size(), 2);      // 이름 일부
        QCOMPARE(m_service->search(QStringLiteral("3333")).size(), 1);    // 연락처 일부
        QCOMPARE(m_service->search(a.accountNumber).first().id, a.id);    // 계좌번호
        QVERIFY(m_service->search(QStringLiteral("없는사람")).isEmpty());
    }

    void search_treatsWildcardsAsText()
    {
        open(QStringLiteral("홍길동"));
        // SQL LIKE의 % 와 _ 가 "아무 글자"로 해석되면 전부 검색돼 버린다
        QVERIFY(m_service->search(QStringLiteral("%")).isEmpty());
        QVERIFY(m_service->search(QStringLiteral("_")).isEmpty());
    }

    // ================= 입금 / 출금 / 잔고 =================
    void deposit_increasesBalance()
    {
        const Account a = open(QStringLiteral("홍길동"));
        QVERIFY(m_service->deposit(a.id, 30000).ok);
        QCOMPARE(m_service->account(a.id)->balance, qint64(30000));
        QVERIFY(!m_service->deposit(a.id, 0).ok);
        QVERIFY(!m_service->deposit(a.id, -500).ok);
        QVERIFY(!m_service->deposit(a.id, BankService::kMaxAmountPerTx + 1).ok);
        QCOMPARE(m_service->account(a.id)->balance, qint64(30000));
    }

    void withdraw_checksPinAndBalance()
    {
        const Account a = open(QStringLiteral("홍길동"), 10000);
        QVERIFY(!m_service->withdraw(a.id, 5000, QStringLiteral("9999")).ok);   // PIN 오류
        QVERIFY(!m_service->withdraw(a.id, 20000, QStringLiteral("2580")).ok);  // 잔액 부족
        QVERIFY(m_service->withdraw(a.id, 4000, QStringLiteral("2580")).ok);
        QCOMPARE(m_service->account(a.id)->balance, qint64(6000));

        const auto history = m_service->history(a.id);
        QCOMPARE(history.first().type, TxType::Withdraw);   // 최신순
        QCOMPARE(history.first().balanceAfter, qint64(6000));
    }

    // ================= 송금 =================
    void transfer_movesMoneyBetweenAccounts()
    {
        const Account a = open(QStringLiteral("김하나"), 100000);
        const Account b = open(QStringLiteral("이두리"), 0);
        QVERIFY(m_service->transfer(a.id, b.accountNumber, 30000, QStringLiteral("2580"), QStringLiteral("밥값")).ok);
        QCOMPARE(m_service->account(a.id)->balance, qint64(70000));
        QCOMPARE(m_service->account(b.id)->balance, qint64(30000));

        const auto out = m_service->history(a.id).first();
        const auto in = m_service->history(b.id).first();
        QCOMPARE(out.type, TxType::TransferOut);
        QCOMPARE(out.counterparty, b.accountNumber);
        QCOMPARE(in.type, TxType::TransferIn);
        QCOMPARE(in.counterparty, a.accountNumber);
        QCOMPARE(in.memo, QStringLiteral("밥값"));
    }

    void transfer_rejectsInvalidCases()
    {
        const Account a = open(QStringLiteral("김하나"), 10000);
        const Account b = open(QStringLiteral("이두리"), 0);
        QVERIFY(!m_service->transfer(a.id, a.accountNumber, 1000, QStringLiteral("2580")).ok);        // 자기 자신
        QVERIFY(!m_service->transfer(a.id, QStringLiteral("110-000-000000"), 1000, QStringLiteral("2580")).ok); // 없는 계좌
        QVERIFY(!m_service->transfer(a.id, b.accountNumber, 50000, QStringLiteral("2580")).ok);       // 잔액 부족
        QCOMPARE(m_service->account(a.id)->balance, qint64(10000));
        QCOMPARE(m_service->account(b.id)->balance, qint64(0));
    }

    // ================= 보안 =================
    void security_pinIsHashedWithUniqueSalt()
    {
        const Account a = open(QStringLiteral("김하나"));
        const Account b = open(QStringLiteral("이두리"));
        QVERIFY(!a.pinHash.contains("2580"));          // 평문 저장 안 함
        QCOMPARE(a.pinHash.size(), 32);
        QVERIFY(a.pinSalt != b.pinSalt);                // 같은 PIN이어도 salt가 달라서
        QVERIFY(a.pinHash != b.pinHash);                // 해시도 다르다
    }

    void security_locksAfterFiveWrongPins()
    {
        const Account a = open(QStringLiteral("홍길동"), 10000);
        for (int i = 0; i < BankService::kMaxPinFailures; ++i)
            QVERIFY(!m_service->withdraw(a.id, 1000, QStringLiteral("0000")).ok);
        QVERIFY(m_service->account(a.id)->locked);
        // 잠긴 뒤에는 맞는 PIN이어도 거래 불가
        QVERIFY(!m_service->withdraw(a.id, 1000, QStringLiteral("2580")).ok);
        QVERIFY(m_service->unlock(a.id).ok);
        QVERIFY(m_service->withdraw(a.id, 1000, QStringLiteral("2580")).ok);
    }

    void security_successResetsFailureCount()
    {
        const Account a = open(QStringLiteral("홍길동"), 10000);
        QVERIFY(!m_service->withdraw(a.id, 1000, QStringLiteral("0000")).ok);
        QCOMPARE(m_service->account(a.id)->failedPinCount, 1);
        QVERIFY(m_service->withdraw(a.id, 1000, QStringLiteral("2580")).ok);
        QCOMPARE(m_service->account(a.id)->failedPinCount, 0);
    }

    void security_changePin()
    {
        const Account a = open(QStringLiteral("홍길동"), 10000);
        QVERIFY(m_service->changePin(a.id, QStringLiteral("2580"), QStringLiteral("7391")).ok);
        QVERIFY(!m_service->withdraw(a.id, 1000, QStringLiteral("2580")).ok);
        QVERIFY(m_service->withdraw(a.id, 1000, QStringLiteral("7391")).ok);
    }
};

QTEST_GUILESS_MAIN(TestBankService)
#include "tst_bankservice.moc"
