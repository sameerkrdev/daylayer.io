// SPDX-License-Identifier: GPL-3.0-or-later
#include "capture_controller.h"

#include "core/capture/crop.h"
#include "palette.h"
#include "platform/linux/portal.h"
#include "preferences.h"

#include <QClipboard>
#include <QCoreApplication>
#include <QDateTime>
#include <QDir>
#include <QFileInfo>
#include <QFont>
#include <QFontMetricsF>
#include <QGuiApplication>
#include <QPainter>
#include <QPainterPath>
#include <QQmlComponent>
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
constexpr int kBarLingerMs = 4000;
constexpr int kRemoteFd = 3; // The recorder reads its PipeWire connection from fd 3.
constexpr qreal kArrowHead = 14;
constexpr int kBlurBlock = 16; // Pixelation block size in frame pixels.
constexpr qreal kCalloutRadius = 10;
constexpr qreal kCalloutTail = 18;
constexpr qreal kCalloutPad = 10;

core::PixelRect pixelRectOf(const QRect& rect) {
    return {.x = rect.x(), .y = rect.y(), .width = rect.width(), .height = rect.height()};
}

QString timestamp() {
    return QDateTime::currentDateTime().toString(QStringLiteral("yyyy-MM-dd HH-mm-ss"));
}

// A new file in `chosen`, or in `folder` under the standard location when nothing is chosen.
QString outputPath(const QString& chosen, QStandardPaths::StandardLocation location,
                   const QString& folder, const QString& suffix) {
    const QDir dir(chosen.isEmpty() ? QStandardPaths::writableLocation(location) + u'/' + folder
                                    : chosen);
    dir.mkpath(QStringLiteral("."));
    return dir.filePath(QStringLiteral("Daylayer ") + timestamp() + suffix);
}

QString helperPath(const QString& name) {
    const QString local = QCoreApplication::applicationDirPath() + u'/' + name;
    return QFileInfo(local).isExecutable() ? local
                                           : QStringLiteral(DAYLAYER_HELPER_DIR) + u'/' + name;
}

QImage pixelate(const QImage& frame) {
    return frame
        .scaled(std::max(1, frame.width() / kBlurBlock), std::max(1, frame.height() / kBlurBlock),
                Qt::IgnoreAspectRatio, Qt::SmoothTransformation)
        .scaled(frame.size(), Qt::IgnoreAspectRatio, Qt::FastTransformation);
}

// A mark from the overlay, in the overlay's logical pixels:
//   {kind, color, opacity, angle, width, dash, fill, bold, style, points: [x0, y0, x1, y1, ...],
//    text, size, number, stepStyle, source}
// kind is pen, marker, line, arrow, box, ellipse, text, emoji, callout, step, blur or image.
// A step's one point is its centre and `size` its radius; its badge shows `number` as a number, a
// letter or nothing (stepStyle number, letter or dot), and `text` is a label in a pill beside it,
// laid out as MarkupCanvas.stepLabelRect() does. Pen and marker points are the stroke; for every
// other kind the first and last points are opposite corners of its box. `angle` turns the mark
// clockwise, in degrees, about the centre of its points' bounding box. The overlay draws in three
// layers, and so does this: blur and image marks, then strokes and shapes, then text. Within a
// layer, marks keep their order.
struct Mark {
    QVariantMap data;
    QString kind;
    QPolygonF points;

    explicit Mark(const QVariant& value) : data(value.toMap()) {
        kind = data.value(QStringLiteral("kind")).toString();
        const QVariantList coords = data.value(QStringLiteral("points")).toList();
        for (qsizetype i = 0; i + 1 < coords.size(); i += 2) {
            points.append({coords.at(i).toReal(), coords.at(i + 1).toReal()});
        }
    }
    [[nodiscard]] QString string(const char* key) const {
        return data.value(QLatin1StringView(key)).toString();
    }
    [[nodiscard]] qreal number(const char* key) const {
        return data.value(QLatin1StringView(key)).toReal();
    }
    [[nodiscard]] QColor color() const { return {string("color")}; }
    [[nodiscard]] qreal opacity() const {
        return data.value(QStringLiteral("opacity"), 1.0).toReal();
    }
    [[nodiscard]] QRectF box() const {
        return QRectF(points.constFirst(), points.constLast()).normalized();
    }
    [[nodiscard]] bool isLayered() const { return kind == u"blur" || kind == u"image"; }
    [[nodiscard]] bool isText() const { return kind == u"text" || kind == u"emoji"; }
};

