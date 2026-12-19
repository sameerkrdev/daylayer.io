// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <functional>
#include <numeric>
#include <optional>
#include <span>
#include <utility>
#include <vector>

namespace daylayer::core {

// Joins pictures of one area, taken while its content scrolls, into one tall picture (CAP-025).
//
// How far the content moved is the shift at which the most rows of two pictures look alike. Rows
// are compared by the brightness of some columns, and columns in which nothing changed do not
// count. So a fixed header, a sidebar or a moving picture only has to leave enough of the rest.
//
// Each picture replaces all but its top third. A row's final look is thus from when it was a third
// of the way down, so things that float over the content near the top or bottom do not repeat.
class ScrollStitcher {
public:
    enum class Result : std::uint8_t {
        Still, // Nothing new at the bottom.
        Grown,
        Lost, // It does not continue what is there: scrolled too far at once, or another page.
        Full, // It has kMaxHeight rows.
    };

    static constexpr int kMaxHeight = 30000; // Qt paints no more than 32767 rows.
    static constexpr int kBytesPerPixel = 4;

    // `pixels` are tightly packed rows of four bytes a pixel.
    Result add(std::span<const std::uint8_t> pixels, int width, int height) {
        const std::size_t stride = static_cast<std::size_t>(width) * kBytesPerPixel;
        if (width <= 0 || height < kMinHeight ||
            pixels.size() < stride * static_cast<std::size_t>(height)) {
            return Result::Lost;
        }
        if (m_bytes.empty()) {
            m_width = width;
            m_view = height;
            m_stride = stride;
            m_last = rowsOf(pixels);
            write(pixels, 0);
            return Result::Grown;
        }
        if (width != m_width || height != m_view) {
            return Result::Lost;
        }
        Rows rows = rowsOf(pixels);
        const std::optional<int> shift = rows == m_last ? 0 : shiftTo(rows);
        if (!shift) {
            return Result::Lost;
        }
        // The old rows stay when nothing moved, so that a very slow scroll adds up.
        if (*shift != 0) {
            m_last = std::move(rows);
            m_lastShift = *shift;
            m_top += *shift;
        }
        if (m_top < m_deepest) {
            return Result::Still; // Scrolled back up.
        }
        const bool grown = m_top > m_deepest;
        m_deepest = m_top;
        write(pixels, m_view / 3);
        if (this->height() >= kMaxHeight) {
            return Result::Full;
        }
        return grown ? Result::Grown : Result::Still;
    }

    [[nodiscard]] int width() const { return m_width; }
    [[nodiscard]] int height() const {
        return m_stride == 0 ? 0 : static_cast<int>(m_bytes.size() / m_stride);
    }
    // Packed like the pictures.
    [[nodiscard]] std::span<std::uint8_t> bytes() { return m_bytes; }

private:
    static constexpr int kMinHeight = 48;
    static constexpr std::size_t kColumns = 32;
    static constexpr int kNoise = 4;           // Of the 765 steps that a column's brightness has.
    static constexpr double kAlike = 0.6;      // Share of rows that must match at a shift,
    static constexpr double kUnmoved = 0.5;    // and at none to say that only the content changed.
    static constexpr int kMinRows = 8;         // Rows with something in them that say anything.
    static constexpr double kNearer = 0.00005; // Between equal shifts, the one like the last wins.

    using Row = std::array<std::int16_t, kColumns>;
    using Rows = std::vector<Row>;

    // One picture's rows in the columns that count, and how much a row differs from its
    // neighbours: the most that a shift by half a pixel can change it, and nothing on blank rows.
    struct Marks {
        Rows rows;
        std::vector<int> contrast;
        std::vector<int> telling; // Rows that are not blank.
    };

    [[nodiscard]] Rows rowsOf(std::span<const std::uint8_t> pixels) const {
        Rows rows(static_cast<std::size_t>(m_view));
        const auto width = static_cast<std::size_t>(m_width);
        for (std::size_t y = 0; y < rows.size(); ++y) {
            const auto line = pixels.subspan(y * m_stride, m_stride);
            for (std::size_t column = 0; column < kColumns; ++column) {
                const std::size_t from = column * width / kColumns;
                const std::size_t to = std::max(from + 1, (column + 1) * width / kColumns);
                std::uint32_t sum = 0;
                for (std::size_t x = from * kBytesPerPixel; x < to * kBytesPerPixel;
                     x += kBytesPerPixel) {
                    sum += std::uint32_t{line[x]} + line[x + 1] + line[x + 2];
                }
                rows[y].at(column) = static_cast<std::int16_t>(sum / (to - from));
            }
        }
        return rows;
    }

    static int difference(const Row& a, const Row& b) {
        return std::inner_product(a.begin(), a.end(), b.begin(), 0, std::plus<>(),
                                  [](int x, int y) { return std::abs(x - y); });
    }

