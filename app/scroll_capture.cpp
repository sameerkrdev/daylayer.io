// SPDX-License-Identifier: GPL-3.0-or-later
#include "scroll_capture.h"

#include "helper_path.h"
#include "preferences.h"

#include <QDataStream>
#include <QFile>
#include <QGuiApplication>
#include <QScreen>
#include <QSettings>

#include <algorithm>
#include <cstring>
#include <utility>

namespace daylayer::app {

namespace {

// shortcut: fixed waits for the compositor to take the overlay, a dialog or the bar off the
// screen; replace with a frame callback if they still get into the picture.
constexpr int kClearMs = 400;
constexpr int kBarGoneMs = 250;
constexpr int kProblemLingerMs = 6000;
constexpr int kExitTimeoutMs = 1000;
constexpr int kFps = 30;

constexpr int kScrollMs = 50; // Between two steps.
// What a step is depends on the app: the same one moves some pages by pixels and others by lines.
// So steps start small and follow how far the page really goes.
constexpr double kFirstStep = 1;
constexpr double kMaxStep = 60;
constexpr int kMeasuredSteps = 4;
constexpr double kMaxChange = 1.5; // Of a step at once, as pages that scroll smoothly lag behind.
constexpr int kMaxSpeed = 60;      // Logical pixels a step, so 1200 a second,
constexpr int kStepParts = 8;      // but no more than this part of the area's height.
constexpr int kEndMs = 2000; // Scrolling this long without anything new is the end of the page.

constexpr QLatin1StringView kLost{"lost"};

// The recorder's file: width and height as 32-bit numbers, then BGRA pixels. Null if it is cut off.
QImage readPicture(const QString& path) {
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        return {};
    }
    QDataStream header(file.read(2 * sizeof(qint32)));
    header.setByteOrder(QDataStream::LittleEndian);
    qint32 width = 0;
    qint32 height = 0;
    header >> width >> height;
    QImage picture(width, height, QImage::Format_RGB32);
    for (int y = 0; y < picture.height(); ++y) {
        const QByteArray row = file.read(picture.bytesPerLine());
        if (row.size() != picture.bytesPerLine()) {
            return {};
        }
        std::memcpy(picture.scanLine(y), row.constData(), static_cast<std::size_t>(row.size()));
    }
    return picture;
}

} // namespace

ScrollCapture::ScrollCapture(QObject* parent) : QObject(parent) {
    m_problemTimer.setSingleShot(true);
    connect(&m_problemTimer, &QTimer::timeout, &m_toolbar, &RecordingToolbar::hide);
    m_scrollTimer.setInterval(kScrollMs);
    connect(&m_scrollTimer, &QTimer::timeout, this, &ScrollCapture::scrollOn);
    connect(&m_toolbar, &RecordingToolbar::stopRequested, this, &ScrollCapture::stop);
    connect(&m_toolbar, &RecordingToolbar::pauseRequested, this, [this](bool paused) {
        m_state.paused = paused;
        m_toolbar.update(m_state);
    });
}

ScrollCapture::~ScrollCapture() {
    if (m_worker != nullptr) {
        m_worker->disconnect(this);
        m_worker->kill(); // Nobody is left to get the picture.
        m_worker->waitForFinished(kExitTimeoutMs);
    }
}

void ScrollCapture::start(int screen, const QRect& area, bool automatic) {
    const QScreen* target = QGuiApplication::screens().value(screen);
    if (isActive() || target == nullptr || area.isEmpty()) {
        return;
    }
    m_problemTimer.stop();
    m_toolbar.hide();
    m_screen = target->geometry();
    m_area = area;
    m_automatic = automatic;
    m_stopping = false;
    m_moving = false;
    const QSizeF size = m_screen.size();
    m_state = {.starting = true,
               .problem = {},
               .screen = target->name(),
               .area = QRectF(area.x() / size.width(), area.y() / size.height(),
                              area.width() / size.width(), area.height() / size.height()),
               .options = {{QStringLiteral("source"), QStringLiteral("scroll")},
                           {QStringLiteral("automatic"), automatic}},
               .videoSize = {}};

    m_cast = new platform::ScreenCastSession(this);
    connect(m_cast, &platform::ScreenCastSession::started, this, &ScrollCapture::onCastStarted);
    connect(m_cast, &platform::ScreenCastSession::failed, this,
            [this](const QString& reason, bool cancelled) { end(cancelled ? QString() : reason); });
    connect(m_cast, &platform::ScreenCastSession::closed, this, &ScrollCapture::stop);
    if (automatic) {
        m_cast->startWithScrolling(m_scrollTokens.take(m_state.screen));
    } else {
        // The same permission as for recording an area.
        m_cast->start(platform::ScreenCastSession::Kind::Monitor,
                      QSettings().value(preferences::castTokenKey(m_state.screen)).toString(),
                      false);
    }
}

void ScrollCapture::onCastStarted(const QDBusUnixFileDescriptor& remote,
                                  const QList<platform::ScreenCastSession::Stream>& streams,
                                  const QString& restoreToken) {
    const QRect& shared = streams.first().geometry;
    if (!shared.isEmpty() && shared != m_screen) {
        end(tr("The desktop shared a different monitor. Start again and pick the monitor you "
               "selected on."));
        return;
    }
    m_node = streams.first().node;
    if (m_automatic) {
        m_scrollTokens.insert(m_state.screen, restoreToken);
    } else if (!restoreToken.isEmpty()) {
        QSettings().setValue(preferences::castTokenKey(m_state.screen), restoreToken);
    }
    m_toolbar.show(m_state);
    QTimer::singleShot(kClearMs, m_cast, [this, remote] { startWorker(remote); });
}

