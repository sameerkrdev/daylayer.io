// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QList>
#include <QObject>
#include <QQmlEngine>
#include <QStringList>
#include <QVariantList>

#include <functional>

namespace daylayer::app {

// Where a file can go next: the places behind the "Use in…" button of every window. Each tool
// says once what it takes, in main.cpp, and all windows then offer it.
class UseIn : public QObject {
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON

public:
    struct Place {
        QString id;
        QStringList kinds; // As Media::kindOf() gives them.
        QString icon;
        QString tint;
        QString name;
        QString detail;
        std::function<bool()> on; // Whether its feature is turned on.
        std::function<void(const QString& path)> run;
    };

    // The one that main() made.
    static UseIn* create(QQmlEngine* engine, QJSEngine* scripts);
    static UseIn& instance();

    void add(const Place& place) { m_places << place; }
    // {id, icon, tint, name, detail} of those that take such a file, but not `without`.
    Q_INVOKABLE [[nodiscard]] QVariantList places(const QString& kind,
                                                  const QString& without) const;
    Q_INVOKABLE void send(const QString& id, const QString& path) const;

private:
    UseIn() = default;

    QList<Place> m_places;
};

} // namespace daylayer::app
