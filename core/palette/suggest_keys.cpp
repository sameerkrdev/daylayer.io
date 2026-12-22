// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/palette/suggest_keys.h"

namespace daylayer::core {

using namespace Qt::StringLiterals;

QString suggestKeys(const QString& title, const QStringList& taken) {
    // GNOME's terminal and "show the desktop" on Ubuntu.
    static const QStringList desktop{u"Ctrl+Alt+T"_s, u"Ctrl+Alt+D"_s};
    QString letters;
    const QStringList words = title.toUpper().split(u' ', Qt::SkipEmptyParts);
    for (const QString& word : words) {
        letters += word.at(0);
    }
    letters += title.toUpper();
    for (const QChar letter : std::as_const(letters)) {
        const QString keys = u"Ctrl+Alt+"_s + letter;
        if (letter >= u'A' && letter <= u'Z' && !desktop.contains(keys) && !taken.contains(keys)) {
            return keys;
        }
    }
    return {};
}

} // namespace daylayer::core
