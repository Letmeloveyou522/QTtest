#include "PinHasher.h"

#include <QCryptographicHash>
#include <QPasswordDigestor>
#include <QRandomGenerator>

namespace {
// 반복 횟수가 클수록 무차별 대입이 느려지지만, PIN은 4자리(1만 가지)라 해시만으로는 한계가 있다.
// 그래서 실제 방어는 5회 실패 잠금이 맡고, 반복 횟수는 웹(WebAssembly)에서도 빠르게 돌도록 적당히 둔다.
constexpr int kIterations = 20000;
constexpr int kKeyLength = 32;       // 256bit
constexpr int kSaltLength = 16;
} // namespace

namespace PinHasher {

QByteArray generateSalt()
{
    QByteArray salt(kSaltLength, Qt::Uninitialized);
    auto *rng = QRandomGenerator::system();  // OS의 암호학적 난수 사용
    for (int i = 0; i < kSaltLength; ++i)
        salt[i] = static_cast<char>(rng->bounded(256));
    return salt;
}

QByteArray hash(const QString &pin, const QByteArray &salt)
{
    return QPasswordDigestor::deriveKeyPbkdf2(QCryptographicHash::Sha256,
                                              pin.toUtf8(), salt, kIterations, kKeyLength);
}

bool verify(const QString &pin, const QByteArray &salt, const QByteArray &expectedHash)
{
    const QByteArray actual = hash(pin, salt);
    if (actual.size() != expectedHash.size())
        return false;
    // 비교 시간이 일치 위치에 따라 달라지지 않도록 전체를 다 비교 (타이밍 공격 방지)
    unsigned char diff = 0;
    for (int i = 0; i < actual.size(); ++i)
        diff |= static_cast<unsigned char>(actual[i] ^ expectedHash[i]);
    return diff == 0;
}

} // namespace PinHasher
