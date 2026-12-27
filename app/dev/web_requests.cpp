// SPDX-License-Identifier: GPL-3.0-or-later
#include "dev/web_requests.h"

#include "ai/secrets.h"
#include "core/ai/private_file.h"
#include "core/dev/table.h"
#include "core/dev/web_request.h"
#include "launcher/launch.h"
#include "platform/linux/portal.h"

#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QRegularExpression>
#include <QStandardPaths>
#include <QUrl>
#include <QUuid>

#include <algorithm>
#include <chrono>

namespace daylayer::app {

using namespace Qt::StringLiterals;
using namespace std::chrono_literals;

namespace {

constexpr qsizetype kMostSent = 50;
constexpr qint64 kMostBytes = 64LL * 1024 * 1024;
constexpr qsizetype kShownBytes = 300'000; // More makes the text box slow.

QString filePath() {
    return QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) +
           u"/web-requests.json"_s;
}

QString secretName(const QString& id) {
    return u"request:"_s + id;
}

} // namespace

WebRequests::WebRequests(QObject* parent) : QObject(parent) {
    m_network.setTransferTimeout(60s);
    const QJsonObject root = core::readKeptFile(filePath()).object();
    m_saved = root.value(u"requests").toArray().toVariantList();
    m_values = root.value(u"values").toArray().toVariantList();
}

void WebRequests::write() {
    const QJsonObject root{{u"requests"_s, QJsonArray::fromVariantList(m_saved)},
                           {u"values"_s, QJsonArray::fromVariantList(m_values)}};
    core::makePrivateFolder(QFileInfo(filePath()).path());
    if (!core::writePrivateFile(filePath(), QJsonDocument(root).toJson())) {
        fail(tr("The requests could not be saved."));
    }
}

void WebRequests::setValues(const QVariantList& values) {
    if (values != m_values) {
        m_values = values;
        write();
        emit valuesChanged();
    }
}

void WebRequests::fail(const QString& problem) {
    m_answer.clear();
    m_body.clear();
    m_problem = problem;
    emit answered();
}

// NOLINTNEXTLINE(readability-function-cognitive-complexity): one part after the other.
void WebRequests::send(const QVariantMap& request, const QString& secret) {
    stop();
    QVariantMap values;
    for (const QVariant& entry : std::as_const(m_values)) {
        const QVariantMap value = entry.toMap();
        values.insert(value.value(u"name"_s).toString(), value.value(u"value"_s));
    }
    QStringList missing;
    const auto filled = [&](const QString& text) {
        missing << core::missingNames(text, values);
        return core::filledIn(text, values);
    };
    QString address = filled(request.value(u"url"_s).toString().trimmed());
    if (!address.isEmpty() && !address.contains(u"://")) {
        static const QRegularExpression here(u"^(localhost|127\\.|\\[::1\\]|0\\.0\\.0\\.0)"_s);
        address.prepend(here.match(address).hasMatch() ? u"http://"_s : u"https://"_s);
    }
    const QUrl url(address);
    if (!url.isValid() || url.host().isEmpty() ||
        (url.scheme() != u"http" && url.scheme() != u"https")) {
        fail(missing.isEmpty() ? tr("That is not a web address.")
                               : tr("There is no value for %1.").arg(missing.constFirst()));
        return;
    }
    const QString method = request.value(u"method"_s).toString().trimmed().toUpper();
    static const QRegularExpression word(u"^[A-Z]{1,20}$"_s);
    if (!word.match(method).hasMatch()) {
        fail(tr("That is not a method."));
        return;
    }
    QNetworkRequest asked(url);
    bool confidential = false;
    for (const QVariant& entry : request.value(u"headers"_s).toList()) {
        const QVariantMap header = entry.toMap();
        const QByteArray name = header.value(u"name"_s).toString().trimmed().toUtf8();
        if (header.value(u"on"_s, true).toBool() && !name.isEmpty()) {
            QString value = filled(header.value(u"value"_s).toString());
            value.remove(u'\r').remove(u'\n'); // Would begin another header.
            asked.setRawHeader(name, value.toUtf8());
            // No way to tell which of them are; they stay with the server.
            confidential = true;
        }
    }
    const QString auth = request.value(u"auth"_s).toString();
    const QString key = filled(secret).trimmed();
    if (auth == u"bearer" && !key.isEmpty()) {
        asked.setRawHeader("Authorization", "Bearer " + key.toUtf8());
        confidential = true;
    } else if (auth == u"basic") {
        const QString user = filled(request.value(u"user"_s).toString());
        asked.setRawHeader("Authorization",
                           "Basic " + (user + u':' + filled(secret)).toUtf8().toBase64());
        confidential = true;
    }
    const QByteArray body = filled(request.value(u"body"_s).toString()).toUtf8();
    if (!missing.isEmpty()) {
        fail(tr("There is no value for %1.").arg(missing.constFirst()));
        return;
    }
    if (!body.isEmpty() && !asked.hasRawHeader("Content-Type")) {
        const bool json = QJsonDocument::fromJson(body).isNull();
        asked.setRawHeader("Content-Type", json ? "text/plain; charset=utf-8" : "application/json");
    }
    asked.setAttribute(QNetworkRequest::CookieLoadControlAttribute, QNetworkRequest::Manual);
    asked.setAttribute(QNetworkRequest::CookieSaveControlAttribute, QNetworkRequest::Manual);
    asked.setAttribute(QNetworkRequest::AuthenticationReuseAttribute, QNetworkRequest::Manual);
    asked.setAttribute(QNetworkRequest::CacheLoadControlAttribute, QNetworkRequest::AlwaysNetwork);
    auto redirects = confidential ? QNetworkRequest::SameOriginRedirectPolicy
                                  : QNetworkRequest::NoLessSafeRedirectPolicy;
    if (!request.value(u"follow"_s, true).toBool()) {
        redirects = QNetworkRequest::ManualRedirectPolicy;
    }
    asked.setAttribute(QNetworkRequest::RedirectPolicyAttribute, redirects);
    if (request.value(u"trusting"_s).toBool()) {
        QSslConfiguration tls = asked.sslConfiguration();
        tls.setPeerVerifyMode(QSslSocket::VerifyNone);
        asked.setSslConfiguration(tls);
    }
    m_problem.clear();
    m_answer.clear();
    m_body.clear();
    m_clock.start();
    // GET with a body too: some services want that.
    QNetworkReply* reply = body.isEmpty() && method == u"HEAD"
                               ? m_network.head(asked)
                               : m_network.sendCustomRequest(asked, method.toUtf8(), body);
    m_reply = reply;
    connect(reply, &QNetworkReply::downloadProgress, reply, [this, reply](qint64 bytes) {
        if (bytes > kMostBytes) {
            stop();
            fail(tr("The answer is bigger than 64 MB."));
        }
    });
    connect(reply, &QNetworkReply::finished, this, [this, reply] { end(reply); });
    m_sent.removeAll(request);
    m_sent.prepend(request);
    m_sent.resize(std::min(m_sent.size(), kMostSent));
    emit sentChanged();
    emit answered();
}

