// SPDX-License-Identifier: GPL-3.0-or-later
#include "capture_controller.h"

#include "core/capture/crop.h"
#include "launcher/companion.h"
#include "markup_painter.h"
#include "output_files.h"
#include "palette.h"
#include "platform/linux/portal.h"
#include "preferences.h"
#include "studio.h"

#include <QClipboard>
#include <QCoreApplication>
#include <QDateTime>
#include <QDir>
#include <QFileInfo>
#include <QFont>
#include <QFontMetricsF>
#include <QGuiApplication>
#include <QPainter>
#include <QPolygonF>
#include <QQmlComponent>
#include <QQuickItem>
#include <QQuickWindow>
#include <QScreen>
#include <QSettings>
#include <QStandardPaths>
#include <QTimer>
#include <QUrl>

#include <fcntl.h>
#include <unistd.h>

#include <algorithm>
#include <cmath>
#include <csignal>
#include <utility>

namespace daylayer::app {

namespace {

// shortcut: a fixed wait for the compositor to drop the palette from the screen before the
// capture; replace with a frame callback from the compositor if captures still show it.
constexpr int kPaletteHideDelayMs = 200;
constexpr int kStopLingerMs = 500;     // The recording toolbar after Stop.
constexpr int kProblemLingerMs = 4000; // The same, with a problem to read.
constexpr int kRemoteFd = 3;           // The recorder reads its PipeWire connection from fd 3.

core::PixelRect pixelRectOf(const QRect& rect) {
    return {.x = rect.x(), .y = rect.y(), .width = rect.width(), .height = rect.height()};
}

QString helperPath(const QString& name) {
    const QString local = QCoreApplication::applicationDirPath() + u'/' + name;
    return QFileInfo(local).isExecutable() ? local
                                           : QStringLiteral(DAYLAYER_HELPER_DIR) + u'/' + name;
}

// Paints the overlay's toolbars as they are on the screen, in the overlay's coordinates.
void paintToolbars(QPainter& painter, QQuickWindow& overlay) {
    const QImage shown = overlay.grabWindow();
    const qreal ratio = shown.devicePixelRatio();
    const auto toolbars = overlay.findChildren<QQuickItem*>(QStringLiteral("captureToolbar"));
    for (const QQuickItem* toolbar : toolbars) {
        if (toolbar->isVisible()) {
            const QRectF area = toolbar->mapRectToScene(toolbar->boundingRect());
            painter.drawImage(area, shown, QRectF(area.topLeft() * ratio, area.size() * ratio));
        }
    }
}

} // namespace

QImage FrozenFrames::requestImage(const QString& id, QSize* size, const QSize& /*requested*/) {
    // The serial at the end only defeats QML's image cache.
    const int screen = id.section(u'/', 1, 1).toInt();
    const QImage image = id.startsWith(u"pixel/") ? pixelated(screen) : frame(screen);
    if (size != nullptr) {
        *size = image.size();
    }
    return image;
}

void FrozenFrames::set(const std::vector<QImage>& frames) {
    std::vector<QImage> pixelatedFrames;
    pixelatedFrames.reserve(frames.size());
    for (const QImage& frame : frames) {
        pixelatedFrames.push_back(pixelate(frame));
    }
    const QMutexLocker lock(&m_mutex);
    m_frames = frames;
    m_pixelated = std::move(pixelatedFrames);
}

QImage FrozenFrames::frame(int screen) const {
    const QMutexLocker lock(&m_mutex);
    return screen >= 0 && std::cmp_less(screen, m_frames.size())
               ? m_frames.at(static_cast<std::size_t>(screen))
               : QImage();
}

QImage FrozenFrames::pixelated(int screen) const {
    const QMutexLocker lock(&m_mutex);
    return screen >= 0 && std::cmp_less(screen, m_pixelated.size())
               ? m_pixelated.at(static_cast<std::size_t>(screen))
               : QImage();
}

// shortcut: always an arrow, whatever shape the pointer had; Wayland tells no app the shape.
void FrozenFrames::paintPointer(int screen, const QPointF& tip, qreal scale) {
    const QMutexLocker lock(&m_mutex);
    if (screen < 0 || std::cmp_greater_equal(screen, m_frames.size())) {
        return;
    }
    QImage& frame = m_frames.at(static_cast<std::size_t>(screen));
    QPainter painter(&frame);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.translate(tip);
    painter.scale(scale, scale);
    painter.setPen(QPen(Qt::white, 1.5, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    painter.setBrush(Qt::black);
    painter.drawPolygon(QPolygonF(
        {{0, 0}, {0, 17}, {4, 13.5}, {6.8, 19.8}, {9.6, 18.6}, {6.8, 12.4}, {12.2, 12.2}}));
    painter.end();
    m_pixelated.at(static_cast<std::size_t>(screen)) = pixelate(frame);
}

CaptureController::CaptureController(Palette& palette, Studio& studio, QString appId,
                                     QObject* parent)
    : QObject(parent), m_palette(palette), m_studio(studio), m_appId(std::move(appId)),
      m_frames(new FrozenFrames) {
    m_palette.engine().addImageProvider(QStringLiteral("daylayer-capture"), m_frames);
    m_toolbarTimer.setSingleShot(true);
    connect(&m_toolbarTimer, &QTimer::timeout, &m_toolbar, &RecordingToolbar::hide);
    connect(&m_toolbar, &RecordingToolbar::stopRequested, this, &CaptureController::stopRecording);
    connect(&m_toolbar, &RecordingToolbar::pauseRequested, this, &CaptureController::setPaused);
    connect(&m_screenshot, &platform::ScreenshotPortal::captured, this,
            [this](const QImage& image) {
                if (m_granting) {
                    // The permission capture still shows the palette; take the real one without it.
                    m_granting = false;
                    captureAfterPaletteHides();
                    return;
                }
                showOverlays(image);
            });
    connect(&m_screenshot, &platform::ScreenshotPortal::failed, this,
            [this](const QString& reason) {
                m_busy = false;
                m_granting = false;
                m_palette.show({});
                m_palette.setStatus(reason);
            });
}

void CaptureController::begin(Mode mode, const QString& activationToken) {
    if (isRecording() || m_cast != nullptr) {
        if (mode == Mode::Record && m_toolbar.isHidden()) {
            setPaused(true);
        } else if (mode == Mode::Record) {
            stopRecording();
        }
        return;
    }
    if (m_busy) {
        return;
    }
    m_busy = true;
    m_mode = mode;
    m_activationToken = activationToken;
    if (platform::ScreenshotPortal::isAllowed(m_appId)) {
        captureAfterPaletteHides();
        return;
    }
    // GNOME shows its one-time permission dialog only while a Daylayer window has focus.
    m_palette.show(activationToken);
    m_palette.setStatus(tr("Daylayer needs permission once to take screenshots. "
                           "Choose Allow in the next dialog."));
    if (m_palette.window()->isActive()) {
        requestPermission();
        return;
    }
    m_waitForFocus = connect(m_palette.window(), &QWindow::activeChanged, this, [this] {
        if (m_palette.window()->isActive()) {
            disconnect(m_waitForFocus);
            requestPermission();
        }
    });
}

void CaptureController::requestPermission() {
    m_granting = true;
    m_screenshot.capture();
}

void CaptureController::captureAfterPaletteHides() {
    m_palette.hide();
    QTimer::singleShot(kPaletteHideDelayMs, this, [this] {
        Companion::skipFlash();
        m_screenshot.capture();
    });
}

void CaptureController::showOverlays(const QImage& desktop) {
    const QList<QScreen*> screens = QGuiApplication::screens();
    const QRect desktopRect = QGuiApplication::primaryScreen()->virtualGeometry();
    std::vector<QImage> images;
    for (const QScreen* screen : screens) {
        const QRect area = screen->geometry().translated(-desktopRect.topLeft());
        const core::PixelRect pixels =
            core::toFramePixels(pixelRectOf(area), desktopRect.width(), desktopRect.height(),
                                desktop.width(), desktop.height(), false);
        images.push_back(desktop.copy(pixels.x, pixels.y, pixels.width, pixels.height));
    }
    m_frames->set(images);
    m_pointerPlaced = false;

    if (!m_activationToken.isEmpty()) {
        // Lets the first overlay take keyboard focus after a global shortcut.
        qputenv("XDG_ACTIVATION_TOKEN", m_activationToken.toLatin1());
    }
    const QString serial = QString::number(QDateTime::currentMSecsSinceEpoch());
    QQmlComponent component(&m_palette.engine(), "Daylayer", "CaptureOverlay");
    for (qsizetype i = 0; i < screens.size(); ++i) {
        const QVariantMap properties{
            {QStringLiteral("controller"), QVariant::fromValue(this)},
            {QStringLiteral("screenIndex"), i},
            {QStringLiteral("mode"),
             m_mode == Mode::Record ? QStringLiteral("record") : QStringLiteral("screenshot")},
            {QStringLiteral("imageSource"),
             QStringLiteral("image://daylayer-capture/frame/%1/%2").arg(i).arg(serial)},
            {QStringLiteral("pixelatedSource"),
             QStringLiteral("image://daylayer-capture/pixel/%1/%2").arg(i).arg(serial)}};
        auto* window =
            qobject_cast<QQuickWindow*>(component.createWithInitialProperties(properties));
        if (window == nullptr) {
            qWarning("Capture overlay failed: %s", qPrintable(component.errorString()));
            continue;
        }
        window->setScreen(screens.at(i));
        window->showFullScreen();
        if (i == 0) {
            window->requestActivate();
        }
        m_overlays.append(window);
    }
    if (m_overlays.isEmpty()) {
        m_busy = false;
    }
}

void CaptureController::closeOverlays() {
    for (const QPointer<QQuickWindow>& window : std::as_const(m_overlays)) {
        if (window != nullptr) {
            window->close();
            window->deleteLater();
        }
    }
    m_overlays.clear();
    m_frames->set({});
    m_busy = false;
}

bool CaptureController::flashes() {
    return platform::animationsEnabled();
}

void CaptureController::cancel() {
    closeOverlays();
}

QImage CaptureController::renderSelection(int screen, const QRectF& selection,
                                          const QVariantList& marks,
                                          const QVariantList& outline) const {
    const QImage frame = m_frames->frame(screen);
    const QScreen* target = QGuiApplication::screens().value(screen);
    if (frame.isNull() || target == nullptr) {
        return {};
    }
    const QSize logical = target->geometry().size();
    const core::PixelRect pixels =
        core::toFramePixels(pixelRectOf(selection.toAlignedRect()), logical.width(),
                            logical.height(), frame.width(), frame.height(), false);
    if (pixels.isEmpty()) {
        return {};
    }
    QImage result = frame.copy(pixels.x, pixels.y, pixels.width, pixels.height)
                        .convertToFormat(QImage::Format_ARGB32_Premultiplied);
    {
        QPainter painter(&result);
        painter.translate(-pixels.x, -pixels.y);
        const qreal scaleX = static_cast<qreal>(frame.width()) / logical.width();
        const qreal scaleY = static_cast<qreal>(frame.height()) / logical.height();
        painter.scale(scaleX, scaleY);
        paintMarks(painter, marks, m_frames->pixelated(screen), scaleX, scaleY);
        QQuickWindow* overlay = m_overlays.value(screen);
        if (preferences::screenshotToolbar() && overlay != nullptr) {
            paintToolbars(painter, *overlay);
        }
    }
    if (outline.size() >= 6) {
        // A freeform area: everything outside the outline becomes transparent.
        QPolygonF shape;
        for (qsizetype i = 0; i + 1 < outline.size(); i += 2) {
            shape.append({outline.at(i).toReal(), outline.at(i + 1).toReal()});
        }
        QTransform toPixels = QTransform::fromTranslate(-pixels.x, -pixels.y);
        toPixels.scale(static_cast<qreal>(frame.width()) / logical.width(),
                       static_cast<qreal>(frame.height()) / logical.height());
        QImage masked(result.size(), QImage::Format_ARGB32_Premultiplied);
        masked.fill(Qt::transparent);
        QPainter painter(&masked);
        painter.setRenderHint(QPainter::Antialiasing);
        painter.setPen(Qt::NoPen);
        painter.setBrush(QBrush(result));
        painter.drawPolygon(toPixels.map(shape));
        painter.end();
        result = masked;
    }
    return result;
}

void CaptureController::openInEditor(int screen, const QRectF& selection, const QVariantList& marks,
                                     const QVariantList& outline) {
    const QImage result = renderSelection(screen, selection, marks, outline);
    if (result.isNull()) {
        return;
    }
    closeOverlays();
    m_studio.open(result, {});
}

bool CaptureController::finishScreenshot(int screen, const QRectF& selection,
                                         const QVariantList& marks, const QVariantList& outline,
                                         const QVariantMap& frame) {
    QImage result = renderSelection(screen, selection, marks, outline);
    if (!result.isNull() && !frame.isEmpty()) {
        result = composeFrame(result, frame, 1);
    }
    if (result.isNull()) {
        return false;
    }
    // Runs inside the overlay's click or key handler: GNOME accepts clipboard writes that
    // follow user input (verified in M0).
    // The settings window keeps at least one of copy and save on.
    const bool save = preferences::screenshotSave();
    if (preferences::screenshotCopy() || !save) {
        QGuiApplication::clipboard()->setImage(result);
    }
    if (!save) {
        return true;
    }
    const QString path =
        outputPath(preferences::screenshotFolder(), QStandardPaths::PicturesLocation,
                   QStringLiteral("Screenshots"), QStringLiteral(".png"));
    const bool saved = result.save(path, "PNG");
    if (!saved) {
        closeOverlays();
        m_palette.show({});
        m_palette.setStatus(tr("Copied, but could not save %1.").arg(path));
    }
    return saved;
}

void CaptureController::startRecording(int screen, const QRectF& selection) {
    const QScreen* target = QGuiApplication::screens().value(screen);
    if (target == nullptr || selection.isEmpty()) {
        return;
    }
    m_recordScreen = target->geometry();
    m_recordScreenIndex = screen;
    m_recordSelection = selection.toAlignedRect();
    // Close the overlay first: the desktop's source picker must not sit behind it.
    closeOverlays();
    m_busy = true;
    m_cast = new platform::ScreenCastSession(this);
    connect(m_cast, &platform::ScreenCastSession::started, this, &CaptureController::onCastStarted);
    connect(m_cast, &platform::ScreenCastSession::failed, this,
            [this](const QString& reason, bool /*cancelled*/) {
                m_cast->deleteLater();
                m_busy = false;
                showToolbar(reason);
            });
    connect(m_cast, &platform::ScreenCastSession::closed, this, &CaptureController::stopRecording);
    const QSettings settings;
    m_cast->start(settings.value(QStringLiteral("capture/screencastRestoreToken")).toString(),
                  preferences::recordingCursor());
}

void CaptureController::onCastStarted(const QDBusUnixFileDescriptor& remote, uint node,
                                      const QRect& geometry, const QString& restoreToken) {
    QSettings settings; // NOLINT(misc-const-correctness): setValue and remove below.
    settings.setValue(QStringLiteral("capture/screencastRestoreToken"), restoreToken);
    const QRect source = geometry.isEmpty() ? m_recordScreen : geometry;
    if (source != m_recordScreen) {
        // shortcut: one remembered monitor; with several monitors the user may need to pick
        // again. Store a token per monitor when multi-monitor support is tested.
        settings.remove(QStringLiteral("capture/screencastRestoreToken"));
        m_cast->close();
        m_cast->deleteLater();
        m_busy = false;
        showToolbar(tr("The desktop shared a different monitor. Start again and pick the monitor "
                       "you selected on."));
        return;
    }
    m_remote = remote;
    m_recordPath = outputPath(preferences::recordingFolder(), QStandardPaths::MoviesLocation,
                              QStringLiteral("Screencasts"), QStringLiteral(".mp4"));
    const QRect& crop = m_recordSelection;
    const QStringList arguments{
        QStringLiteral("--node"),
        QString::number(node),
        QStringLiteral("--source-size"),
        QStringLiteral("%1x%2").arg(source.width()).arg(source.height()),
        QStringLiteral("--crop"),
        QStringLiteral("%1,%2,%3,%4")
            .arg(crop.x())
            .arg(crop.y())
            .arg(crop.width())
            .arg(crop.height()),
        QStringLiteral("--output"),
        m_recordPath,
        QStringLiteral("--encoder"),
        preferences::recordingEncoder() == u"software" ? QStringLiteral("software")
                                                       : QStringLiteral("auto"),
        QStringLiteral("--quality"),
        QString::number(std::clamp(preferences::recordingQuality(), 10, 40))};

    m_recorder = new QProcess(this);
    m_recorder->setProcessChannelMode(QProcess::ForwardedErrorChannel);
    const int fd = m_remote.fileDescriptor();
    m_recorder->setChildProcessModifier([fd] {
        // In the child after fork: hand the PipeWire connection over as fd 3, without CLOEXEC.
        if (fd == kRemoteFd) {
            ::fcntl(fd, F_SETFD, 0);
        } else {
            ::dup2(fd, kRemoteFd);
        }
    });
    connect(m_recorder, &QProcess::finished, this,
            [this](int exitCode, QProcess::ExitStatus status) {
                const bool ok = status == QProcess::NormalExit && exitCode == 0 &&
                                QFileInfo(m_recordPath).size() > 0;
                endRecording(ok ? QString() : tr("Recording failed; see the terminal output."));
            });
    m_recorder->start(helperPath(QStringLiteral("daylayer-recorder")), arguments);
    if (!m_recorder->waitForStarted()) {
        endRecording(tr("Could not start daylayer-recorder."));
        return;
    }
    showToolbar();
}

void CaptureController::endRecording(const QString& problem) {
    m_recorder->deleteLater();
    m_recorder = nullptr;
    m_paused = false;
    m_remote = {};
    if (m_cast != nullptr) {
        m_cast->close();
        m_cast->deleteLater();
    }
    m_busy = false;
    if (!problem.isEmpty()) {
        showToolbar(problem);
        m_toolbarTimer.start(kProblemLingerMs);
        return;
    }
    m_toolbar.update(toolbarState());
    if (!m_toolbarTimer.isActive()) {
        m_toolbarTimer.start(kStopLingerMs); // Stopped by the desktop, not by Stop.
    }
}

void CaptureController::chooseImage(int screen) {
    platform::chooseFile(
        this, tr("Add image"), false,
        [this, screen](const QUrl& url) { emit imageChosen(screen, url); },
        [this, screen] {
            if (screen < m_overlays.size() && m_overlays.at(screen) != nullptr) {
                m_overlays.at(screen)->requestActivate();
            }
        });
}

QString CaptureController::colorAt(int screen, qreal x, qreal y) const {
    const QImage frame = m_frames->frame(screen);
    const QScreen* target = QGuiApplication::screens().value(screen);
    if (frame.isNull() || target == nullptr) {
        return {};
    }
    const QSize logical = target->geometry().size();
    const int px =
        std::clamp(static_cast<int>(x * frame.width() / logical.width()), 0, frame.width() - 1);
    const int py =
        std::clamp(static_cast<int>(y * frame.height() / logical.height()), 0, frame.height() - 1);
    return frame.pixelColor(px, py).name();
}

bool CaptureController::placePointer(int screen, qreal x, qreal y) {
    const QScreen* target = QGuiApplication::screens().value(screen);
    const QImage frame = m_frames->frame(screen);
    if (m_pointerPlaced || !preferences::screenshotCursor() || target == nullptr ||
        frame.isNull()) {
        return false;
    }
    m_pointerPlaced = true;
    const qreal scale = static_cast<qreal>(frame.width()) / target->geometry().width();
    m_frames->paintPointer(screen, QPointF(x, y) * scale, scale);
    return true;
}

void CaptureController::stopRecording() {
    if (m_recorder != nullptr && m_recorder->state() != QProcess::NotRunning) {
        m_recorder->terminate(); // SIGTERM: the recorder finishes the file and exits.
        m_toolbarTimer.start(kStopLingerMs);
    } else if (m_cast != nullptr) {
        m_cast->close();
        m_cast->deleteLater();
        m_busy = false;
    }
}

CaptureController::~CaptureController() = default;

void CaptureController::setPaused(bool paused) {
    if (m_recorder == nullptr || m_recorder->state() != QProcess::Running || paused == m_paused) {
        return;
    }
    // SIGUSR1 pauses the recorder and SIGUSR2 resumes it (see workers/recorder/main.cpp).
    if (::kill(static_cast<pid_t>(m_recorder->processId()), paused ? SIGUSR1 : SIGUSR2) == 0) {
        m_paused = paused;
        m_toolbar.update(toolbarState());
    }
}

ToolbarState CaptureController::toolbarState(const QString& problem) const {
    const QScreen* screen = QGuiApplication::screens().value(m_recordScreenIndex);
    const QSizeF size = m_recordScreen.size();
    const QRectF area = m_recordSelection;
    return {.recording = isRecording(),
            .paused = m_paused,
            .problem = problem,
            .screen = screen != nullptr ? screen->name() : QString(),
            .area = size.isEmpty()
                        ? QRectF()
                        : QRectF(area.x() / size.width(), area.y() / size.height(),
                                 area.width() / size.width(), area.height() / size.height())};
}

void CaptureController::showToolbar(const QString& problem) {
    m_toolbarTimer.stop();
    m_toolbar.show(toolbarState(problem));
}

} // namespace daylayer::app
