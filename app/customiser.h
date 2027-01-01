// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "core/look/look_file.h"

#include <QElapsedTimer>
#include <QHash>
#include <QMap>
#include <QObject>
#include <QPointer>
#include <QStringList>
#include <QTimer>
#include <QVariantList>
#include <QVariantMap>
#include <QtQmlIntegration>

#include <functional>

class QQmlEngine;
class QQuickWindow;

namespace daylayer::app {

class Companion;

// The customisation window (SYS-110, ADR 0040). GNOME's and the docks' settings are read and
// written with `gsettings`, only those of core/look/look_settings.h; what GNOME has no setting for
// is done by the companion while Daylayer runs. The value that a setting had before Daylayer
// changed it first is kept, to put everything back.
class Customiser : public QObject {
    Q_OBJECT
    QML_NAMED_ELEMENT(LookBackend)
    QML_UNCREATABLE("Created in C++")
    // By id, as in look_settings.h. What this desktop does not have is not in it.
    Q_PROPERTY(QVariantMap values READ values NOTIFY changed)
    Q_PROPERTY(bool canUndo READ canUndo NOTIFY changed)
    // Whether anything is changed that could be put back.
    Q_PROPERTY(bool canPutBack READ canPutBack NOTIFY changed)
    // What the last action answered or what went wrong; empty for nothing.
    Q_PROPERTY(QString message READ message NOTIFY changed)
    // Why the companion cannot do its part; empty when it can.
    Q_PROPERTY(QString missing READ missing NOTIFY changed)
    // [{name, about, own, values}], Daylayer's own first.
    Q_PROPERTY(QVariantList looks READ looks NOTIFY looksChanged)
    // The dock that is on, "Ubuntu Dock" or "Dash to Dock"; empty for none that has settings here.
    Q_PROPERTY(QString dock READ dock NOTIFY extensionsChanged)
    // The settings of the desktop icons that are on, such as "org.gnome.shell.extensions.ding".
    Q_PROPERTY(QString icons READ icons NOTIFY extensionsChanged)
    // Other extensions that change the same things: [{uuid, name}].
    Q_PROPERTY(QVariantList others READ others NOTIFY extensionsChanged)
    // What is in the top bar now, [{key, name, box}] in its order; `box` is "left", "center" or
    // "right". Empty until readBar(), or while the companion cannot tell.
    Q_PROPERTY(QVariantList barItems READ barItems NOTIFY barItemsChanged)

public:
    Customiser(QQmlEngine& engine, Companion& companion, QObject* parent = nullptr);

    void open(const QString& activationToken = {});
    Q_INVOKABLE void openWindow() { open(); }

    [[nodiscard]] QVariantMap values() const;
    [[nodiscard]] bool canUndo() const { return !m_undo.isEmpty(); }
    [[nodiscard]] bool canPutBack() const { return !m_before.isEmpty(); }
    [[nodiscard]] QString message() const { return m_message; }
    [[nodiscard]] QString missing() const;
    [[nodiscard]] QVariantList looks() const;
    [[nodiscard]] QString dock() const { return m_dock; }
    [[nodiscard]] QString icons() const { return m_icons; }
    [[nodiscard]] QVariantList others() const { return m_others; }

    [[nodiscard]] QVariantList barItems() const { return m_barItems; }
    Q_INVOKABLE void readBar();
    // {left, center, right}: the keys of all `barItems` as they should be; an empty map for the
    // order that they come in by themselves.
    Q_INVOKABLE void arrangeBar(const QVariantMap& boxes);

    // Settings of this desktop change at once. Values that are not allowed change nothing.
    Q_INVOKABLE void change(const QString& id, const QVariant& value);
    Q_INVOKABLE void changeAll(const QVariantMap& values);
    Q_INVOKABLE void undo();
    // Every setting as it was before Daylayer changed it.
    Q_INVOKABLE void putBack();

