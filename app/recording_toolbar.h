// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QByteArray>
#include <QList>
#include <QObject>
#include <QQmlEngine>
#include <QRectF>
#include <QSize>
#include <QSocketNotifier>
#include <QString>
#include <QTimer>
#include <QVariantMap>
#include <QtQmlIntegration>

#include <memory>

class QJsonObject;
class QProcess;
class QQuickWindow;

namespace daylayer::app {

// The recording toolbar runs as its own process, "daylayer recording-toolbar" (ADR 0008): on
// GNOME Wayland that process is an X11 client, because GNOME keeps X11 windows on top when they
// ask and Wayland windows cannot ask. The resident process writes one JSON object per line to the
// toolbar's stdin; the toolbar writes "stop", "pause", "resume", "hidden" or "shown" lines, and
// commands for the recorder (workers/recorder/main.cpp), to its stdout. It ends when its stdin
// closes, so it never outlives the resident process.
//
// It is also the bar of a scrolling screenshot (ScrollingBar.qml), with "scroll" as the options'
// "source". They then also have "automatic" and "lost", and videoSize is the picture's size.
// And it is the bar of focus time (FocusBar.qml), with "focus" as the source.
//
// It is the card after a screenshot (ScreenshotCard.qml), with "shot" as the source, and "path" and
// "url" of the picture in the options.
//
// And it is dictation's pill (DictationPill.qml), with "dictate" as the source, and "level" (0 to
// 1) and "seconds" in the options. It also writes "cancel".

struct ToolbarState {
    bool recording = false;
    bool paused = false;
    bool starting = false; // Not recording yet.
    int countdown = 0;     // Seconds until it starts.
    QString problem;       // Shown instead of the controls when not empty.
    QString screen;        // QScreen::name() of the recorded screen.
    // The recorded area as fractions of that screen; empty when it is not a part of the screen.
    QRectF area;
    QVariantMap options; // Preferences.recordingOptions().
    QSize videoSize;     // In pixels, once the recording runs.
};

// The resident process's end.
class RecordingToolbar : public QObject {
    Q_OBJECT

public:
    explicit RecordingToolbar(QObject* parent = nullptr);
    ~RecordingToolbar() override;
    Q_DISABLE_COPY_MOVE(RecordingToolbar)

    // Starts the toolbar if it is not running.
    void show(const ToolbarState& state);
    // Does nothing while the toolbar is not running.
    void update(const ToolbarState& state);
    void hide();
    // It runs, but keeps itself out of the video (Preferences.recordingToolbar).
    [[nodiscard]] bool isHidden() const { return m_hidden; }

signals:
    void stopRequested();
    void pauseRequested(bool paused);
    void cancelRequested(); // Dictation only.
    void recorderCommand(const QByteArray& command);

private:
    void start();
    void send();

    QProcess* m_process = nullptr;
    ToolbarState m_state;
    bool m_useX11 = false;
    bool m_hidden = false;
};

// The toolbar process's end, and the backend of RecordingBar.qml.
class RecordingBackend : public QObject {
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("Created in C++")
    Q_PROPERTY(bool recording READ recording NOTIFY changed)
    Q_PROPERTY(bool paused READ paused NOTIFY changed)
    Q_PROPERTY(bool starting READ starting NOTIFY changed)
    Q_PROPERTY(int countdown READ countdown NOTIFY changed)
    Q_PROPERTY(QString problem READ problem NOTIFY changed)
    // The recorded area, relative to the top left of its screen; empty when it is not a part of
    // the screen.
    Q_PROPERTY(QRectF recordArea READ recordArea NOTIFY changed)
    Q_PROPERTY(QVariantMap options READ options NOTIFY changed)
    Q_PROPERTY(QSize videoSize READ videoSize NOTIFY changed) // Empty until it is known.
    // Another workspace shows than the toolbar's, or Daylayer cannot tell. Always false unless a
    // workspace is recorded.
    Q_PROPERTY(bool away READ away NOTIFY awayChanged)
    // The window is where it asked to be, so it knows where it is on its screen.
    Q_PROPERTY(bool placed READ placed CONSTANT)

public:
    explicit RecordingBackend(QObject* parent = nullptr);
    ~RecordingBackend() override;
    Q_DISABLE_COPY_MOVE(RecordingBackend)

    [[nodiscard]] bool recording() const { return m_state.recording; }
    [[nodiscard]] bool paused() const { return m_state.paused; }
    [[nodiscard]] bool starting() const { return m_state.starting; }
    [[nodiscard]] int countdown() const { return m_state.countdown; }
    [[nodiscard]] QString problem() const { return m_state.problem; }
    [[nodiscard]] QRectF recordArea() const { return m_recordArea; }
    [[nodiscard]] QVariantMap options() const { return m_state.options; }
    [[nodiscard]] QSize videoSize() const { return m_state.videoSize; }
    [[nodiscard]] bool away() const { return m_away; }
    [[nodiscard]] static bool placed();

    Q_INVOKABLE static void stopRecording();
    // Paused time is left out of the video.
    Q_INVOKABLE static void setPaused(bool paused);
    // Tells the resident process, whose recording shortcut brings a hidden toolbar back.
    Q_INVOKABLE static void setHidden(bool hidden);
    // "mute microphone on" and the like.
    Q_INVOKABLE static void tellRecorder(const QString& command);
    // From here: GNOME takes nothing for the clipboard from a program that was not clicked.
    Q_INVOKABLE static bool copyPicture(const QString& path);
    // Where the toolbar's window takes pointer input, in its own coordinates; clicks elsewhere
    // reach the windows below. No areas means the whole window (drawing).
    Q_INVOKABLE void setInputAreas(const QList<QRectF>& areas);

signals:
    void changed();
    void awayChanged();

private:
    void readInput();
    void checkWorkspace();
    void apply(const QJsonObject& message);
    void showWindow();
    void showWithoutFocus();

    QSocketNotifier m_notifier;
    QByteArray m_input;
    ToolbarState m_state;
    QRectF m_recordArea;
    QTimer m_workspaceTimer;
    bool m_away = false;
    QQmlEngine m_engine;
    // Destroyed before the engine and this object, which its bindings read.
    std::unique_ptr<QQuickWindow> m_window;
};

} // namespace daylayer::app
