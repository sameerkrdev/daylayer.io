// SPDX-License-Identifier: GPL-3.0-or-later
#include "recording_devices.h"

#include "core/capture/webcam.h"
#include "helper_path.h"

#include <QImageReader>
#include <QPainter>
#include <QPainterPath>
#include <QStandardPaths>
#include <QVariantMap>

#include <algorithm>
#include <array>
#include <cstring>

namespace daylayer::app {

namespace {

constexpr qsizetype kHeaderSize = 8; // Width and height, 32 bits each.
constexpr int kMaxSide = 4096;
constexpr int kBytesPerPixel = 4;

core::WebcamPlace webcamPlaceOf(const QVariantMap& options) {
    return {.x = options.value(QStringLiteral("webcamX")).toDouble(),
            .y = options.value(QStringLiteral("webcamY")).toDouble(),
            .width = options.value(QStringLiteral("webcamWidth")).toDouble(),
            .height = options.value(QStringLiteral("webcamHeight")).toDouble(),
            .circle = options.value(QStringLiteral("webcamShape")).toString() == u"circle"};
}

QString recorderPath() {
    return helperPath(QStringLiteral("daylayer-recorder"));
}

} // namespace

bool RecordingDevices::hasFfmpeg() {
    return !QStandardPaths::findExecutable(QStringLiteral("ffmpeg")).isEmpty();
}

QRectF RecordingDevices::webcamRect(const QSizeF& size, const QVariantMap& options) {
    const core::PixelRect rect = core::webcamRect(
        static_cast<int>(size.width()), static_cast<int>(size.height()), webcamPlaceOf(options));
    return QRect(rect.x, rect.y, rect.width, rect.height).toRectF();
}

QSizeF RecordingDevices::imageSize(const QUrl& file) {
    QImageReader reader(file.toLocalFile());
    reader.setAutoTransform(true);
    return reader.size().toSizeF();
}

void RecordingDevices::refresh() {
    if (m_process != nullptr) {
        return;
    }
    auto* process = new QProcess(this);
    m_process = process;
    connect(process, &QProcess::finished, this, [this, process] {
        QVariantList webcams;
        QVariantList microphones;
        for (const QByteArray& line : process->readAllStandardOutput().split('\n')) {
            const QList<QByteArray> fields = line.split('\t');
            if (fields.size() != 3) {
                continue;
            }
            const QVariantMap device{{QStringLiteral("value"), QString::fromUtf8(fields.at(1))},
                                     {QStringLiteral("label"), QString::fromUtf8(fields.at(2))}};
            (fields.at(0) == "webcam" ? webcams : microphones).append(device);
        }
        if (webcams != m_webcams || microphones != m_microphones) {
            m_webcams = webcams;
            m_microphones = microphones;
            emit changed();
        }
        process->deleteLater();
    });
    connect(process, &QProcess::errorOccurred, process, &QObject::deleteLater);
    process->start(recorderPath(), {QStringLiteral("--list-devices")});
}

WebcamPreview::WebcamPreview(QQuickItem* parent) : QQuickPaintedItem(parent) {
    connect(this, &QQuickItem::visibleChanged, this, &WebcamPreview::restart);
    connect(this, &WebcamPreview::radiusChanged, this, [this] { update(); });
}

WebcamPreview::~WebcamPreview() {
    stop();
}

void WebcamPreview::setDevice(const QString& device) {
    if (device != m_device) {
        m_device = device;
        emit deviceChanged();
        restart();
    }
}

void WebcamPreview::stop() {
    if (m_process != nullptr) {
        m_process->disconnect(this);
        m_process->kill(); // It has nothing to save.
        m_process->waitForFinished();
        m_process->deleteLater();
        m_process = nullptr;
    }
    m_data.clear();
    m_image = {};
}

void WebcamPreview::restart() {
    stop();
    setFailed(false);
    update();
    if (!isVisible() || m_device.isEmpty()) {
        return;
    }
    m_process = new QProcess(this);
    connect(m_process, &QProcess::readyReadStandardOutput, this, &WebcamPreview::read);
    connect(m_process, &QProcess::finished, this, [this] { setFailed(true); });
    connect(m_process, &QProcess::errorOccurred, this, [this] { setFailed(true); });
    m_process->start(recorderPath(), {QStringLiteral("--preview"), m_device});
}

void WebcamPreview::setFailed(bool failed) {
    if (failed != m_failed) {
        m_failed = failed;
        emit failedChanged();
    }
}

void WebcamPreview::read() {
    m_data += m_process->readAllStandardOutput();
    while (m_data.size() >= kHeaderSize) {
        std::array<qint32, 2> size{};
        std::memcpy(size.data(), m_data.constData(), kHeaderSize);
        const auto [width, height] = size;
        if (width < 1 || height < 1 || width > kMaxSide || height > kMaxSide) {
            stop();
            setFailed(true);
            return;
        }
        const qsizetype total = kHeaderSize + (qsizetype{width} * height * kBytesPerPixel);
        if (m_data.size() < total) {
            return;
        }
        m_image = QImage(width, height, QImage::Format_RGB32);
        const auto pixels = QByteArrayView(m_data).sliced(kHeaderSize, total - kHeaderSize);
        std::memcpy(m_image.bits(), pixels.data(), static_cast<std::size_t>(pixels.size()));
        m_data.remove(0, total);
        update();
    }
}

void WebcamPreview::paint(QPainter* painter) {
    const QRectF area = boundingRect();
    QPainterPath shape;
    shape.addRoundedRect(area, m_radius, m_radius);
    painter->setRenderHint(QPainter::Antialiasing);
    painter->fillPath(shape, Qt::black);
    if (m_image.isNull()) {
        return;
    }
    // The picture fills the area; what sticks out is cut off.
    const QSizeF size = QSizeF(m_image.size()).scaled(area.size(), Qt::KeepAspectRatioByExpanding);
    QBrush brush(m_image);
    QTransform transform;
    transform.translate((area.width() - size.width()) / 2, (area.height() - size.height()) / 2);
    transform.scale(size.width() / m_image.width(), size.height() / m_image.height());
    brush.setTransform(transform);
    painter->setRenderHint(QPainter::SmoothPixmapTransform);
    painter->fillPath(shape, brush);
}

} // namespace daylayer::app