void ScrollCapture::startWorker(const QDBusUnixFileDescriptor& remote) {
    const auto rect = [](const QRect& r) {
        return QStringLiteral("%1,%2,%3,%4").arg(r.x()).arg(r.y()).arg(r.width()).arg(r.height());
    };
    m_folder = std::make_unique<QTemporaryDir>();
    m_worker = new QProcess(this);
    m_worker->setProcessChannelMode(QProcess::ForwardedErrorChannel);
    passRemote(*m_worker, remote.fileDescriptor());
    connect(m_worker, &QProcess::readyReadStandardOutput, this, &ScrollCapture::readWorker);
    connect(m_worker, &QProcess::finished, this, [this](int code, QProcess::ExitStatus status) {
        onWorkerFinished(status == QProcess::NormalExit && code == 0);
    });
    m_worker->start(helperPath(QStringLiteral("daylayer-recorder")),
                    {QStringLiteral("--scroll"), QStringLiteral("on"), QStringLiteral("--output"),
                     m_folder->filePath(QStringLiteral("picture")), QStringLiteral("--fps"),
                     QString::number(kFps), QStringLiteral("--screen"),
                     QString::number(m_node) + u',' + rect(QRect({}, m_screen.size())),
                     QStringLiteral("--crop"), rect(m_area)});
    if (!m_worker->waitForStarted()) {
        end(tr("Could not start daylayer-recorder."));
        return;
    }
    if (m_automatic) {
        m_cast->point(m_node, QRectF(m_area).center());
    }
}

void ScrollCapture::readWorker() {
    while (m_worker->canReadLine()) {
        const QByteArray line = m_worker->readLine().trimmed();
        if (line == "lost" || line == "found") {
            m_state.options.insert(kLost, line == "lost");
            m_sinceGrowth.start();
            m_step = line == "lost" ? m_step / 2 : m_step;
        } else if (line == "full") {
            stop();
        } else if (line.startsWith("size ")) {
            const QList<QByteArray> words = line.split(' ');
            m_state.videoSize = QSize(words.value(1).toInt(), words.value(2).toInt());
            m_sinceGrowth.start();
            if (!std::exchange(m_state.recording, true)) {
                m_state.starting = false;
                m_viewHeight = m_state.videoSize.height();
                m_measuredHeight = m_viewHeight;
                m_step = kFirstStep;
                m_steps = 0;
                if (m_automatic) {
                    m_scrollTimer.start();
                }
            }
        }
    }
    if (!m_stopping) {
        m_toolbar.update(m_state);
    }
}

void ScrollCapture::scrollOn() {
    const bool lost = m_state.options.value(kLost).toBool();
    const bool late = m_sinceGrowth.elapsed() > kEndMs;
    if (m_state.paused || (lost && late)) {
        if (m_state.paused) {
            m_sinceGrowth.start();
        }
        if (std::exchange(m_moving, false)) {
            m_cast->scroll(0, true);
        }
        return;
    }
    if (late) {
        stop();
        return;
    }
    m_moving = true;
    if (lost) {
        m_cast->scroll(-m_step, false); // Too far at once: back to where it was.
        m_steps = 0;
        return;
    }
    if (++m_steps >= kMeasuredSteps) {
        adjustStep();
    }
    m_cast->scroll(m_step, false);
}

void ScrollCapture::adjustStep() {
    const int height = m_state.videoSize.height();
    const int grown = height - m_measuredHeight;
    const double wanted = kMeasuredSteps * m_viewHeight *
                          std::min(1.0 / kStepParts, double{kMaxSpeed} / m_area.height());
    // Once it has moved, standing still means the end or a page that is loading, not a small step.
    if (grown > 0 || height == m_viewHeight) {
        m_step = std::min(
            kMaxStep, m_step * std::clamp(wanted / std::max(1, grown), 1 / kMaxChange, kMaxChange));
    }
    m_measuredHeight = height;
    m_steps = 0;
}

void ScrollCapture::stop() {
    if (!isActive() || m_stopping) {
        return;
    }
    if (m_worker == nullptr) {
        end({});
        return;
    }
    m_stopping = true;
    m_scrollTimer.stop();
    if (std::exchange(m_moving, false)) {
        m_cast->scroll(0, true);
    }
    // The bar may lie over the area; the last picture is without it.
    m_toolbar.hide();
    QTimer::singleShot(kBarGoneMs, m_worker, [this] { m_worker->terminate(); });
}

void ScrollCapture::onWorkerFinished(bool ok) {
    const QImage picture =
        ok ? readPicture(m_folder->filePath(QStringLiteral("picture"))) : QImage();
    if (picture.isNull()) {
        end(tr("The scrolling screenshot failed; see the terminal output."));
        return;
    }
    end({});
    emit finished(picture);
}

void ScrollCapture::end(const QString& problem) {
    m_scrollTimer.stop();
    if (m_worker != nullptr) {
        m_worker->disconnect(this);
        m_worker->deleteLater();
        m_worker = nullptr;
    }
    m_folder.reset();
    if (m_cast != nullptr) {
        m_cast->disconnect(this);
        m_cast->close();
        m_cast->deleteLater();
        m_cast = nullptr;
    }
    if (problem.isEmpty()) {
        m_toolbar.hide();
        return;
    }
    m_state.problem = problem;
    m_toolbar.show(m_state);
    m_problemTimer.start(kProblemLingerMs);
}

} // namespace daylayer::app
