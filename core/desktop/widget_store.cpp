// SPDX-License-Identifier: GPL-3.0-or-later
#include "widget_store.h"

#include "core/ai/private_file.h"

#include <QDateTime>
#include <QFile>
#include <QJsonDocument>
#include <QUuid>

#include <algorithm>
#include <utility>

namespace daylayer::core {

using namespace Qt::StringLiterals;

namespace {

constexpr qsizetype kMostPlaces = 30; // Sets of monitors that are remembered.

QJsonObject toObject(const DesktopWidget& widget) {
    return {{u"id"_s, widget.id},
            {u"kind"_s, widget.kind},
            {u"size"_s, widget.size},
            {u"desktop"_s, widget.desktop},
            {u"settings"_s, widget.settings},
            {u"places"_s, widget.places},
            {u"last"_s, widget.last}};
}

} // namespace

bool WidgetStore::load(const QString& path) {
    m_path.clear();
    m_widgets.clear();
    QFile file(path);
    if (file.exists()) {
        if (!file.open(QIODevice::ReadOnly)) {
            return false;
        }
        QJsonParseError error;
        const QJsonDocument document = QJsonDocument::fromJson(file.readAll(), &error);
        file.close();
        if (error.error != QJsonParseError::NoError || !document.isArray()) {
            const QString stamp = QDateTime::currentDateTime().toString(u"yyyyMMdd-HHmmss"_s);
            if (!QFile::rename(path, path + u".damaged-"_s + stamp)) {
                return false;
            }
        }
        const QJsonArray list = document.array();
        for (const QJsonValue value : list) {
            DesktopWidget widget{.id = value[u"id"].toString(),
                                 .kind = value[u"kind"].toString(),
                                 .size = value[u"size"].toString(u"small"_s),
                                 .desktop = value[u"desktop"].toInt(),
                                 .settings = value[u"settings"].toObject(),
                                 .places = value[u"places"].toObject(),
                                 .last = value[u"last"].toObject()};
            if (!widget.id.isEmpty() && !widget.kind.isEmpty() && m_widgets.size() < kMost) {
                m_widgets.append(std::move(widget));
            }
        }
    }
    m_path = path;
    return true;
}

std::optional<DesktopWidget> WidgetStore::find(const QString& id) const {
    const auto found = std::ranges::find(m_widgets, id, &DesktopWidget::id);
    return found == m_widgets.cend() ? std::nullopt : std::optional(*found);
}

QJsonArray WidgetStore::toJson() const {
    QJsonArray list;
    for (const DesktopWidget& widget : m_widgets) {
        QJsonObject object = toObject(widget);
        if (widget.last.isEmpty()) {
            object.remove(u"last"_s); // New: the companion looks for a free place.
        }
        list.append(object);
    }
    return list;
}

QString WidgetStore::add(DesktopWidget widget) {
    if (m_widgets.size() >= kMost) {
        return {};
    }
    widget.id = QUuid::createUuid().toString(QUuid::Id128).first(12);
    m_widgets.append(widget);
    return save() ? widget.id : QString();
}

bool WidgetStore::remove(const QString& id) {
    return m_widgets.removeIf([&id](const DesktopWidget& widget) { return widget.id == id; }) > 0 &&
           save();
}

bool WidgetStore::change(const DesktopWidget& widget) {
    const auto found = std::ranges::find(m_widgets, widget.id, &DesktopWidget::id);
    if (found == m_widgets.end()) {
        return false;
    }
    *found = widget;
    return save();
}

bool WidgetStore::place(const QString& id, const QString& setup, const QJsonObject& place) {
    const auto found = std::ranges::find(m_widgets, id, &DesktopWidget::id);
    if (found == m_widgets.end() || setup.isEmpty() || place.isEmpty()) {
        return false;
    }
    if (!found->places.contains(setup) && found->places.size() >= kMostPlaces) {
        found->places.erase(found->places.begin());
    }
    found->places.insert(setup, place);
    found->last = place;
    return save();
}

bool WidgetStore::save() const {
    return !m_path.isEmpty() &&
           writePrivateFile(m_path, QJsonDocument(toJson()).toJson(QJsonDocument::Compact));
}

} // namespace daylayer::core
