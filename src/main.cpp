#include "core/BankService.h"
#include "core/MemoryAccountStore.h"
#include "ui/MainWindow.h"

#ifdef HAS_QT_SQL
#include "core/SqliteAccountStore.h"
#endif

#include <QApplication>
#include <QDir>
#include <QFont>
#include <QFontDatabase>
#include <QStandardPaths>
#include <memory>

namespace {

constexpr auto kDemoPin = "2580";

// 데모용 샘플 계좌 (웹 버전 또는 --demo 옵션으로 실행할 때)
void seedDemoData(BankService &service)
{
    Account a, b;
    service.openAccount(QStringLiteral("김하나"), QStringLiteral("010-1111-2222"), kDemoPin, 1500000, &a);
    service.openAccount(QStringLiteral("이두리"), QStringLiteral("010-3333-4444"), kDemoPin, 320000, &b);
    service.openAccount(QStringLiteral("박세나"), QStringLiteral("010-5555-6666"), kDemoPin, 0);
    service.withdraw(a.id, 50000, kDemoPin, QStringLiteral("ATM 출금"));
    service.transfer(a.id, b.accountNumber, 100000, kDemoPin, QStringLiteral("점심값"));
}

} // namespace

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);
    QApplication::setApplicationName(QStringLiteral("QtSimpleBank"));
    QApplication::setOrganizationName(QStringLiteral("QtSimpleBank"));

#ifdef BANK_EMBED_KOREAN_FONT
    // 웹 버전: 앱에 넣어둔 나눔고딕을 등록하고 기본 폰트로 지정 (안 하면 한글이 네모로 보임)
    const int fontId = QFontDatabase::addApplicationFont(QStringLiteral(":/resources/fonts/NanumGothic-Regular.ttf"));
    const QStringList families = QFontDatabase::applicationFontFamilies(fontId);
    if (!families.isEmpty()) {
        QFont font(families.first());
        font.setPointSize(10);
        QApplication::setFont(font);
    } else {
        qWarning("한글 폰트를 불러오지 못했습니다.");
    }
#endif

#ifdef Q_OS_WASM
    const bool demoMode = true;   // 웹 버전은 새로고침하면 데이터가 사라지므로 항상 데모 데이터로 시작
#else
    const bool demoMode = app.arguments().contains(QStringLiteral("--demo"));
#endif

    // ---- 저장소 선택: SQLite를 쓸 수 있으면 SQLite, 아니면 메모리 ----
    std::unique_ptr<AccountStore> store;
    QString storageInfo;
#ifdef HAS_QT_SQL
    if (SqliteAccountStore::isDriverAvailable()) {
        QString dbPath;
        if (demoMode) {
            dbPath = QStringLiteral(":memory:");
            storageInfo = QStringLiteral("SQLite (메모리, 데모)");
        } else {
            const QString dir = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
            QDir().mkpath(dir);
            dbPath = dir + QStringLiteral("/bank.db");
            storageInfo = QStringLiteral("SQLite (%1)").arg(QDir::toNativeSeparators(dbPath));
        }
        auto sqlite = std::make_unique<SqliteAccountStore>(dbPath);
        QString error;
        if (sqlite->open(&error))
            store = std::move(sqlite);
        else
            qWarning("SQLite를 열 수 없어 메모리 저장소로 대체합니다: %s", qPrintable(error));
    }
#endif
    if (!store) {
        store = std::make_unique<MemoryAccountStore>();
        store->open(nullptr);
        storageInfo = QStringLiteral("메모리 (프로그램 종료 시 삭제)");
    }

    BankService service(*store);
    if (demoMode && service.search(QString()).isEmpty())
        seedDemoData(service);

    MainWindow window(service, storageInfo);
    if (demoMode) {
        window.showBanner(QObject::tr("데모 모드입니다. 샘플 계좌의 PIN은 모두 %1이고, 새로고침하면 처음 상태로 돌아갑니다.")
                              .arg(QLatin1String(kDemoPin)));
    }
    window.show();
    return app.exec();
}