    // `noise` is kNoise for all columns that count.
    static Marks marksOf(Rows rows, const std::array<bool, kColumns>& counts, int noise) {
        for (Row& row : rows) {
            for (std::size_t i = 0; i < kColumns; ++i) {
                row.at(i) = counts.at(i) ? row.at(i) : std::int16_t{0};
            }
        }
        Marks marks{.rows = std::move(rows), .contrast = {}, .telling = {}};
        const std::size_t count = marks.rows.size();
        marks.contrast.resize(count);
        for (std::size_t y = 1; y < count; ++y) {
            const int step = difference(marks.rows[y], marks.rows[y - 1]);
            marks.contrast[y] = std::max(marks.contrast[y], step);
            marks.contrast[y - 1] = std::max(marks.contrast[y - 1], step);
            if (step > noise) {
                marks.telling.push_back(static_cast<int>(y));
            }
        }
        return marks;
    }

    struct Match {
        int alike = 0;
        int seen = 0;

        [[nodiscard]] double share() const {
            return seen == 0 ? 0 : static_cast<double>(alike) / seen;
        }
    };

    // Looks for the telling rows of `a` in `b`, `shift` rows further down.
    static void compare(const Marks& a, const Marks& b, int shift, int noise, Match& match) {
        const int count = static_cast<int>(b.rows.size());
        for (const int y : a.telling) {
            const int other = y + shift;
            if (other < 0 || other >= count) {
                continue;
            }
            const auto at = static_cast<std::size_t>(y);
            ++match.seen;
            match.alike += difference(a.rows[at], b.rows[static_cast<std::size_t>(other)]) <=
                                   noise + (a.contrast[at] / 2)
                               ? 1
                               : 0;
        }
    }

    // How many rows the content moved up since the last picture; nothing if that is unclear.
    [[nodiscard]] std::optional<int> shiftTo(const Rows& rows) const {
        std::array<bool, kColumns> counts{};
        for (std::size_t y = 0; y < rows.size(); ++y) {
            for (std::size_t i = 0; i < kColumns; ++i) {
                counts.at(i) = counts.at(i) || std::abs(rows[y].at(i) - m_last[y].at(i)) > kNoise;
            }
        }
        const int noise =
            kNoise *
            static_cast<int>(std::max<std::ptrdiff_t>(1, std::ranges::count(counts, true)));
        const Marks now = marksOf(rows, counts, noise);
        const Marks before = marksOf(m_last, counts, noise);
        const auto matchAt = [&](int shift) {
            Match match;
            compare(now, before, shift, noise, match);
            compare(before, now, -shift, noise, match);
            return match;
        };
        const int enough =
            std::max(kMinRows, static_cast<int>(now.telling.size() + before.telling.size()) / 10);
        // Further than this would leave rows that no picture showed outside its top third.
        const int furthest = m_view * 2 / 3;
        int best = 0;
        double bestScore = 0;
        double bestShare = 0;
        for (int shift = -furthest; shift <= furthest; ++shift) {
            const Match match = matchAt(shift);
            const double score = match.share() - (kNearer * std::abs(shift - m_lastShift));
            if (match.seen >= enough && score > bestScore) {
                best = shift;
                bestScore = score;
                bestShare = match.share();
            }
        }
        if (bestShare >= kAlike) {
            return best;
        }
        const Match unmoved = matchAt(0);
        // Too little to see, such as a blinking cursor on an empty page, is no movement either.
        if (unmoved.seen < kMinRows || unmoved.share() >= kUnmoved) {
            return 0;
        }
        return std::nullopt;
    }

    // Puts the picture's rows from `from` on into the result, at its place.
    void write(std::span<const std::uint8_t> pixels, int from) {
        const int end = std::min(m_deepest + m_view, kMaxHeight);
        const int begin = m_deepest + from;
        if (end <= begin) {
            return;
        }
        m_bytes.resize(std::max(m_bytes.size(), static_cast<std::size_t>(end) * m_stride));
        const auto rows = pixels.subspan(static_cast<std::size_t>(from) * m_stride,
                                         static_cast<std::size_t>(end - begin) * m_stride);
        std::ranges::copy(rows,
                          std::span(m_bytes)
                              .subspan(static_cast<std::size_t>(begin) * m_stride, rows.size())
                              .begin());
    }

    int m_width = 0;
    int m_view = 0; // Rows of one picture.
    std::size_t m_stride = 0;
    int m_top = 0;     // Where the last picture is in the result.
    int m_deepest = 0; // The lowest place any had.
    int m_lastShift = 0;
    Rows m_last;
    std::vector<std::uint8_t> m_bytes;
};

} // namespace daylayer::core
