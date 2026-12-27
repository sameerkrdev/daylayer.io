// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QByteArray>
#include <QElapsedTimer>
#include <QNetworkAccessManager>
#include <QObject>
#include <QPointer>
#include <QVariantList>
#include <QVariantMap>
#include <QtQmlIntegration>

class QNetworkReply;

namespace daylayer::app {

// Requests to web services, sent when the user presses Send. A request is a map, see
// core/dev/web_request.h, with {id, follow, trusting} besides. Tokens and passwords go to the
// desktop's keyring. Cookies are not kept.
class WebRequests : public QObject {
    Q_OBJECT
    QML_NAMED_ELEMENT(WebRequests)
    QML_UNCREATABLE("Created in C++")
    Q_PROPERTY(QVariantList saved READ saved NOTIFY savedChanged)
    // What was sent since Daylayer started, the newest first.
    Q_PROPERTY(QVariantList sent READ sent NOTIFY sentChanged)
    // [{name, value}] for {{name}} in a request.
    Q_PROPERTY(QVariantList values READ values WRITE setValues NOTIFY valuesChanged)
    Q_PROPERTY(bool busy READ busy NOTIFY answered)
    // {status, reason, good, took, size, headers: [{name, value}], text, cut} or {}.
    Q_PROPERTY(QVariantMap answer READ answer NOTIFY answered)
    Q_PROPERTY(QString problem READ problem NOTIFY answered)

public:
    explicit WebRequests(QObject* parent = nullptr);

    [[nodiscard]] QVariantList saved() const { return m_saved; }
    [[nodiscard]] QVariantList sent() const { return m_sent; }
    [[nodiscard]] QVariantList values() const { return m_values; }
    void setValues(const QVariantList& values);
    [[nodiscard]] bool busy() const { return !m_reply.isNull(); }
    [[nodiscard]] QVariantMap answer() const { return m_answer; }
    [[nodiscard]] QString problem() const { return m_problem; }

    Q_INVOKABLE void send(const QVariantMap& request, const QString& secret);
    Q_INVOKABLE void stop();
    // Gives the request with its id. An empty secret takes the kept one away.
    // `known`: an empty secret is the user's wish, not one that could not be read.
    Q_INVOKABLE QVariantMap save(const QVariantMap& request, const QString& secret, bool known);
    Q_INVOKABLE void remove(const QString& id);
    // secretRead() follows.
    Q_INVOKABLE void readSecret(const QString& id);
    // {request, secret} of a curl command, or {}.
    Q_INVOKABLE [[nodiscard]] static QVariantMap fromCurl(const QString& command);
    Q_INVOKABLE static void copyAsCurl(const QVariantMap& request);
    Q_INVOKABLE void saveBody();

signals:
    void savedChanged();
    void sentChanged();
    void valuesChanged();
    void answered();
    void secretRead(const QString& id, const QString& secret);

private:
    void write();
    void end(QNetworkReply* reply);
    void fail(const QString& problem);

    QNetworkAccessManager m_network;
    QPointer<QNetworkReply> m_reply;
    QElapsedTimer m_clock;
    QVariantList m_saved;
    QVariantList m_sent;
    QVariantList m_values;
    QVariantMap m_answer;
    QByteArray m_body;
    QString m_problem;
};

} // namespace daylayer::app
