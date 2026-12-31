// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/palette/trigger.h"

#include <QHash>
#include <QRegularExpression>
#include <QSet>
#include <QStringList>

namespace daylayer::core {

using namespace Qt::StringLiterals;

namespace {

// Names that the X keyboard extension, which the portal follows, has for what Qt calls
// something else.
const QHash<QString, QString>& keyNames() {
    static const QHash<QString, QString> names{
        {u"Ctrl"_s, u"CTRL"_s},
        {u"Alt"_s, u"ALT"_s},
        {u"Shift"_s, u"SHIFT"_s},
        {u"Meta"_s, u"LOGO"_s},
        {u"Hyper"_s, u"HYPER"_s},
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
        {u"+"_s, u"plus"_s},
        {u"!"_s, u"exclam"_s},
        {u"\""_s, u"quotedbl"_s},
        {u"#"_s, u"numbersign"_s},
        {u"$"_s, u"dollar"_s},
        {u"%"_s, u"percent"_s},
        {u"&"_s, u"ampersand"_s},
        {u"("_s, u"parenleft"_s},
        {u")"_s, u"parenright"_s},
        {u"*"_s, u"asterisk"_s},
        {u":"_s, u"colon"_s},
        {u"<"_s, u"less"_s},
        {u">"_s, u"greater"_s},
        {u"?"_s, u"question"_s},
        {u"@"_s, u"at"_s},
        {u"^"_s, u"asciicircum"_s},
        {u"_"_s, u"underscore"_s},
        {u"{"_s, u"braceleft"_s},
        {u"|"_s, u"bar"_s},
        {u"}"_s, u"braceright"_s},
        {u"~"_s, u"asciitilde"_s},
        {u"Backtab"_s, u"Tab"_s},
        {u"Enter"_s, u"KP_Enter"_s},
        {u"ScrollLock"_s, u"Scroll_Lock"_s},
        {u"Volume Up"_s, u"XF86AudioRaiseVolume"_s},
        {u"Volume Down"_s, u"XF86AudioLowerVolume"_s},
        {u"Volume Mute"_s, u"XF86AudioMute"_s},
        {u"Microphone Mute"_s, u"XF86AudioMicMute"_s},
        {u"Media Play"_s, u"XF86AudioPlay"_s},
        {u"Toggle Media Play/Pause"_s, u"XF86AudioPlay"_s},
        {u"Media Pause"_s, u"XF86AudioPause"_s},
        {u"Media Stop"_s, u"XF86AudioStop"_s},
        {u"Media Next"_s, u"XF86AudioNext"_s},
        {u"Media Previous"_s, u"XF86AudioPrev"_s},
        {u"Monitor Brightness Up"_s, u"XF86MonBrightnessUp"_s},
        {u"Monitor Brightness Down"_s, u"XF86MonBrightnessDown"_s},
        {u"Home Page"_s, u"XF86HomePage"_s},
        {u"Search"_s, u"XF86Search"_s},
        {u"Refresh"_s, u"XF86Reload"_s},
        {u"Back"_s, u"XF86Back"_s},
        {u"Forward"_s, u"XF86Forward"_s},
        {u"Favorites"_s, u"XF86Favorites"_s},
        {u"Launch Mail"_s, u"XF86Mail"_s},
        {u"Calculator"_s, u"XF86Calculator"_s},
        {u"Eject"_s, u"XF86Eject"_s}};
    return names;
}

} // namespace

QString portalTrigger(const QString& keys) {
    const QHash<QString, QString>& names = keyNames();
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
                                                   {u"LOGO"_s, u"<Super>"_s},
                                                   {u"HYPER"_s, u"<Hyper>"_s}};
    // Only the last part is the key: "CTRL+plus" has no plus in it, "CTRL++" never comes back.
    QStringList parts = portalTrigger(keys).split(u'+');
    const QString key = parts.takeLast();
    QString result;
    for (const QString& part : std::as_const(parts)) {
        result += modifiers.value(part, part);
    }
    return result + key;
}

