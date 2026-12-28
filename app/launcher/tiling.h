// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "companion.h"
#include "core/window/zones.h"
#include "palette_item.h"
#include "tool_host.h"

#include <QObject>
#include <QPointer>
#include <QTimer>
#include <QVariant>
#include <QVariantList>
#include <QtQmlIntegration>

#include <functional>
#include <optional>

class QQmlEngine;
class QQuickWindow;

namespace daylayer::app {

class WindowTools;

// The colours of the theme, for what the companion draws.
[[nodiscard]] QJsonObject companionColors(QQmlEngine& engine);

// Layouts and tiling (ADR 0028): tells the companion what to do while windows are dragged, moves
// windows between the places of a screen's layout, and follows the windows for app rules,
// automatic tiling, screens that come back and the last session. The layouts and workspaces
// themselves are in WindowTools' file. Also what the Windows page and the layout editor need.
class Tiling : public QObject {
    Q_OBJECT
    QML_NAMED_ELEMENT(TilingBackend)
    QML_UNCREATABLE("Created in C++")
    // What is missing to move windows, for the user; empty when nothing is.
    Q_PROPERTY(QString missing READ missing NOTIFY changed)
    // Another extension that also moves windows, by name; empty for none.
    Q_PROPERTY(QString other READ other NOTIFY otherChanged)
    // [{id, name, own, zones: [{x, y, width, height}]}]
    Q_PROPERTY(QVariantList layouts READ layouts NOTIFY changed)
    // [{key, name, width, height, layout}], `layout` being the id of the one in use.
    Q_PROPERTY(QVariantList screens READ screens NOTIFY changed)
    // [{name, id, others, windows: [...]}]; a window is {app, name, icon, argument, screen, x, y,
    // width, height, maximized, desktop}.
    Q_PROPERTY(QVariantList workspaces READ workspaces NOTIFY changed)
    // The user's own window commands: [{name, place, id, keys}]
    Q_PROPERTY(QVariantList ownCommands READ ownCommands NOTIFY changed)
    // The dialog to show on the Windows page: {kind: "command", old, name, place} or {kind:
    // "layout", old, name, others, windows}, `old` being empty for a new one; empty for none.
    Q_PROPERTY(QVariantMap wanted READ wanted WRITE want NOTIFY wantedChanged)
    Q_PROPERTY(bool defaultKeys READ defaultKeys NOTIFY changed)

public:
    Tiling(QQmlEngine& engine, ToolHost host, WindowTools& tools);

    // For the "Window" group.
    [[nodiscard]] QList<PaletteItem> commands();

    [[nodiscard]] QString missing() const;
    [[nodiscard]] QString other() const { return m_other; }
    [[nodiscard]] QVariantList layouts() const;
    [[nodiscard]] QVariantList screens() const;
    [[nodiscard]] QVariantList workspaces() const;
    [[nodiscard]] QVariantList ownCommands() const;
    [[nodiscard]] QVariantMap wanted() const { return m_wanted; }
    void want(const QVariantMap& dialog);
    [[nodiscard]] bool defaultKeys() const;

    // Looks for other extensions and the screens; the Windows page does it when it opens.
    Q_INVOKABLE void look();
    // Turns the other extension off, when the user presses the button for it: Daylayer never does
    // that by itself. With an older companion it opens GNOME's own app for it.
    Q_INVOKABLE void turnOffOther();
    Q_INVOKABLE void openExtensions();
    // All these give a message, empty when it went well.
    Q_INVOKABLE QString setDefaultKeys(bool on);
    Q_INVOKABLE QString resetKeys();
    // Other window managers whose keys can be taken over, and what does it, by its place there.
    Q_INVOKABLE [[nodiscard]] static QStringList presets();
    Q_INVOKABLE QString setPreset(int preset);
    Q_INVOKABLE QString useLayout(const QString& screen, const QString& layout);
    Q_INVOKABLE QString deleteLayout(const QString& id);
    Q_INVOKABLE QString openWorkspace(const QString& name);
    Q_INVOKABLE QString deleteWorkspace(const QString& name);
    // `windows` as in `workspaces`; `others`: "minimize", "close" or empty.
    Q_INVOKABLE QString changeWorkspace(const QString& name, const QVariantList& windows,
                                        const QString& others);
    // As changeWorkspace(), with a name that may be new; an empty `old` makes a new one.
    Q_INVOKABLE QString saveWorkspace(const QString& old, const QString& name,
                                      const QVariantList& windows, const QString& others);
    Q_INVOKABLE QString saveCommand(const QString& old, const QString& name, const QString& place);
    Q_INVOKABLE QString deleteCommand(const QString& name);
    // The parts of a place such as "50% x 100% right": {width, height, anchor, x, y, screen}, each
    // length being {value, percent}. Empty when it is no place.
    Q_INVOKABLE [[nodiscard]] static QVariantMap placeValues(const QString& place);
    // Where it puts a usual window on such a screen, from 0 to 1.
    Q_INVOKABLE [[nodiscard]] static QVariantMap placed(const QString& place, int width,
                                                        int height);
    // [{value, label, icon}] for a PickList; `value` is the .desktop file's name.
    Q_INVOKABLE [[nodiscard]] static QVariantList apps();
    // The windows on this desktop; openWindowsRead() follows, with an empty list for none.
    Q_INVOKABLE void readOpenWindows();
    // The editor's window: for a layout, or for a new one, which starts from `id` if there is one.
    Q_INVOKABLE void editLayout(const QString& id, bool asNew = false);

