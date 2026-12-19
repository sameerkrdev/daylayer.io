// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "platform/linux/screencast_session.h"
#include "recording_toolbar.h"

#include <QElapsedTimer>
#include <QHash>
#include <QImage>
#include <QObject>
#include <QPointer>
#include <QProcess>
#include <QRect>
#include <QTemporaryDir>
#include <QTimer>

#include <memory>

namespace daylayer::app {

// A scrolling screenshot (CAP-025, ADR 0013): daylayer-recorder joins what scrolls by in an area
// into one tall picture. The user scrolls, or, with `automatic`, Daylayer does through the
// RemoteDesktop portal, until Stop, the end of the page or the longest picture. Its bar
// (ScrollingBar.qml) runs in the recording toolbar's process.
class ScrollCapture : public QObject {
    Q_OBJECT

public:
    explicit ScrollCapture(QObject* parent = nullptr);
    ~ScrollCapture() override;
    Q_DISABLE_COPY_MOVE(ScrollCapture)

    // `area` is on that screen, in logical pixels.
    void start(int screen, const QRect& area, bool automatic);
    // Ends it; finished() follows if there is a picture.
    void stop();
    [[nodiscard]] bool isActive() const { return m_cast != nullptr; }

signals:
    void finished(const QImage& picture);

private:
    void onCastStarted(const QDBusUnixFileDescriptor& remote,
                       const QList<platform::ScreenCastSession::Stream>& streams,
                       const QString& restoreToken);
    void startWorker(const QDBusUnixFileDescriptor& remote);
    void readWorker();
    void scrollOn();
    void adjustStep();
    void onWorkerFinished(bool ok);
    // Cleans up. `problem`, when not empty, shows in the bar for a while.
    void end(const QString& problem);

    QPointer<platform::ScreenCastSession> m_cast;
    // By screen. Not stored: the desktop asks again after Daylayer restarts.
    QHash<QString, QString> m_scrollTokens;
    RecordingToolbar m_toolbar;
    ToolbarState m_state;
    QTimer m_problemTimer; // Hides the bar after a problem.
    QProcess* m_worker = nullptr;
    std::unique_ptr<QTemporaryDir> m_folder;
    QRect m_screen;
    QRect m_area;
    uint m_node = 0;
    bool m_automatic = false;
    bool m_stopping = false;
    bool m_moving = false; // In a scroll gesture.
    QTimer m_scrollTimer;
    double m_step = 0;
    int m_steps = 0;          // Since the step was last adjusted,
    int m_measuredHeight = 0; // and the picture's height then.
    int m_viewHeight = 0;     // Of the first picture.
    QElapsedTimer m_sinceGrowth;
};

} // namespace daylayer::app
