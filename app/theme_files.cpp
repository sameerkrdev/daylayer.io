// SPDX-License-Identifier: GPL-3.0-or-later
#include "theme_files.h"

#include "core/theme/theme.h"
#include "output_files.h"
#include "platform/linux/portal.h"

#include <QFile>
#include <QSaveFile>

namespace daylayer::app {

using namespace Qt::StringLiterals;

namespace {

constexpr qint64 kMaxRead = (qint64{64} * 1024) + 1; // One more than a theme may have.

core::Theme themeOf(const QVariantMap& map) {
    core::Theme theme{.name = map.value(u"name"_s).toString(),
                      .dark = map.value(u"dark"_s).toBool(),
                      .colors = {}};
    const QVariantMap colors = map.value(u"colors"_s).toMap();
    for (auto it = colors.begin(); it != colors.end(); ++it) {
        theme.colors.insert(it.key(), it.value().toString());
    }
    return theme;
}

QVariantMap readBytes(const QByteArray& json) {
    const core::ReadTheme read = core::themeFromJson(json);
    if (!read.error.isEmpty()) {
        return {{u"error"_s, read.error}};
    }
    QVariantMap colors;
    for (auto it = read.theme.colors.begin(); it != read.theme.colors.end(); ++it) {
        colors.insert(it.key(), it.value());
    }
    return {{u"name"_s, read.theme.name}, {u"dark"_s, read.theme.dark}, {u"colors"_s, colors}};
}

} // namespace

QStringList ThemeFiles::colorNames() {
    return core::themeColorNames();
}

QVariantMap ThemeFiles::read(const QString& json) {
    return readBytes(json.toUtf8());
}

QString ThemeFiles::write(const QVariantMap& theme) {
    return QString::fromUtf8(core::themeToJson(themeOf(theme)));
}

QVariantList ThemeFiles::problems(const QVariantMap& colors) {
    QVariantList result;
    const QList<core::LowContrast> low = core::lowContrast(themeOf({{u"colors"_s, colors}}).colors);
    for (const core::LowContrast& pair : low) {
        result.append(QVariantMap{
            {u"front"_s, pair.front}, {u"back"_s, pair.back}, {u"ratio"_s, pair.ratio}});
    }
    return result;
}

QVariantMap ThemeFiles::save(const QVariantMap& theme) {
    const QString path = outputPath({}, QStandardPaths::DownloadLocation, {}, u" theme.json"_s);
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly) || file.write(core::themeToJson(themeOf(theme))) < 0 ||
        !file.commit()) {
        return {{u"error"_s, tr("Could not write %1.").arg(path)}};
    }
    return {{u"path"_s, path}};
}

void ThemeFiles::choose() {
    platform::chooseFile(this, tr("Choose a theme"), false, [this](const QUrl& url) {
        QFile file(url.toLocalFile());
        emit chosen(file.open(QIODevice::ReadOnly)
                        ? readBytes(file.read(kMaxRead))
                        : QVariantMap{{u"error"_s, tr("Could not read the file.")}});
    });
}

} // namespace daylayer::app
