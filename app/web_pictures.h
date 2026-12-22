// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QByteArray>
#include <QList>
#include <QObject>
#include <QSet>
#include <QString>
#include <QUrl>
#include <QVariantMap>
#include <QtQmlIntegration>

#include <functional>

namespace daylayer::app {

// Icons of websites (CMD-155), and the title and picture of a link's page (CMD-156). Each is off
// until the user turns it on; then it comes from the site itself, over https and nothing else
// (ADR 0032, core/web/site_rules.h), and is kept as a small picture that Daylayer drew itself, in
// a folder that empty() clears. Not while a proxy is in use: the check of the address would go
// past it.
class WebPictures : public QObject {
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON
    // Goes up when a picture came.
    Q_PROPERTY(int revision READ revision NOTIFY changed)

public:
    explicit WebPictures(QObject* parent = nullptr) : QObject(parent) {}

    [[nodiscard]] int revision() const { return m_revision; }
    // What is there already: a file's URL, and {title, image}. Empty while the switch is off.
    [[nodiscard]] Q_INVOKABLE static QString icon(const QString& host);
    [[nodiscard]] Q_INVOKABLE static QVariantMap page(const QString& link);
    // Fetches it, unless it is there, was tried before, or may not be; changed() follows.
    Q_INVOKABLE void wantIcon(const QString& host);
    Q_INVOKABLE void wantPage(const QString& link);
    // Whether anything can be fetched, for the settings.
    [[nodiscard]] Q_INVOKABLE static bool throughProxy();
    Q_INVOKABLE void empty();

signals:
    void changed();

private:
    using Done = std::function<void(const QByteArray& body, const QUrl& from)>;
    struct Wanted {
        QUrl url;
        QString site; // Redirects stay on it.
        qsizetype most = 0;
        bool startIsEnough = false; // Of a page; a picture has to be whole.
        Done done;
        int redirects = 0;
    };
    void fetch(const Wanted& wanted);
    void next();
    void look(const Wanted& wanted);
    void ask(const Wanted& wanted, const QString& address);
    void finish(const Wanted& wanted, const QByteArray& body = {});
    // Tries the addresses one after the other until one gives a picture.
    void fetchIcon(const QString& host, QList<QUrl> places);
    void keepPage(const QString& link, const QString& title, const QByteArray& picture);
    void told();

    QList<Wanted> m_waiting;
    QSet<QString> m_tried;
    int m_running = 0;
    int m_revision = 0;
};

} // namespace daylayer::app
