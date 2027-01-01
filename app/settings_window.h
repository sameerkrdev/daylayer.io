// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "ai/ai.h"
#include "backup.h"
#include "core/palette/palette_store.h"
#include "customiser.h"
#include "desktop/desktop_widgets.h"
#include "extensions/extension_store.h"
#include "extensions/extensions.h"
#include "launcher/browser_link.h"
#include "launcher/calendar.h"
#include "launcher/desktop_parts.h"
#include "launcher/tiling.h"
#include "monitor/monitor.h"
#include "palette_model.h"

#include <QHash>
#include <QObject>
#include <QPointer>
#include <QVariantMap>
#include <QtQmlIntegration>

class QQmlEngine;
class QQuickWindow;

namespace daylayer::app {

// The settings window (doc/05-design-system.md, Settings). It is built when opened
// and destroyed when closed. Preferences themselves live in qml/Preferences.qml; this object
// gives the window what QML cannot do alone.
class SettingsWindow : public QObject {
    Q_OBJECT
    QML_NAMED_ELEMENT(SettingsBackend)
    QML_UNCREATABLE("Created in C++")
    // Trigger descriptions by shortcut id, as the desktop reports them ("Press <Control><Alt>s").
    Q_PROPERTY(QVariantMap shortcuts READ shortcuts NOTIFY shortcutsChanged)
    // Whether the companion holds the keys, so that they are changed here (ADR 0014).
    Q_PROPERTY(bool ownsShortcuts READ ownsShortcuts NOTIFY shortcutsChanged)
    // How long the second step of a shortcut is waited for, in milliseconds.
    Q_PROPERTY(int shortcutWait READ shortcutWait WRITE setShortcutWait NOTIFY shortcutWaitChanged)
    // Shortcut ids whose keys something else already has.
    Q_PROPERTY(QStringList takenShortcuts READ takenShortcuts NOTIFY shortcutsChanged)
    // Why the desktop gives Daylayer no shortcuts; empty when it does.
    Q_PROPERTY(QString shortcutProblem READ shortcutProblem NOTIFY shortcutsChanged)
    Q_PROPERTY(bool runAtLogin READ runAtLogin WRITE setRunAtLogin NOTIFY runAtLoginChanged)
    Q_PROPERTY(bool canEditShortcuts READ canEditShortcuts CONSTANT)
    Q_PROPERTY(QString version READ version CONSTANT)
    // Installed browsers, for a Segmented: [{value, label}].
    Q_PROPERTY(QVariantList browsers READ browsers CONSTANT)
    Q_PROPERTY(daylayer::app::PaletteModel* palette READ palette CONSTANT)
    Q_PROPERTY(daylayer::app::Calendar* calendar READ calendar CONSTANT)
    Q_PROPERTY(daylayer::app::Ai* ai READ ai CONSTANT)
    // For the fallback commands.
    Q_PROPERTY(QObject* launcher READ launcher CONSTANT)
    Q_PROPERTY(daylayer::app::Tiling* tiling READ tiling CONSTANT)
    Q_PROPERTY(daylayer::app::Customiser* look READ look CONSTANT)
    Q_PROPERTY(daylayer::app::DesktopParts* desktopParts READ desktopParts CONSTANT)
    Q_PROPERTY(daylayer::app::Monitor* monitor READ monitor CONSTANT)
    Q_PROPERTY(daylayer::app::DesktopWidgets* desktopWidgets READ desktopWidgets CONSTANT)
    Q_PROPERTY(daylayer::app::BrowserLink* browser READ browser CONSTANT)
    Q_PROPERTY(daylayer::app::Backup* backup READ backup CONSTANT)
    Q_PROPERTY(daylayer::app::Extensions* extensions READ extensions CONSTANT)
    Q_PROPERTY(daylayer::app::ExtensionStore* store READ store CONSTANT)
    // Whether Daylayer's GNOME extension is there.
    Q_PROPERTY(bool companionRuns READ companionRuns NOTIFY companionChanged)
    // The user's own sites to search: [{key, link}].
    Q_PROPERTY(QVariantList sites READ sites NOTIFY sitesChanged)

public:
    SettingsWindow(QQmlEngine& engine, QString appId, PaletteModel& palette, Calendar& calendar,
                   core::PaletteStore& store, Backup& backup, QObject* parent = nullptr);

