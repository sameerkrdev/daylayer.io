// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/text/qr_code.h"

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstdlib>
#include <utility>

namespace daylayer::core {

namespace {

constexpr int kMaxVersion = 20;
// For error correction M, by version.
constexpr std::array<int, kMaxVersion + 1> kCheckBytes{0,  10, 16, 26, 18, 24, 16, 18, 22, 22, 26,
                                                       30, 22, 22, 24, 24, 28, 28, 26, 26, 26};
constexpr std::array<int, kMaxVersion + 1> kBlocks{0, 1, 1, 1, 2,  2,  4,  4,  4,  5, 5,
                                                   5, 8, 9, 9, 10, 10, 11, 13, 14, 16};

template <typename Array> int at(const Array& array, int index) {
    return array.at(static_cast<std::size_t>(index));
}

// Squares left for data and check bits once the fixed patterns are drawn.
int dataSquares(int version) {
    int squares = (((16 * version) + 128) * version) + 64;
    if (version >= 2) {
        const int patterns = (version / 7) + 2;
        squares -= (((25 * patterns) - 10) * patterns) - 55;
    }
    return version >= 7 ? squares - 36 : squares;
}

int dataBytes(int version) {
    return (dataSquares(version) / 8) - (at(kCheckBytes, version) * at(kBlocks, version));
}

int lengthBits(int version) {
    return version < 10 ? 8 : 16;
}

// Multiplication in GF(2^8) with the polynomial 0x11D.
std::uint8_t times(std::uint8_t a, std::uint8_t b) {
    unsigned product = 0;
    for (int bit = 7; bit >= 0; --bit) {
        product = (product << 1) ^ ((product >> 7) * 0x11D);
        product ^= ((static_cast<unsigned>(b) >> bit) & 1U) * a;
    }
    return static_cast<std::uint8_t>(product);
}

// The Reed-Solomon check bytes of a block.
QByteArray checkBytes(const QByteArray& block, int count) {
    QByteArray divisor(count, '\0');
    divisor[count - 1] = 1;
    std::uint8_t root = 1;
    for (int i = 0; i < count; ++i) {
        for (int j = 0; j < count; ++j) {
            auto value = times(static_cast<std::uint8_t>(divisor.at(j)), root);
            if (j + 1 < count) {
                value ^= static_cast<std::uint8_t>(divisor.at(j + 1));
            }
            divisor[j] = static_cast<char>(value);
        }
        root = times(root, 2);
    }
    QByteArray result(count, '\0');
    for (const char byte : block) {
        const auto factor = static_cast<std::uint8_t>(byte ^ result.at(0));
        result = result.sliced(1) + '\0';
        for (int i = 0; i < count; ++i) {
            result[i] = static_cast<char>(static_cast<std::uint8_t>(result.at(i)) ^
                                          times(static_cast<std::uint8_t>(divisor.at(i)), factor));
        }
    }
    return result;
}

// The data with its header, filled up to the size of the version.
QByteArray padded(const QByteArray& data, int version) {
    QByteArray bits;
    const auto append = [&bits](int value, int count) {
        for (int i = count - 1; i >= 0; --i) {
            bits += static_cast<char>((value >> i) & 1);
        }
    };
    append(4, 4); // Byte mode.
    append(static_cast<int>(data.size()), lengthBits(version));
    for (const char byte : data) {
        append(static_cast<std::uint8_t>(byte), 8);
    }
    const int capacity = dataBytes(version) * 8;
    append(0, std::min(4, capacity - static_cast<int>(bits.size())));
    append(0, (8 - (static_cast<int>(bits.size()) % 8)) % 8);
    for (int fill = 0xEC; bits.size() < capacity; fill ^= 0xEC ^ 0x11) {
        append(fill, 8);
    }
    QByteArray bytes(bits.size() / 8, '\0');
    for (qsizetype i = 0; i < bits.size(); ++i) {
        bytes[i / 8] = static_cast<char>((bytes.at(i / 8) << 1) | bits.at(i));
    }
    return bytes;
}

// Splits the data into blocks, adds check bytes to each and weaves the blocks together.
QByteArray woven(const QByteArray& data, int version) {
    const int blocks = at(kBlocks, version);
    const int check = at(kCheckBytes, version);
    const int total = dataSquares(version) / 8;
    const int shortBlocks = blocks - (total % blocks);
    const int shortData = (total / blocks) - check;
    QList<QByteArray> dataParts;
    QList<QByteArray> checkParts;
    qsizetype start = 0;
    for (int i = 0; i < blocks; ++i) {
        const int size = shortData + (i < shortBlocks ? 0 : 1);
        dataParts.append(data.sliced(start, size));
        checkParts.append(checkBytes(dataParts.constLast(), check));
        start += size;
    }
    QByteArray result;
    const auto weave = [&result](const QList<QByteArray>& parts, int size) {
        for (int i = 0; i < size; ++i) {
            for (const QByteArray& part : parts) {
                if (i < part.size()) {
                    result += part.at(i);
                }
            }
        }
    };
    weave(dataParts, shortData + 1);
    weave(checkParts, check);
    return result;
}

class Drawing {
public:
    explicit Drawing(int version)
        : m_version(version), m_dark(m_size, QByteArray(m_size, '\0')), m_fixed(m_dark) {
        drawFixed();
    }

