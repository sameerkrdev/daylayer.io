// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QByteArrayView>

#include <algorithm>
#include <cmath>
#include <optional>
#include <vector>

namespace daylayer::app {

// Nearest-rank percentile, p in (0, 100]. nullopt for no samples.
inline std::optional<double> percentile(std::vector<double> samples, double p) {
    if (samples.empty()) {
        return std::nullopt;
    }
    std::ranges::sort(samples);
    const auto rank =
        static_cast<std::size_t>(std::ceil(p / 100.0 * static_cast<double>(samples.size())));
    return samples.at(std::clamp<std::size_t>(rank, 1, samples.size()) - 1);
}

// Value in kB of a field such as "Rss" in /proc/<pid>/smaps_rollup text.
inline std::optional<long long> smapsFieldKb(QByteArrayView text, QByteArrayView field) {
    for (qsizetype start = 0; start < text.size();) {
        qsizetype end = text.indexOf('\n', start);
        if (end < 0) {
            end = text.size();
        }
        const QByteArrayView line = text.sliced(start, end - start);
        start = end + 1;
        if (!line.startsWith(field) || line.size() <= field.size() || line[field.size()] != ':') {
            continue;
        }
        QByteArrayView value = line.sliced(field.size() + 1).trimmed();
        if (!value.endsWith(" kB")) {
            return std::nullopt;
        }
        value.chop(3);
        bool ok = false;
        const long long kb = value.trimmed().toLongLong(&ok);
        return ok ? std::optional(kb) : std::nullopt;
    }
    return std::nullopt;
}

} // namespace daylayer::app
