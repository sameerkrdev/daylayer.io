// SPDX-License-Identifier: GPL-3.0-or-later
#include "translate_window.h"

#include "core/answers/answers.h"
#include "launcher/companion.h"
#include "preferences.h"

#include <QClipboard>
#include <QGuiApplication>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QQmlComponent>
#include <QQmlEngine>
#include <QQuickWindow>
#include <QSettings>

#include <chrono>
#include <utility>

namespace daylayer::app {

using namespace Qt::StringLiterals;
using namespace std::chrono_literals;

namespace {

constexpr qint64 kMaxReply = 500'000;
const QString kPairs = u"translate/pairs"_s;

QString pairOf(const QString& from, const QString& to) {
    return from + u'>' + to;
}

} // namespace

TranslateWindow::TranslateWindow(QQmlEngine& engine, Companion& companion, QObject* parent)
    : QObject(parent), m_engine(engine), m_companion(companion) {}

void TranslateWindow::open(const QString& text, const QString& from, const QString& to) {
    delete m_window;
    stop();
    m_text = text;
    m_from = from.isEmpty() ? u"auto"_s : from;
    m_to = to.isEmpty() ? preferences::translateTo() : to;
    m_result.clear();
    m_guessed.clear();
    m_problem.clear();
    m_canType = false;
    m_companion.canType([this](bool can) {
        m_canType = can;
        emit changed();
    });
    QQmlComponent component(&m_engine, "Daylayer", "TranslateWindow");
    QObject* object =
        component.createWithInitialProperties({{u"backend"_s, QVariant::fromValue(this)}});
    m_window = qobject_cast<QQuickWindow*>(object);
    if (m_window.isNull()) {
        qWarning().noquote() << "Could not load the translation window:" << component.errorString();
        delete object;
        return;
    }
    if (m_text.isEmpty()) {
        // Opened by its own shortcut: the selection arrives once the window has the keyboard.
        const QClipboard* clipboard = QGuiApplication::clipboard();
        connect(
            clipboard, &QClipboard::selectionChanged, m_window,
            [this, clipboard] {
                m_text = clipboard->text(QClipboard::Selection);
                emit textChanged();
            },
            Qt::SingleShotConnection);
    }
    connect(m_window, &QQuickWindow::closing, m_window, &QObject::deleteLater);
    connect(m_window, &QObject::destroyed, this, &TranslateWindow::stop);
    m_window->show();
    m_window->requestActivate();
}

QStringList TranslateWindow::pairs() {
    return QSettings().value(kPairs).toStringList();
}

void TranslateWindow::removePair(const QString& pair) {
    QStringList all = pairs();
    all.removeAll(pair);
    QSettings().setValue(kPairs, all);
}

QVariantList TranslateWindow::languages() {
    QVariantList result{
        QVariantMap{{u"value"_s, u"auto"_s}, {u"label"_s, tr("Guess the language")}}};
    for (const QString& code : core::languageCodes()) {
        result.append(QVariantMap{{u"value"_s, code}, {u"label"_s, core::languageName(code)}});
    }
    return result;
}

void TranslateWindow::translate(const QString& text, const QString& from, const QString& to) {
    stop();
    m_result.clear();
    m_problem.clear();
    m_guessed.clear();
    QString source = from;
    if (from == u"auto") {
        source = languageOf(text);
        m_guessed = core::languageName(source);
    }
    m_from = source;
    m_to = to;
    m_parts = core::translationParts(text);
    if (text.trimmed().isEmpty()) {
        m_problem = tr("Type the text to translate.");
    } else if (m_parts.isEmpty()) {
        m_problem = tr("That is too long: MyMemory takes about 5000 letters a day.");
    } else if (source == to) {
        m_problem = tr("The text seems to be in %1 already. Choose its language if it is not.")
                        .arg(core::languageName(source));
        m_parts.clear();
    }
    next();
}

// Asks for the first of the parts left, one after the other to keep their order.
void TranslateWindow::next() {
    while (!m_parts.isEmpty() && m_parts.first().trimmed().isEmpty()) {
        m_result += m_parts.takeFirst();
    }
    if (m_parts.isEmpty()) {
        emit changed();
        return;
    }
    const QString part = m_parts.takeFirst();
    const QString trimmed = part.trimmed();
    // What MyMemory would drop: the line ends and spaces around it.
    const qsizetype start = part.indexOf(trimmed);
    const QString before = part.first(start);
    const QString after = part.sliced(start + trimmed.size());
    if (m_network == nullptr) {
        m_network = std::make_unique<QNetworkAccessManager>();
    }
    QNetworkRequest request(core::translationUrl(trimmed, m_from, m_to));
    request.setTransferTimeout(10s);
    QNetworkReply* reply = m_network->get(request);
    m_reply = reply;
    connect(reply, &QNetworkReply::finished, this, [this, reply, before, after] {
        reply->deleteLater();
        if (reply != m_reply) {
            return; // Another text has been asked for since.
        }
        m_reply.clear();
        const core::Translated translated = core::translationIn(reply->read(kMaxReply));
        if (translated.text.isEmpty()) {
            m_parts.clear();
            m_problem = translated.problem.isEmpty()
                            ? tr("MyMemory gave no translation: %1").arg(reply->errorString())
                            : tr("MyMemory gave no translation: %1").arg(translated.problem);
        } else {
            m_result += before + translated.text + after;
        }
        next();
    });
    emit changed();
}

void TranslateWindow::stop() {
    m_parts.clear();
    if (QNetworkReply* reply = std::exchange(m_reply, nullptr)) {
        reply->abort();
    }
}

void TranslateWindow::use(const QString& text) {
    const bool type = m_canType;
    if (!type) {
        copy(text); // While this window has the keyboard.
    }
    if (!m_window.isNull()) {
        m_window->close();
    }
    if (type) {
        m_companion.type(text);
    }
}

void TranslateWindow::copy(const QString& text) {
    QGuiApplication::clipboard()->setText(text);
}

QString TranslateWindow::languageOf(const QString& text) {
    const QString guess = core::guessLanguage(text);
    return guess.isEmpty() ? preferences::translateFrom() : guess;
}

bool TranslateWindow::hasPair(const QString& from, const QString& to) {
    return pairs().contains(pairOf(from, to));
}

void TranslateWindow::savePair(const QString& from, const QString& to) {
    if (!hasPair(from, to)) {
        QSettings().setValue(kPairs, pairs() << pairOf(from, to));
        emit pairsChanged();
    }
}

} // namespace daylayer::app
