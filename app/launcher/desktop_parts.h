// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QJsonObject>
#include <QObject>
#include <QSet>
#include <QString>
#include <QStringList>
#include <QTimer>
#include <QVariant>
#include <QVariantList>
#include <QtQmlIntegration>

class QQmlEngine;

namespace daylayer::app {

class Companion;

// Desktops by mouse (ADR 0037), touchpad gestures (ADR 0038) and mouse tools (ADR 0042): sends the
// user's settings to the companion, which does the work inside GNOME. Without the companion nothing
// here happens.
class DesktopParts : public QObject {
    Q_OBJECT
    QML_NAMED_ELEMENT(DesktopBackend)
    QML_UNCREATABLE("Created in C++")
    // What is missing for them to work, for the user; empty when nothing is.
    Q_PROPERTY(QString missing READ missing NOTIFY changed)
    // Other extensions that are on and do the same: [{id, name, desktops, gestures}], the last two
    // saying which of the two pages it concerns.
    Q_PROPERTY(QVariantList others READ others NOTIFY changed)
    // GNOME's names of the desktops, in order.
    Q_PROPERTY(QStringList names READ names NOTIFY changed)

public:
    DesktopParts(QQmlEngine& engine, Companion& companion);

    [[nodiscard]] QString missing() const;
    [[nodiscard]] QVariantList others() const { return m_others; }
    [[nodiscard]] QStringList names() const { return m_names; }

    // Reads what the pages show; they do it when they open.
    Q_INVOKABLE void look();
    // Turns that one off, when the user presses the button for it.
    Q_INVOKABLE void turnOff(const QString& id);
    // One name in a line.
    Q_INVOKABLE void setNames(const QString& lines);
    // Whether the user gave this command to a gesture or a corner, so that the companion may ask
    // for it without a shortcut.
    [[nodiscard]] bool runs(const QString& command) const { return m_commands.contains(command); }

public slots: // NOLINT(readability-redundant-access-specifiers)
    void push();

signals:
    void changed();

private: // NOLINT(readability-redundant-access-specifiers)
    [[nodiscard]] QVariant setting(const char* name) const;
    [[nodiscard]] QJsonObject corners() const;
    [[nodiscard]] QJsonObject desktops() const;
    [[nodiscard]] QJsonObject gestures() const;
    [[nodiscard]] QJsonObject mouse() const;
    void send(const QString& method, const QJsonObject& config);

    QQmlEngine& m_engine;
    Companion& m_companion;
    QObject* m_preferences;
    QVariantList m_others;
    QStringList m_names;
    QSet<QString> m_commands;
    QTimer m_push;       // For a few settings that change together.
    bool m_old = false;  // GNOME runs an extension from before these parts.
    bool m_sent = false; // Something other than GNOME's own ways.
};

} // namespace daylayer::app
