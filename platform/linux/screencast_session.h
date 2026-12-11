// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QDBusUnixFileDescriptor>
#include <QObject>
#include <QRect>

namespace daylayer::platform {

// One ScreenCast portal session for a single monitor.
// The restore token lets later sessions skip the desktop's source picker.
class ScreenCastSession : public QObject {
    Q_OBJECT

public:
    using QObject::QObject;

    // Asynchronous; ends with started() or failed().
    // `showCursor` draws the mouse pointer into the frames.
    void start(const QString& restoreToken, bool showCursor);
    void close();

signals:
    // `remote` is the PipeWire connection for the stream `node`; `geometry` is the monitor in
    // logical desktop coordinates. Save `restoreToken` for the next session.
    void started(const QDBusUnixFileDescriptor& remote, uint node, const QRect& geometry,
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
    bool m_showCursor = true;
};

} // namespace daylayer::platform
