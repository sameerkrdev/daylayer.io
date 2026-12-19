// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QDBusUnixFileDescriptor>
#include <QList>
#include <QObject>
#include <QPointF>
#include <QRect>

#include <cstdint>

namespace daylayer::platform {

// One ScreenCast portal session, for monitors or windows. The desktop lets the user pick them;
// the restore token lets later sessions skip that.
class ScreenCastSession : public QObject {
    Q_OBJECT

public:
    enum class Kind : std::uint8_t { Monitor, Windows, Monitors };

    struct Stream {
        uint node = 0; // Its PipeWire node.
        // The monitor in logical desktop coordinates. Empty for a window.
        QRect geometry;
    };

    using QObject::QObject;

    // Asynchronous; ends with started() or failed().
    // `showCursor` draws the mouse pointer into the frames.
    void start(Kind kind, const QString& restoreToken, bool showCursor);
    // The same for one monitor, without the pointer, on which point() and scroll() work (ADR
    // 0013). It is a RemoteDesktop session, for which the desktop asks the user separately.
    void startWithScrolling(const QString& restoreToken);
    void close();

    // Moves the mouse pointer to `position` on the stream's monitor, in logical pixels.
    void point(uint node, const QPointF& position);
    // Scrolls what is under the pointer down by about `distance` pixels. `last` ends the gesture.
    void scroll(double distance, bool last);

signals:
    // `remote` is the PipeWire connection for the streams, of which there is at least one. Save
    // `restoreToken` for the next session; it is empty for windows, which are picked each time.
    void started(const QDBusUnixFileDescriptor& remote,
                 const QList<daylayer::platform::ScreenCastSession::Stream>& streams,
                 const QString& restoreToken);
    void failed(const QString& reason, bool cancelled);
    // The desktop ended the session, for example from its sharing indicator.
    void closed();

private slots:
    void onClosed();

private: // NOLINT(readability-redundant-access-specifiers)
    void create(const QString& restoreToken);
    void selectPointer(const QString& restoreToken);
    void selectSources(const QString& restoreToken);
    void notify(const QString& method, const QVariantList& arguments);
    void startStream();
    void opened(const QVariantMap& results);

    QString m_session;
    Kind m_kind = Kind::Monitor;
    bool m_showCursor = true;
    bool m_scrolls = false;
};

} // namespace daylayer::platform
