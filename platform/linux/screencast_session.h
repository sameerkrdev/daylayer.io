// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QDBusUnixFileDescriptor>
#include <QList>
#include <QObject>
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
    void close();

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
    void selectSources(const QString& restoreToken);
    void startStream();
    void opened(const QVariantMap& results);

    QString m_session;
    Kind m_kind = Kind::Monitor;
    bool m_showCursor = true;
};

} // namespace daylayer::platform
