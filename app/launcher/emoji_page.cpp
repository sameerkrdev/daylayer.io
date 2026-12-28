// SPDX-License-Identifier: GPL-3.0-or-later
// Emoji and symbols as a page of the palette (CMD-012), in tiles, and after ":" in its search.
#include "emoji_uses.h"
#include "launcher.h"
#include "palette.h"
#include "palette_model.h"
#include "preferences.h"
#include "sources.h"

#include <QGuiApplication>

#include <algorithm>
#include <utility>

namespace daylayer::app {

using namespace Qt::StringLiterals;

namespace {

using sources::item;
using After = PaletteAction::After;

constexpr int kUsed = -1; // Of Picker::findEmoji().
constexpr int kAll = -2;

} // namespace

int Launcher::emojiTone() const {
    return m_preferences == nullptr ? 0 : m_preferences->property("emojiTone").toInt();
}

PalettePage Launcher::emojiPage() {
    QList<std::pair<QString, QString>> groups{{tr("All categories"), {}},
                                              {tr("Frequently used"), QString::number(kUsed)}};
    const QStringList names = Picker::emojiGroups();
    for (qsizetype i = 0; i < names.size(); ++i) {
        groups.append({names.at(i), QString::number(i)});
    }
    m_emojiGroup.clear();
    return {.title = tr("Emoji and symbols"),
            .placeholder = tr("Search emoji and symbols"),
            .items = [this](const QString& query) { return emojiTiles(query); },
            .filtered = false,
            .tiles = true,
            .filters = groups,
            .filter = [this] { return m_emojiGroup; },
            .setFilter = [this](const QString& value) { m_emojiGroup = value; },
            .id = u"emoji"_s};
}

QList<PaletteItem> Launcher::emojiTiles(const QString& query) {
    const int tone = emojiTone();
    const int chosen = m_emojiGroup.isEmpty() ? kAll : m_emojiGroup.toInt();
    const QStringList names = Picker::emojiGroups();
    const QStringList several = m_picker.gathered();
    const bool types = m_picker.canType();
    const bool pastes = types && preferences::emojiPrimary() != u"copy";
    QString use = pastes ? tr("Paste") : tr("Copy");
    if (!several.isEmpty()) {
        use = (pastes ? tr("Paste %1") : tr("Copy %1")).arg(several.join(QString()));
    }
    QList<PaletteItem> rows;
    const auto add = [&](const QList<Picker::Emoji>& found, const QString& section, bool used) {
        for (const Picker::Emoji& emoji : found) {
            PaletteItem row = item(
                {}, emoji.name, u"text:"_s + emoji.text,
                {{.title = use,
                  .icon = pastes ? u"clipboard"_s : u"duplicate"_s,
                  .run = [this, emoji, pastes] { return useEmoji(emoji, emoji.text, !pastes); }}});
            row.section = section.isEmpty() ? names.value(emoji.group) : section;
            row.key = (used ? u"used "_s : QString()) + emoji.base;
            row.more = [this, emoji] { return emojiActions(emoji); };
            rows << row;
        }
    };
    if (!query.isEmpty()) {
        add(m_picker.findEmoji(query, chosen < 0 ? kAll : chosen, tone), tr("Results"), false);
        return rows;
    }
    if (chosen < 0) {
        add(m_picker.findEmoji({}, kUsed, tone), tr("Frequently used"), true);
    }
    if (chosen != kUsed) {
        add(m_picker.findEmoji({}, chosen, tone), {}, false);
    }
    return rows;
}

// With what was gathered before, if anything was.
QString Launcher::useEmoji(const Picker::Emoji& emoji, const QString& text, bool copy) {
    const QStringList several = m_picker.gathered();
    if (several.isEmpty()) { // Gathered ones are counted when they are taken in.
        m_picker.countEmoji({emoji.base});
    }
    m_picker.use(several.isEmpty() ? text : several.join(QString()), copy);
    return {};
}

QList<PaletteAction> Launcher::emojiActions(const Picker::Emoji& emoji) {
    const bool types = m_picker.canType();
    const bool pastes = types && preferences::emojiPrimary() != u"copy";
    QList<PaletteAction> actions;
    const auto add = [&actions](const QString& title, const QString& icon, const QString& keys,
                                const std::function<QString()>& run, After after = After::Stay) {
        actions.append({.title = title, .icon = icon, .run = run, .after = after, .keys = keys});
    };
    if (types) {
        add(
            pastes ? tr("Copy") : tr("Paste"), pastes ? u"duplicate"_s : u"clipboard"_s, {},
            [this, emoji, pastes] { return useEmoji(emoji, emoji.text, pastes); }, After::Hide);
    }
    const auto changed = [this](const std::function<void()>& what) {
        // NOLINTNEXTLINE(clang-analyzer-cplusplus.NewDeleteLeaks): the function owns its copy.
        return [this, what] {
            what();
            m_model.refresh();
            return QString();
        };
    };
    add(tr("Use together with others"), u"plus"_s, u"Shift+Return"_s, changed([this, emoji] {
            m_picker.gather(emoji.text);
            m_picker.countEmoji({emoji.base});
        }));
    if (!m_picker.gathered().isEmpty()) {
        add(tr("Take the last one out again"), u"undo"_s, u"Backspace"_s,
            changed([this] { m_picker.leaveOutLast(); }));
    }
    if (emoji.tone) {
        const auto tones = [this, emoji](bool copy) {
            return [this, emoji, copy] {
                const QStringList names{tr("No skin tone"), tr("Light"),       tr("Medium-light"),
                                        tr("Medium"),       tr("Medium-dark"), tr("Dark")};
                QList<PaletteAction> choices;
                for (int tone = 0; tone < names.size(); ++tone) {
                    const QString text = withTone(emoji.base, tone);
                    choices.append(
                        {.title = text + u"  "_s + names.at(tone),
                         .icon = u"emoji"_s,
                         .run = [this, emoji, text, copy] { return useEmoji(emoji, text, copy); }});
                }
                return choices;
            };
        };
        if (types) {
            actions.append({.title = tr("Paste with a skin tone..."),
                            .icon = u"emoji"_s,
                            .run = {},
                            .keys = u"Ctrl+Alt+V"_s,
                            .submenu = tones(false)});
        }
        actions.append({.title = tr("Copy with a skin tone..."),
                        .icon = u"emoji"_s,
                        .run = {},
                        .keys = u"Ctrl+Alt+C"_s,
                        .submenu = tones(true)});
    }
    const auto copy = [this](const QString& text) {
        return [this, text] {
            m_picker.use(text, true);
            return QString();
        };
    };
    add(tr("Copy the Unicode, %1").arg(codePoints(emoji.text)), u"code"_s, u"Ctrl+Alt+Shift+C"_s,
        copy(codePoints(emoji.text)), After::Hide);
    add(tr("Copy the name"), u"text"_s, {}, copy(emoji.name), After::Hide);
    add(emoji.pinned ? tr("Unpin") : tr("Pin"), u"star"_s, u"Ctrl+."_s,
        changed([this, emoji] { m_picker.pinEmoji(emoji.base, !emoji.pinned); }));
    actions.append({.title = tr("Your own search words..."),
                    .icon = u"pen"_s,
                    .run = {},
                    .keys = u"Ctrl+E"_s,
                    .input = u"text"_s,
                    .prompt = tr("Words to find it by"),
                    .typed = emoji.words,
                    .take = [this, base = emoji.base](const QString& words) {
                        m_picker.setEmojiWords(base, words);
                        m_model.refresh();
                        return QString();
                    }});
    return actions;
}

// ":" and a word, as in Slack: a second colon and "_" for a space may be typed too.
QList<PaletteItem> Launcher::emojiRows(const QString& typed) {
    constexpr qsizetype kMost = 40;
    QString words = typed;
    words.remove(u':').replace(u'_', u' ');
    QList<PaletteItem> rows;
    const QList<Picker::Emoji> found = m_picker.suggest(words, emojiTone());
    for (const Picker::Emoji& emoji : found.first(std::min(found.size(), kMost))) {
        const auto counted = [this, base = emoji.base](PaletteAction action) {
            action.run = [this, base, run = action.run] {
                m_picker.countEmoji({base});
                return run();
            };
            return action;
        };
        QList<PaletteAction> actions{counted(sources::copyAction(tr("Copy"), emoji.text))};
        if (m_canPaste) {
            actions.prepend(counted(pasteAction(emoji.text)));
        }
        rows << item({}, emoji.name, u"text:"_s + emoji.text, actions);
    }
    return rows;
}

} // namespace daylayer::app