QPen penFor(const Mark& mark) {
    QPen pen(mark.color(), mark.number("width"), Qt::SolidLine,
             mark.kind == u"marker" ? Qt::FlatCap : Qt::RoundCap, Qt::RoundJoin);
    // Dash lengths are in line widths, as in the overlay's Canvas.
    if (mark.string("dash") == u"dash") {
        pen.setDashPattern({3, 2.5});
    } else if (mark.string("dash") == u"dot") {
        pen.setDashPattern({0.01, 2});
    }
    return pen;
}

QFont stepFont(qreal radius, bool bold) {
    QFont font(QStringLiteral("sans-serif"));
    font.setPixelSize(std::max(1, static_cast<int>(radius)));
    font.setBold(bold);
    return font;
}

QString stepBadge(const Mark& mark) {
    const QString style = mark.string("stepStyle");
    if (style == u"dot") {
        return {};
    }
    auto n = static_cast<int>(mark.number("number"));
    if (style != u"letter") {
        return QString::number(n);
    }
    QString letters; // 1 → A, 26 → Z, 27 → AA.
    while (n > 0) {
        n -= 1;
        letters.prepend(QChar(u'A' + (n % 26)));
        n /= 26;
    }
    return letters;
}

// The pill beside a step holding its label; empty when the label is.
QRectF stepLabelRect(const Mark& mark) {
    const QString label = mark.string("text");
    if (label.isEmpty()) {
        return {};
    }
    const qreal radius = mark.number("size");
    const QPointF centre = mark.points.constFirst();
    const qreal width = QFontMetricsF(stepFont(radius, false)).horizontalAdvance(label) + radius;
    return {centre.x() + (1.3 * radius), centre.y() - radius, width, 2 * radius};
}

// The callout bubble: a rounded box with a tail from its lower left corner.
QPainterPath calloutPath(const QRectF& box) {
    QPainterPath path;
    path.addRoundedRect(box, kCalloutRadius, kCalloutRadius);
    QPainterPath tail;
    const qreal left = box.left() + std::min(box.width() * 0.2, 40.0);
    tail.moveTo(left, box.bottom() - 1);
    tail.lineTo(left + kCalloutTail, box.bottom() - 1);
    tail.lineTo(left - (kCalloutTail / 2), box.bottom() + kCalloutTail);
    tail.closeSubpath();
    return path.united(tail);
}

// Black or white, whichever reads better on `background`.
QColor textOn(const QColor& background) {
    return background.lightnessF() > 0.6 ? QColor(Qt::black) : QColor(Qt::white);
}

void paintLayered(QPainter& painter, const Mark& mark, const QImage& pixelated, qreal scaleX,
                  qreal scaleY) {
    const QRectF area = mark.box();
    if (mark.kind == u"image") {
        // Fit inside the mark's box, centred, as the overlay's Image does.
        const QImage image(QUrl(mark.string("source")).toLocalFile());
        const QSizeF fitted = QSizeF(image.size()).scaled(area.size(), Qt::KeepAspectRatio);
        painter.drawImage(
            QRectF(area.center() - QPointF(fitted.width(), fitted.height()) / 2, fitted), image);
    } else if (mark.string("style") == u"redact") {
        painter.fillRect(area, Qt::black);
    } else {
        painter.drawImage(area, pixelated,
                          QRectF(area.x() * scaleX, area.y() * scaleY, area.width() * scaleX,
                                 area.height() * scaleY));
    }
}

void paintArrowHead(QPainter& painter, const QPointF& from, const QPointF& to, qreal width) {
    const qreal angle = std::atan2(to.y() - from.y(), to.x() - from.x());
    const qreal head = std::max(kArrowHead, width * 4);
    for (const qreal side : {-0.5, 0.5}) {
        painter.drawLine(
            to, to - QPointF(std::cos(angle + side) * head, std::sin(angle + side) * head));
    }
}

void paintShape(QPainter& painter, const Mark& mark) {
    const QPen pen = penFor(mark);
    painter.setPen(pen);
    const bool filled = mark.data.value(QStringLiteral("fill")).toBool();
    painter.setBrush(filled ? QBrush(mark.color()) : QBrush(Qt::NoBrush));
    const QPointF first = mark.points.constFirst();
    const QPointF last = mark.points.constLast();
    if (mark.kind == u"box") {
        painter.drawRect(mark.box());
    } else if (mark.kind == u"ellipse") {
        painter.drawEllipse(mark.box());
    } else if (mark.kind == u"callout") {
        painter.setPen(Qt::NoPen);
        painter.setBrush(mark.color());
        painter.drawPath(calloutPath(mark.box()));
    } else if (mark.kind == u"step") {
        const qreal radius = mark.number("size");
        painter.setPen(Qt::NoPen);
        painter.setBrush(mark.color());
        painter.drawEllipse(first, radius, radius);
        if (const QRectF pill = stepLabelRect(mark); !pill.isEmpty()) {
            painter.drawRoundedRect(pill, radius, radius);
        }
    } else if (mark.kind == u"line" || mark.kind == u"arrow") {
        painter.drawLine(first, last);
        if (mark.kind == u"arrow") {
            painter.setPen(QPen(pen.color(), pen.widthF(), Qt::SolidLine, Qt::RoundCap));
            paintArrowHead(painter, first, last, pen.widthF());
        }
    } else {
        painter.drawPolyline(mark.points);
    }
}

