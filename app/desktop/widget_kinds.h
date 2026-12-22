// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QJsonArray>
#include <QJsonObject>
#include <QJsonValue>
#include <QList>
#include <QString>
#include <QStringList>

namespace daylayer::app {

// A setting of a widget. `type`: "choice" and "switch" are also in the widget's menu on the
// desktop; "text", "lines", "date", "folder", "note", "apps" and "card" only in the settings.
struct WidgetField {
    QString key;
    QString name;
    QString type;
    QJsonValue value;     // Until the user changes it.
    QJsonArray options{}; // Of a choice: {value, label}.
    QString hint{};
};

// What can be put on the desktop (NOT-123 to NOT-141).
struct WidgetKind {
    QString id;
    QString name;
    QString icon; // Of the settings page.
    QString description;
    QStringList sizes; // The first one is for a new widget. None: any size.
    int every = 0;     // Seconds after which what it shows is asked for again; 0 for never.
    QList<WidgetField> fields{};
    QJsonObject example{}; // For the gallery.
};

[[nodiscard]] const QList<WidgetKind>& widgetKinds();
[[nodiscard]] const WidgetKind* widgetKind(const QString& id);
// `settings` with every field of the kind and nothing else.
[[nodiscard]] QJsonObject widgetSettings(const WidgetKind& kind, const QJsonObject& settings);
// The line for a day from Daylayer's own list (NOT-138).
[[nodiscard]] QString quoteOf(qint64 day);

} // namespace daylayer::app
