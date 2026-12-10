// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "platform/linux/screencast_session.h"
#include "platform/linux/screenshot_portal.h"

#include <QDBusUnixFileDescriptor>
#include <QImage>
#include <QMutex>
#include <QObject>
#include <QPointer>
#include <QProcess>
#include <QQuickImageProvider>
#include <QtQmlIntegration>

#include <vector>

class QQuickWindow;

namespace daylayer::app {

class Palette;

// Serves the frozen desktop to the overlay windows: per screen, the frame and a pixelated copy
// that blur marks show through. Image ids are "frame/<screen>/<serial>" or "pixel/...".
class FrozenFrames : public QQuickImageProvider {
public:
    FrozenFrames() : QQuickImageProvider(QQuickImageProvider::Image) {}
    QImage requestImage(const QString& id, QSize* size, const QSize& requestedSize) override;
    void set(const std::vector<QImage>& frames);
    [[nodiscard]] QImage frame(int screen) const;
    [[nodiscard]] QImage pixelated(int screen) const;

private:
    mutable QMutex m_mutex;
    std::vector<QImage> m_frames;
    std::vector<QImage> m_pixelated;
};

// Daylayer's own screenshot and recording flow (CAP-001, REC-001/002): freeze the screen, let
// the user select and mark up a region, then copy and save it, or record it.
class CaptureController : public QObject {
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("Created in C++")
    Q_PROPERTY(bool recording READ isRecording NOTIFY recordingChanged)
    Q_PROPERTY(QString status READ status NOTIFY statusChanged)

public:
    enum class Mode : std::uint8_t { Screenshot, Record };

    CaptureController(Palette& palette, QString appId, QObject* parent = nullptr);

    // Starts a capture from a shortcut or the palette. While recording, Record stops it.
    void begin(Mode mode, const QString& activationToken);

    [[nodiscard]] bool isRecording() const { return m_recorder != nullptr; }
    [[nodiscard]] QString status() const { return m_status; }

    // Called by the overlay. `selection` is in the overlay window's coordinates, `marks` is the
    // markup and `outline`, when not empty, is a freeform area as [x0, y0, x1, y1, ...] in the same
    // coordinates. Copies and saves the result; returns false on failure.
    Q_INVOKABLE bool finishScreenshot(int screen, const QRectF& selection,
                                      const QVariantList& marks, const QVariantList& outline);
    Q_INVOKABLE void startRecording(int screen, const QRectF& selection);
    // Opens the desktop's file chooser; imageChosen() follows if the user picks a file.
    Q_INVOKABLE void chooseImage(int screen);
    // The frozen frame's colour at overlay point (x, y), as "#rrggbb".
    [[nodiscard]] Q_INVOKABLE QString colorAt(int screen, qreal x, qreal y) const;
    Q_INVOKABLE void stopRecording();
    Q_INVOKABLE void cancel();

signals:
    void recordingChanged();
    void imageChosen(int screen, const QUrl& url);
    void statusChanged();

private:
    void setStatus(const QString& status);
    void requestPermission();
    void captureAfterPaletteHides();
    void showOverlays(const QImage& desktop);
    void closeOverlays();
    void onCastStarted(const QDBusUnixFileDescriptor& remote, uint node, const QRect& geometry,
                       const QString& restoreToken);
    void showBar();

    Palette& m_palette;
    QString m_appId;
    Mode m_mode = Mode::Screenshot;
    QString m_activationToken;
    bool m_busy = false;
    bool m_granting = false;
    QString m_status;
    platform::ScreenshotPortal m_screenshot;
    FrozenFrames* m_frames = nullptr; // Owned by the QML engine.
    QList<QPointer<QQuickWindow>> m_overlays;
    QPointer<QQuickWindow> m_bar;
    QMetaObject::Connection m_waitForFocus;

    // Recording state.
    QPointer<platform::ScreenCastSession> m_cast;
    QDBusUnixFileDescriptor m_remote;
    QRect m_recordScreen;
    QRect m_recordSelection;
    QString m_recordPath;
    QProcess* m_recorder = nullptr;
};

} // namespace daylayer::app
