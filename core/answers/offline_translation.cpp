// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/answers/offline_translation.h"

#include <QRegularExpression>

namespace daylayer::core {

using namespace Qt::StringLiterals;

namespace {

QString argosCode(const QString& language) {
    return language == u"zh-CN" ? u"zh"_s : language;
}

} // namespace

QStringList offlinePairs(const QByteArray& listed) {
    static const QRegularExpression package(u"^translate-([a-z]{2,3})_([a-z]{2,3})\\s*$"_s,
                                            QRegularExpression::MultilineOption);
    QStringList pairs;
    for (const QRegularExpressionMatch& match : package.globalMatch(QString::fromUtf8(listed))) {
        pairs.append(match.captured(1) + u'>' + match.captured(2));
    }
    return pairs;
}

bool translatesOffline(const QStringList& pairs, const QString& from, const QString& to) {
    const QString start = argosCode(from);
    const QString end = argosCode(to);
    return pairs.contains(start + u'>' + end) ||
           (pairs.contains(start + u">en"_s) && pairs.contains(u"en>"_s + end));
}

QStringList offlineTranslation(const QString& from, const QString& to) {
    const QString nowhere = u"http://127.0.0.1:9"_s;
    QStringList command{u"env"_s};
    for (const QString& name : {u"http_proxy"_s, u"https_proxy"_s, u"all_proxy"_s}) {
        command << name + u'=' + nowhere << name.toUpper() + u'=' + nowhere;
    }
    command << u"no_proxy="_s << u"NO_PROXY="_s;
    return command << u"argos-translate"_s << u"--from-lang"_s << argosCode(from) << u"--to-lang"_s
                   << argosCode(to);
}

QString offlineInstall(const QString& from, const QString& to) {
    const QString start = argosCode(from);
    const QString end = argosCode(to);
    const QString result = u"argospm update"_s;
    if (start == u"en" || end == u"en") {
        return result + u" && argospm install translate-%1_%2"_s.arg(start, end);
    }
    return result + u" && argospm install translate-%1_en && argospm install translate-en_%2"_s.arg(
                        start, end);
}

} // namespace daylayer::core
