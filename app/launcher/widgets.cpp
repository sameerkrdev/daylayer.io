// SPDX-License-Identifier: GPL-3.0-or-later
// The row of small cards above the empty palette (CMD-070 to CMD-077). Each is a PaletteItem of
// a feature; it is left out while that feature is off.
#include "core/answers/answers.h"
#include "launcher.h"
#include "palette.h"
#include "palette_model.h"
#include "preferences.h"
#include "sources.h"

#include <QDBusArgument>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusPendingCallWatcher>
#include <QSet>

#include <algorithm>
#include <chrono>
#include <memory>

namespace daylayer::app {

using namespace Qt::StringLiterals;
using namespace std::chrono_literals;

namespace {

using sources::item;
using After = PaletteAction::After;

constexpr qsizetype kMostWidgets = 4;
constexpr int kTimeoutMs = 1000;

bool isPlaying(const QVariantMap& player) {
    return player.value(u"PlaybackStatus"_s).toString() == u"Playing";
}

} // namespace

QList<PaletteItem> Launcher::widgets() {
    QList<PaletteItem> result;
    if (!preferences::extensionOn(u"widgets"_s)) {
        return result;
    }
    const QStringList chosen = preferences::widgets().split(u' ', Qt::SkipEmptyParts);
    for (const QString& id : chosen) {
        PaletteItem card;
        if (id == u"next" && preferences::extensionOn(u"calendar"_s)) {
            card = nextEventCard();
        } else if (id == u"schedule" && preferences::extensionOn(u"calendar"_s)) {
            card = scheduleCard();
        } else if (id == u"notes" && preferences::extensionOn(u"notes"_s)) {
            card = notesCard();
        } else if (id == u"media" && preferences::extensionOn(u"systemCommands"_s)) {
            card = mediaCard();
        } else if (id == u"focus" && preferences::extensionOn(u"everyday"_s)) {
            card = focusCard();
        } else if (id == u"reminders" && preferences::extensionOn(u"everyday"_s)) {
            card = reminderCard();
        } else if (id == u"weather" && preferences::extensionOn(u"web"_s)) {
            card = weatherCard();
        } else if (id == u"clock" && preferences::extensionOn(u"calculator"_s)) {
            card = clockCard();
        } else if (id.startsWith(u"ext:") && preferences::extensionOn(u"extensions"_s)) {
            card = m_installed.card(id);
            if (card.title.isEmpty()) {
                continue; // It is gone.
            }
        } else {
            continue;
        }
        card.id = id;
        card.actions << PaletteAction{
            .title = tr("Choose and order the cards..."), .icon = u"sliders"_s, .run = [this] {
                m_model.runById(u"app.widgets"_s);
                return QString();
            }};
        result << card;
    }
    return result.first(std::min(result.size(), kMostWidgets));
}

PaletteAction Launcher::openPageAction(const QString& title, const QString& page) {
    return {.title = title,
            .icon = u"play"_s,
            .run =
                [this, page] {
                    m_model.runById(page);
                    return QString();
                },
            .after = After::Stay};
}

PaletteItem Launcher::nextEventCard() {
    const PaletteAction all = openPageAction(tr("My schedule"), u"page.schedule"_s);
    const QList<core::CalendarEvent> upcoming = m_calendar.upcoming();
    // From tomorrow on it is no news.
    if (upcoming.isEmpty() || upcoming.constFirst().start.date() > QDate::currentDate()) {
        PaletteItem card =
            item({}, m_calendar.isAvailable() ? tr("No more events") : tr("No calendars"),
                 u"icon:calendar"_s, {all});
        card.subtitle = tr("Today");
        return card;
    }
    const core::CalendarEvent& event = upcoming.constFirst();
    PaletteItem card = eventItem(event);
    card.subtitle =
        startsText(event) + u" · "_s + QLocale().toString(event.start.time(), QLocale::ShortFormat);
    card.actions << all;
    return card;
}

PaletteItem Launcher::scheduleCard() {
    const PaletteAction all = openPageAction(tr("My schedule"), u"page.schedule"_s);
    QList<core::CalendarEvent> today = m_calendar.upcoming();
    today.removeIf([](const core::CalendarEvent& event) {
        return event.allDay || event.start.date() > QDate::currentDate();
    });
    PaletteItem card =
        item({}, tr("%n more event(s) today", nullptr, static_cast<int>(today.size())),
             u"icon:calendar"_s, {all});
    card.subtitle = tr("Today");
    if (!m_calendar.isAvailable()) {
        card.title = tr("No calendars");
    } else if (today.isEmpty()) {
        card.title = tr("Nothing more today");
    } else {
        const auto last = std::ranges::max(today, {}, &core::CalendarEvent::end).end;
        card.subtitle = tr("Until %1").arg(QLocale().toString(last.time(), QLocale::ShortFormat));
    }
    return card;
}

PaletteItem Launcher::notesCard() {
    const PaletteAction all = openPageAction(tr("Search notes"), u"page.search-notes"_s);
    const QList<Notes::Found> notes = m_notes.search({});
    if (notes.isEmpty()) {
        PaletteItem card = item({}, tr("No notes yet"), u"icon:note"_s, {all});
        card.subtitle = tr("Notes");
        return card;
    }
    const core::Note note = std::ranges::max(notes, {}, [](const Notes::Found& found) {
                                return found.note.modified;
                            }).note;
    PaletteItem card = item({}, note.title, u"icon:note"_s,
                            {{.title = tr("Open"),
                              .icon = u"play"_s,
                              .run =
                                  [this, file = note.file] {
                                      m_palette.hide();
                                      m_notes.show(file);
                                      return QString();
                                  }},
                             all});
    card.subtitle = tr("Last note");
    return card;
}

PaletteItem Launcher::mediaCard() {
    if (m_player.first.isEmpty()) {
        PaletteItem card = item({}, tr("Nothing is playing"), u"icon:sound"_s,
                                {openPageAction(tr("Players"), u"page.media"_s)});
        card.subtitle = tr("Now playing");
        return card;
    }
    PaletteItem card = sources::player(m_player.first, m_player.second);
    // The card shows what Enter does.
    card.icon = isPlaying(m_player.second) ? u"icon:pause"_s : u"icon:play"_s;
    if (card.subtitle.isEmpty()) {
        card.subtitle = card.kind;
    }
    for (PaletteAction& action : card.actions) {
        action.after = After::Stay;
        action.run = [this, run = action.run] {
            // The player tells of the change only a little later.
            constexpr auto kLater = 300ms;
            QTimer::singleShot(kLater, this, &Launcher::readPlayer);
            return run();
        };
    }
    return card;
}

PaletteItem Launcher::focusCard() {
    const PaletteAction page = openPageAction(tr("Focus time"), u"page.focus"_s);
    if (!m_focus.isOn()) {
        PaletteItem card = item({}, tr("Start"), u"icon:timer"_s, {page});
        card.subtitle = tr("Focus time");
        return card;
    }
    PaletteItem card = item({}, m_focus.status(), u"icon:timer"_s,
                            {page,
                             {.title = tr("End focus time"),
                              .icon = u"close"_s,
                              .run =
                                  [this] {
                                      m_focus.finish(true);
                                      m_model.refreshWidgets();
                                      return QString();
                                  },
                              .after = After::Stay}});
    card.subtitle = tr("Focus time");
    return card;
}

PaletteItem Launcher::reminderCard() {
    const PaletteAction page = openPageAction(tr("Timers and reminders"), u"page.reminders"_s);
    const PaletteItem first = m_reminders.list().constFirst();
    PaletteItem card = item({}, tr("No reminders"), u"icon:bell"_s, {page});
    card.subtitle = tr("Timers and reminders");
    if (!first.kind.isEmpty()) { // It says how soon; the hint for an empty list does not.
        card.title = first.title;
        card.subtitle = first.kind;
    }
    return card;
}

// Asks open-meteo.com about the place the user named, at most every half hour and only while the
// palette is open: the user chose this card for that.
PaletteItem Launcher::weatherCard() {
    const QString place = preferences::widgetWeatherPlace().simplified();
    PaletteItem card =
        item({}, place.isEmpty() ? tr("No place yet") : tr("Asking..."), u"icon:weather"_s, {});
    card.subtitle = place.isEmpty() ? tr("Weather: name one in settings") : place;
    if (place.isEmpty()) {
        return card;
    }
    const QStringList now = m_lookup.weatherNow(place);
    if (!now.isEmpty()) {
        card.title = now.constFirst();
        card.subtitle = now.size() > 1 ? place + u" · "_s + now.at(1) : place;
    }
    card.actions << PaletteAction{.title = tr("Show the next days"),
                                  .icon = u"weather"_s,
                                  .run =
                                      [this, place] {
                                          m_palette.search(u"weather "_s + place);
                                          return QString();
                                      },
                                  .after = After::Stay};
    return card;
}

PaletteItem Launcher::clockCard() {
    const QString place = preferences::widgetClockPlace().simplified();
    const QList<core::Answer> now =
        core::dateAnswers(u"time in "_s + place, QDateTime::currentDateTime());
    if (place.isEmpty() || now.isEmpty()) {
        PaletteItem card = item({}, place.isEmpty() ? tr("No city yet") : tr("Not a known city"),
                                u"icon:timer"_s, {});
        card.subtitle = place.isEmpty() ? tr("Clock: name one in settings") : place;
        return card;
    }
    const core::Answer& answer = now.constFirst();
    PaletteItem card = item({}, answer.text, u"icon:timer"_s,
                            {sources::copyAction(tr("Copy the time"), answer.copy)});
    card.subtitle = answer.detail;
    return card;
}

// While the palette is open, for the times on the cards and the media player.
void Launcher::updateWidgets() {
    if (!m_palette.isVisible()) {
        m_widgetTick.stop();
        return;
    }
    m_model.refreshWidgets();
    readPlayer();
}

void Launcher::readPlayer() {
    if (!preferences::extensionOn(u"widgets"_s) || !preferences::widgets().contains(u"media")) {
        return;
    }
    findPlayer([this](const QString& service, const QVariantMap& properties) {
        m_player = {service, properties};
        m_model.refreshWidgets();
    });
}

// Asked without waiting: a player that hangs must not hold up the palette.
void Launcher::findPlayer(const PlayerFound& found) {
    const auto call = [this](const QDBusMessage& message, const auto& done) {
        auto* watcher = new QDBusPendingCallWatcher(
            QDBusConnection::sessionBus().asyncCall(message, kTimeoutMs), this);
        connect(watcher, &QDBusPendingCallWatcher::finished, this, [watcher, done] {
            watcher->deleteLater();
            done(watcher->reply());
        });
    }; // NOLINT(clang-analyzer-cplusplus.NewDeleteLeaks): `this` owns the watcher.
    struct Search {
        qsizetype waiting = 0;
        std::pair<QString, QVariantMap> found;
    };
    const QDBusMessage names =
        QDBusMessage::createMethodCall(u"org.freedesktop.DBus"_s, u"/org/freedesktop/DBus"_s,
                                       u"org.freedesktop.DBus"_s, u"ListNames"_s);
    call(names, [found, call](const QDBusMessage& reply) {
        QStringList services = reply.arguments().value(0).toStringList();
        services.removeIf(
            [](const QString& name) { return !name.startsWith(u"org.mpris.MediaPlayer2."); });
        if (services.isEmpty()) {
            found({}, {});
            return;
        }
        auto search = std::make_shared<Search>();
        search->waiting = services.size();
        for (const QString& service : std::as_const(services)) {
            QDBusMessage question =
                QDBusMessage::createMethodCall(service, u"/org/mpris/MediaPlayer2"_s,
                                               u"org.freedesktop.DBus.Properties"_s, u"GetAll"_s);
            question << u"org.mpris.MediaPlayer2.Player"_s;
            call(question, [search, service, found](const QDBusMessage& answer) {
                const auto player = qdbus_cast<QVariantMap>(answer.arguments().value(0));
                const bool stopped =
                    player.value(u"PlaybackStatus"_s, u"Stopped"_s).toString() == u"Stopped";
                if (isPlaying(player) || (search->found.first.isEmpty() && !stopped)) {
                    search->found = {service, player};
                }
                if (--search->waiting == 0) {
                    found(search->found.first, search->found.second);
                }
            });
        }
    });
}

} // namespace daylayer::app
