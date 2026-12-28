// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/ui/settings_index.h"

#include <QRegularExpression>
#include <QSet>

#include <algorithm>
#include <utility>

namespace daylayer::core {

using namespace Qt::StringLiterals;

namespace {

QStringList typesIn(const QString& qml) {
    static const QRegularExpression type(uR"(\b([A-Z]\w+) \{)"_s);
    QStringList result;
    for (const QRegularExpressionMatch& match : type.globalMatch(qml)) {
        result.append(match.captured(1));
    }
    return result;
}

// Rows (SettingRow), and the entries of lists from which rows are made: {name or title, …}.
QList<SettingPlace> settingsIn(const QString& qml) {
    static const QRegularExpression property(
        uR"re(^(title|name|description): .*?qsTr\("((?:[^"\\]|\\.)*)"\))re"_s);
    struct Block {
        bool wanted = false;
        SettingPlace found;
    };
    QList<SettingPlace> result;
    QList<Block> open;
    const QStringList lines = qml.split(u'\n');
    for (const QString& whole : lines) {
        const QString line = whole.trimmed();
        if (line.startsWith(u"//")) {
            continue;
        }
        if (line.startsWith(u'}') && !open.isEmpty()) {
            const Block block = open.takeLast();
            if (block.wanted && !block.found.title.isEmpty() &&
                // Starts with a blank, such as "%1 is on too": a notice or a name, not a setting.
                !block.found.title.startsWith(u'%')) {
                result.append(block.found);
            }
        }
        if (!open.isEmpty() && open.constLast().wanted) {
            if (const auto match = property.match(line); match.hasMatch()) {
                SettingPlace& found = open.last().found;
                (match.captured(1) == u"description" ? found.description : found.title) =
                    match.captured(2).replace(u"\\\""_s, u"\""_s).replace(u"\\n"_s, u" "_s);
            }
        }
        if (line.endsWith(u'{')) {
            open.append({.wanted = line == u"{" || line.endsWith(u"SettingRow {"), .found = {}});
        }
    }
    return result;
}

// The types on each page: its Component in the window, by the names the window's maps give.
QList<std::pair<QString, QStringList>> pagesIn(const QString& window) {
    static const QRegularExpression id(uR"(\bid: (\w+))"_s);
    static const QRegularExpression entry(uR"(\b(\w+): (\w+)\b)"_s);
    QHash<QString, QStringList> components;
    const QStringList parts = window.split(u"\n    Component {\n"_s);
    for (const QString& part : parts.sliced(1)) {
        components.insert(id.match(part).captured(1), typesIn(part));
    }
    QList<std::pair<QString, QStringList>> result;
    for (const QRegularExpressionMatch& match : entry.globalMatch(window)) {
        if (match.captured(1) != u"id" && components.contains(match.captured(2))) {
            result.append({match.captured(1), components.value(match.captured(2))});
        }
    }
    return result;
}

} // namespace

QList<SettingPlace> settingsIndex(const QHash<QString, QString>& sources) {
    QList<SettingPlace> result;
    for (const auto& [page, types] : pagesIn(sources.value(u"SettingsWindow"_s))) {
        QStringList next = types;
        QSet<QString> seen{u"SettingsWindow"_s};
        while (!next.isEmpty()) {
            const QString type = next.takeFirst();
            if (seen.contains(type) || !sources.contains(type)) {
                continue;
            }
            seen.insert(type);
            const QString qml = sources.value(type);
            for (SettingPlace& found : settingsIn(qml)) {
                found.page = page;
                found.file = type;
                const auto same = [&found](const SettingPlace& other) {
                    return other.page == found.page && other.title == found.title;
                };
                if (std::ranges::none_of(result, same)) {
                    result.append(found);
                }
            }
            next.append(typesIn(qml));
        }
    }
    return result;
}

} // namespace daylayer::core