// Text is laid out as the overlay's Text items lay it out: top-left aligned, callouts wrapped.
void paintText(QPainter& painter, const Mark& mark) {
    QFont font(QStringLiteral("sans-serif"));
    const QPointF first = mark.points.constFirst();
    if (mark.kind == u"step") {
        const qreal radius = mark.number("size");
        painter.setPen(textOn(mark.color()));
        painter.setFont(stepFont(radius, true));
        painter.drawText(QRectF(first.x() - radius, first.y() - radius, 2 * radius, 2 * radius),
                         Qt::AlignCenter, stepBadge(mark));
        if (const QRectF pill = stepLabelRect(mark); !pill.isEmpty()) {
            painter.setFont(stepFont(radius, false));
            painter.drawText(pill.adjusted(radius / 2, 0, 0, 0), Qt::AlignLeft | Qt::AlignVCenter,
                             mark.string("text"));
        }
        return;
    }
    font.setPixelSize(static_cast<int>(mark.number("size")));
    font.setBold(mark.data.value(QStringLiteral("bold")).toBool());
    painter.setFont(font);
    if (mark.kind == u"callout") {
        painter.setPen(textOn(mark.color()));
        painter.drawText(mark.box().adjusted(kCalloutPad, kCalloutPad, -kCalloutPad, -kCalloutPad),
                         Qt::AlignLeft | Qt::AlignTop | Qt::TextWordWrap, mark.string("text"));
        return;
    }
    painter.setPen(mark.color());
    painter.drawText(QRectF(mark.box().topLeft(), QSizeF(1e5, 1e5)), Qt::AlignLeft | Qt::AlignTop,
                     mark.string("text"));
}

