// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QList>
#include <QRect>
#include <QRectF>
#include <QString>
#include <QStringList>

#include <cstdint>
#include <optional>

// Layouts: a screen divided into zones, without any apps (WRK-003, WRK-004). A zone is a part of
// the screen's free area, from 0 to 1.
namespace daylayer::core {

using Zones = QList<QRectF>;

struct ZoneLayout {
    QString id;
    QString name;
    Zones zones;

    bool operator==(const ZoneLayout&) const = default;
};
// The layouts Daylayer comes with; turned for a screen that is higher than wide.
[[nodiscard]] QList<ZoneLayout> zoneTemplates();
[[nodiscard]] Zones turned(const Zones& zones);
// Whether every zone is inside the screen and large enough to use, and there are not too many.
[[nodiscard]] bool usable(const Zones& zones);

// A monitor as the desktop describes it.
struct Monitor {
    QString connector;
    QString maker;
    QString model;
    QString serial;
};
// A lasting name for each: maker, model and serial, or the connector where these are missing or
// two monitors have the same (WRK-008, WRK-022).
[[nodiscard]] QStringList monitorKeys(const QList<Monitor>& monitors);

enum class Side : std::uint8_t { Left, Right, Up, Down };
// The one of `places` that comes next on that side of `from`, in line with it, or -1 (WRK-006,
// WRK-074).
[[nodiscard]] int nextTo(const QList<QRect>& places, const QRect& from, Side side);
// Whether the window fills the place; terminals round their size to whole letters.
[[nodiscard]] bool isPlaced(const QRect& frame, const QRect& place);

// The line between zones, for the editor: at `at`, from `from` to `to`.
struct ZoneLine {
    bool vertical = true;
    double at = 0;
    double from = 0;
    double to = 0;

    bool operator==(const ZoneLine&) const = default;
};
[[nodiscard]] QList<ZoneLine> linesOf(const Zones& zones);
// Each gives nothing when it is not possible.
[[nodiscard]] std::optional<Zones> split(const Zones& zones, int index, bool sideBySide);
[[nodiscard]] std::optional<Zones> merged(const Zones& zones, const QList<int>& indexes);
// To `to`, as far as the zones beside it allow. With `snap`, onto a half, third or quarter nearby.
[[nodiscard]] std::optional<Zones> withLineAt(const Zones& zones, const ZoneLine& line, double to,
                                              bool snap);
[[nodiscard]] std::optional<Zones> withoutLine(const Zones& zones, const ZoneLine& line);

// Places for that many windows (WRK-019): the first on one half, the others below each other on
// the other half.
[[nodiscard]] Zones tiles(int windows);

// Where windows were on monitors that are gone, to put them back when one returns (WRK-022).
class MonitorMemory {
public:
    struct Spot {
        unsigned window = 0;
        QString screen; // As monitorKeys() names it.
        QRectF place;
        bool maximized = false;
    };
    // What is on which screen now. Gives the windows of a screen that has just come back, with
    // where they were, unless they closed or were moved meanwhile.
    [[nodiscard]] QList<Spot> update(const QStringList& screens, const QList<Spot>& windows);
    // The user moved it: it stays where it is.
    void moved(unsigned window);

private:
    QStringList m_screens;
    QList<Spot> m_now;
    QList<Spot> m_away;
};

// "Firefox: place 2, desktop 3" (WRK-013, WRK-017). Numbers count from 1; 0 for none.
struct AppRule {
    QString app; // As it was typed: a name or a .desktop file name.
    int place = 0;
    int desktop = 0;

    bool operator==(const AppRule&) const = default;
};
// One rule on each line; lines that are not understood are left out.
[[nodiscard]] QList<AppRule> appRules(const QString& lines);

} // namespace daylayer::core
