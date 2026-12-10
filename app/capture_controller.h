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
#include <QTimer>
#include <QtQmlIntegration>

#include <memory>
#include <vector>

class QQuickWindow;

namespace daylayer::app {

class Palette;
class Studio;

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
    Q_PROPERTY(bool paused READ isPaused NOTIFY pausedChanged)
    // The recorded rectangle in the recording toolbar's window, which fills the recorded screen.
    Q_PROPERTY(QRectF recordArea READ recordArea NOTIFY recordingChanged)

public:
    enum class Mode : std::uint8_t { Screenshot, Record };

    CaptureController(Palette& palette, Studio& studio, QString appId, QObject* parent = nullptr);
    ~CaptureController() override;
    Q_DISABLE_COPY_MOVE(CaptureController)

    // Starts a capture from a shortcut or the palette. While recording, Record stops it.
    void begin(Mode mode, const QString& activationToken);

    [[nodiscard]] bool isRecording() const { return m_recorder != nullptr; }
    [[nodiscard]] QString status() const { return m_status; }
    [[nodiscard]] bool isPaused() const { return m_paused; }
    [[nodiscard]] QRectF recordArea() const { return m_recordSelection; }

    // Called by the overlay. `selection` is in the overlay window's coordinates, `marks` is the
    // markup and `outline`, when not empty, is a freeform area as [x0, y0, x1, y1, ...] in the same
    // coordinates. `frame`, when not empty, is a frame style (see composeFrame() in studio.h) to
    // put the result on. Copies and saves the result; returns false on failure.
    Q_INVOKABLE bool finishScreenshot(int screen, const QRectF& selection,
                                      const QVariantList& marks, const QVariantList& outline,
                                      const QVariantMap& frame);
    // Like finishScreenshot(), but opens the result in the image editor to frame and export it.
    Q_INVOKABLE void openInEditor(int screen, const QRectF& selection, const QVariantList& marks,
                                  const QVariantList& outline);
    Q_INVOKABLE void startRecording(int screen, const QRectF& selection);
    // Opens the desktop's file chooser; imageChosen() follows if the user picks a file.
    Q_INVOKABLE void chooseImage(int screen);
    // The frozen frame's colour at overlay point (x, y), as "#rrggbb".
    [[nodiscard]] Q_INVOKABLE QString colorAt(int screen, qreal x, qreal y) const;
    Q_INVOKABLE void stopRecording();
    // Paused time is left out of the video.
    Q_INVOKABLE void setPaused(bool paused);
    // Where the recording toolbar's window takes pointer input, in its own coordinates; clicks
    // elsewhere reach the windows below. An empty area means the whole window (drawing).
    Q_INVOKABLE void setInputArea(const QRectF& area);
    Q_INVOKABLE void cancel();

signals:
    void recordingChanged();
    void pausedChanged();
    void imageChosen(int screen, const QUrl& url);
    void statusChanged();

private:
    void setStatus(const QString& status);
    // The selected area of the frozen frame with its markup, in frame pixels; null on failure.
    [[nodiscard]] QImage renderSelection(int screen, const QRectF& selection,
                                         const QVariantList& marks,
                                         const QVariantList& outline) const;
    void requestPermission();
    void captureAfterPaletteHides();
    void showOverlays(const QImage& desktop);
    void closeOverlays();
    void onCastStarted(const QDBusUnixFileDescriptor& remote, uint node, const QRect& geometry,
                       const QString& restoreToken);
    void showBar();
    // Cleans up after the recorder. `problem`, when not empty, is shown in the toolbar.
    void endRecording(const QString& problem);

    Palette& m_palette;
    Studio& m_studio;
    QString m_appId;
    Mode m_mode = Mode::Screenshot;
    QString m_activationToken;
    bool m_busy = false;
    bool m_granting = false;
    QString m_status;
    platform::ScreenshotPortal m_screenshot;
    FrozenFrames* m_frames = nullptr; // Owned by the QML engine.
    QList<QPointer<QQuickWindow>> m_overlays;
    // Owned here rather than by a Qt parent, so that it is destroyed while this controller still
    // exists: its bindings read the controller.
    std::unique_ptr<QQuickWindow> m_bar;
    QTimer m_barTimer; // Hides m_bar after a recording.
    QMetaObject::Connection m_waitForFocus;

    // Recording state.
    QPointer<platform::ScreenCastSession> m_cast;
    QDBusUnixFileDescriptor m_remote;
    QRect m_recordScreen;
    int m_recordScreenIndex = 0;
    bool m_paused = false;
    QRect m_recordSelection;
    QString m_recordPath;
    QProcess* m_recorder = nullptr;
};

} // namespace daylayer::app
