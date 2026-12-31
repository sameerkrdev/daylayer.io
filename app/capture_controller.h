// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "platform/linux/screencast_session.h"
#include "platform/linux/screenshot_portal.h"
#include "recording_toolbar.h"
#include "scroll_capture.h"
#include "vision/picture_reader.h"

#include <QDBusUnixFileDescriptor>
#include <QImage>
#include <QList>
#include <QMutex>
#include <QObject>
#include <QPointer>
#include <QProcess>
#include <QQuickImageProvider>
#include <QSize>
#include <QTemporaryDir>
#include <QTimer>
#include <QVariantMap>
#include <QWindow>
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
    // Draws a mouse pointer with its tip at `tip`, in pixels.
    void paintPointer(int screen, const QPointF& tip, qreal scale);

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

public:
    // Text copies what is written in the area; no picture is saved (AI-001).
    // Ask gives the picture to the AI (AI-082) and nothing else; see lookFor().
    // Measure is the screen ruler (CAP-030), with an overlay of its own.
    // Whole saves the whole screen at once: a dialog of GNOME is open, over which no overlay can be
    // used (CAP-001).
    enum class Mode : std::uint8_t { Screenshot, Record, Text, Ask, Measure, Whole };

    CaptureController(Palette& palette, Studio& studio, QString appId, QObject* parent = nullptr);
    ~CaptureController() override;
    Q_DISABLE_COPY_MOVE(CaptureController)

    // Starts a capture from a shortcut or the palette. While recording, Record stops it, or, with
    // the toolbar hidden, pauses it to show the toolbar. Screenshot ends a scrolling one.
    void begin(Mode mode, const QString& activationToken);

    // Takes a picture for the AI: with an empty `area` the user draws one, otherwise that part of
    // the desktop. Daylayer's own windows are hidden meanwhile. pictureForAi() always follows. The
    // picture is not saved or copied.
    void lookFor(const QRect& area, const QString& title);

    [[nodiscard]] bool isRecording() const { return m_recorder != nullptr; }

    // Called by the overlay. `selection` is in the overlay window's coordinates, `marks` is the
    // markup and `outline`, when not empty, is a freeform area as [x0, y0, x1, y1, ...] in the same
    // coordinates. `frame`, when not empty, is a frame style (see composeFrame() in studio.h) to
    // put the result on. Copies and saves the result; returns false on failure. The overlay then
    // flashes and calls cancel().
    Q_INVOKABLE bool finishScreenshot(int screen, const QRectF& selection,
                                      const QVariantList& marks, const QVariantList& outline,
                                      const QVariantMap& frame);
    // Copies the text in the area and closes the overlay, which stays open while it is read:
    // GNOME takes nothing for the clipboard from a program without the keyboard.
    Q_INVOKABLE void readText(int screen, const QRectF& selection);
    // Like finishScreenshot(), but opens the result in the image editor to frame and export it.
    Q_INVOKABLE void openInEditor(int screen, const QRectF& selection, const QVariantList& marks,
                                  const QVariantList& outline);
    // Closes the overlay and captures the area while its content scrolls: by itself, with
    // `automatic`, or by the user. The result opens in the image editor.
    Q_INVOKABLE void startScrolling(int screen, const QRectF& selection, bool automatic);
    // `options` is Preferences.recordingOptions(); `selection` matters when its source is "area".
    Q_INVOKABLE void startRecording(int screen, const QRectF& selection,
                                    const QVariantMap& options);
    // Opens the desktop's file chooser; imageChosen() follows if the user picks a file.
    Q_INVOKABLE void chooseImage(int screen);
    // The frozen frame's colour at overlay point (x, y), as "#rrggbb".
    [[nodiscard]] Q_INVOKABLE QString colorAt(int screen, qreal x, qreal y) const;
    // The ruler: the space around overlay point (x, y) where the colour stays the same, give or
    // take `tolerance`, or the size of `area`: {x, y, width, height} in the overlay and
    // {pixelWidth, pixelHeight} on the screen.
    [[nodiscard]] Q_INVOKABLE QVariantMap spaceAt(int screen, qreal x, qreal y,
                                                  int tolerance) const;
    [[nodiscard]] Q_INVOKABLE QVariantMap sizeOf(int screen, const QRectF& area) const;
    // Called from a click or a key, or GNOME refuses it.
    Q_INVOKABLE static void copyText(const QString& text);
    // Puts the mouse pointer into the frozen frame at overlay point (x, y), once per capture.
    // True when the frame changed. The Screenshot portal has no option for the pointer.
    Q_INVOKABLE bool placePointer(int screen, qreal x, qreal y);
    Q_INVOKABLE void cancel();
    // Whether the overlay flashes when it captures.
    [[nodiscard]] Q_INVOKABLE static bool flashes();