QString keysOfAccelerator(const QString& accelerator) {
    static const QRegularExpression modifier(u"<([^>]+)>"_s);
    static const QHash<QString, QString> modifiers{
        {u"primary"_s, u"Ctrl"_s}, {u"control"_s, u"Ctrl"_s}, {u"ctrl"_s, u"Ctrl"_s},
        {u"alt"_s, u"Alt"_s},      {u"mod1"_s, u"Alt"_s},     {u"shift"_s, u"Shift"_s},
        {u"super"_s, u"Meta"_s},   {u"mod4"_s, u"Meta"_s},    {u"hyper"_s, u"Hyper"_s}};
    QSet<QString> held;
    for (auto it = modifier.globalMatch(accelerator); it.hasNext();) {
        const QString name = modifiers.value(it.next().captured(1).toLower());
        if (name.isEmpty()) {
            return {};
        }
        held.insert(name);
    }
    QString key = QString(accelerator).remove(modifier);
    if (key.isEmpty()) {
        return {};
    }
    // "Tab" is what Qt says as well; Backtab is Tab with Shift.
    if (const QString named = keyNames().key(key); !named.isEmpty() && key != u"Tab") {
        key = named;
    } else if (key.size() == 1) {
        key = key.toUpper();
    }
    QStringList parts;
    for (const QString& name : {u"Hyper"_s, u"Meta"_s, u"Ctrl"_s, u"Alt"_s, u"Shift"_s}) {
        if (held.contains(name)) { // In the order in which Qt writes them.
            parts.append(name);
        }
    }
    return (parts << key).join(u'+');
}

QHash<QString, QString> appKeys(const QString& written) {
    static const QRegularExpression one(
        uR"re(\('([^']+)', \{'shortcuts': <(?:@as )?\[(?:'([^']*)')?[^\]]*\]>)re"_s);
    QHash<QString, QString> result;
    for (auto it = one.globalMatch(written); it.hasNext();) {
        const QRegularExpressionMatch found = it.next();
        result.insert(found.captured(1), found.captured(2));
    }
    return result;
}

KeySteps keySteps(const QString& keys) {
    // From the second character: a step may be the comma itself, as in "Ctrl+,, T".
    const qsizetype at = keys.indexOf(u", "_s, 1);
    if (at < 0) {
        return {.first = keys, .second = {}};
    }
    return {.first = keys.first(at), .second = keys.sliced(at + 2)};
}

bool standsAlone(const QString& step) {
    static const QRegularExpression special(u"^(F\\d+|XF86.+|Print|Pause|Menu|Help)$"_s);
    const QStringList parts = portalTrigger(step).split(u'+');
    const QStringList held = parts.first(parts.size() - 1);
    return (!held.isEmpty() && held != QStringList{u"SHIFT"_s}) ||
           special.match(parts.constLast()).hasMatch();
}

KeyClash keyClash(const QString& keys, const QString& other) {
    if (keys.isEmpty() || other.isEmpty()) {
        return KeyClash::None;
    }
    if (keys == other) {
        return KeyClash::Same;
    }
    if (keySteps(other).first == keys) {
        return KeyClash::StartsOther;
    }
    return keySteps(keys).first == other ? KeyClash::OtherStarts : KeyClash::None;
}

QString comparable(const QString& accelerator) {
    static const QRegularExpression modifier(u"<([^>]+)>"_s);
    QStringList held;
    auto matches = modifier.globalMatch(accelerator.toLower());
    while (matches.hasNext()) {
        const QString name = matches.next().captured(1);
        held.append(name == u"primary" || name == u"ctrl" ? u"control"_s : name);
    }
    held.sort();
    const QString key = accelerator.toLower().remove(modifier);
    return key.isEmpty() ? QString() : (held << key).join(u'+');
}

QHash<QString, QString> gnomeKeys(const QString& listing) {
    static const QRegularExpression line(u"^\\S+ (\\S+) (\\[.*\\])$"_s);
    static const QRegularExpression quoted(u"'([^']+)'"_s);
    QHash<QString, QString> result;
    for (const QString& one : listing.split(u'\n')) {
        const QRegularExpressionMatch found = line.match(one);
        auto keys = quoted.globalMatch(found.captured(2));
        while (keys.hasNext()) {
            const QString accelerator = comparable(keys.next().captured(1));
            QString name = found.captured(1);
            if (!accelerator.isEmpty()) {
                result.insert(accelerator, name.replace(u'-', u' '));
            }
        }
    }
    // One that the user made: a name and what it is pressed with.
    static const QRegularExpression custom(u" (name|binding) '(.*)'$"_s,
                                           QRegularExpression::MultilineOption);
    QHash<QString, QString> own;
    for (auto it = custom.globalMatch(listing); it.hasNext();) {
        const QRegularExpressionMatch found = it.next();
        own.insert(found.captured(1), found.captured(2));
    }
    if (const QString keys = comparable(own.value(u"binding"_s)); !keys.isEmpty()) {
        result.insert(keys, own.value(u"name"_s));
    }
    return result;
}

} // namespace daylayer::core
