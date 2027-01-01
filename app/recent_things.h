// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "media/clip_previews.h"

#include <QDateTime>
#include <QList>
#include <QObject>
#include <QQmlEngine>
#include <QStringList>
#include <QVariantList>

#include <functional>

namespace daylayer::app {

struct RecentThing {
    QString kind; // "note", "project", "screenshot", "recording" or "download".
    QString path;
    QString title;
    QString what; // "Note", "Video project"; what it is, for the user.
    QDateTime when;
    QString place;   // Where it opens, as UseIn knows it.
    QString picture; // The address of its picture, if there is one.
    QString film;    // Or a video that has one.
};

// The newest of each kind first, then the next ones, but never more than `most`; the result goes
// from the newest to the oldest.
[[nodiscard]] QList<RecentThing> newestOfEach(QList<RecentThing> things, qsizetype most);

// What the user made or got last, in whichever tool, for Home and for the video editor. main.cpp
// says once for each tool where to look; nothing is kept here.
class RecentThings : public QObject {
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON
    Q_PROPERTY(daylayer::app::ClipPreviews* previews READ previews CONSTANT)

public:
    using Source = std::function<QList<RecentThing>()>;

    static RecentThings* create(QQmlEngine* engine, QJSEngine* scripts);
    static RecentThings& instance();

    void add(const Source& source) { m_sources << source; }
    [[nodiscard]] ClipPreviews* previews() { return &m_previews; }
    // {kind, path, title, what, when, place, picture, film}; of all kinds when `kinds` is empty.
    Q_INVOKABLE [[nodiscard]] QVariantList newest(const QStringList& kinds, int most) const;
    // Those of `kinds` with every one of `words` in their title, the newest first.
    [[nodiscard]] QList<RecentThing> named(const QStringList& words, const QStringList& kinds,
                                           qsizetype most) const;
    // The same about one file, also when it is not new; empty for one that no tool here opens.
    Q_INVOKABLE [[nodiscard]] QVariantMap about(const QString& path) const;
    // Makes the picture of a video, for a ClipStrip with `previews`.
    Q_INVOKABLE void addCover(const QString& film);

private:
    RecentThings() = default;
    [[nodiscard]] QList<RecentThing> all() const;

    QList<Source> m_sources;
    ClipPreviews m_previews;
};

} // namespace daylayer::app
