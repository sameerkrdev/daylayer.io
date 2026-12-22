// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "core/extensions/store_index.h"
#include "extensions/extensions.h"

#include <QByteArray>
#include <QElapsedTimer>
#include <QNetworkAccessManager>
#include <QObject>
#include <QString>
#include <QVariantList>
#include <QtQmlIntegration>

#include <functional>
#include <optional>

namespace daylayer::app {

// The extension store (AUT-018, ADR 0010): a signed list that is downloaded when the user opens
// its page, and packages that are downloaded when the user installs one. Nothing by itself, and
// nothing about the user is sent.
class ExtensionStore : public QObject {
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("Created in C++")
    // Whether there is a store: this Daylayer knows the key its list is signed with.
    Q_PROPERTY(bool exists READ exists CONSTANT)
    Q_PROPERTY(QString address READ address CONSTANT) // Its server's name.
    // [{id, name, description, version, author, license, source, published, permissions: [text],
    // added: [text], commands, installed, update, withdrawn, developing}], by name.
    Q_PROPERTY(QVariantList entries READ entries NOTIFY changed)
    Q_PROPERTY(bool loading READ loading NOTIFY changed)
    Q_PROPERTY(QString installing READ installing NOTIFY changed) // An id, or empty.
    Q_PROPERTY(QString problem READ problem NOTIFY changed)

public:
    explicit ExtensionStore(Extensions& extensions, QObject* parent = nullptr);

    [[nodiscard]] static bool exists();
    [[nodiscard]] static QString address();
    [[nodiscard]] QVariantList entries() const;
    [[nodiscard]] bool loading() const { return m_loading; }
    [[nodiscard]] QString installing() const { return m_installing; }
    [[nodiscard]] QString problem() const { return m_problem; }

    // Downloads the list, unless that was a few minutes ago.
    Q_INVOKABLE void open();
    // Installs or updates it.
    Q_INVOKABLE void install(const QString& id);
    // Downloads the pictures of one; pictureReady() follows for each that is right.
    Q_INVOKABLE void loadPictures(const QString& id);
    // Opens the page with its code in the browser.
    Q_INVOKABLE void openSource(const QString& id);

signals:
    void changed();
    // `picture` is a data: address, so that QML loads nothing.
    void pictureReady(const QString& id, int index, const QString& picture);

private:
    // `done` gets the file or a problem. Stops at `most` bytes.
    void download(const QString& name, qint64 most,
                  const std::function<void(const QByteArray&, const QString&)>& done);
    void takeList(const QByteArray& list, const QByteArray& signature);
    [[nodiscard]] QString unpack(const core::StoreEntry& entry, const QByteArray& package);
    [[nodiscard]] const core::StoreEntry* find(const QString& id) const;
    void end(const QString& problem);

    Extensions& m_extensions;
    QNetworkAccessManager m_network;
    std::optional<core::StoreIndex> m_index;
    QElapsedTimer m_age;
    bool m_loading = false;
    QString m_installing;
    QString m_problem;
};

} // namespace daylayer::app
