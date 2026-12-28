// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "core/palette/palette_store.h"

#include <QObject>
#include <QPointer>
#include <QStringList>
#include <QUrl>
#include <QVariantList>
#include <QVariantMap>
#include <QtQmlIntegration>

class QQmlEngine;
class QQuickWindow;

namespace daylayer::app {

// The window that a snippet or a quick link is written in (CLP-060). It is built when opened and
// goes when closed.
class EntryForm : public QObject {
    Q_OBJECT
    QML_NAMED_ELEMENT(EntryFormBackend)
    QML_UNCREATABLE("Created in C++")
    Q_PROPERTY(bool link READ link CONSTANT)   // A quick link, not a snippet.
    Q_PROPERTY(bool isNew READ isNew CONSTANT) // Not a change of one there is.
    // What to start with: {name, value, keyword, tags, icon, app}.
    Q_PROPERTY(QVariantMap entry READ entry CONSTANT)
    Q_PROPERTY(QStringList tags READ tags CONSTANT) // Those in use, of snippets and links.
    // What can open a link: [{value, label, icon}], `value` being the app's desktop id.
    Q_PROPERTY(QVariantList apps READ apps CONSTANT)

public:
    EntryForm(QQmlEngine& engine, core::PaletteStore& store, QObject* parent = nullptr);

    // `entry` with an empty `old` is a new one, filled in as far as it is known; otherwise it is
    // what the one named `old` has now.
    void open(bool link, const QString& old, const core::PaletteStore::Entry& entry);

    [[nodiscard]] bool link() const { return m_link; }
    [[nodiscard]] bool isNew() const { return m_old.isEmpty(); }
    [[nodiscard]] QVariantMap entry() const;
    [[nodiscard]] QStringList tags() const;
    [[nodiscard]] static QVariantList apps();
    // Opens the desktop's folder chooser; folderChosen() follows if the user picks one.
    Q_INVOKABLE void chooseFolder();

    // Saves what is in the form, with entry()'s fields. What is wrong with it, or nothing.
    Q_INVOKABLE [[nodiscard]] QString save(const QVariantMap& fields);
    // The placeholders in `text` that will not be filled in, such as "{clipbord}".
    Q_INVOKABLE [[nodiscard]] QStringList mistakes(const QString& text) const;

signals:
    void saved(bool link);
    void folderChosen(const QUrl& folder);

private:
    [[nodiscard]] QString clash(const core::PaletteStore::Entry& entry) const;

    QQmlEngine& m_engine;
    core::PaletteStore& m_store;
    QPointer<QQuickWindow> m_window;
    bool m_link = false;
    QString m_old;
    core::PaletteStore::Entry m_entry;
};

} // namespace daylayer::app
