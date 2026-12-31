// SPDX-License-Identifier: GPL-3.0-or-later
#include "capture_controller.h"

#include "core/capture/crop.h"
#include "core/capture/measure.h"
#include "helper_path.h"
#include "launcher/companion.h"
#include "launcher/launch.h"
#include "markup_painter.h"
#include "output_files.h"
#include "palette.h"
#include "platform/linux/portal.h"
#include "preferences.h"
#include "saved_pictures.h"
#include "studio.h"

#include <QClipboard>
#include <QCoreApplication>
#include <QDataStream>
#include <QDateTime>
#include <QDir>
#include <QFileInfo>
#include <QFont>
#include <QFontMetricsF>
#include <QGuiApplication>
#include <QHash>
#include <QImageReader>
#include <QPainter>
#include <QPolygonF>
#include <QQmlComponent>
#include <QQuickItem>
#include <QQuickWindow>
#include <QRegularExpression>
#include <QScreen>
#include <QSettings>
#include <QStandardPaths>
#include <QThreadPool>
#include <QTimer>
#include <QUrl>

#include <algorithm>
#include <chrono>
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
constexpr std::chrono::minutes kGifLimit{30};
constexpr int kFinishTimeoutMs = 3000; // For the recorder, when Daylayer quits.
constexpr int kSecondMs = 1000;
// The recorder counts places in thousandths and sizes in 10000ths (workers/recorder/options.h).
constexpr double kPlaceSteps = 1000;
constexpr double kSizeSteps = 10000;
constexpr int kLayerSide = 2048; // Pictures larger than this are made smaller for the recorder.

