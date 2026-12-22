// SPDX-License-Identifier: GPL-3.0-or-later
#include "desktop_settings.h"

#include <QRegularExpression>

#include <algorithm>

namespace daylayer::core {

using namespace Qt::StringLiterals;

namespace {

const QString kHyper = u"caps:hyper"_s;

bool isCapsJob(const QString& option) {
    return option.startsWith(u"caps:") || option == u"ctrl:nocaps" || option == u"ctrl:swapcaps" ||
           option == u"ctrl:hyper_capscontrol";
}

} // namespace

QStringList textList(const QString& written) {
    static const QRegularExpression text(u"'((?:[^'\\\\]|\\\\.)*)'"_s);
    QStringList result;
    for (auto it = text.globalMatch(written); it.hasNext();) {
        result.append(it.next().captured(1).replace(u"\\'"_s, u"'"_s).replace(u"\\\\"_s, u"\\"_s));
    }
    return result;
}

QString writtenList(const QStringList& texts) {
    QStringList quoted;
    for (QString text : texts) {
        text.replace(u'\\', u"\\\\"_s).replace(u'\'', u"\\'"_s);
        quoted.append(u'\'' + text + u'\'');
    }
    return u"@as ["_s + quoted.join(u", ") + u']';
}

bool hasHyper(const QStringList& options) {
    return options.contains(kHyper);
}

QStringList withHyper(const QStringList& options) {
    QStringList result = options;
    result.removeIf(isCapsJob);
    return result << kHyper;
}

QStringList withoutHyper(const QStringList& options, const QStringList& before) {
    QStringList result = options;
    result.removeAll(kHyper);
    if (!std::ranges::any_of(result, isCapsJob)) { // Unless the user chose another one since.
        std::ranges::copy_if(before, std::back_inserter(result), [](const QString& option) {
            return isCapsJob(option) && option != kHyper;
        });
    }
    return result;
}

bool isDark(QTime now, QTime from, QTime until) {
    return from <= until ? now >= from && now < until : now >= from || now < until;
}

QDateTime nextChange(const QDateTime& now, QTime from, QTime until) {
    const auto next = [&now](QTime time) {
        const QDateTime today(now.date(), time);
        return today > now ? today : QDateTime(now.date().addDays(1), time);
    };
    return std::min(next(from), next(until));
}

SteamGame steamGame(const QString& manifest) {
    const auto field = [&manifest](const QString& name) {
        const QRegularExpression pattern(u"\"%1\"\\s+\"([^\"]*)\""_s.arg(name));
        return pattern.match(manifest).captured(1);
    };
    static const QRegularExpression number(u"^\\d{1,12}$"_s);
    static const QRegularExpression tool(u"^(?:Proton\\b|Steam Linux Runtime|Steamworks Common)"_s);
    const SteamGame game{.id = field(u"appid"_s), .name = field(u"name"_s)};
    return number.match(game.id).hasMatch() && !game.name.isEmpty() &&
                   !tool.match(game.name).hasMatch()
               ? game
               : SteamGame();
}

} // namespace daylayer::core
