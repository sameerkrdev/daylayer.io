// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QNetworkAccessManager>
#include <QObject>
#include <QPointer>
#include <QProcess>
#include <QStringList>
#include <QVariantList>
#include <QtQmlIntegration>

#include <memory>

class QQmlEngine;
class QQuickWindow;

namespace daylayer::app {

class Companion;

// The translation window (CMD-114): a text and its translation side by side. A text goes to
// MyMemory (mymemory.translated.net) when the user presses Translate, and while typing only if they
// turned that on (CMD-158); or to Argos Translate on this computer, if they chose that, and then
// never to a website (CMD-157).
// The window is built when opened and goes when closed; nothing is kept.
class TranslateWindow : public QObject {
    Q_OBJECT
    QML_NAMED_ELEMENT(TranslateBackend)
    QML_UNCREATABLE("Created in C++")
    // [{value, label}], the first being "auto", to guess it.
    Q_PROPERTY(QVariantList languages READ languages CONSTANT)
    // What to start with.
    Q_PROPERTY(QString text READ text NOTIFY textChanged)
    Q_PROPERTY(QString from READ from CONSTANT)
    Q_PROPERTY(QString to READ to CONSTANT)
    Q_PROPERTY(QString result READ result NOTIFY changed)
    // The language that was guessed for `result`, by name; empty when it was chosen.
    Q_PROPERTY(QString guessed READ guessed NOTIFY changed)
    Q_PROPERTY(QString problem READ problem NOTIFY changed)
    Q_PROPERTY(bool busy READ busy NOTIFY changed)
    // The commands that make the pair just asked for work offline, when it does not yet.
    Q_PROPERTY(QString install READ install NOTIFY changed)
    // Whether use() types into the app the user came from; otherwise it copies.
    Q_PROPERTY(bool canType READ canType NOTIFY changed)

public:
    TranslateWindow(QQmlEngine& engine, Companion& companion, QObject* parent = nullptr);

    // Languages are ISO 639-1 codes; an empty `from` is guessed and an empty `to` the default.
    // `now` translates right away: the user has asked for it.
    void open(const QString& text, const QString& from = {}, const QString& to = {},
              bool now = false);

    // Fixed pairs the user saved as commands, "en>fr" (CMD-115).
    [[nodiscard]] static QStringList pairs();
    static void removePair(const QString& pair);

    [[nodiscard]] static QVariantList languages();
    [[nodiscard]] QString text() const { return m_text; }
    [[nodiscard]] QString from() const { return m_from; }
    [[nodiscard]] QString to() const { return m_to; }
    [[nodiscard]] QString result() const { return m_result; }
    [[nodiscard]] QString guessed() const { return m_guessed; }
    [[nodiscard]] QString problem() const { return m_problem; }
    [[nodiscard]] bool busy() const { return m_reply != nullptr || m_program != nullptr; }
    [[nodiscard]] QString install() const { return m_install; }
    [[nodiscard]] bool canType() const { return m_canType; }

    Q_INVOKABLE void translate(const QString& text, const QString& from, const QString& to);
    // Types or copies `text` and closes.
    Q_INVOKABLE void use(const QString& text);
    Q_INVOKABLE static void copy(const QString& text);
    // The language to swap to when "auto" was chosen: what `text` seems to be, or the default.
    Q_INVOKABLE [[nodiscard]] static QString languageOf(const QString& text);
    Q_INVOKABLE [[nodiscard]] static bool hasPair(const QString& from, const QString& to);
    // Makes "Translate English to French" a command of the palette.
    Q_INVOKABLE void savePair(const QString& from, const QString& to);

signals:
    void changed();
    void textChanged();
    void pairsChanged();

private:
    void next();
    void translateHere(const QString& text);
    void stop();

    QQmlEngine& m_engine;
    Companion& m_companion;
    QPointer<QQuickWindow> m_window;
    std::unique_ptr<QNetworkAccessManager> m_network;
    QPointer<QNetworkReply> m_reply;
    QPointer<QProcess> m_program; // Argos Translate.
    QString m_install;
    QString m_text;
    QString m_from;
    QString m_to;
    QStringList m_parts; // Still to translate.
    QString m_result;
    QString m_guessed;
    QString m_problem;
    bool m_canType = false;
};

} // namespace daylayer::app
