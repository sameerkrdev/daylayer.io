// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/palette/trigger.h"

#include <QHash>
#include <QStringList>

namespace daylayer::core {

using namespace Qt::StringLiterals;

QString portalTrigger(const QString& keys) {
    // Names that the X keyboard extension, which the portal follows, has for what Qt calls
    // something else.
    static const QHash<QString, QString> names{{u"Ctrl"_s, u"CTRL"_s},
                                               {u"Alt"_s, u"ALT"_s},
                                               {u"Shift"_s, u"SHIFT"_s},
                                               {u"Meta"_s, u"LOGO"_s},
                                               {u"Space"_s, u"space"_s},
                                               {u"Del"_s, u"Delete"_s},
                                               {u"Ins"_s, u"Insert"_s},
                                               {u"PgUp"_s, u"Page_Up"_s},
                                               {u"PgDown"_s, u"Page_Down"_s},
                                               {u"Esc"_s, u"Escape"_s},
                                               {u"Backspace"_s, u"BackSpace"_s},
                                               {u","_s, u"comma"_s},
                                               {u"."_s, u"period"_s},
                                               {u"/"_s, u"slash"_s},
                                               {u";"_s, u"semicolon"_s},
                                               {u"'"_s, u"apostrophe"_s},
                                               {u"["_s, u"bracketleft"_s},
                                               {u"]"_s, u"bracketright"_s},
                                               {u"-"_s, u"minus"_s},
                                               {u"="_s, u"equal"_s},
                                               {u"\\"_s, u"backslash"_s},
                                               {u"`"_s, u"grave"_s},
                                               {u"+"_s, u"plus"_s}};
    QString rest = keys;
    QString last;
    if (rest.endsWith(u"++")) { // The plus key itself.
        last = u"+"_s;
        rest.chop(2);
    }
    QStringList parts = rest.split(u'+', Qt::SkipEmptyParts);
    if (!last.isEmpty()) {
        parts.append(last);
    }
    for (QString& part : parts) {
        part = names.value(part, part.size() == 1 ? part.toLower() : part);
    }
    return parts.join(u'+');
}

QString gnomeAccelerator(const QString& keys) {
    static const QHash<QString, QString> modifiers{{u"CTRL"_s, u"<Control>"_s},
                                                   {u"ALT"_s, u"<Alt>"_s},
                                                   {u"SHIFT"_s, u"<Shift>"_s},
                                                   {u"LOGO"_s, u"<Super>"_s}};
    // Only the last part is the key: "CTRL+plus" has no plus in it, "CTRL++" never comes back.
    QStringList parts = portalTrigger(keys).split(u'+');
    const QString key = parts.takeLast();
    QString result;
    for (const QString& part : std::as_const(parts)) {
        result += modifiers.value(part, part);
    }
    return result + key;
}

} // namespace daylayer::core
