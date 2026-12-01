#pragma once

#include <QByteArray>
#include <QString>

// PIN을 평문으로 저장하지 않고 PBKDF2-HMAC-SHA256으로 해시해서 저장한다.
namespace PinHasher {

QByteArray generateSalt();
QByteArray hash(const QString &pin, const QByteArray &salt);
bool verify(const QString &pin, const QByteArray &salt, const QByteArray &expectedHash);

} // namespace PinHasher