    // `index` in `looks`.
    Q_INVOKABLE void useLook(int index);
    Q_INVOKABLE void saveLook(const QString& name);
    Q_INVOKABLE void deleteLook(int index);
    // The current look as a file in Downloads, without pictures from the home folder.
    Q_INVOKABLE void exportLook();
    // Adds a file's look to the list; it is not used by itself.
    Q_INVOKABLE void importLook();

    // Looks for other extensions, and for settings changed elsewhere.
    Q_INVOKABLE void look();
    // Only for one of `others`, and only when the user asks.
    Q_INVOKABLE void turnOff(const QString& uuid);

    // Pictures on this computer, as file URLs.
    Q_INVOKABLE [[nodiscard]] static QStringList wallpapers();
    // `where`: "both", "light" or "dark".
    Q_INVOKABLE void setPicture(const QString& url, const QString& where);
    // For both, also while the window is closed and GNOME's settings are not known.
    void useAsWallpaper(const QString& path);
    Q_INVOKABLE void choosePicture(const QString& where);
    Q_INVOKABLE void chooseSlideshow(int minutes);
    // The accent nearest to the wallpaper; empty when it cannot tell.
    Q_INVOKABLE QString suggestedAccent();
    Q_INVOKABLE [[nodiscard]] static QString accentHex(const QString& name);

    // `kind`: "gtk", "shell", "icons", "cursors" or "sounds". The one in use is always there.
    Q_INVOKABLE [[nodiscard]] QStringList themes(const QString& kind) const;
    // A few of an icon theme's pictures, as file URLs.
    Q_INVOKABLE [[nodiscard]] static QStringList iconsOf(const QString& theme);
    // {family, size} of a font as GNOME writes it, and back.
    Q_INVOKABLE [[nodiscard]] static QVariantMap fontOf(const QString& written);
    Q_INVOKABLE [[nodiscard]] static QString fontText(const QString& family, double size);

    // A page of GNOME's own settings: "mouse", "sound", "display" or "background".
    Q_INVOKABLE void openSettings(const QString& page);
    // Daylayer's own settings of a feature.
    Q_INVOKABLE void openFeature(const QString& feature) { emit settingsWanted(feature); }

public slots: // NOLINT(readability-redundant-access-specifiers)
    // GNOME's settings were changed somewhere: shows them, while the window is open.
    void follow();
    // Sends the companion's part, or nothing while the feature is off.
    void push();

signals:
    void changed();
    void looksChanged();
    void extensionsChanged();
    void barItemsChanged();
    void settingsWanted(const QString& feature);

private: // NOLINT(readability-redundant-access-specifiers)
    [[nodiscard]] bool isOn() const;
    void say(const QString& message);
    void read();
    void readNext();
    void findExtensions(const QStringList& active);
    // `step`: whether Undo takes it back.
    void apply(const core::LookValues& values, bool step);
    void setOwn(const QString& id, const QVariant& value);
    [[nodiscard]] core::LookValues allowed(const QVariantMap& values);
    void writeNext();
    void saveBefore() const;
    void setLooks(const QList<core::Look>& looks);
    [[nodiscard]] core::LookValues current() const;

    QQmlEngine& m_engine;
    Companion& m_companion;
    QObject* m_preferences;
    core::LookValues m_values;
    core::LookValues m_before;      // As they were at first, of all that was changed.
    QList<core::LookValues> m_undo; // Each step's values before it.
    QElapsedTimer m_lastStep;
    QMap<QString, QVariant> m_queue; // To write, by id.
    QTimer m_write;
    bool m_writing = false;
    bool m_readAgain = false;
    QHash<QString, QString> m_folders; // Of schemas that are only in an extension's folder.
    QStringList m_toRead;              // Those schemas, while reading.
    core::LookValues m_read;
    bool m_reading = false;
    QTimer m_push;
    bool m_pushed = false; // The companion has something of ours.
    bool m_old = false;    // GNOME runs an extension that does not know SetLook.
    QString m_message;
    QString m_dock;
    QString m_icons;
    QVariantList m_others;
    QVariantList m_barItems;
    QList<core::Look> m_looks; // The user's own.
    QPointer<QQuickWindow> m_window;
};

} // namespace daylayer::app
