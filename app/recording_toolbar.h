// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QByteArray>
#include <QObject>
#include <QQmlEngine>
#include <QRectF>
#include <QSocketNotifier>
#include <QString>
#include <QtQmlIntegration>

#include <memory>

class QJsonObject;
class QProcess;
class QQuickWindow;

namespace daylayer::app {

// The recording toolbar runs as its own process, "daylayer recording-toolbar" (ADR 0008): on
// GNOME Wayland that process is an X11 client, because GNOME keeps X11 windows on top when they
// ask and Wayland windows cannot ask. The resident process writes one JSON object per line to the
// toolbar's stdin; the toolbar writes "stop", "pause", "resume", "hidden" or "shown" lines to its
// stdout. It ends when its stdin closes, so it never outlives the resident process.

struct ToolbarState {
    bool recording = false;
    bool paused = false;
    QString problem; // Shown instead of the controls when not empty.
    QString screen;  // QScreen::name() of the recorded screen.
    QRectF area;     // The recorded area as fractions of that screen.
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
    Q_PROPERTY(QString problem READ problem NOTIFY changed)
    // The recorded area, relative to the top left of its screen.
    Q_PROPERTY(QRectF recordArea READ recordArea NOTIFY changed)
    // The window is where it asked to be, so it knows where it is on its screen.
    Q_PROPERTY(bool placed READ placed CONSTANT)

public:
    explicit RecordingBackend(QObject* parent = nullptr);
    ~RecordingBackend() override;
    Q_DISABLE_COPY_MOVE(RecordingBackend)

    [[nodiscard]] bool recording() const { return m_state.recording; }
    [[nodiscard]] bool paused() const { return m_state.paused; }
    [[nodiscard]] QString problem() const { return m_state.problem; }
    [[nodiscard]] QRectF recordArea() const { return m_recordArea; }
    [[nodiscard]] static bool placed();

    Q_INVOKABLE static void stopRecording();
    // Paused time is left out of the video.
    Q_INVOKABLE static void setPaused(bool paused);
    // Tells the resident process, whose recording shortcut brings a hidden toolbar back.
    Q_INVOKABLE static void setHidden(bool hidden);
    // Where the toolbar's window takes pointer input, in its own coordinates; clicks elsewhere
    // reach the windows below. An empty area means the whole window (drawing).
    Q_INVOKABLE void setInputArea(const QRectF& area);

signals:
    void changed();

private:
    void readInput();
    void apply(const QJsonObject& message);
    void showWindow();

    QSocketNotifier m_notifier;
    QByteArray m_input;
    ToolbarState m_state;
    QRectF m_recordArea;
    QQmlEngine m_engine;
    // Destroyed before the engine and this object, which its bindings read.
    std::unique_ptr<QQuickWindow> m_window;
};

} // namespace daylayer::app
