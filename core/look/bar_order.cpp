// SPDX-License-Identifier: GPL-3.0-or-later
#include "bar_order.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>

#include <algorithm>

namespace daylayer::core {

using namespace Qt::StringLiterals;

namespace {

constexpr auto kClock = "dateMenu"_L1; // GNOME's name for it.
constexpr qsizetype kMost = 100;
constexpr qsizetype kLongest = 200;

bool isBox(const QString& name) {
    return name == u"left" || name == u"center" || name == u"right";
}

bool isKey(const QString& key) {
    return !key.isEmpty() && key.size() <= kLongest &&
           std::ranges::all_of(key, [](QChar c) { return c.isPrint(); });
}

} // namespace

std::optional<BarOrder> readBarOrder(const QString& text) {
    if (text.isEmpty()) {
        return BarOrder();
    }
    const QJsonDocument document = QJsonDocument::fromJson(text.toUtf8());
    if (!document.isObject()) {
        return std::nullopt;
    }
    BarOrder result;
    const QJsonObject boxes = document.object();
    for (auto it = boxes.begin(); it != boxes.end(); ++it) {
        const QJsonArray keys = it.value().toArray();
        if (!isBox(it.key()) || !it.value().isArray() || keys.size() > kMost) {
            return std::nullopt;
        }
        QStringList& list = result[it.key()];
        for (const QJsonValue key : keys) {
            if (!isKey(key.toString())) {
                return std::nullopt;
            }
            list.append(key.toString());
        }
    }
    return result;
}

QString writtenBarOrder(const BarOrder& order) {
    QJsonObject boxes;
    bool isEmpty = true;
    for (auto it = order.begin(); it != order.end(); ++it) {
        boxes.insert(it.key(), QJsonArray::fromStringList(it.value()));
        isEmpty = isEmpty && it.value().isEmpty();
    }
    return isEmpty ? QString()
                   : QString::fromUtf8(QJsonDocument(boxes).toJson(QJsonDocument::Compact));
}

BarOrder withAbsent(const BarOrder& shown, const BarOrder& before) {
    BarOrder result = shown;
    QStringList named;
    for (const QStringList& keys : shown) {
        named += keys;
    }
    for (auto it = before.begin(); it != before.end(); ++it) {
        QStringList& list = result[it.key()];
        qsizetype at = 0;
        for (const QString& key : it.value()) {
            if (!named.contains(key)) {
                list.insert(at++, key);
            } else if (const qsizetype here = list.indexOf(key); here >= 0) {
                at = here + 1;
            }
        }
    }
    return result;
}

BarOrder withClockIn(BarOrder order, const QString& box) {
    for (QStringList& keys : order) {
        keys.removeAll(kClock);
    }
    order[box].append(kClock);
    return order;
}

QString clockBox(const BarOrder& order) {
    for (auto it = order.begin(); it != order.end(); ++it) {
        if (it.value().contains(kClock)) {
            return it.key();
        }
    }
    return {};
}

} // namespace daylayer::core
