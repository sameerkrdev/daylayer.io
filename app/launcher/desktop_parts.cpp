// SPDX-License-Identifier: GPL-3.0-or-later
#include "desktop_parts.h"

#include "companion.h"
#include "core/desktop/desktop_settings.h"
#include "launch.h"
#include "tiling.h"

#include <QJsonDocument>
#include <QJsonValue>
#include <QQmlEngine>

#include <algorithm>
#include <array>
#include <chrono>

namespace daylayer::app {

using namespace Qt::StringLiterals;
using namespace std::chrono_literals;

namespace {

constexpr auto kTogether = 100ms;
constexpr QLatin1StringView kRun("run:");
constexpr QLatin1StringView kNameSchema("org.gnome.desktop.wm.preferences");
constexpr QLatin1StringView kNameKey("workspace-names");
constexpr qsizetype kMostNames = 36; // GNOME has no more desktops.

struct Other {
    const char* id;
    const char* name;
    bool desktops;
    bool gestures;
};

// NOLINTBEGIN(modernize-use-designated-initializers): a table.
constexpr std::array kOthers{
    Other{"vertical-workspaces@G-dH.github.com", "V-Shell", true, false},
    Other{"just-perfection-desktop@just-perfection", "Just Perfection", true, false},
    Other{"custom-hot-corners-extended@G-dH.github.com", "Custom Hot Corners", true, false},
    Other{"touchpad-gesture-customization@coooolapps.com", "Touchpad Gesture Customization", false,
          true},
    Other{"gestureImprovements@gestures", "Gesture Improvements", false, true},
    Other{"x11gestures@joseexposito.github.io", "X11 Gestures", false, true},
};
// NOLINTEND(modernize-use-designated-initializers)

// "run:<command>" in a gesture or a corner.
void collect(const QJsonObject& actions, QSet<QString>& commands) {
    for (const QJsonValue action : actions) {
        if (action.toString().startsWith(kRun)) {
            commands.insert(action.toString().sliced(kRun.size()));
        }
    }
}

} // namespace

DesktopParts::DesktopParts(QQmlEngine& engine, Companion& companion)
    : m_engine(engine), m_companion(companion),
      m_preferences(engine.singletonInstance<QObject*>("Daylayer", "Preferences")) {
    m_push.setSingleShot(true);
    m_push.setInterval(kTogether);
    connect(&m_push, &QTimer::timeout, this, &DesktopParts::push);
    if (m_preferences != nullptr) {
        for (const char* signal :
             {SIGNAL(desktopsEnabledChanged()),   SIGNAL(desktopsVerticalChanged()),
              SIGNAL(desktopsScrollBarChanged()), SIGNAL(desktopsScrollEdgeChanged()),
              SIGNAL(desktopsSignChanged()),      SIGNAL(desktopsStripChanged()),
              SIGNAL(desktopsStripSizeChanged()), SIGNAL(desktopsStripNamesChanged()),
              SIGNAL(desktopsDashChanged()),      SIGNAL(desktopsCornersChanged()),
              SIGNAL(gesturesEnabledChanged()),   SIGNAL(gestureActionsChanged()),
              SIGNAL(gestureSpeedChanged()),      SIGNAL(mouseEnabledChanged()),
              SIGNAL(mouseShakeChanged()),        SIGNAL(mouseRingChanged()),
              SIGNAL(mouseLinesChanged()),        SIGNAL(mouseSizeChanged()),
              SIGNAL(mouseColorChanged()),        SIGNAL(mouseShakeEaseChanged())}) {
            connect(m_preferences, signal, &m_push, SLOT(start()));
        }
    }
    if (const QObject* tokens = engine.singletonInstance<QObject*>("Daylayer", "Tokens")) {
        connect(tokens, SIGNAL(colorsChanged()), &m_push, SLOT(start()));
    }
    connect(&companion, &Companion::came, this, &DesktopParts::push);
    m_push.start();
}

// The settings as they are now: QML writes them to the file a little later.
QVariant DesktopParts::setting(const char* name) const {
    return m_preferences == nullptr ? QVariant() : m_preferences->property(name);
}

QString DesktopParts::missing() const {
    if (!Companion::isRunning()) {
        return tr("This needs Daylayer's GNOME extension. Turn it on in the settings of this "
                  "feature.");
    }
    return m_old ? Companion::oldExtension() : QString();
}

QJsonObject DesktopParts::corners() const {
    return QJsonDocument::fromJson(setting("desktopsCorners").toString().toUtf8()).object();
}

QJsonObject DesktopParts::desktops() const {
    if (!setting("desktopsEnabled").toBool()) {
        return {};
    }
    return {{u"vertical"_s, setting("desktopsVertical").toBool()},
            {u"scrollBar"_s, setting("desktopsScrollBar").toBool()},
            {u"scrollEdge"_s, setting("desktopsScrollEdge").toString()},
            {u"sign"_s, setting("desktopsSign").toBool()},
            {u"corners"_s, corners()},
            {u"strip"_s, setting("desktopsStrip").toString()},
            {u"stripSize"_s, setting("desktopsStripSize").toInt()},
            {u"stripNames"_s, setting("desktopsStripNames").toBool()},
            {u"dash"_s, setting("desktopsDash").toString()},
            {u"colors"_s, companionColors(m_engine)},
            {u"texts"_s, QJsonObject{{u"desktop"_s, tr("Desktop")}, {u"close"_s, tr("Close")}}}};
}

QJsonObject DesktopParts::gestures() const {
    if (!setting("gesturesEnabled").toBool()) {
        return {};
    }
    constexpr double kWhole = 100;
    return {{u"actions"_s,
             QJsonDocument::fromJson(setting("gestureActions").toString().toUtf8()).object()},
            {u"speed"_s, setting("gestureSpeed").toInt() / kWhole}};
}

QJsonObject DesktopParts::mouse() const {
    if (!setting("mouseEnabled").toBool()) {
        return {};
    }
    constexpr double kWhole = 100;
    const QString color = setting("mouseColor").toString();
    return {{u"shake"_s, setting("mouseShake").toBool()},
            {u"ring"_s, setting("mouseRing").toBool()},
            {u"lines"_s, setting("mouseLines").toBool()},
            {u"size"_s, setting("mouseSize").toInt() / kWhole},
            {u"ease"_s, setting("mouseShakeEase").toString()},
            {u"color"_s,
             color.isEmpty() ? companionColors(m_engine).value(u"accent") : QJsonValue(color)}};
}

void DesktopParts::push() {
    const QJsonObject desks = desktops();
    const QJsonObject fingers = gestures();
    const QJsonObject pointer = mouse();
    m_commands.clear();
    collect(desks.value(u"corners").toObject(), m_commands);
    collect(fingers.value(u"actions").toObject(), m_commands);
    if (Companion::isRunning()) {
        // An older companion need not be asked while both are off.
        const bool some = !desks.isEmpty() || !fingers.isEmpty() || !pointer.isEmpty();
        if (some || m_sent) {
            m_sent = some;
            send(u"SetDesktops"_s, desks);
            send(u"SetGestures"_s, fingers);
            send(u"SetMouse"_s, pointer);
        }
    }
    emit changed();
}

void DesktopParts::send(const QString& method, const QJsonObject& config) {
    m_companion.setPart(method, config, [this](bool known) {
        if (m_old == known) {
            m_old = !known;
            emit changed();
        }
    });
}

void DesktopParts::look() {
    launch::run({.command = {u"gnome-extensions"_s, u"list"_s, u"--active"_s},
                 .input = {},
                 .directory = {}},
                this, [this](const QString& text, bool ok) {
                    m_others.clear();
                    const QStringList active = text.split(u'\n');
                    for (const Other& other : kOthers) {
                        const QString id = QString::fromLatin1(other.id);
                        if (ok && active.contains(id)) {
                            m_others.append(
                                QVariantMap{{u"id"_s, id},
                                            {u"name"_s, QString::fromLatin1(other.name)},
                                            {u"desktops"_s, other.desktops},
                                            {u"gestures"_s, other.gestures}});
                        }
                    }
                    emit changed();
                });
    launch::run({.command = {u"gsettings"_s, u"get"_s, kNameSchema, kNameKey},
                 .input = {},
                 .directory = {}},
                this, [this](const QString& text, bool ok) {
                    m_names = ok ? core::textList(text) : QStringList();
                    emit changed();
                });
}

void DesktopParts::turnOff(const QString& id) {
    m_companion.turnOff(id, [this, id](bool done) {
        if (!done) {
            launch::notify(tr("Not turned off"),
                           tr("Turn it off in GNOME's Extensions app: %1").arg(id));
        }
        QTimer::singleShot(1s, this, &DesktopParts::look); // GNOME takes a moment.
    });
}

void DesktopParts::setNames(const QString& lines) {
    QStringList names;
    for (const QString& line :
         lines.split(u'\n').first(std::min(kMostNames, lines.count(u'\n') + 1))) {
        names.append(line.simplified());
    }
    while (!names.isEmpty() && names.constLast().isEmpty()) {
        names.removeLast();
    }
    if (names == m_names) {
        return;
    }
    m_names = names;
    const QString problem =
        launch::start({u"gsettings"_s, u"set"_s, kNameSchema, kNameKey, core::writtenList(names)});
    if (!problem.isEmpty()) {
        launch::notify(tr("Not saved"), problem);
    }
    emit changed();
}

} // namespace daylayer::app
