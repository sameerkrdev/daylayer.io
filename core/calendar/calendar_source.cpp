// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/calendar/calendar_source.h"

#include <QHash>
#include <QStringList>

namespace daylayer::core {

using namespace Qt::StringLiterals;

std::optional<CalendarSource> calendarSource(const QString& id, const QString& data) {
    QHash<QString, QString> values; // "Calendar/Color".
    QString section;
    for (const QString& raw : data.split(u'\n')) {
        const QString line = raw.trimmed();
        if (line.startsWith(u'[') && line.endsWith(u']')) {
            section = line.sliced(1, line.size() - 2);
            values.insert(section, {});
        } else if (const qsizetype equals = line.indexOf(u'='); equals > 0) {
            values.insert(section + u'/' + line.first(equals).trimmed(),
                          line.sliced(equals + 1).trimmed());
        }
    }
    const auto on = [&values](const QString& key) {
        return values.value(key, u"true"_s) == u"true";
    };
    if (id.isEmpty() || !values.contains(u"Calendar"_s) || !on(u"Data Source/Enabled"_s) ||
        !on(u"Calendar/Enabled"_s)) {
        return std::nullopt;
    }
    static const QStringList readOnly{u"contacts"_s, u"webcal"_s, u"weather"_s};
    return CalendarSource{.id = id,
                          .name = values.value(u"Data Source/DisplayName"_s, id),
                          .color = values.value(u"Calendar/Color"_s),
                          .shown = on(u"Calendar/Selected"_s),
                          .writable = !readOnly.contains(values.value(u"Calendar/BackendName"_s))};
}

} // namespace daylayer::core
