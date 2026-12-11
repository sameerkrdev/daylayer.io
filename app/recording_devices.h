// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QByteArray>
#include <QImage>
#include <QObject>
#include <QPointer>
#include <QProcess>
#include <QQuickPaintedItem>
#include <QRectF>
#include <QSizeF>
#include <QUrl>
#include <QVariantList>
#include <QVariantMap>
#include <QtQmlIntegration>

namespace daylayer::app {

// The webcams and microphones that can be recorded.
class RecordingDevices : public QObject {
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON
    // Each a list of {value, label} for a Segmented; the value is the device's name.
    Q_PROPERTY(QVariantList webcams READ webcams NOTIFY changed)
    Q_PROPERTY(QVariantList microphones READ microphones NOTIFY changed)
    Q_PROPERTY(bool hasWorkspaces READ hasWorkspaces CONSTANT)
    Q_PROPERTY(bool hasFfmpeg READ hasFfmpeg CONSTANT) // To make GIFs.

public:
    using QObject::QObject;

    [[nodiscard]] QVariantList webcams() const { return m_webcams; }
    [[nodiscard]] QVariantList microphones() const { return m_microphones; }

    // Desktops tell which workspace shows through X11 (RecordingBackend::away).
    [[nodiscard]] static bool hasWorkspaces() { return qEnvironmentVariableIsSet("DISPLAY"); }
    [[nodiscard]] static bool hasFfmpeg();
    // Where the webcam goes in a recording of this size; see core::webcamRect().
    [[nodiscard]] Q_INVOKABLE static QRectF webcamRect(const QSizeF& size,
                                                       const QVariantMap& options);

    // The size of a picture file; empty when it cannot be read.
    [[nodiscard]] Q_INVOKABLE static QSizeF imageSize(const QUrl& file);

    // Looks for devices again. Does not turn any of them on.
    Q_INVOKABLE void refresh();

signals:
    void changed();

private:
    QPointer<QProcess> m_process;
    QVariantList m_webcams;
    QVariantList m_microphones;
};

// What a webcam sees, live, filling the item. The webcam is on while the item is visible.
class WebcamPreview : public QQuickPaintedItem {
    Q_OBJECT
    QML_ELEMENT
    Q_PROPERTY(QString device MEMBER m_device WRITE setDevice NOTIFY deviceChanged)
    Q_PROPERTY(qreal radius MEMBER m_radius NOTIFY radiusChanged) // Of the corners.
    // The webcam cannot be used.
    Q_PROPERTY(bool failed MEMBER m_failed NOTIFY failedChanged)

public:
    explicit WebcamPreview(QQuickItem* parent = nullptr);
    ~WebcamPreview() override;
    Q_DISABLE_COPY_MOVE(WebcamPreview)

    void setDevice(const QString& device);
    void paint(QPainter* painter) override;

signals:
    void deviceChanged();
    void radiusChanged();
    void failedChanged();

private:
    void restart();
    void stop();
    void read();
    void setFailed(bool failed);

    QString m_device;
    qreal m_radius = 0;
    bool m_failed = false;
    QProcess* m_process = nullptr;
    QByteArray m_data;
    QImage m_image;
};

} // namespace daylayer::app