    // activationToken is an xdg-activation token from the caller, or empty. `page` is a page
    // name of SettingsWindow.qml, such as "extensions"; empty keeps the current one.
    void show(const QString& activationToken, const QString& page = {});
    // The page of a feature; the Shortcuts page if it is empty.
    void showFeature(const QString& feature);

    [[nodiscard]] QVariantMap shortcuts() const { return m_shortcuts; }
    [[nodiscard]] bool ownsShortcuts() const { return m_ownsShortcuts; }
    [[nodiscard]] QStringList takenShortcuts() const { return m_takenShortcuts; }
    void setShortcuts(const QVariantMap& shortcuts, bool owned = false, QStringList taken = {});
    [[nodiscard]] QString shortcutProblem() const { return m_shortcutProblem; }
    void setShortcutProblem(const QString& problem);
    // Asks the desktop for the shortcuts again.
    Q_INVOKABLE void retryShortcuts() { emit shortcutsWanted(); }
    // The keys of one of Daylayer's own shortcuts ("Ctrl+Alt+S"), and a change of them.
    [[nodiscard]] Q_INVOKABLE QString builtInKeys(const QString& id) const;
    Q_INVOKABLE void setBuiltInKeys(const QString& id, const QString& keys);

    // The palette's commands of one feature, as PaletteModel::commands() gives them.
    [[nodiscard]] Q_INVOKABLE QVariantList commandsOf(const QString& feature) const;
    // The apps on this computer by name, as commands() gives them.
    [[nodiscard]] Q_INVOKABLE QVariantList installedApps() const;
    // What Files leaves out by itself.
    [[nodiscard]] Q_INVOKABLE static QStringList usuallyLeftOut();
    // Every command, but no app or script, to give to a gesture or a corner: [{value, label}].
    [[nodiscard]] Q_INVOKABLE QVariantList commandActions() const;

    // The same for the shortcuts page: those that fit `query`, of one feature (empty for all),
    // and `show`: "all", "keys" or "alias" (that have some), "on" or "off".
    [[nodiscard]] Q_INVOKABLE QVariantList shortcutCommands(const QString& query,
                                                            const QString& feature,
                                                            const QString& show) const;
    // Free keys for commands that are used often and have none: [{id, title, keys}].
    [[nodiscard]] Q_INVOKABLE QVariantList suggestedKeys() const;
    // Why `id` cannot simply have these keys (INP-123): {text, take}; empty when it can.
    // `take`: setKeys() may take them from the other one.
    [[nodiscard]] Q_INVOKABLE QVariantMap keyClash(const QString& id, const QString& keys) const;
    // Reads GNOME's own keys, for keyClash(); pages with keys do it when they open.
    Q_INVOKABLE void readGnomeKeys();
    [[nodiscard]] static int shortcutWait();
    void setShortcutWait(int milliseconds);
    // "CHANGELOG.md" or a licence, as it came with this version; see app/CMakeLists.txt.
    [[nodiscard]] Q_INVOKABLE static QString document(const QString& name);
    // Every setting that the pages' own files name, for the search: [{page, title, description}].
    [[nodiscard]] Q_INVOKABLE static QVariantList settingsIndex();
    // Opens the project's issue page in the browser. Nothing is sent.
    Q_INVOKABLE void reportProblem();

    // An XDG autostart entry for this app in the user's config folder.
    [[nodiscard]] bool runAtLogin() const;
    void setRunAtLogin(bool enabled);

    [[nodiscard]] static bool companionRuns();
    // Turns Daylayer's GNOME extension on; what to do next, for the user.
    Q_INVOKABLE static QString turnOnCompanion();

    // GNOME owns portal shortcuts; its Settings app can change them.
    [[nodiscard]] static bool canEditShortcuts();
    Q_INVOKABLE void openShortcutSettings() const;
    // Opens the palette with `text` typed in, for the examples in the guide. Nothing runs.
    // Runs a command as its hotkey would, for Home.
    Q_INVOKABLE void run(const QString& id) { emit commandWanted(id); }
    Q_INVOKABLE void tryInPalette(const QString& text) { emit paletteWanted(text); }