void WebRequests::end(QNetworkReply* reply) {
    reply->deleteLater();
    if (reply != m_reply) {
        return;
    }
    m_reply = nullptr;
    const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    if (status == 0) { // An answer such as 404 is no problem of ours.
        fail(reply->errorString());
        return;
    }
    m_body = reply->readAll();
    QVariantList headers;
    for (const auto& [name, value] : reply->rawHeaderPairs()) {
        headers << QVariantMap{{u"name"_s, QString::fromUtf8(name)},
                               {u"value"_s, QString::fromUtf8(value)}};
    }
    const bool text = !m_body.first(std::min<qsizetype>(m_body.size(), 4096)).contains('\0');
    const bool cut = m_body.size() > kShownBytes;
    QString shown = tr("Not a text. Save it to look at it.");
    if (text) {
        shown = QString::fromUtf8(m_body.first(std::min(m_body.size(), kShownBytes)));
        shown = cut ? shown : core::tidiedJson(shown);
    }
    m_answer = {
        {u"status"_s, status},
        {u"reason"_s, reply->attribute(QNetworkRequest::HttpReasonPhraseAttribute).toString()},
        {u"good"_s, status < 400},
        {u"took"_s, m_clock.elapsed()},
        {u"size"_s, QLocale().formattedDataSize(m_body.size())},
        {u"headers"_s, headers},
        {u"address"_s, reply->url().toString(QUrl::RemoveUserInfo)},
        {u"text"_s, shown},
        {u"cut"_s, text && cut}};
    m_problem.clear();
    emit answered();
}

void WebRequests::stop() {
    if (QNetworkReply* reply = m_reply) {
        m_reply = nullptr;
        reply->abort(); // end() lets it go.
        emit answered();
    }
}

QVariantMap WebRequests::save(const QVariantMap& request, const QString& secret, bool known) {
    QVariantMap kept = request;
    QString id = kept.value(u"id"_s).toString();
    if (id.isEmpty()) {
        id = QUuid::createUuid().toString(QUuid::WithoutBraces);
        kept.insert(u"id"_s, id);
    }
    if (kept.value(u"name"_s).toString().trimmed().isEmpty()) {
        kept.insert(u"name"_s, kept.value(u"url"_s));
    }
    const auto place = std::ranges::find_if(
        m_saved, [&id](const QVariant& entry) { return entry.toMap().value(u"id"_s) == id; });
    if (place == m_saved.end()) {
        m_saved << kept;
    } else {
        *place = kept;
    }
    write();
    emit savedChanged();
    const auto done = [this](const QString& problem) {
        if (!problem.isEmpty()) {
            m_problem = problem;
            emit answered();
        }
    };
    const bool none = kept.value(u"auth"_s).toString() == u"none";
    if (none || (secret.isEmpty() && known)) {
        secrets::remove(secretName(id), this, [](const QString&) {});
    } else if (!secret.isEmpty()) {
        secrets::store(secretName(id), secret, this, done);
    }
    return kept;
}

void WebRequests::remove(const QString& id) {
    m_saved.removeIf([&id](const QVariant& entry) { return entry.toMap().value(u"id"_s) == id; });
    write();
    emit savedChanged();
    secrets::remove(secretName(id), this, [](const QString&) {});
}

void WebRequests::readSecret(const QString& id) {
    secrets::read(secretName(id), this, [this, id](const QString& secret, const QString& problem) {
        if (!problem.isEmpty()) {
            m_problem = problem;
            emit answered();
            return;
        }
        emit secretRead(id, secret);
    });
}

QVariantMap WebRequests::fromCurl(const QString& command) {
    QString secret;
    const QVariantMap request = core::requestFromCurl(command.trimmed(), secret);
    return request.isEmpty() ? QVariantMap()
                             : QVariantMap{{u"request"_s, request}, {u"secret"_s, secret}};
}

void WebRequests::copyAsCurl(const QVariantMap& request) {
    launch::copy(core::curlOf(request));
}

void WebRequests::saveBody() {
    platform::chooseSaveFile(
        this, tr("Save the answer"), u"answer"_s, {}, [this, body = m_body](const QUrl& url) {
            if (!url.isLocalFile() || !core::writePrivateFile(url.toLocalFile(), body)) {
                m_problem = tr("The file could not be written.");
                emit answered();
            }
        });
}

} // namespace daylayer::app