core::PixelRect pixelRectOf(const QRect& rect) {
    return {.x = rect.x(), .y = rect.y(), .width = rect.width(), .height = rect.height()};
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

QString castTokenKey(const QString& source, const QScreen* screen) {
    return preferences::castTokenKey(source == u"desktop" || screen == nullptr ? source
                                                                               : screen->name());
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
    m_countdownTimer.setInterval(kSecondMs);
    connect(&m_countdownTimer, &QTimer::timeout, this, [this] {
        if (--m_countdown > 0) {
            m_toolbar.update(toolbarState());
            return;
        }
        m_countdownTimer.stop();
        startRecorder();
    });
    connect(&m_toolbar, &RecordingToolbar::stopRequested, this, &CaptureController::stopRecording);
    connect(&m_toolbar, &RecordingToolbar::pauseRequested, this, &CaptureController::setPaused);
    connect(&m_toolbar, &RecordingToolbar::recorderCommand, this,
            [this](const QByteArray& command) {
                if (isRecording()) {
                    m_recorder->write(command + '\n');
                }
            });
    connect(&m_shotCard, &RecordingToolbar::recorderCommand, this, &CaptureController::onShotCard);
    connect(&m_scroll, &ScrollCapture::finished, this, &CaptureController::finishScrolling);
    connect(&m_screenshot, &platform::ScreenshotPortal::captured, this,
            [this](const QImage& image) {
                if (m_granting) {
                    // The permission capture still shows the palette; take the real one without it.
                    m_granting = false;
                    m_palette.hide();
                    captureSoon();
                    return;
                }
                if (m_mode == Mode::Whole) {
                    m_busy = false;
                    (void)saveScreenshot(image, QGuiApplication::primaryScreen()->name());
                    return;
                }
                showOverlays(image);
            });
    connect(&m_screenshot, &platform::ScreenshotPortal::failed, this,
            [this](const QString& reason) {
                m_busy = false;
                m_granting = false;
                if (m_mode == Mode::Ask) {
                    m_palette.hide(); // It may have asked for the permission.
                    giveToAi({}, reason);
                    return;
                }
                m_palette.show({});
                m_palette.setStatus(reason);
            });
}

void CaptureController::begin(Mode mode, const QString& activationToken) {
    if (m_scroll.isActive()) {
        if (mode == Mode::Screenshot) {
            m_activationToken = activationToken;
            m_scroll.stop();
        }
        return;
    }
    if (isRecording() || m_cast != nullptr || m_countdownTimer.isActive()) {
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
    if (mode == Mode::Text && missingReaders().size() == 2) {
        Reading reading;
        reading.missing = missingReaders();
        emit pictureRead(reading);
        return;
    }
    m_shotCard.hide(); // Not in the next picture.
    m_busy = true;
    m_mode = mode;
    m_activationToken = activationToken;
    if (platform::ScreenshotPortal::isAllowed(m_appId)) {
        captureSoon();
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

void CaptureController::lookFor(const QRect& area, const QString& title) {
    if (m_busy || m_scroll.isActive() || isRecording() || m_cast != nullptr ||
        m_countdownTimer.isActive()) {
        emit pictureForAi({}, title, tr("Finish the screenshot or the recording first."));
        return;
    }
    m_askArea = area;
    m_askTitle = title;
    begin(Mode::Ask, {});
}

void CaptureController::giveToAi(const QImage& picture, const QString& problem) {
    for (const QPointer<QWindow>& window : std::exchange(m_hidden, {})) {
        if (window != nullptr) {
            window->show();
        }
    }
    emit pictureForAi(picture, m_askTitle, problem);
}

void CaptureController::requestPermission() {
    m_granting = true;
    m_screenshot.capture();
}

// A palette that was open when the shortcut came stays for the picture; one that ran the command
// closes by itself meanwhile.
void CaptureController::captureSoon() {
    if (m_mode == Mode::Ask) {
        m_palette.hide(); // First, so that it is not shown again afterwards.
        const QList<QWindow*> windows = QGuiApplication::topLevelWindows();
        for (QWindow* window : windows) {
            if (window->isVisible()) {
                m_hidden.append(window);
                window->hide();
            }
        }
    }
    QTimer::singleShot(kPaletteHideDelayMs, this, [this] {
        Companion::skipFlash();
        m_screenshot.capture();
    });
}

void CaptureController::showOverlays(const QImage& desktop) {
    const QList<QScreen*> screens = QGuiApplication::screens();
    const QRect desktopRect = QGuiApplication::primaryScreen()->virtualGeometry();
    if (m_mode == Mode::Ask && !m_askArea.isEmpty()) {
        const core::PixelRect part = core::toFramePixels(
            pixelRectOf(m_askArea.translated(-desktopRect.topLeft())), desktopRect.width(),
            desktopRect.height(), desktop.width(), desktop.height(), false);
        m_busy = false;
        giveToAi(part.isEmpty() ? QImage() : desktop.copy(part.x, part.y, part.width, part.height),
                 part.isEmpty() ? tr("The window is not on the screen.") : QString());
        return;
    }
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
    QString modeName = QStringLiteral("screenshot");
    if (m_mode != Mode::Screenshot) {
        modeName = m_mode == Mode::Record ? QStringLiteral("record") : QStringLiteral("text");
    }
    const QString serial = QString::number(QDateTime::currentMSecsSinceEpoch());
    const bool measures = m_mode == Mode::Measure;
    QQmlComponent component(&m_palette.engine(), "Daylayer",
                            measures ? "RulerOverlay" : "CaptureOverlay");
    for (qsizetype i = 0; i < screens.size(); ++i) {
        QVariantMap properties{
            {QStringLiteral("controller"), QVariant::fromValue(this)},
            {QStringLiteral("screenIndex"), i},
            {QStringLiteral("imageSource"),
             QStringLiteral("image://daylayer-capture/frame/%1/%2").arg(i).arg(serial)}};
        if (!measures) {
            properties.insert(QStringLiteral("mode"), modeName);
            properties.insert(QStringLiteral("forAi"), m_mode == Mode::Ask);
            properties.insert(
                QStringLiteral("pixelatedSource"),
                QStringLiteral("image://daylayer-capture/pixel/%1/%2").arg(i).arg(serial));
        }
        auto* window =
            qobject_cast<QQuickWindow*>(component.createWithInitialProperties(properties));
        if (window == nullptr) {
            qWarning("Capture overlay failed: %s", qPrintable(component.errorString()));
            continue;
        }
        // GNOME knows the window only once it has shown it.
        connect(window, &QWindow::activeChanged, window, [window] {
            if (window->isActive()) {
                Companion::keepCaptureAbove(true);
            }
        });
        window->setScreen(screens.at(i));
        window->showFullScreen();
        if (i == 0) {
            window->requestActivate();
        }
        m_overlays.append(window);
    }
    m_palette.hide(); // It is in the frozen frame, and must not be in a recording.
    if (m_overlays.isEmpty()) {
        m_busy = false;
        if (m_mode == Mode::Ask) {
            giveToAi({}, tr("The screen could not be shown."));
        }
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
    ++m_reading;
    m_frames->set({});
    m_busy = false;
}

bool CaptureController::flashes() {
    return platform::animationsEnabled();
}

void CaptureController::cancel() {
    const bool asking = m_mode == Mode::Ask && m_busy;
    closeOverlays();
    if (asking) {
        giveToAi({});
    }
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
        if (m_mode != Mode::Text && preferences::screenshotToolbar() && overlay != nullptr) {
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

void CaptureController::readText(int screen, const QRectF& selection) {
    const QImage area = renderSelection(screen, selection, {}, {});
    if (m_mode == Mode::Ask) {
        closeOverlays();
        giveToAi(area);
        return;
    }
    if (area.isNull()) {
        closeOverlays();
        return;
    }
    readPicture(area, this, [this, run = ++m_reading](const Reading& reading) {
        if (run != m_reading) {
            return; // Cancelled meanwhile.
        }
        if (!reading.onlyText()) {
            closeOverlays();
            emit pictureRead(reading);
            return;
        }
        QGuiApplication::clipboard()->setText(reading.text);
        closeOverlays();
        const int words = core::wordCount(reading.text);
        launch::notify(tr("Text copied"), words == 1
                                              ? tr("1 word is on the clipboard.")
                                              : tr("%1 words are on the clipboard.").arg(words));
    });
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
    const QScreen* target = QGuiApplication::screens().value(screen);
    return saveScreenshot(result, target == nullptr ? QString() : target->name());
}

bool CaptureController::saveScreenshot(const QImage& picture, const QString& screen) {
    const QString path =
        outputPath(preferences::screenshotFolder(), QStandardPaths::PicturesLocation,
                   QStringLiteral("Screenshots"), QStringLiteral(".png"));
    const bool saved = picture.save(path, "PNG");
    if (saved) {
        saved_pictures::remember(path);
        if (preferences::screenshotCard()) {
            m_shotPath = path;
            ToolbarState state;
            state.screen = screen;
            state.options = {{QStringLiteral("source"), QStringLiteral("shot")},
                             {QStringLiteral("path"), path},
                             {QStringLiteral("url"), QUrl::fromLocalFile(path).toString()}};
            m_shotCard.show(state);
        }
    } else {
        closeOverlays();
        m_palette.show({});
        m_palette.setStatus(tr("Could not save %1.").arg(path));
    }
    return saved;
}

void CaptureController::onShotCard(const QByteArray& command) {
    m_shotCard.hide();
    if (command == "shot edit") {
        m_studio.openPath(m_shotPath);
    } else if (command == "shot folder") {
        if (const QString problem = launch::showInFolder(m_shotPath); !problem.isEmpty()) {
            launch::notify(problem, m_shotPath);
        }
    } else if (command == "shot delete" && !QFile::moveToTrash(m_shotPath)) {
        launch::notify(tr("The screenshot is not in the trash"), m_shotPath);
    }
}

void CaptureController::startScrolling(int screen, const QRectF& selection, bool automatic) {
    closeOverlays(); // What scrolls is the real page, not the frozen picture.
    m_activationToken.clear();
    m_scroll.start(screen, selection.toAlignedRect(), automatic);
}

void CaptureController::finishScrolling(const QImage& picture) {
    if (preferences::screenshotSave()) {
        const QString path =
            outputPath(preferences::screenshotFolder(), QStandardPaths::PicturesLocation,
                       QStringLiteral("Screenshots"), QStringLiteral(".png"));
        // Writing a tall PNG takes seconds.
        QThreadPool::globalInstance()->start([picture, path] {
            const bool saved = picture.save(path, "PNG");
            QMetaObject::invokeMethod(qApp, [path, saved] {
                if (saved) {
                    saved_pictures::remember(path);
                } else {
                    launch::notify(tr("Could not save the scrolling screenshot"), path, false);
                }
            });
        });
    }
    // GNOME takes nothing for the clipboard from a program without the keyboard, so the editor,
    // which has a Copy button, comes up.
    m_studio.open(picture, m_activationToken);
}

QString CaptureController::recordSource() const {
    return m_recordOptions.value(QStringLiteral("source")).toString();
}

void CaptureController::startRecording(int screen, const QRectF& selection,
                                       const QVariantMap& options) {
    const QScreen* target = QGuiApplication::screens().value(screen);
    m_recordOptions = options;
    const QString source = recordSource();
    if (target == nullptr || (source == u"area" && selection.isEmpty())) {
        return;
    }
    m_recordScreen = target->geometry();
    m_recordScreenIndex = screen;
    m_recordSelection = {};
    if (source == u"area") {
        m_recordSelection = selection.toAlignedRect();
    } else if (source == u"screen" || source == u"workspace" || source == u"desktop") {
        m_recordSelection = QRect({}, m_recordScreen.size());
    }
    // Close the overlay first: the desktop's source picker must not sit behind it.
    closeOverlays();
    m_busy = true;
    if (source == u"none") {
        countDown();
    } else {
        startCast();
    }
}

void CaptureController::startCast() {
    using Kind = platform::ScreenCastSession::Kind;
    m_cast = new platform::ScreenCastSession(this);
    connect(m_cast, &platform::ScreenCastSession::started, this, &CaptureController::onCastStarted);
    connect(m_cast, &platform::ScreenCastSession::failed, this,
            [this](const QString& reason, bool /*cancelled*/) {
                m_cast->deleteLater();
                m_busy = false;
                showToolbar(reason);
            });
    connect(m_cast, &platform::ScreenCastSession::closed, this, &CaptureController::stopRecording);
    const QString source = recordSource();
    Kind kind = Kind::Monitor;
    if (source == u"window") {
        kind = Kind::Windows;
    } else if (source == u"desktop") {
        kind = Kind::Monitors;
    }
    const QSettings settings;
    const QString token =
        settings.value(castTokenKey(source, QGuiApplication::screens().value(m_recordScreenIndex)))
            .toString();
    m_cast->start(kind, token, preferences::recordingCursor());
}

void CaptureController::closeCast() {
    if (m_cast != nullptr) {
        m_cast->close();
        m_cast->deleteLater();
    }
    m_busy = false;
}

void CaptureController::onCastStarted(const QDBusUnixFileDescriptor& remote,
                                      const QList<platform::ScreenCastSession::Stream>& streams,
                                      const QString& restoreToken) {
    const QString source = recordSource();
    m_streams = streams;
    QRect& shared = m_streams.first().geometry;
    if (source != u"window" && shared.isEmpty()) {
        shared = m_recordScreen;
    }
    if (source == u"area" && shared != m_recordScreen) {
        closeCast();
        showToolbar(tr("The desktop shared a different monitor. Start again and pick the monitor "
                       "you selected on."));
        return;
    }
    if ((source == u"screen" || source == u"workspace") && shared != m_recordScreen) {
        // The user picked another one in the desktop's dialog: record that.
        const QList<QScreen*> screens = QGuiApplication::screens();
        for (qsizetype i = 0; i < screens.size(); ++i) {
            if (screens.at(i)->geometry() == shared) {
                m_recordScreenIndex = static_cast<int>(i);
            }
        }
        m_recordScreen = shared;
        m_recordSelection = QRect({}, shared.size());
    }
    if (!restoreToken.isEmpty()) {
        QSettings settings;
        settings.setValue(
            castTokenKey(source, QGuiApplication::screens().value(m_recordScreenIndex)),
            restoreToken);
    }
    m_remote = remote;
    countDown();
}

void CaptureController::countDown() {
    m_countdown = std::clamp(m_recordOptions.value(QStringLiteral("countdown")).toInt(), 0, 60);
    if (m_countdown == 0) {
        startRecorder();
        return;
    }
    m_countdownTimer.start();
    showToolbar();
}

QStringList CaptureController::recorderArguments() const {
    const auto text = [this](const char* key) {
        return m_recordOptions.value(QLatin1StringView(key)).toString();
    };
    const auto number = [this](const char* key, int low, int high) {
        return QString::number(
            std::clamp(m_recordOptions.value(QLatin1StringView(key)).toInt(), low, high));
    };
    const auto isOn = [this](const char* key) {
        return m_recordOptions.value(QLatin1StringView(key)).toBool();
    };
    const auto rect = [](const QRect& r) {
        return QStringLiteral("%1,%2,%3,%4").arg(r.x()).arg(r.y()).arg(r.width()).arg(r.height());
    };
    const QString source = recordSource();
    QStringList arguments{QStringLiteral("--output"),
                          m_recordPath,
                          QStringLiteral("--encoder"),
                          preferences::recordingEncoder() == u"software"
                              ? QStringLiteral("software")
                              : QStringLiteral("auto"),
                          QStringLiteral("--quality"),
                          number("quality", 10, 40),
                          QStringLiteral("--fps"),
                          number("fps", 1, 240),
                          QStringLiteral("--codec"),
                          text("codec")};
    if (const QString height = text("maxHeight"); height.toInt() > 0) {
        arguments << QStringLiteral("--max-height") << height;
    }
    if (source != u"none") {
        for (const auto& stream : m_streams) {
            // One monitor is its own desktop, starting at 0, 0 like the selection.
            const QRect area =
                source == u"desktop" ? stream.geometry : QRect({}, stream.geometry.size());
            arguments << QStringLiteral("--screen")
                      << QString::number(stream.node) + u',' + rect(area);
        }
    }
    if (source == u"area") {
        arguments << QStringLiteral("--crop") << rect(m_recordSelection);
    }
    if (source == u"workspace") {
        arguments << QStringLiteral("--hideable") << QStringLiteral("on");
    }
    if (isOn("webcam")) {
        const auto part = [this](const char* key, double steps) {
            return qRound(
                std::clamp(m_recordOptions.value(QLatin1StringView(key)).toDouble(), 0.0, 1.0) *
                steps);
        };
        arguments << QStringLiteral("--webcam") << text("webcamDevice")
                  << QStringLiteral("--webcam-place")
                  << QStringLiteral("%1,%2,%3,%4,%5")
                         .arg(part("webcamX", kPlaceSteps))
                         .arg(part("webcamY", kPlaceSteps))
                         .arg(std::max(1, part("webcamWidth", kSizeSteps)))
                         .arg(std::max(1, part("webcamHeight", kSizeSteps)))
                         .arg(text("webcamShape"));
    }
    arguments << m_layerArguments;
    if (isOn("microphone")) {
        arguments << QStringLiteral("--microphone") << text("microphoneDevice");
    }
    if (isOn("systemAudio")) {
        arguments << QStringLiteral("--system-audio") << QStringLiteral("on");
    }
    if (isOn("separateTracks")) {
        arguments << QStringLiteral("--separate-tracks") << QStringLiteral("on");
    }
    return arguments;
}

void CaptureController::startRecorder() {
    const bool hasPicture =
        recordSource() != u"none" || m_recordOptions.value(QStringLiteral("webcam")).toBool();
    m_recordPath = outputPath(preferences::recordingFolder(), QStandardPaths::MoviesLocation,
                              QStringLiteral("Screencasts"),
                              hasPicture ? QStringLiteral(".mp4") : QStringLiteral(".m4a"));
    m_started = false;
    m_stopping = false;
    m_videoSize = {};
    if (const QString bad = hasPicture ? writeLayers() : QString(); !bad.isEmpty()) {
        closeCast();
        showToolbar(tr("Could not read %1. Take it off the video or pick it again.").arg(bad));
        m_toolbarTimer.start(kProblemLingerMs);
        return;
    }
    m_recorder = new QProcess(this);
    m_recorder->setProcessChannelMode(QProcess::ForwardedErrorChannel);
    if (recordSource() != u"none") {
        passRemote(*m_recorder, m_remote.fileDescriptor());
    }
    connect(m_recorder, &QProcess::readyReadStandardOutput, this, [this] {
        const QByteArray output = m_recorder->readAllStandardOutput();
        if (output.contains("recording")) {
            static const QRegularExpression kSize(QStringLiteral("recording (\\d+)x(\\d+)"));
            const QRegularExpressionMatch size = kSize.match(QString::fromUtf8(output));
            if (size.hasMatch()) {
                m_videoSize = {size.captured(1).toInt(), size.captured(2).toInt()};
            }
            m_started = true;
            m_toolbar.update(toolbarState());
        }
    });
    connect(m_recorder, &QProcess::finished, this,
            [this](int exitCode, QProcess::ExitStatus status) {
                const bool ok = status == QProcess::NormalExit && exitCode == 0 &&
                                QFileInfo(m_recordPath).size() > 0;
                if (ok || (m_stopping && !m_started)) {
                    endRecording({});
                    if (ok && m_recordOptions.value(QStringLiteral("gif")).toBool()) {
                        makeGif(m_recordPath);
                    }
                    return;
                }
                // The codes are the recorder's (workers/recorder/main.cpp).
                static const QHash<int, QString> kProblems{
                    {10, tr("The webcam did not start. Is another app using it?")},
                    {11, tr("The microphone did not start. Choose another one.")},
                    {12, tr("The computer's sound could not be recorded.")},
                    {13, tr("A picture for the video could not be read.")}};
                endRecording(
                    kProblems.value(exitCode, tr("Recording failed; see the terminal output.")));
            });
    m_recorder->start(helperPath(QStringLiteral("daylayer-recorder")), recorderArguments());
    if (!m_recorder->waitForStarted()) {
        endRecording(tr("Could not start daylayer-recorder."));
        return;
    }
    showToolbar();
}

QString CaptureController::writeLayers() {
    static_assert(Q_BYTE_ORDER == Q_LITTLE_ENDIAN, "ARGB32 pixels must be BGRA in memory");
    m_layerArguments.clear();
    m_layerFiles.reset();
    const QVariantList layers = m_recordOptions.value(QStringLiteral("layers")).toList();
    if (layers.isEmpty()) {
        return {};
    }
    m_layerFiles = std::make_unique<QTemporaryDir>();
    for (qsizetype i = 0; i < layers.size(); ++i) {
        const QVariantMap layer = layers.at(i).toMap();
        const QString file = QUrl(layer.value(QStringLiteral("file")).toString()).toLocalFile();
        QImageReader reader(file);
        reader.setAutoTransform(true);
        // A drawing (SVG) is made as large as allowed; a photo only smaller.
        const QSize size = reader.size();
        const QSize limit(kLayerSide, kLayerSide);
        if (size.isValid() &&
            (reader.format() == "svg" || size.width() > kLayerSide || size.height() > kLayerSide)) {
            reader.setScaledSize(size.scaled(limit, Qt::KeepAspectRatio));
        }
        const QImage image = reader.read().convertToFormat(QImage::Format_ARGB32);
        QByteArray bytes;
        QDataStream header(&bytes, QIODevice::WriteOnly);
        header.setByteOrder(QDataStream::LittleEndian);
        header << qint32{image.width()} << qint32{image.height()};
        for (int row = 0; row < image.height(); ++row) {
            bytes.append(QByteArrayView(image.constScanLine(row), qsizetype{image.width()} * 4));
        }
        QFile out(m_layerFiles->filePath(QString::number(i)));
        if (image.isNull() || !out.open(QIODevice::WriteOnly) || out.write(bytes) != bytes.size()) {
            m_layerArguments.clear();
            return QFileInfo(file).fileName();
        }
        const auto steps = [&layer](const char* key) {
            return QString::number(
                qRound(layer.value(QLatin1StringView(key)).toDouble() * kSizeSteps));
        };
        m_layerArguments << QStringLiteral("--layer")
                         << QStringList{steps("x"), steps("y"), steps("width"), steps("height"),
                                        out.fileName()}
                                .join(u',');
    }
    m_layerArguments << QStringLiteral("--webcam-layer")
                     << QString::number(
                            m_recordOptions.value(QStringLiteral("webcamLayer")).toInt());
    return {};
}

void CaptureController::endRecording(const QString& problem) {
    m_recorder->deleteLater();
    m_recorder = nullptr;
    m_layerFiles.reset();
    m_started = false;
    m_paused = false;
    m_remote = {};
    closeCast();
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

void CaptureController::makeGif(const QString& video) {
    if (!video.endsWith(u".mp4")) {
        return; // Sound only.
    }
    const QString gif = video.chopped(4) + QStringLiteral(".gif");
    launch::run(
        {.command = gifCommand(video, gif), .input = {}, .directory = {}, .limit = kGifLimit}, this,
        [gif](const QString& text, bool ok) {
            launch::notify(ok ? tr("GIF saved") : tr("Could not make the GIF"), ok ? gif : text,
                           false);
        });
}

void CaptureController::chooseImage(int screen) {
    Companion::keepCaptureAbove(false); // Until it is active again; the dialog must be over it.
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

QVariantMap CaptureController::spaceAt(int screen, qreal x, qreal y, int tolerance) const {
    const QImage frame = m_frames->frame(screen);
    const QScreen* target = QGuiApplication::screens().value(screen);
    if (frame.isNull() || target == nullptr || frame.depth() != 32) {
        return {};
    }
    const QSizeF logical = target->geometry().size();
    const qreal scaleX = frame.width() / logical.width();
    const qreal scaleY = frame.height() / logical.height();
    const core::PixelRect space = core::spaceAround(
        {frame.constBits(), static_cast<std::size_t>(frame.sizeInBytes())},
        static_cast<std::size_t>(frame.bytesPerLine()), frame.width(), frame.height(),
        static_cast<int>(x * scaleX), static_cast<int>(y * scaleY), tolerance);
    if (space.isEmpty()) {
        return {};
    }
    return {{QStringLiteral("x"), space.x / scaleX},
            {QStringLiteral("y"), space.y / scaleY},
            {QStringLiteral("width"), space.width / scaleX},
            {QStringLiteral("height"), space.height / scaleY},
            {QStringLiteral("pixelWidth"), space.width},
            {QStringLiteral("pixelHeight"), space.height}};
}

QVariantMap CaptureController::sizeOf(int screen, const QRectF& area) const {
    const QImage frame = m_frames->frame(screen);
    const QScreen* target = QGuiApplication::screens().value(screen);
    if (frame.isNull() || target == nullptr) {
        return {};
    }
    const QSizeF logical = target->geometry().size();
    return {
        {QStringLiteral("x"), area.x()},
        {QStringLiteral("y"), area.y()},
        {QStringLiteral("width"), area.width()},
        {QStringLiteral("height"), area.height()},
        {QStringLiteral("pixelWidth"), qRound(area.width() * frame.width() / logical.width())},
        {QStringLiteral("pixelHeight"), qRound(area.height() * frame.height() / logical.height())}};
}

void CaptureController::copyText(const QString& text) {
    QGuiApplication::clipboard()->setText(text);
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
        m_stopping = true;
        m_recorder->terminate(); // SIGTERM: the recorder finishes the file and exits.
        m_toolbarTimer.start(kStopLingerMs);
    } else if (m_cast != nullptr || m_countdownTimer.isActive()) {
        m_countdownTimer.stop();
        closeCast();
        m_toolbar.hide();
    }
}

CaptureController::~CaptureController() {
    if (m_recorder != nullptr) {
        m_recorder->disconnect(this);
        m_recorder->terminate(); // It finishes the file.
        m_recorder->waitForFinished(kFinishTimeoutMs);
    }
}

void CaptureController::setPaused(bool paused) {
    if (m_recorder == nullptr || m_recorder->state() != QProcess::Running || !m_started ||
        paused == m_paused) {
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
    const bool counting = m_countdownTimer.isActive();
    return {.recording = m_started,
            .paused = m_paused,
            .starting = counting || (isRecording() && !m_started),
            .countdown = counting ? m_countdown : 0,
            .problem = problem,
            .screen = screen != nullptr ? screen->name() : QString(),
            .area = size.isEmpty()
                        ? QRectF()
                        : QRectF(area.x() / size.width(), area.y() / size.height(),
                                 area.width() / size.width(), area.height() / size.height()),
            .options = m_recordOptions,
            .videoSize = m_videoSize};
}

void CaptureController::showToolbar(const QString& problem) {
    m_toolbarTimer.stop();
    m_toolbar.show(toolbarState(problem));
}

} // namespace daylayer::app