    // Opens the desktop's folder chooser; folderChosen() follows if the user picks one.
    Q_INVOKABLE void chooseFolder(const QString& key);

    // Opens the file chooser; folderChosen() brings the file added to `others`, one per line.
    Q_INVOKABLE void addFile(const QString& key, const QString& others);

    [[nodiscard]] static QString version();
    [[nodiscard]] static QVariantList browsers();

    [[nodiscard]] PaletteModel* palette() const { return &m_palette; }
    [[nodiscard]] Calendar* calendar() const { return &m_calendar; }
    // Before the window is first shown.
    void setLauncher(QObject* launcher) { m_launcher = launcher; }
    [[nodiscard]] QObject* launcher() const { return m_launcher; }
    void setAi(Ai* ai) { m_ai = ai; }
    [[nodiscard]] Ai* ai() const { return m_ai; }
    void setTiling(Tiling* tiling) { m_tiling = tiling; }
    [[nodiscard]] Tiling* tiling() const { return m_tiling; }
    void setLook(Customiser* look) { m_look = look; }
    [[nodiscard]] Customiser* look() const { return m_look; }
    void setDesktopParts(DesktopParts* parts) { m_desktopParts = parts; }
    [[nodiscard]] DesktopParts* desktopParts() const { return m_desktopParts; }
    void setMonitor(Monitor* monitor) { m_monitor = monitor; }
    [[nodiscard]] Monitor* monitor() const { return m_monitor; }
    void setDesktopWidgets(DesktopWidgets* widgets) { m_desktopWidgets = widgets; }
    [[nodiscard]] DesktopWidgets* desktopWidgets() const { return m_desktopWidgets; }
    void setBrowser(BrowserLink* browser) { m_browser = browser; }
    [[nodiscard]] BrowserLink* browser() const { return m_browser; }
    [[nodiscard]] Backup* backup() const { return &m_backup; }
    void setExtensions(Extensions* extensions, ExtensionStore* store) {
        m_extensions = extensions;
        m_extensionStore = store;
    }
    [[nodiscard]] Extensions* extensions() const { return m_extensions; }
    [[nodiscard]] ExtensionStore* store() const { return m_extensionStore; }
    [[nodiscard]] QVariantList sites() const;
    // `kind`: "parameter", "path" or "within" (see web::QueryKind). Returns a problem, or nothing.
    Q_INVOKABLE QString addSite(const QString& key, const QString& address, const QString& kind,
                                const QString& parameter);
    Q_INVOKABLE void removeSite(const QString& key);

signals:
    void shortcutsChanged();
    void shortcutWaitChanged();
    void shortcutsWanted();
    void runAtLoginChanged();
    void companionChanged();
    void sitesChanged();
    void paletteWanted(const QString& text);
    void commandWanted(const QString& id);
    void folderChosen(const QString& key, const QString& path);
    // A problem to show in the window, such as an autostart file that could not be written.
    void failed(const QString& message);

private:
    [[nodiscard]] QString autostartPath() const;

    QQmlEngine& m_engine;
    QString m_appId;
    PaletteModel& m_palette;
    Calendar& m_calendar;
    QObject* m_launcher = nullptr;
    Ai* m_ai = nullptr;
    Tiling* m_tiling = nullptr;
    Customiser* m_look = nullptr;
    DesktopParts* m_desktopParts = nullptr;
    Monitor* m_monitor = nullptr;
    DesktopWidgets* m_desktopWidgets = nullptr;
    BrowserLink* m_browser = nullptr;
    Extensions* m_extensions = nullptr;
    ExtensionStore* m_extensionStore = nullptr;
    core::PaletteStore& m_store;
    Backup& m_backup;
    QPointer<QQuickWindow> m_window;
    QVariantMap m_shortcuts;
    bool m_ownsShortcuts = false;
    QStringList m_takenShortcuts;
    QString m_shortcutProblem;
    QHash<QString, QString> m_gnomeKeys; // What GNOME does with an accelerator.
};

} // namespace daylayer::app
