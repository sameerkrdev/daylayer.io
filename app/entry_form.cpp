// SPDX-License-Identifier: GPL-3.0-or-later
#include "entry_form.h"

#include "core/palette/quick_link.h"
#include "core/palette/snippet.h"
#include "launcher/sources.h"
#include "launcher/web.h"
#include "platform/linux/portal.h"

#include <QQmlComponent>
#include <QQmlEngine>
#include <QQuickWindow>

#include <algorithm>
#include <utility>

namespace daylayer::app {

using namespace Qt::StringLiterals;
using Entry = core::PaletteStore::Entry;

EntryForm::EntryForm(QQmlEngine& engine, core::PaletteStore& store, QObject* parent)
    : QObject(parent), m_engine(engine), m_store(store) {}

void EntryForm::open(bool link, const QString& old, const Entry& entry) {
    delete m_window; // One at a time; the store has what was saved.
    m_link = link;
    m_old = old;
    m_entry = entry;
    QQmlComponent component(&m_engine, "Daylayer", "EntryForm");
    QObject* object =
        component.createWithInitialProperties({{u"backend"_s, QVariant::fromValue(this)}});
    m_window = qobject_cast<QQuickWindow*>(object);
    if (m_window.isNull()) {
        qWarning().noquote() << "Could not load the form:" << component.errorString();
        delete object;
        return;
    }
    connect(m_window, &QQuickWindow::closing, m_window, &QObject::deleteLater);
    m_window->show();
    m_window->requestActivate();
}

QVariantMap EntryForm::entry() const {
    return {{u"name"_s, m_entry.name}, {u"value"_s, m_entry.value}, {u"keyword"_s, m_entry.keyword},
            {u"tags"_s, m_entry.tags}, {u"icon"_s, m_entry.icon},   {u"app"_s, m_entry.app}};
}

QStringList EntryForm::tags() const {
    QStringList result;
    for (const Entry& entry : m_store.snippets() + m_store.links()) {
        result += entry.tags;
    }
    result.removeDuplicates();
    result.sort(Qt::CaseInsensitive);
    return result;
}

QVariantList EntryForm::apps() {
    QList<sources::InstalledEntry> entries = sources::desktopEntries();
    entries.removeIf([](const sources::InstalledEntry& app) { return app.entry.noDisplay; });
    std::ranges::sort(entries, [](const auto& one, const auto& other) {
        return one.entry.name.localeAwareCompare(other.entry.name) < 0;
    });
    QVariantList result{QVariantMap{{u"value"_s, QString()}, {u"label"_s, tr("Default")}}};
    for (const sources::InstalledEntry& app : std::as_const(entries)) {
        result.append(QVariantMap{{u"value"_s, app.id},
                                  {u"label"_s, app.entry.name},
                                  {u"icon"_s, u"app:"_s + app.entry.icon}});
    }
    return result;
}

void EntryForm::chooseFolder() {
    platform::chooseFile(
        this, tr("Choose a folder"), true, [this](const QUrl& url) { emit folderChosen(url); },
        [this] {
            if (!m_window.isNull()) {
                m_window->requestActivate();
            }
        });
}

// Why another entry is in the way of this one; empty if none is.
QString EntryForm::clash(const Entry& entry) const {
    const QList<Entry>& others = m_link ? m_store.links() : m_store.snippets();
    for (const Entry& other : others) {
        if (other.name == m_old) {
            continue;
        }
        if (other.name == entry.name) {
            return tr("Another one is named “%1”.").arg(entry.name);
        }
        if (!entry.keyword.isEmpty() && other.keyword == entry.keyword) {
            return tr("“%1” has this keyword already.").arg(other.name);
        }
    }
    return {};
}

QString EntryForm::save(const QVariantMap& fields) {
    const auto text = [&fields](const QString& name) { return fields.value(name).toString(); };
    Entry entry = m_entry;
    entry.name = text(u"name"_s).trimmed();
    entry.value = text(u"value"_s);
    entry.keyword = text(u"keyword"_s).trimmed();
    entry.icon = text(u"icon"_s).trimmed();
    entry.app = text(u"app"_s);
    entry.tags.clear();
    const QStringList tags = fields.value(u"tags"_s).toStringList();
    for (const QString& tag : tags) {
        if (const QString clean = tag.trimmed().remove(u'#'); !clean.isEmpty()) {
            entry.tags.append(clean);
        }
    }
    if (entry.name.isEmpty()) {
        return tr("Give it a name.");
    }
    if (entry.value.trimmed().isEmpty()) {
        return m_link ? tr("Type its address.") : tr("Type its text.");
    }
    if (const QString problem = clash(entry); !problem.isEmpty()) {
        return problem;
    }
    if (m_link) {
        entry.value = entry.value.trimmed();
        // Files and other apps' links keep their address as it is; the rest must be a web one.
        const bool web = entry.value.startsWith(u"http"_s) || !entry.value.contains(u"://"_s);
        if (web && !entry.value.startsWith(u"mailto:"_s)) {
            const QUrl url = web::address(core::fillLink(entry.value, u"x x x x x x"_s));
            if (!url.isValid() || url.isEmpty()) {
                return tr("That is not a web address.");
            }
            if (!entry.value.contains(u"://")) {
                entry.value.prepend(u"https://"_s);
            }
        }
        m_store.replaceLink(m_old, entry);
    } else {
        m_store.replaceSnippet(m_old, entry);
    }
    emit saved(m_link);
    return {};
}

QStringList EntryForm::mistakes(const QString& text) const {
    QStringList result;
    for (const core::PlaceholderMark& mark : core::placeholderMarks(text, m_link)) {
        if (!mark.valid) {
            result.append(text.sliced(mark.start, mark.length));
        }
    }
    return result;
}

} // namespace daylayer::app