signals:
    void imageChosen(int screen, const QUrl& url);
    // What readText() found, unless it is only text.
    void pictureRead(const Reading& reading);
    // Null when the user cancelled, or with a `problem`.
    void pictureForAi(const QImage& picture, const QString& title, const QString& problem);

private:
    // Into the screenshot folder, with its card on the screen of this name.
    bool saveScreenshot(const QImage& picture, const QString& screen);
    void finishScrolling(const QImage& picture);
    // What was pressed on the card after a screenshot.
    void onShotCard(const QByteArray& command);
    void stopRecording();
    // Paused time is left out of the video.
    void setPaused(bool paused);
    // The selected area of the frozen frame with its markup, in frame pixels; null on failure.
    [[nodiscard]] QImage renderSelection(int screen, const QRectF& selection,
                                         const QVariantList& marks,
                                         const QVariantList& outline) const;
    // Ends a picture for the AI and shows Daylayer's windows again.
    void giveToAi(const QImage& picture, const QString& problem = {});
    void requestPermission();
    void captureSoon();
    void showOverlays(const QImage& desktop);
    void closeOverlays();
    void startCast();
    void onCastStarted(const QDBusUnixFileDescriptor& remote,
                       const QList<platform::ScreenCastSession::Stream>& streams,
                       const QString& restoreToken);
    void closeCast();
    void countDown();
    void startRecorder();
    void makeGif(const QString& video);
    [[nodiscard]] QString recordSource() const; // Preferences.recordSource
    [[nodiscard]] QStringList recorderArguments() const;
    // Writes the pictures on the video for the recorder and sets m_layerArguments. Returns the
    // name of one that cannot be read, or nothing.
    QString writeLayers();
    [[nodiscard]] ToolbarState toolbarState(const QString& problem = {}) const;
    void showToolbar(const QString& problem = {});
    // Cleans up after the recorder. `problem`, when not empty, is shown in the toolbar.
    void endRecording(const QString& problem);

    Palette& m_palette;
    Studio& m_studio;
    QString m_appId;
    Mode m_mode = Mode::Screenshot;
    QString m_activationToken;
    bool m_busy = false;
    bool m_granting = false;
    bool m_pointerPlaced = false;
    QRect m_askArea; // Of the desktop; empty while the user draws it.
    QString m_askTitle;
    QList<QPointer<QWindow>> m_hidden; // Daylayer's windows, to show again.
    int m_reading = 0;                 // Goes up when a reading starts or the overlay closes.
    platform::ScreenshotPortal m_screenshot;
    FrozenFrames* m_frames = nullptr; // Owned by the QML engine.
    QList<QPointer<QQuickWindow>> m_overlays;
    ScrollCapture m_scroll;
    RecordingToolbar m_toolbar;
    RecordingToolbar m_shotCard;
    QString m_shotPath;
    QTimer m_toolbarTimer; // Hides m_toolbar after a recording.
    QMetaObject::Connection m_waitForFocus;

    // Recording state.
    QVariantMap m_recordOptions;
    QPointer<platform::ScreenCastSession> m_cast;
    QDBusUnixFileDescriptor m_remote;
    QList<platform::ScreenCastSession::Stream> m_streams;
    QRect m_recordScreen;
    int m_recordScreenIndex = 0;
    QRect m_recordSelection; // On that screen; empty when no part of it is recorded as such.
    QTimer m_countdownTimer;
    int m_countdown = 0;
    bool m_paused = false;
    bool m_stopping = false;
    bool m_started = false; // The recorder has everything it needs.
    QString m_recordPath;
    std::unique_ptr<QTemporaryDir> m_layerFiles; // The pictures, as the recorder reads them.
    QStringList m_layerArguments;
    QSize m_videoSize; // As the recorder says, once it records.
    QProcess* m_recorder = nullptr;
};

} // namespace daylayer::app
