// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QByteArray>
#include <QList>

namespace daylayer::core {

// `data` as a QR code (ISO/IEC 18004, byte mode, error correction M): one entry per row, one
// byte per square, 1 for dark, without the empty border it needs. Empty when there is nothing or
// more than 666 bytes.
[[nodiscard]] QList<QByteArray> qrCode(const QByteArray& data);

} // namespace daylayer::core
