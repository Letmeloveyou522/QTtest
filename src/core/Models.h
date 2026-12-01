#pragma once

#include <QDateTime>
#include <QString>
#include <QtGlobal>

// 계좌 한 건
struct Account {
    int id = -1;                 // 저장소가 부여하는 내부 ID
    QString accountNumber;       // 예: 110-123-456789
    QString ownerName;
    QString phone;
    qint64 balance = 0;          // 원 단위 (부동소수점 오차 방지를 위해 정수)
    QByteArray pinHash;          // PBKDF2-SHA256 결과
    QByteArray pinSalt;          // 계좌별 랜덤 salt
    int failedPinCount = 0;      // 연속 PIN 실패 횟수
    bool locked = false;         // 5회 실패 시 잠금
    QDateTime createdAt;
};

enum class TxType {
    Deposit,
    Withdraw,
    TransferIn,
    TransferOut,
};

// 거래 내역 한 건
struct Transaction {
    int id = -1;
    int accountId = -1;
    TxType type = TxType::Deposit;
    qint64 amount = 0;
    qint64 balanceAfter = 0;
    QString counterparty;        // 송금 상대 계좌번호
    QString memo;
    QDateTime timestamp;
};

inline QString txTypeToString(TxType t)
{
    switch (t) {
    case TxType::Deposit:     return QStringLiteral("DEPOSIT");
    case TxType::Withdraw:    return QStringLiteral("WITHDRAW");
    case TxType::TransferIn:  return QStringLiteral("TRANSFER_IN");
    case TxType::TransferOut: return QStringLiteral("TRANSFER_OUT");
    }
    return QStringLiteral("DEPOSIT");
}

inline TxType txTypeFromString(const QString &s)
{
    if (s == QLatin1String("WITHDRAW"))     return TxType::Withdraw;
    if (s == QLatin1String("TRANSFER_IN"))  return TxType::TransferIn;
    if (s == QLatin1String("TRANSFER_OUT")) return TxType::TransferOut;
    return TxType::Deposit;
}

// 화면 표시용 한글 이름
inline QString txTypeLabel(TxType t)
{
    switch (t) {
    case TxType::Deposit:     return QStringLiteral("입금");
    case TxType::Withdraw:    return QStringLiteral("출금");
    case TxType::TransferIn:  return QStringLiteral("송금 받음");
    case TxType::TransferOut: return QStringLiteral("송금 보냄");
    }
    return {};
}