    QList<QByteArray> finished(const QByteArray& bytes) {
        drawData(bytes);
        return m_dark;
    }

private:
    void set(int x, int y, bool dark) {
        m_dark[y][x] = dark ? 1 : 0;
        m_fixed[y][x] = 1;
    }

    // A square of rings around (x, y): the corner marks and, without a border, the small ones.
    void drawRings(int centerX, int centerY, int radius, bool corner) {
        for (int dy = -radius; dy <= radius; ++dy) {
            for (int dx = -radius; dx <= radius; ++dx) {
                const int x = centerX + dx;
                const int y = centerY + dy;
                const int ring = std::max(std::abs(dx), std::abs(dy));
                if (x >= 0 && y >= 0 && x < m_size && y < m_size) {
                    set(x, y, corner ? ring != 2 && ring != 4 : ring != 1);
                }
            }
        }
    }

    void drawFixed() {
        for (int i = 0; i < m_size; ++i) {
            set(6, i, i % 2 == 0);
            set(i, 6, i % 2 == 0);
        }
        QList<int> centers;
        if (m_version >= 2) {
            const int count = (m_version / 7) + 2;
            const int step = (((m_version * 8) + (count * 3) + 5) / ((count * 4) - 4)) * 2;
            for (int i = 0; i + 1 < count; ++i) {
                centers.prepend(m_size - 7 - (i * step));
            }
            centers.prepend(6);
        }
        const int last = m_size - 7;
        for (const int y : std::as_const(centers)) {
            for (const int x : std::as_const(centers)) {
                const bool atCorner =
                    (x == 6 && y == 6) || (x == 6 && y == last) || (x == last && y == 6);
                if (!atCorner) {
                    drawRings(x, y, 2, false);
                }
            }
        }
        drawRings(3, 3, 4, true);
        drawRings(m_size - 4, 3, 4, true);
        drawRings(3, m_size - 4, 4, true);
        drawFormat();
        drawVersion();
    }

    // `data` followed by its check bits.
    static int checked(int data, int polynomial, int count) {
        int rest = data;
        for (int i = 0; i < count; ++i) {
            rest = (rest << 1) ^ ((rest >> (count - 1)) * polynomial);
        }
        return (data << count) | rest;
    }

    // Error correction M (0) and mask 0.
    void drawFormat() {
        const int bits = checked(0, 0x537, 10) ^ 0x5412;
        const auto bit = [bits](int i) { return ((bits >> i) & 1) != 0; };
        for (int i = 0; i < 6; ++i) {
            set(8, i, bit(i));
        }
        set(8, 7, bit(6));
        set(8, 8, bit(7));
        set(7, 8, bit(8));
        for (int i = 9; i < 15; ++i) {
            set(14 - i, 8, bit(i));
        }
        for (int i = 0; i < 8; ++i) {
            set(m_size - 1 - i, 8, bit(i));
        }
        for (int i = 8; i < 15; ++i) {
            set(8, m_size - 15 + i, bit(i));
        }
        set(8, m_size - 8, true);
    }

    void drawVersion() {
        if (m_version < 7) {
            return;
        }
        const int bits = checked(m_version, 0x1F25, 12);
        for (int i = 0; i < 18; ++i) {
            const bool dark = ((bits >> i) & 1) != 0;
            set(m_size - 11 + (i % 3), i / 3, dark);
            set(i / 3, m_size - 11 + (i % 3), dark);
        }
    }

    // The bits go up and down in columns two wide, from the right; mask 0 flips every other one.
    void drawData(const QByteArray& bytes) {
        qsizetype next = 0;
        const auto place = [&](int x, int y) {
            if (m_fixed.at(y).at(x) != 0) {
                return;
            }
            const bool bit =
                next < bytes.size() * 8 &&
                ((static_cast<std::uint8_t>(bytes.at(next / 8)) >> (7 - (next % 8))) & 1) != 0;
            m_dark[y][x] = bit != ((x + y) % 2 == 0) ? 1 : 0;
            ++next;
        };
        for (int right = m_size - 1; right >= 1; right -= 2) {
            if (right == 6) {
                right = 5;
            }
            const bool up = ((right + 1) & 2) == 0;
            for (int i = 0; i < m_size; ++i) {
                const int y = up ? m_size - 1 - i : i;
                place(right, y);
                place(right - 1, y);
            }
        }
    }

    int m_version;
    int m_size = (4 * m_version) + 17;
    QList<QByteArray> m_dark;
    QList<QByteArray> m_fixed; // 1 for squares that hold no data.
};

} // namespace

QList<QByteArray> qrCode(const QByteArray& data) {
    if (data.isEmpty()) {
        return {};
    }
    for (int version = 1; version <= kMaxVersion; ++version) {
        if (4 + lengthBits(version) + (data.size() * 8) <= qsizetype{dataBytes(version)} * 8) {
            return Drawing(version).finished(woven(padded(data, version), version));
        }
    }
    return {};
}

} // namespace daylayer::core
