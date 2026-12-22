// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QByteArray>
#include <QByteArrayView>

#include <optional>

// Encryption of what Daylayer keeps on the disk (ADR 0031): AES-256-GCM from OpenSSL. A sealed
// text is a mark with the version, a nonce that is random each time, the encrypted bytes and the
// tag. `kind` says what it is, such as "clipboard history"; it is checked but not stored, so that
// one sealed file cannot take the place of another.
namespace daylayer::core {

constexpr qsizetype kSealKeySize = 32;

// A random key. Empty when the system gave no random numbers.
[[nodiscard]] QByteArray newSealKey();
// Empty when it failed, which includes a key of another size.
[[nodiscard]] QByteArray seal(const QByteArray& key, QByteArrayView kind, const QByteArray& plain);
// Nothing for another key or kind, or when one bit was changed.
[[nodiscard]] std::optional<QByteArray> unseal(const QByteArray& key, QByteArrayView kind,
                                               const QByteArray& sealed);

// The cipher itself, for the tests with known answers: the encrypted bytes, then the tag.
[[nodiscard]] QByteArray encryptGcm(const QByteArray& key, const QByteArray& nonce,
                                    const QByteArray& associated, const QByteArray& plain);

} // namespace daylayer::core