void paintMarks(QPainter& painter, const QVariantList& values, const QImage& pixelated,
                qreal scaleX, qreal scaleY) {
    std::vector<Mark> marks;
    marks.reserve(static_cast<std::size_t>(values.size()));
    for (const QVariant& value : values) {
        Mark mark(value);
        if (!mark.points.isEmpty()) {
            marks.push_back(std::move(mark));
        }
    }
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setRenderHint(QPainter::SmoothPixmapTransform);
    painter.setRenderHint(QPainter::TextAntialiasing);
    // Applies the mark's opacity and angle around one paint call.
    const auto transformed = [&painter](const Mark& mark, const auto& paint) {
        painter.save();
        painter.setOpacity(mark.opacity());
        const qreal angle = mark.number("angle");
        if (angle != 0) {
            const QPointF centre = mark.points.boundingRect().center();
            painter.translate(centre);
            painter.rotate(angle);
            painter.translate(-centre);
        }
        paint();
        painter.restore();
    };
    for (const Mark& mark : marks) {
        if (mark.isLayered()) {
            transformed(mark, [&] { paintLayered(painter, mark, pixelated, scaleX, scaleY); });
        }
    }
    for (const Mark& mark : marks) {
        if (!mark.isLayered() && !mark.isText()) {
            transformed(mark, [&] { paintShape(painter, mark); });
        }
    }
    for (const Mark& mark : marks) {
        if (mark.isText() || mark.kind == u"callout" || mark.kind == u"step") {
            transformed(mark, [&] { paintText(painter, mark); });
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

CaptureController::CaptureController(Palette& palette, QString appId, QObject* parent)
    : QObject(parent), m_palette(palette), m_appId(std::move(appId)), m_frames(new FrozenFrames) {
    m_palette.engine().addImageProvider(QStringLiteral("daylayer-capture"), m_frames);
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
        if (mode == Mode::Record) {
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
    QTimer::singleShot(kPaletteHideDelayMs, this, [this] { m_screenshot.capture(); });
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

void CaptureController::cancel() {
    closeOverlays();
}

bool CaptureController::finishScreenshot(int screen, const QRectF& selection,
                                         const QVariantList& marks, const QVariantList& outline) {
    const QImage frame = m_frames->frame(screen);
    const QScreen* target = QGuiApplication::screens().value(screen);
    if (frame.isNull() || target == nullptr) {
        return false;
    }
    const QSize logical = target->geometry().size();
    const core::PixelRect pixels =
        core::toFramePixels(pixelRectOf(selection.toAlignedRect()), logical.width(),
                            logical.height(), frame.width(), frame.height(), false);
    if (pixels.isEmpty()) {
        return false;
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
    // Runs inside the overlay's click or key handler: GNOME accepts clipboard writes that
    // follow user input (verified in M0).
    // The settings window keeps at least one of copy and save on.
    const bool save = preferences::screenshotSave();
    if (preferences::screenshotCopy() || !save) {
        QGuiApplication::clipboard()->setImage(result);
    }
    if (!save) {
        closeOverlays();
        return true;
    }
    const QString path =
        outputPath(preferences::screenshotFolder(), QStandardPaths::PicturesLocation,
                   QStringLiteral("Screenshots"), QStringLiteral(".png"));
    const bool saved = result.save(path, "PNG");
    closeOverlays();
    if (!saved) {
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
                setStatus(reason);
                showBar();
            });
    connect(m_cast, &platform::ScreenCastSession::closed, this, &CaptureController::stopRecording);
    const QSettings settings;
    m_cast->start(settings.value(QStringLiteral("capture/screencastRestoreToken")).toString());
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
        setStatus(tr("The desktop shared a different monitor. Start again and pick the monitor "
                     "you selected on."));
        showBar();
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
                setStatus(ok ? tr("Saved %1").arg(QFileInfo(m_recordPath).fileName())
                             : tr("Recording failed; see the terminal output."));
                m_recorder->deleteLater();
                m_recorder = nullptr;
                if (m_paused) {
                    m_paused = false;
                    emit pausedChanged();
                }
                m_remote = {};
                if (m_cast != nullptr) {
                    m_cast->close();
                    m_cast->deleteLater();
                }
                m_busy = false;
                emit recordingChanged();
                QTimer::singleShot(kBarLingerMs, this, [this] {
                    if (!isRecording() && m_bar != nullptr) {
                        m_bar->hide();
                    }
                });
            });
    m_recorder->start(helperPath(QStringLiteral("daylayer-recorder")), arguments);
    if (!m_recorder->waitForStarted()) {
        setStatus(tr("Could not start daylayer-recorder."));
    } else {
        setStatus({});
    }
    emit recordingChanged();
    showBar();
}

void CaptureController::chooseImage(int screen) {
    // shortcut: no file-type filter (the portal wants a(sa(us)) marshalling); a file that is not
    // an image simply does not show. Add the filter when the chooser is reused elsewhere.
    auto* request = platform::PortalRequest::call(
        QStringLiteral("org.freedesktop.portal.FileChooser"), QStringLiteral("OpenFile"),
        {QString(), tr("Add image"), QVariantMap()});
    connect(request, &platform::PortalRequest::finished, this,
            [this, screen](uint code, const QVariantMap& results) {
                const QStringList uris = results.value(QStringLiteral("uris")).toStringList();
                if (code == 0 && !uris.isEmpty()) {
                    emit imageChosen(screen, QUrl(uris.constFirst()));
                }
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

void CaptureController::stopRecording() {
    if (m_recorder != nullptr && m_recorder->state() != QProcess::NotRunning) {
        m_recorder->terminate(); // SIGTERM: the recorder finishes the file and exits.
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
        emit pausedChanged();
    }
}

void CaptureController::setInputArea(const QRectF& area) {
    if (m_bar != nullptr) {
        m_bar->setMask(area.isEmpty() ? QRegion() : QRegion(area.toAlignedRect()));
    }
}

void CaptureController::setStatus(const QString& status) {
    if (m_status != status) {
        m_status = status;
        emit statusChanged();
    }
}

void CaptureController::showBar() {
    if (m_bar == nullptr) {
        QQmlComponent component(&m_palette.engine(), "Daylayer", "RecordingBar");
        m_bar.reset(qobject_cast<QQuickWindow*>(component.createWithInitialProperties(
            {{QStringLiteral("controller"), QVariant::fromValue(this)}})));
        if (m_bar == nullptr) {
            qWarning("Recording bar failed: %s", qPrintable(component.errorString()));
            return;
        }
    }
    // A transparent window over the recorded screen's work area: GNOME ignores where a window
    // asks to be, so the toolbar is placed inside this one (see RecordingBar.qml). Maximized, not
    // full screen: GNOME 50 paints black behind full-screen windows, which hides the desktop.
    if (QScreen* screen = QGuiApplication::screens().value(m_recordScreenIndex)) {
        m_bar->setScreen(screen);
    }
    m_bar->showMaximized();
}

} // namespace daylayer::app
