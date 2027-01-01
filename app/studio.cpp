// SPDX-License-Identifier: GPL-3.0-or-later
#include "studio.h"

#include "app_identity.h"
#include "code_image.h"
#include "core/capture/frame.h"
#include "markup_painter.h"
#include "output_files.h"
#include "picture_edit.h"
#include "platform/linux/portal.h"
#include "preferences.h"
#include "saved_pictures.h"

#include <QClipboard>
#include <QGuiApplication>
#include <QImageWriter>
#include <QJsonDocument>
#include <QLinearGradient>
#include <QPainter>
#include <QPainterPath>
#include <QQmlComponent>
#include <QQmlEngine>
#include <QQuickWindow>
#include <QUrl>

#include <KSyntaxHighlighting/Repository>
#include <algorithm>
#include <cmath>

namespace daylayer::app {

namespace {

constexpr qreal kMaxShadowBlur = 0.06;  // Share of the picture's longer side at shadow 100.
constexpr qreal kMaxShadowAlpha = 0.55; // Shadow darkness at shadow 100.
constexpr qreal kShadowDrop = 0.35;     // Downward offset, as a share of the blur.
constexpr int kJpegQuality = 92;

core::FrameLayout layoutOf(const QSize& picture, const QVariantMap& style) {
    const QVariantList ratio = style.value(QStringLiteral("ratio")).toList();
    return core::layoutFrame(
        picture.width(), picture.height(), style.value(QStringLiteral("padding")).toDouble(),
        ratio.size() == 2 ? ratio.at(0).toInt() : 0, ratio.size() == 2 ? ratio.at(1).toInt() : 0);
}

void paintBackground(QPainter& painter, const QRectF& area, const QVariantMap& style) {
    const QString kind = style.value(QStringLiteral("background")).toString();
    const QVariantList colors = style.value(QStringLiteral("colors")).toList();
    const QColor first(colors.value(0).toString());
    if (kind == u"solid") {
        painter.fillRect(area, first);
    } else if (kind == u"gradient") {
        // A line through the centre at `angle`, long enough to reach the corners.
        const qreal angle = style.value(QStringLiteral("angle")).toDouble() * M_PI / 180;
        const QPointF centre = area.center();
        const qreal reach = (std::abs(std::cos(angle)) * area.width() / 2) +
                            (std::abs(std::sin(angle)) * area.height() / 2);
        const QPointF along(std::cos(angle) * reach, std::sin(angle) * reach);
        QLinearGradient gradient(centre - along, centre + along);
        gradient.setColorAt(0, first);
        gradient.setColorAt(1, QColor(colors.value(1).toString()));
        painter.fillRect(area, gradient);
    } else if (kind == u"image") {
        const QImage image(style.value(QStringLiteral("image")).toString());
        if (!image.isNull()) {
            const QImage cover = image.scaled(area.size().toSize(), Qt::KeepAspectRatioByExpanding,
                                              Qt::SmoothTransformation);
            painter.drawImage(area.topLeft(),
                              cover.copy((cover.width() - static_cast<int>(area.width())) / 2,
                                         (cover.height() - static_cast<int>(area.height())) / 2,
                                         static_cast<int>(area.width()),
                                         static_cast<int>(area.height())));
        }
    }
}

// A soft shadow under `shape`: the shape drawn small and scaled back up, which blurs it.
void paintShadow(QPainter& painter, const QRectF& shape, qreal radius, qreal blur, qreal alpha) {
    if (blur < 1 || alpha <= 0) {
        return;
    }
    const qreal step = std::max(1.0, blur / 3);
    const QRectF bounds = shape.adjusted(-2 * blur, -2 * blur, 2 * blur, 2 * blur);
    QImage small(std::max(1, static_cast<int>(bounds.width() / step)),
                 std::max(1, static_cast<int>(bounds.height() / step)),
                 QImage::Format_ARGB32_Premultiplied);
    small.fill(Qt::transparent);
    {
        QPainter p(&small);
        p.setRenderHint(QPainter::Antialiasing);
        p.scale(1 / step, 1 / step);
        p.translate(-bounds.topLeft());
        p.setPen(Qt::NoPen);
        QColor colour(Qt::black);
        colour.setAlphaF(static_cast<float>(alpha));
        p.setBrush(colour);
        p.drawRoundedRect(shape, radius, radius);
    }
    // Two smooth scalings soften the edge more than one.
    const QImage half =
        small.scaled(small.size() / 2, Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
    painter.save();
    painter.setRenderHint(QPainter::SmoothPixmapTransform);
    painter.drawImage(
        bounds.translated(0, blur * kShadowDrop),
        half.isNull() ? small
                      : half.scaled(small.size(), Qt::IgnoreAspectRatio, Qt::SmoothTransformation));
    painter.restore();
}

QString extensionOf(const QString& format) {
    return format == u"jpg" ? QStringLiteral("jpg") : format;
}

} // namespace

QImage composeFrame(const QImage& picture, const QVariantMap& style, qreal scale) {
    const core::FrameLayout layout = layoutOf(picture.size(), style);
    if (layout.width <= 0 || scale <= 0) {
        return {};
    }
    QImage result(std::max(1, static_cast<int>(std::lround(layout.width * scale))),
                  std::max(1, static_cast<int>(std::lround(layout.height * scale))),
                  QImage::Format_ARGB32_Premultiplied);
    result.fill(Qt::transparent);
    QPainter painter(&result);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setRenderHint(QPainter::SmoothPixmapTransform);
    paintBackground(painter, QRectF(QPointF(0, 0), result.size()), style);

    const QRectF target(layout.picture.x * scale, layout.picture.y * scale,
                        layout.picture.width * scale, layout.picture.height * scale);
    const qreal radius = std::clamp(style.value(QStringLiteral("radius")).toDouble() * scale, 0.0,
                                    std::min(target.width(), target.height()) / 2);
    const qreal shadow = std::clamp(style.value(QStringLiteral("shadow")).toDouble(), 0.0, 100.0);
    paintShadow(painter, target, radius,
                std::max(target.width(), target.height()) * kMaxShadowBlur * shadow / 100,
                kMaxShadowAlpha * shadow / 100);

    QBrush brush(picture);
    brush.setTransform(QTransform::fromTranslate(target.x(), target.y()).scale(scale, scale));
    painter.setPen(Qt::NoPen);
    painter.setBrush(brush);
    painter.drawRoundedRect(target, radius, radius);
    return result;
}

QImage StudioImages::requestImage(const QString& id, QSize* size, const QSize& /*requested*/) {
    const QStringList parts = id.split(u'/');
    QImage image;
    {
        const QMutexLocker lock(&m_mutex);
        if (parts.value(0) == u"pixel") {
            image = m_pixelated;
        } else if (parts.value(0) == u"frame" && parts.size() >= 4) {
            const QByteArray json =
                QByteArray::fromPercentEncoding(parts.mid(3).join(u'/').toUtf8());
            image = composeFrame(m_picture, QJsonDocument::fromJson(json).toVariant().toMap(),
                                 parts.at(2).toDouble());
        } else {
            image = m_picture;
        }
    }
    if (size != nullptr) {
        *size = image.size();
    }
    return image;
}

void StudioImages::set(const QImage& picture) {
    QImage pixelatedPicture = picture.isNull() ? QImage() : pixelate(picture);
    const QMutexLocker lock(&m_mutex);
    m_picture = picture;
    m_pixelated = std::move(pixelatedPicture);
}

Studio::Studio(QQmlEngine& engine, QObject* parent)
    : QObject(parent), m_engine(engine), m_images(new StudioImages) {
    m_engine.addImageProvider(QStringLiteral("studio"), m_images); // The engine owns it.
}

Studio::~Studio() = default;

void Studio::open(const QImage& picture, const QString& activationToken, const QString& name) {
    if (picture.isNull()) {
        return;
    }
    m_codeMode = false;
    m_name = name;
    setPicture(picture);
    show(activationToken);
}

void Studio::openCode(const QString& activationToken) {
    m_codeMode = true;
    m_name.clear();
    setCode({}, {}, codeThemes().value(0).toMap().value(QStringLiteral("name")).toString(), {});
    show(activationToken);
}

KSyntaxHighlighting::Repository& Studio::repository() {
    if (m_repository == nullptr) {
        m_repository = std::make_unique<KSyntaxHighlighting::Repository>();
    }
    return *m_repository;
}

QVariantList Studio::codeThemes() {
    return app::codeThemes(repository());
}

QStringList Studio::codeLanguages() {
    return app::codeLanguages();
}

void Studio::setCode(const QString& code, const QString& language, const QString& theme,
                     const QString& title) {
    if (m_codeMode) {
        setPicture(renderCode(repository(), code, language, theme, title));
    }
}

void Studio::setPicture(const QImage& picture) {
    m_original = picture.convertToFormat(QImage::Format_ARGB32_Premultiplied);
    m_adjustments.clear();
    m_undo.clear();
    m_redo.clear();
    draw();
}

void Studio::draw() {
    m_picture =
        adjusted(m_original, m_adjustments).convertToFormat(QImage::Format_ARGB32_Premultiplied);
    m_images->set(m_picture);
    ++m_serial;
    emit pictureChanged();
}

void Studio::remember(const QVariantMap& markup) {
    constexpr qsizetype kMost = 20; // Each may have a whole picture.
    m_undo << Step{.picture = m_original, .adjustments = m_adjustments, .markup = markup};
    if (m_undo.size() > kMost) {
        m_undo.removeFirst();
    }
    m_redo.clear();
    m_lastAdjusted.clear();
}

void Studio::adjust(const QVariantMap& values, const QVariantMap& markup) {
    // A slider that is dragged is one step.
    constexpr int kTogetherMs = 900;
    const QString what = values.keys().join(u',');
    if (what != m_lastAdjusted || m_sinceAdjusted.elapsed() > kTogetherMs ||
        !markup.value(QStringLiteral("history")).toList().isEmpty()) {
        remember(markup);
        m_lastAdjusted = what;
    }
    m_sinceAdjusted.start();
    for (const auto& [key, value] : values.asKeyValueRange()) {
        if (value.toDouble() == 0) {
            m_adjustments.remove(key);
        } else {
            m_adjustments.insert(key, value);
        }
    }
    draw();
}

bool Studio::edit(const QString& change, const QVariantMap& options, const QVariantMap& markup) {
    const QVariantList marks = markup.value(QStringLiteral("marks")).toList();
    // What is picked by its colour is picked as it is seen.
    const bool seen = !marks.isEmpty() || change == u"clear";
    const QImage result = edited(seen ? marked(marks) : m_original, change, options);
    if (result.isNull()) {
        emit failed(tr("That is not possible with this picture."));
        return false;
    }
    remember(markup);
    m_original = result.convertToFormat(QImage::Format_ARGB32_Premultiplied);
    if (seen) {
        m_adjustments.clear();
    }
    draw();
    return true;
}

void Studio::swapStep(QList<Step>& from, QList<Step>& to, const QVariantMap& markup) {
    if (from.isEmpty()) {
        return;
    }
    to << Step{.picture = m_original, .adjustments = m_adjustments, .markup = markup};
    const Step step = from.takeLast();
    m_original = step.picture;
    m_adjustments = step.adjustments;
    m_lastAdjusted.clear();
    draw();
    emit restored(step.markup);
}

void Studio::undoEdit(const QVariantMap& markup) {
    swapStep(m_undo, m_redo, markup);
}

void Studio::redoEdit(const QVariantMap& markup) {
    swapStep(m_redo, m_undo, markup);
}

void Studio::show(const QString& activationToken) {
    if (!activationToken.isEmpty()) {
        qputenv("XDG_ACTIVATION_TOKEN", activationToken.toLatin1());
    }
    if (m_window == nullptr) {
        QQmlComponent component(&m_engine, "Daylayer", "StudioWindow");
        QObject* object = component.createWithInitialProperties(
            {{QStringLiteral("backend"), QVariant::fromValue(this)}});
        m_window = qobject_cast<QQuickWindow*>(object);
        if (m_window == nullptr) {
            qWarning().noquote() << "Could not load the image editor:" << component.errorString();
            delete object;
            return;
        }
        // Built on demand and unloaded on close, with the picture (doc/06-architecture.md).
        connect(m_window, &QQuickWindow::closing, this, [this] {
            m_window->deleteLater();
            m_original = {};
            m_picture = {};
            m_undo.clear();
            m_redo.clear();
            m_images->set({});
            m_repository.reset();
        });
    }
    emit opened();
    activate();
}

void Studio::activate() {
    if (m_window != nullptr) {
        const AppIdentity identity(QStringLiteral("ImageEditor"));
        m_window->show();
        m_window->raise();
        m_window->requestActivate();
    }
}

QStringList Studio::formats() {
    const QList<QByteArray> writable = QImageWriter::supportedImageFormats();
    QStringList result;
    for (const char* format : {"png", "jpg", "webp"}) {
        if (writable.contains(format)) {
            result.append(QString::fromLatin1(format));
        }
    }
    return result;
}

void Studio::openFile() {
    platform::chooseFile(
        this, tr("Open an image"), false, [this](const QUrl& url) { openPath(url.toLocalFile()); },
        [this] { activate(); });
}

void Studio::openPath(const QString& path) {
    if (path.isEmpty()) {
        // The picture that is open stays.
        if (m_window != nullptr) {
            activate();
        } else {
            openFile();
        }
        return;
    }
    const QImage image(path);
    if (image.isNull()) {
        emit failed(tr("%1 is not a picture Daylayer can open.").arg(QFileInfo(path).fileName()));
        activate();
        return;
    }
    open(image, {}, QFileInfo(path).fileName());
}

QVariantMap Studio::layout(const QVariantMap& style, const QSize& picture) {
    const core::FrameLayout layout = layoutOf(picture, style);
    return {{QStringLiteral("width"), layout.width},
            {QStringLiteral("height"), layout.height},
            {QStringLiteral("x"), layout.picture.x},
            {QStringLiteral("y"), layout.picture.y}};
}

QString Studio::colorAt(qreal x, qreal y) const {
    if (m_picture.isNull()) {
        return {};
    }
    return m_picture
        .pixelColor(std::clamp(static_cast<int>(x), 0, m_picture.width() - 1),
                    std::clamp(static_cast<int>(y), 0, m_picture.height() - 1))
        .name();
}

void Studio::chooseImage() {
    platform::chooseFile(
        this, tr("Add image"), false, [this](const QUrl& url) { emit imageChosen(url); },
        [this] { activate(); });
}

void Studio::chooseBackground() {
    platform::chooseFile(
        this, tr("Choose a background picture"), false,
        [this](const QUrl& url) { emit backgroundChosen(url.toLocalFile()); },
        [this] { activate(); });
}

QImage Studio::marked(const QVariantList& marks) const {
    QImage image = m_picture;
    if (!marks.isEmpty()) {
        QPainter painter(&image);
        paintMarks(painter, marks, pixelate(m_picture), 1, 1);
    }
    return image;
}

QImage Studio::finished(const QVariantMap& style, const QVariantList& marks) const {
    return composeFrame(marked(marks), style, 1);
}

bool Studio::copy(const QVariantMap& style, const QVariantList& marks) {
    const QImage image = finished(style, marks);
    if (image.isNull()) {
        return false;
    }
    // Runs inside a button's click handler: GNOME accepts clipboard writes that follow input.
    QGuiApplication::clipboard()->setImage(image);
    return true;
}

void Studio::readText() {
    emit failed(tr("Reading the picture..."));
    readPicture(m_picture, this, [this, serial = m_serial](const Reading& reading) {
        if (serial != m_serial || m_window == nullptr) {
            return; // Another picture is open, or none.
        }
        if (reading.onlyText()) {
            QGuiApplication::clipboard()->setText(reading.text);
            emit failed(tr("Copied the text."));
            return;
        }
        emit failed({});
        emit pictureRead(reading);
    });
}

QString Studio::save(const QVariantMap& style, const QVariantList& marks, const QString& format) {
    QImage image = finished(style, marks);
    if (image.isNull() || !formats().contains(format)) {
        return {};
    }
    if (format == u"jpg") {
        // JPEG has no transparency: put a see-through frame on white.
        QImage opaque(image.size(), QImage::Format_RGB32);
        opaque.fill(Qt::white);
        QPainter(&opaque).drawImage(0, 0, image);
        image = opaque;
    }
    QString path = outputPath(preferences::screenshotFolder(), QStandardPaths::PicturesLocation,
                              QStringLiteral("Screenshots"), u'.' + extensionOf(format));
    QImageWriter writer(path, format.toLatin1());
    if (format == u"jpg") {
        writer.setQuality(kJpegQuality);
    }
    if (!writer.write(image)) {
        emit failed(tr("Could not save %1: %2").arg(path, writer.errorString()));
        return {};
    }
    saved_pictures::remember(path);
    return path;
}

} // namespace daylayer::app
