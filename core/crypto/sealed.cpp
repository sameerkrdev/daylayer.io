// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/crypto/sealed.h"

#include <openssl/evp.h>
#include <openssl/rand.h>

#include <iterator>
#include <limits>
#include <memory>

namespace daylayer::core {

namespace {

constexpr QByteArrayView kMark("DAYSEAL\x01"); // The last byte is the version.
constexpr int kNonce = 12;
constexpr int kTag = 16;

struct Free {
    void operator()(EVP_CIPHER_CTX* context) const { EVP_CIPHER_CTX_free(context); }
};
using Context = std::unique_ptr<EVP_CIPHER_CTX, Free>;

const unsigned char* bytes(QByteArrayView data) {
    // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast): OpenSSL's type for bytes.
    return reinterpret_cast<const unsigned char*>(data.data());
}
unsigned char* bytes(QByteArray& data, qsizetype from = 0) {
    // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast)
    return reinterpret_cast<unsigned char*>(std::next(data.data(), from));
}

// OpenSSL takes lengths as int.
bool fits(const QByteArray& data) {
    return data.size() < std::numeric_limits<int>::max();
}

QByteArray randomBytes(qsizetype count) {
    QByteArray result(count, Qt::Uninitialized);
    return RAND_bytes(bytes(result), static_cast<int>(count)) == 1 ? result : QByteArray();
}

QByteArray associatedFor(QByteArrayView kind) {
    return QByteArray(kMark.data(), kMark.size()).append(kind);
}

} // namespace

QByteArray newSealKey() {
    return randomBytes(kSealKeySize);
}

QByteArray encryptGcm(const QByteArray& key, const QByteArray& nonce, const QByteArray& associated,
                      const QByteArray& plain) {
    if (key.size() != kSealKeySize || nonce.size() != kNonce || !fits(plain) || !fits(associated)) {
        return {};
    }
    const Context context(EVP_CIPHER_CTX_new());
    QByteArray result(plain.size() + kTag, Qt::Uninitialized);
    int length = 0;
    int last = 0;
    // GCM's nonce has these 12 bytes unless told otherwise.
    const bool done =
        context != nullptr &&
        EVP_EncryptInit_ex(context.get(), EVP_aes_256_gcm(), nullptr, bytes(QByteArrayView(key)),
                           bytes(QByteArrayView(nonce))) == 1 &&
        EVP_EncryptUpdate(context.get(), nullptr, &length, bytes(QByteArrayView(associated)),
                          static_cast<int>(associated.size())) == 1 &&
        EVP_EncryptUpdate(context.get(), bytes(result), &length, bytes(QByteArrayView(plain)),
                          static_cast<int>(plain.size())) == 1 &&
        EVP_EncryptFinal_ex(context.get(), bytes(result, length), &last) == 1 &&
        length + last == plain.size() &&
        EVP_CIPHER_CTX_ctrl(context.get(), EVP_CTRL_GCM_GET_TAG, kTag,
                            bytes(result, plain.size())) == 1;
    return done ? result : QByteArray();
}

QByteArray seal(const QByteArray& key, QByteArrayView kind, const QByteArray& plain) {
    const QByteArray nonce = randomBytes(kNonce);
    const QByteArray encrypted = encryptGcm(key, nonce, associatedFor(kind), plain);
    return encrypted.isEmpty() ? QByteArray()
                               : QByteArray(kMark.data(), kMark.size()) + nonce + encrypted;
}

std::optional<QByteArray> unseal(const QByteArray& key, QByteArrayView kind,
                                 const QByteArray& sealed) {
    const qsizetype size = sealed.size() - kMark.size() - kNonce - kTag;
    if (key.size() != kSealKeySize || size < 0 || !sealed.startsWith(kMark) || !fits(sealed)) {
        return std::nullopt;
    }
    const QByteArrayView nonce = QByteArrayView(sealed).sliced(kMark.size(), kNonce);
    const QByteArrayView encrypted = QByteArrayView(sealed).sliced(kMark.size() + kNonce, size);
    QByteArray tag = sealed.last(kTag);
    const QByteArray associated = associatedFor(kind);
    const Context context(EVP_CIPHER_CTX_new());
    QByteArray result(size + kTag, Qt::Uninitialized); // Never empty: OpenSSL gets no null.
    int length = 0;
    int last = 0;
    const bool done =
        context != nullptr &&
        EVP_DecryptInit_ex(context.get(), EVP_aes_256_gcm(), nullptr, bytes(QByteArrayView(key)),
                           bytes(nonce)) == 1 &&
        EVP_DecryptUpdate(context.get(), nullptr, &length, bytes(QByteArrayView(associated)),
                          static_cast<int>(associated.size())) == 1 &&
        EVP_DecryptUpdate(context.get(), bytes(result), &length, bytes(encrypted),
                          static_cast<int>(size)) == 1 &&
        EVP_CIPHER_CTX_ctrl(context.get(), EVP_CTRL_GCM_SET_TAG, kTag, bytes(tag)) == 1 &&
        // Fails unless the tag is right.
        EVP_DecryptFinal_ex(context.get(), bytes(result, length), &last) == 1 &&
        length + last == size;
    if (!done) {
        return std::nullopt; // What came out before the tag was checked is thrown away.
    }
    result.truncate(size);
    return result;
}

} // namespace daylayer::core
