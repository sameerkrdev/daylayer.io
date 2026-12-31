// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QList>
#include <QObject>
#include <QQmlEngine>
#include <QStringList>
#include <QVariantList>

#include <functional>

namespace daylayer::app {

// Where a file or a text can go next: the places behind the "Use in…" button of every window. Each
// tool says once what it takes, in main.cpp, and all windows then offer it.
class UseIn : public QObject {
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON

public:
    struct Place {
        QString id;
        QStringList kinds; // As Media::kindOf() gives them, "folder" or "text".
        QString icon;
        QString tint;
        QString name;
        QString detail;
        bool inPalette = false;   // It goes on in the palette, which has to stay open.
        std::function<bool()> on; // Whether its feature is turned on.
        std::function<void(const QString& what)> run; // The path of the file, or the text.
    };

    // The one that main() made.
    static UseIn* create(QQmlEngine* engine, QJSEngine* scripts);
    static UseIn& instance();

    void add(const Place& place) { m_places << place; }
    // {id, icon, tint, name, detail, inPalette} of those that take such a file, but not `without`.
    Q_INVOKABLE [[nodiscard]] QVariantList places(const QString& kind,
                                                  const QString& without) const;
    Q_INVOKABLE void send(const QString& id, const QString& what) const;

private:
    UseIn() = default;

    QList<Place> m_places;
};

} // namespace daylayer::app