    // What the editor does with its zones, [{x, y, width, height}]; an empty list when it cannot.
    Q_INVOKABLE [[nodiscard]] static QVariantList split(const QVariantList& zones, int index,
                                                        bool sideBySide);
    Q_INVOKABLE [[nodiscard]] static QVariantList merge(const QVariantList& zones,
                                                        const QVariantList& indexes);
    // [{vertical, at, from, to}]
    Q_INVOKABLE [[nodiscard]] static QVariantList lines(const QVariantList& zones);
    Q_INVOKABLE [[nodiscard]] static QVariantList
    moveLine(const QVariantList& zones, const QVariantMap& line, qreal to, bool snap);
    Q_INVOKABLE [[nodiscard]] static QVariantList deleteLine(const QVariantList& zones,
                                                             const QVariantMap& line);
    // Saves it, for the screen `screen` too. An empty `id` makes a new layout.
    Q_INVOKABLE QString saveLayout(const QString& id, const QString& name,
                                   const QVariantList& zones, const QString& screen);
    // The user's own layouts as a file in Downloads: {path}, or {error} (WRK-106).
    Q_INVOKABLE [[nodiscard]] QVariantMap exportLayouts() const;
    // Opens the file chooser and adds the layouts of the file; imported() follows.
    Q_INVOKABLE void importLayouts();
    // Shows the places on that screen for two seconds.
    Q_INVOKABLE void tryLayout(const QString& screen, const QString& name,
                               const QVariantList& zones);

public slots: // NOLINT(readability-redundant-access-specifiers)
    // Sends the settings and layouts to the companion.
    void push();

signals:
    void changed();
    void otherChanged();
    void imported(const QString& message);
    void wantedChanged();
    void openWindowsRead(const QVariantList& windows);
    void settingsWanted(const QString& feature);

private slots:
    void onNotificationAction(uint id, const QString& action);

private: // NOLINT(readability-redundant-access-specifiers)
    using Windows = QList<Companion::Window>;
    using Screens = QList<Companion::Screen>;
    using Seen = std::function<void(const Windows&, const Screens&)>;

    [[nodiscard]] QList<core::ZoneLayout> allLayouts() const;
    [[nodiscard]] core::ZoneLayout layoutOf(const Companion::Screen& screen) const;
    // For another desktop than the one shown; -1 for the screen's, whatever the desktop.
    [[nodiscard]] core::ZoneLayout layoutOf(const Companion::Screen& screen, int desktop) const;
    // Where the places of a screen's layout are.
    [[nodiscard]] QList<QRect> placesOf(const Companion::Screen& screen) const;
    [[nodiscard]] QVariant setting(const char* name) const;
    [[nodiscard]] bool on(const char* name) const { return setting(name).toBool(); }
    [[nodiscard]] QString text(const char* name) const { return setting(name).toString(); }
    [[nodiscard]] int gap() const { return setting("windowsGap").toInt(); }
    [[nodiscard]] int screenGap() const;          // At the screen's edges.
    [[nodiscard]] QStringList screenKeys() const; // Sorted.
    void noteScreens(const Screens& screens);
    void addLayouts(const QByteArray& json);
    // Surveys, and says what is missing when there is nothing.
    QString withWindows(const Seen& seen);
    [[nodiscard]] QString run(const QString& what);
    void toZone(core::Side side);
    void toPlace(int number);
    void joinPlace(core::Side side);
    QString changeLayout(int step);
    void focusOrSwap(core::Side side, bool swap);
    void cycleInZone(int step);
    void showOrSay(const QString& what, const QJsonObject& details = {}) const;
    [[nodiscard]] QJsonObject config() const;

    void onWindowEvent(const QString& what, uint window, const QString& appId);
    void applyRules(uint window, const QString& appId);
    void tileAll();
    void tile(Windows& windows, const QRect& area, uint front);
    void remember();
    void putBack(const Windows& windows, const Screens& screens,
                 const QList<core::MonitorMemory::Spot>& back);
    static void saveSession(const Windows& windows, const Screens& screens);
    void offerSession();
    QString openSession();
    // A notification with a button; `act` is what the button does.
    void notifyWith(const QString& title, const QString& text, const QString& button,
                    const std::function<void()>& act);

    QQmlEngine& m_engine;
    ToolHost m_host;
    WindowTools& m_tools;
    QObject* m_preferences;
    Screens m_screens; // As of the last survey.
    int m_desktop = 0; // GNOME's desktop shown then, from 0.
    QString m_other;
    QString m_otherId;
    bool m_old = false; // GNOME runs an extension that does not know SetTiling.
    QTimer m_tile;
    QTimer m_remember;
    QList<uint> m_order; // Of the automatic tiles.
    core::MonitorMemory m_memory;
    std::optional<QByteArray> m_session; // The one before this login.
    QHash<uint, std::function<void()>> m_buttons;
    QPointer<QQuickWindow> m_editor;
    QVariantMap m_wanted;
};

} // namespace daylayer::app
