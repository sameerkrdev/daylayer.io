// SPDX-License-Identifier: GPL-3.0-or-later
#include "picker.h"

#include "core/palette/palette_store.h"
#include "core/palette/snippet.h"
#include "launcher/clipboard_history.h"
#include "launcher/companion.h"
#include "preferences.h"

#include <QClipboard>
#include <QDateTime>
#include <QFile>
#include <QGuiApplication>
#include <QImage>
#include <QQmlComponent>
#include <QQmlEngine>
#include <QQuickWindow>
#include <QUrl>

#include <algorithm>
#include <array>

namespace daylayer::app {

using namespace Qt::StringLiterals;

namespace {

struct Group {
    const char* name;
    QStringView first; // Its first emoji in Unicode's order, which emoji.tsv keeps.
};

// Unicode's emoji groups, then the symbols that emoji.tsv adds (their words are "symbol").
// NOLINTBEGIN(modernize-use-designated-initializers): a table.
const std::array kGroups{
    Group{QT_TRANSLATE_NOOP("Picker", "Smileys"), u"😀"},
    Group{QT_TRANSLATE_NOOP("Picker", "People"), u"👋"},
    Group{QT_TRANSLATE_NOOP("Picker", "Animals and nature"), u"🐵"},
    Group{QT_TRANSLATE_NOOP("Picker", "Food and drink"), u"🍇"},
    Group{QT_TRANSLATE_NOOP("Picker", "Travel and places"), u"🌍"},
    Group{QT_TRANSLATE_NOOP("Picker", "Activities"), u"🎃"},
    Group{QT_TRANSLATE_NOOP("Picker", "Objects"), u"👓"},
    Group{QT_TRANSLATE_NOOP("Picker", "Symbols"), u"🏧"},
    Group{QT_TRANSLATE_NOOP("Picker", "Flags"), u"🏁"},
    Group{QT_TRANSLATE_NOOP("Picker", "Characters"), u"→"},
};
// NOLINTEND(modernize-use-designated-initializers)
constexpr int kCharacters = static_cast<int>(kGroups.size()) - 1;
const QString kArgument = u"{argument}"_s; // What a snippet asks for.

QString kindOf(const Clip& clip, const QString& colour) {
    if (!clip.image.isEmpty()) {
        return u"picture"_s;
    }
    if (!colour.isEmpty()) {
        return u"colour"_s;
    }
    return isLink(clip.text) ? u"link"_s : u"text"_s;
}

bool hasEvery(const QStringList& terms, const QString& text) {
    return std::ranges::all_of(
        terms, [&text](const QString& term) { return text.contains(term, Qt::CaseInsensitive); });
}

} // namespace

Picker::Picker(QQmlEngine& engine, ClipboardHistory& history, Companion& companion,
               core::PaletteStore& store, QObject* parent)
    : QObject(parent), m_engine(engine), m_history(history), m_companion(companion),
      m_store(store) {}

void Picker::show(const QString& tab, const QString& activationToken) {
    if (m_emoji.isEmpty()) {
        QFile file(u":/daylayer/emoji.tsv"_s);
        if (file.open(QIODevice::ReadOnly)) {
            int group = 0;
            for (const QString& line : QString::fromUtf8(file.readAll()).split(u'\n')) {
                const QStringList fields = line.split(u'\t');
                if (fields.size() < 3) {
                    continue;
                }
                const auto* const next = std::ranges::find(kGroups, fields.at(0), &Group::first);
                if (fields.at(2) == u"symbol") {
                    group = kCharacters;
                } else if (next != kGroups.end()) {
                    group = static_cast<int>(next - kGroups.begin());
                }
                m_emoji.append({.text = fields.at(0),
                                .name = fields.at(1),
                                .words = (fields.at(1) + u' ' + fields.at(2)).toLower(),
                                .group = group,
                                .tone = fields.value(3) == u"tone"});
            }
        }
    }
    if (m_window.isNull()) {
        QQmlComponent component(&m_engine, "Daylayer", "PickerWindow");
        QObject* object =
            component.createWithInitialProperties({{u"backend"_s, QVariant::fromValue(this)}});
        m_window = qobject_cast<QQuickWindow*>(object);
        if (m_window.isNull()) {
            qWarning().noquote() << "Could not load the picker:" << component.errorString();
            delete object;
            return;
        }
    }
    m_history.update();
    Companion::watchClipboard(preferences::paletteClipboard());
    refresh();
    m_window->setProperty("tab", tab);
    if (!activationToken.isEmpty()) {
        // Qt's Wayland plugin consumes and clears this variable in requestActivate().
        qputenv("XDG_ACTIVATION_TOKEN", activationToken.toLatin1());
    }
    m_window->show();
    m_window->raise();
    m_window->requestActivate();
    // After show(): the companion places the window when it takes the keyboard.
    m_canType = Companion::placeAtCursor();
    emit canTypeChanged();
}

void Picker::refresh() {
    ++m_revision;
    emit clipsChanged();
}

QVariantList Picker::groups() {
    QVariantList result;
    for (const Group& group : kGroups) {
        result.append(
            QVariantMap{{u"name"_s, tr(group.name)}, {u"icon"_s, group.first.toString()}});
    }
    return result;
}

bool Picker::historyOn() {
    return preferences::paletteClipboard();
}

bool Picker::paused() const {
    return m_history.paused();
}

QVariantList Picker::findEmoji(const QString& query, int group, int tone) const {
    const QStringList terms = query.split(u' ', Qt::SkipEmptyParts);
    // The five skin tone modifiers, lightest first.
    static const QStringList kModifiers{u"🏻"_s, u"🏼"_s, u"🏽"_s, u"🏾"_s, u"🏿"_s};
    const QString modifier = kModifiers.value(tone - 1);
    QVariantList result;
    for (const Emoji& emoji : m_emoji) {
        if (terms.isEmpty() ? emoji.group != group : !hasEvery(terms, emoji.words)) {
            continue;
        }
        QString text = emoji.text;
        if (emoji.tone && !modifier.isEmpty()) {
            // Unicode's rule: the modifier after the first character, in place of U+FE0F there.
            const qsizetype first = text.at(0).isHighSurrogate() ? 2 : 1;
            const qsizetype selector = text.mid(first, 1) == u"\uFE0F" ? 1 : 0;
            text = text.left(first) + modifier + text.mid(first + selector);
        }
        result.append(QVariantMap{{u"text"_s, text}, {u"name"_s, emoji.name}});
    }
    return result;
}

QVariantList Picker::findClips(const QString& query, const QString& kind) const {
    const QStringList terms = query.split(u' ', Qt::SkipEmptyParts);
    QVariantList result;
    for (const Clip& clip : m_history.clips()) {
        if (!terms.isEmpty() && (!clip.image.isEmpty() || !hasEvery(terms, clip.text))) {
            continue;
        }
        const QString colour = colourOf(clip.text);
        const QString clipKind = kindOf(clip, colour);
        if (!kind.isEmpty() && kind != clipKind) {
            continue;
        }
        result.append(QVariantMap{{u"key"_s, clip.key()},
                                  {u"text"_s, clip.text},
                                  {u"image"_s, clip.image.isEmpty()
                                                   ? QString()
                                                   : QUrl::fromLocalFile(clip.image).toString()},
                                  {u"pinned"_s, clip.pinned},
                                  {u"kind"_s, clipKind},
                                  {u"colour"_s, colour}});
    }
    return result;
}

QVariantList Picker::findSnippets(const QString& query) const {
    const QStringList terms = query.split(u' ', Qt::SkipEmptyParts);
    QVariantList result;
    for (const core::PaletteStore::Entry& snippet : m_store.snippets()) {
        if (hasEvery(terms, snippet.name + u' ' + snippet.value)) {
            result.append(QVariantMap{{u"name"_s, snippet.name},
                                      {u"text"_s, snippet.value},
                                      {u"asks"_s, snippet.value.contains(kArgument)}});
        }
    }
    return result;
}

void Picker::pick(const QString& text) {
    if (m_canType) {
        m_canType = false; // The companion types once per shortcut.
        hide();
        m_companion.type(text);
        return;
    }
    QGuiApplication::clipboard()->setText(text); // While this window has the keyboard.
    hide();
}

void Picker::pickClip(const QString& key) {
    const QList<Clip> clips = m_history.clips();
    const auto clip = std::ranges::find(clips, key, &Clip::key);
    if (clip == clips.end()) {
        return;
    }
    if (clip->image.isEmpty()) {
        pick(clip->text);
        return;
    }
    QGuiApplication::clipboard()->setImage(QImage(clip->image));
    hide();
}

void Picker::pickSnippet(const QString& name, const QString& argument) {
    const QList<core::PaletteStore::Entry>& snippets = m_store.snippets();
    const auto snippet = std::ranges::find(snippets, name, &core::PaletteStore::Entry::name);
    if (snippet != snippets.end()) {
        pick(core::expandSnippet(snippet->value, QGuiApplication::clipboard()->text(),
                                 QDateTime::currentDateTime())
                 .replace(kArgument, argument));
    }
}

void Picker::removeSnippet(const QString& name) {
    m_store.removeSnippet(name);
    refresh();
}

void Picker::pin(const QString& key, bool pinned) {
    m_history.setPinned(key, pinned);
    refresh();
}

void Picker::remove(const QString& key) {
    m_history.remove(key);
    refresh();
}

void Picker::clear() {
    m_history.clear();
    refresh();
}

void Picker::setPaused(bool paused) {
    m_history.setPaused(paused);
    refresh();
}

void Picker::runCommand(const QString& id) {
    hide();
    emit commandWanted(id);
}

void Picker::hide() {
    if (!m_window.isNull()) {
        m_window->hide();
    }
}

} // namespace daylayer::app
