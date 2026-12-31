// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QByteArray>
#include <QColor>
#include <QHash>
#include <QImage>
#include <QObject>
#include <QQuickPaintedItem>
#include <QStringList>
#include <QtQmlIntegration>

namespace daylayer::app {

// What the timeline draws on a clip.
struct ClipPreview {
    QImage film; // Small pictures side by side.
    int pictures = 0;
    double step = 0; // Seconds of the file from one to the next.
    QByteArray peaks;
};

// Small pictures and sound waves of the files in the video editor. FFmpeg makes them once for each
// file, one file after the other, and they stay in memory while the file is in the list.
class ClipPreviews : public QObject {
    Q_OBJECT
    QML_ANONYMOUS

public:
    using QObject::QObject;

    void add(const QString& file, const QString& kind, double seconds, bool sound);
    void forget(const QString& file);
    [[nodiscard]] const ClipPreview* find(const QString& file) const;

signals:
    void ready(const QString& file);

private:
    struct Work {
        QString file;
        QStringList command;
        bool film = false;
        int pictures = 0;
        double step = 0;
        qsizetype each = 0; // Samples in one peak.
    };

    void next();
    void take(const Work& work, const QByteArray& output);

    QHash<QString, ClipPreview> m_previews;
    QList<Work> m_waiting;
    bool m_working = false;
};

// Draws the part of a clip that is in sight.
class ClipStrip : public QQuickPaintedItem {
    Q_OBJECT
    QML_ELEMENT
    Q_PROPERTY(
        daylayer::app::ClipPreviews* previews MEMBER m_previews WRITE setPreviews NOTIFY changed)
    Q_PROPERTY(QString file MEMBER m_file NOTIFY changed)
    // Where in the file the clip begins, and seconds of the file for each pixel.
    Q_PROPERTY(double from MEMBER m_from NOTIFY changed)
    Q_PROPERTY(double perPixel MEMBER m_perPixel NOTIFY changed)
    // Pixels of the clip that are left of this item.
    Q_PROPERTY(double skipped MEMBER m_skipped NOTIFY changed)
    // How much of the height the sound has.
    Q_PROPERTY(double wave MEMBER m_wave NOTIFY changed)
    // One picture that fills the item, instead of the film.
    Q_PROPERTY(bool cover MEMBER m_cover NOTIFY changed)
    Q_PROPERTY(QColor waveColor MEMBER m_waveColor NOTIFY changed)

public:
    explicit ClipStrip(QQuickItem* parent = nullptr);
    void setPreviews(ClipPreviews* previews);
    void paint(QPainter* painter) override;

signals:
    void changed();

private:
    void paintCover(QPainter* painter, const ClipPreview& preview) const;
    void paintFilm(QPainter* painter, const ClipPreview& preview, double height) const;
    void paintWave(QPainter* painter, const ClipPreview& preview, double top) const;

    ClipPreviews* m_previews = nullptr;
    QString m_file;
    double m_from = 0;
    double m_perPixel = 0;
    double m_skipped = 0;
    double m_wave = 0;
    bool m_cover = false;
    QColor m_waveColor;
};

} // namespace daylayer::app
