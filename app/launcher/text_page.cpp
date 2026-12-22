// SPDX-License-Identifier: GPL-3.0-or-later
#include "text_page.h"

#include "core/answers/answers.h"
#include "core/text/text_tools.h"
#include "launch.h"
#include "preferences.h"
#include "preview.h"
#include "sources.h"
#include "web.h"

#include <QDir>
#include <QFileInfo>

#include <algorithm>
#include <utility>

namespace daylayer::app {

using namespace Qt::StringLiterals;

namespace {

using sources::item;

constexpr qsizetype kMaxSearch = 300; // Longer texts are not for a web search.
constexpr qsizetype kShown = 120;

// The site of the list whose key is `key`, for this text.
PaletteItem siteItem(const QString& key, const QString& title, const QString& icon,
                     const QString& text) {
    QString link;
    for (const web::Site& site : web::sites()) {
        if (site.key == key) {
            link = site.link;
        }
    }
    const QUrl url = web::filledIn(link, text);
    return item({}, title, u"icon:"_s + icon,
                {{.title = sources::tr("Open"), .icon = u"play"_s, .run = [url] {
                      return launch::open(url);
                  }}});
}

// What the text is: a link, a file, a calculation.
QList<PaletteItem> meaningOf(const QString& text) {
    QList<PaletteItem> result;
    if (const QUrl url = web::address(text); url.isValid() && !url.isEmpty()) {
        result << item({}, sources::tr("Open %1").arg(url.toString()), u"icon:link"_s,
                       {{.title = sources::tr("Open"), .icon = u"play"_s, .run = [url] {
                             return launch::open(url);
                         }}});
    }
    const QString path = text.startsWith(u"~/") ? QDir::homePath() + text.sliced(1) : text;
    const QFileInfo info(path);
    if (path.startsWith(u'/') && info.exists()) {
        result << sources::file(path, info.isDir());
    }
    const QList<core::Answer> answers =
        core::answersTo(text, QDateTime::currentDateTime(), answerSettings());
    for (const core::Answer& answer : answers) {
        PaletteItem row = item({}, answer.text, u"icon:calculator"_s,
                               {sources::copyAction(sources::tr("Copy the answer"), answer.copy)});
        row.subtitle = answer.detail;
        result << row;
    }
    return result;
}

PaletteItem presentItem(const QString& title, const QString& icon, const QVariantMap& preview,
                        const std::function<void(const QVariantMap&)>& present) {
    return item({}, title, u"icon:"_s + icon,
                {{.title = sources::tr("Show"),
                  .icon = u"play"_s,
                  .run =
                      [present, preview] {
                          present(preview);
                          return QString();
                      },
                  .after = PaletteAction::After::Stay}});
}

} // namespace

core::AnswerSettings answerSettings() {
    return {.remPixels = static_cast<double>(std::max(1, preferences::calculatorRemPixels())),
            .decimalComma = preferences::calculatorComma()};
}

QList<PaletteItem> textItems(const QString& text,
                             const std::function<void(const QVariantMap&)>& present,
                             const std::function<void(const QString&)>& saveSnippet) {
    const QString trimmed = text.trimmed();
    QList<PaletteItem> result = meaningOf(trimmed);
    if (trimmed.size() <= kMaxSearch) {
        result << web::searchItems(trimmed.simplified());
        result << siteItem(u"tr"_s, sources::tr("Translate it in the browser"), u"text"_s, trimmed);
        if (!trimmed.contains(u' ') && !trimmed.contains(u'\n')) {
            result << siteItem(u"def"_s, sources::tr("Look up its meaning"), u"info"_s, trimmed);
        }
    }
    if (const QVariantMap code = preview::qrCode(trimmed); !code.isEmpty()) {
        result << presentItem(sources::tr("Show as a QR code"), u"grid"_s, code, present);
    }
    result << presentItem(sources::tr("Show in large letters"), u"fullscreen"_s,
                          preview::largeText(trimmed), present);
    result << item({}, sources::tr("Save as a snippet"), u"icon:plus"_s,
                   {{.title = sources::tr("Save"),
                     .icon = u"check"_s,
                     .run =
                         [saveSnippet, text] {
                             saveSnippet(text);
                             return QString();
                         },
                     .after = PaletteAction::After::Stay}});
    result << item({}, sources::tr("Copy without formatting"), u"icon:clipboard"_s,
                   {sources::copyAction(sources::tr("Copy"), text)});
    for (const core::TextTool& tool : core::textTools()) {
        const QString changed = tool.apply(text);
        if (changed.isEmpty() || changed == text) {
            continue;
        }
        PaletteItem row = item({}, tool.title, u"icon:text"_s,
                               {sources::copyAction(sources::tr("Copy the result"), changed)});
        row.subtitle = changed.left(kShown).simplified();
        row.text = changed;
        result << row;
    }
    return result;
}

} // namespace daylayer::app
