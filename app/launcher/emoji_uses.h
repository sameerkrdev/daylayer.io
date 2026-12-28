// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QDateTime>
#include <QHash>
#include <QString>
#include <QStringList>
#include <QVariantList>

namespace daylayer::app {

// The weight of `count` picks of an emoji, the last one `ageDays` ago, for the "frecency" order:
// it halves every two weeks.
[[nodiscard]] double frecency(int count, double ageDays);
// `emoji` with skin tone `tone`, 1 (light) to 5 (dark), or as it is for 0. Only for an emoji that
// takes a tone.
[[nodiscard]] QString withTone(const QString& emoji, int tone);
// Emoji for a word after ":", as [{text, name}] (NOT-072): names that start with it, then others
// with a word that does. `lines` are those of emoji.tsv; "_" stands for a space.
[[nodiscard]] QVariantList emojiFor(const QStringList& lines, const QString& word, int most);
// A text's Unicode code points, such as "U+1F44B U+1F3FB".
[[nodiscard]] QString codePoints(const QString& text);

// What the user does with emoji: how often and when last each was picked, the pinned ones and the
// user's own words for them. Kept in Daylayer's settings file, group "emoji".
class EmojiUses {
public:
    EmojiUses();

    void use(const QString& emoji, const QDateTime& now);
    [[nodiscard]] double score(const QString& emoji, const QDateTime& now) const;
    // The pinned emoji in the order they were pinned, then the most used, `most` in all.
    [[nodiscard]] QStringList frequent(const QDateTime& now, qsizetype most) const;
    [[nodiscard]] bool pinned(const QString& emoji) const { return m_pinned.contains(emoji); }
    void setPinned(const QString& emoji, bool pinned);
    [[nodiscard]] QString words(const QString& emoji) const { return m_words.value(emoji); }
    // Empty words take them away.
    void setWords(const QString& emoji, const QString& words);

private:
    struct Use {
        int count = 0;
        QDateTime last;
    };
    void save() const;

    QHash<QString, Use> m_uses;
    QStringList m_pinned;
    QHash<QString, QString> m_words;
};

} // namespace daylayer::app
