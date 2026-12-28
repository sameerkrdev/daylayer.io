// SPDX-License-Identifier: GPL-3.0-or-later
#include "emoji_uses.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSettings>

#include <algorithm>
#include <cmath>

namespace daylayer::app {

using namespace Qt::StringLiterals;

namespace {

constexpr double kHalfLifeDays = 14;
constexpr double kSecondsPerDay = 86400;

QJsonObject readJson(const QSettings& settings, const QString& key) {
    return QJsonDocument::fromJson(settings.value(key).toString().toUtf8()).object();
}

QString toJson(const QJsonObject& object) {
    return QString::fromUtf8(QJsonDocument(object).toJson(QJsonDocument::Compact));
}

} // namespace

double frecency(int count, double ageDays) {
    return count * std::exp2(-std::max(0.0, ageDays) / kHalfLifeDays);
}

QString withTone(const QString& emoji, int tone) {
    // The five skin tone modifiers, lightest first.
    static const QStringList kModifiers{u"🏻"_s, u"🏼"_s, u"🏽"_s, u"🏾"_s, u"🏿"_s};
    const QString modifier = kModifiers.value(tone - 1);
    if (modifier.isEmpty() || emoji.isEmpty()) {
        return emoji;
    }
    // Unicode's rule: the modifier after the first character, in place of U+FE0F there.
    const qsizetype first = emoji.at(0).isHighSurrogate() ? 2 : 1;
    const qsizetype selector = emoji.mid(first, 1) == u"\uFE0F" ? 1 : 0;
    return emoji.left(first) + modifier + emoji.mid(first + selector);
}

QVariantList emojiFor(const QStringList& lines, const QString& word, int most) {
    QVariantList first;
    QVariantList others;
    const QString start = QString(word).replace(u'_', u' ');
    for (const QString& line : lines) {
        const QStringList fields = line.split(u'\t');
        if (fields.size() < 3 || fields.at(2) == u"symbol") {
            continue;
        }
        const QVariantMap one{{u"text"_s, fields.at(0)}, {u"name"_s, fields.at(1)}};
        if (fields.at(1).startsWith(start, Qt::CaseInsensitive)) {
            first.append(one);
        } else if ((u' ' + fields.at(1) + u' ' + fields.at(2))
                       .contains(u' ' + start, Qt::CaseInsensitive)) {
            others.append(one);
        }
        if (first.size() >= most) {
            break;
        }
    }
    first << others;
    return first.first(std::min<qsizetype>(first.size(), most));
}

QString codePoints(const QString& text) {
    QStringList result;
    for (const char32_t point : text.toUcs4()) {
        constexpr int kWidth = 4;
        constexpr int kBase = 16;
        result.append(u"U+"_s +
                      QString::number(point, kBase).toUpper().rightJustified(kWidth, u'0'));
    }
    return result.join(u' ');
}

EmojiUses::EmojiUses() {
    const QSettings settings;
    const QJsonObject uses = readJson(settings, u"emoji/uses"_s);
    for (auto use = uses.begin(); use != uses.end(); ++use) {
        const QJsonArray fields = use.value().toArray();
        m_uses.insert(use.key(),
                      {.count = fields.at(0).toInt(),
                       .last = QDateTime::fromString(fields.at(1).toString(), Qt::ISODate)});
    }
    m_pinned = settings.value(u"emoji/pinned"_s).toStringList();
    const QJsonObject words = readJson(settings, u"emoji/words"_s);
    for (auto word = words.begin(); word != words.end(); ++word) {
        m_words.insert(word.key(), word.value().toString());
    }
}

void EmojiUses::use(const QString& emoji, const QDateTime& now) {
    Use& use = m_uses[emoji];
    ++use.count;
    use.last = now;
    save();
}

double EmojiUses::score(const QString& emoji, const QDateTime& now) const {
    const auto use = m_uses.constFind(emoji);
    if (use == m_uses.constEnd()) {
        return 0;
    }
    return frecency(use->count, static_cast<double>(use->last.secsTo(now)) / kSecondsPerDay);
}

QStringList EmojiUses::frequent(const QDateTime& now, qsizetype most) const {
    QStringList used;
    for (auto use = m_uses.begin(); use != m_uses.end(); ++use) {
        if (!m_pinned.contains(use.key())) {
            used.append(use.key());
        }
    }
    std::ranges::sort(used, [this, &now](const QString& one, const QString& other) {
        const double a = score(one, now);
        const double b = score(other, now);
        return a != b ? a > b : one < other; // The same order every time.
    });
    return (m_pinned + used).mid(0, most);
}

void EmojiUses::setPinned(const QString& emoji, bool pinned) {
    m_pinned.removeAll(emoji);
    if (pinned) {
        m_pinned.append(emoji);
    }
    save();
}

void EmojiUses::setWords(const QString& emoji, const QString& words) {
    if (words.trimmed().isEmpty()) {
        m_words.remove(emoji);
    } else {
        m_words.insert(emoji, words.trimmed());
    }
    save();
}

void EmojiUses::save() const {
    QJsonObject uses;
    for (auto use = m_uses.begin(); use != m_uses.end(); ++use) {
        uses.insert(use.key(), QJsonArray{use->count, use->last.toString(Qt::ISODate)});
    }
    QJsonObject words;
    for (auto word = m_words.begin(); word != m_words.end(); ++word) {
        words.insert(word.key(), word.value());
    }
    QSettings settings;
    settings.setValue(u"emoji/uses"_s, toJson(uses));
    settings.setValue(u"emoji/pinned"_s, m_pinned);
    settings.setValue(u"emoji/words"_s, toJson(words));
}

} // namespace daylayer::app
