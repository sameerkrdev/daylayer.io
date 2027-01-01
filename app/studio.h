// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "vision/picture_reader.h"

#include <QElapsedTimer>
#include <QImage>
#include <QMutex>
#include <QObject>
#include <QPointer>
#include <QQuickImageProvider>
#include <QSize>
#include <QStringList>
#include <QVariantMap>
#include <QtQmlIntegration>

#include <KSyntaxHighlighting/Repository>
#include <memory>

class QQmlEngine;
class QQuickWindow;

namespace daylayer::app {

// Pictures for the image editor, as image://studio/<kind>/<serial>[/<scale>/<style>]:
//   picture  the picture being edited
//   pixel    the same, pixelated, for blur marks
//   frame    the picture on its background, without markup, at <scale>, for the preview;
//            <style> is the frame style as percent-encoded JSON (see composeFrame()).
// The serial changes with each picture and only defeats QML's image cache.
class StudioImages : public QQuickImageProvider {
public:
    StudioImages() : QQuickImageProvider(QQuickImageProvider::Image) {}
    QImage requestImage(const QString& id, QSize* size, const QSize& requestedSize) override;
    void set(const QImage& picture);

private:
    QMutex m_mutex;
    QImage m_picture;
    QImage m_pixelated;
};

// The picture placed on its frame (CAP-013 to CAP-016), `scale` times the picture's size. Style:
//   background  "none", "solid", "gradient" or "image"
//   colors      [first, second] for solid (first only) and gradient
//   angle       gradient direction in degrees, 0 = left to right, clockwise
//   image       local path of a background picture, drawn to cover the frame
//   padding     space around the picture, % of its longer side
//   radius      picture corner radius, in picture pixels
//   shadow      0 to 100
//   ratio       [width, height] of the frame, or [0, 0] for the padded picture's own shape
[[nodiscard]] QImage composeFrame(const QImage& picture, const QVariantMap& style, qreal scale);

// The image editor (CAP-003, CAP-013 to CAP-018, CAP-027, doc/modules/cap.md): a picture, markup
// on it with the shared MarkupCanvas, and a frame around it, copied or saved in one step. In code
// mode the picture is highlighted source code that the window edits (setCode()). The window is
// built when opened and unloaded when closed.
class Studio : public QObject {
    Q_OBJECT
    QML_NAMED_ELEMENT(StudioBackend)
    QML_UNCREATABLE("Created in C++")
    Q_PROPERTY(QSize pictureSize READ pictureSize NOTIFY pictureChanged)
    Q_PROPERTY(int serial READ serial NOTIFY pictureChanged)
    Q_PROPERTY(QString name READ name NOTIFY pictureChanged) // Of its file, if it came from one.
    // Image formats this Qt can write, of png, jpg and webp.
    Q_PROPERTY(QStringList formats READ formats CONSTANT)
    // The light and colours, as adjusted() takes them.
    Q_PROPERTY(QVariantMap adjustments READ adjustments NOTIFY pictureChanged)
    Q_PROPERTY(bool canUndo READ canUndo NOTIFY pictureChanged)
    Q_PROPERTY(bool canRedo READ canRedo NOTIFY pictureChanged)
    Q_PROPERTY(bool codeMode READ codeMode NOTIFY pictureChanged)
    // Code themes as {name, background, dark} and language names, for code mode.
    Q_PROPERTY(QVariantList codeThemes READ codeThemes CONSTANT)
    Q_PROPERTY(QStringList codeLanguages READ codeLanguages CONSTANT)

public:
    Studio(QQmlEngine& engine, QObject* parent = nullptr);
    ~Studio() override;
    Q_DISABLE_COPY_MOVE(Studio)

    // Shows the editor with `picture`. activationToken is an xdg-activation token, or empty.
    void open(const QImage& picture, const QString& activationToken, const QString& name = {});
    // Shows the editor in code mode (CAP-027); the window then sends the code with setCode().
    void openCode(const QString& activationToken);
    // Shows the picture in a file; asks for one when `path` is empty.
    void openPath(const QString& path);

    [[nodiscard]] QSize pictureSize() const { return m_picture.size(); }
    [[nodiscard]] int serial() const { return m_serial; }
    [[nodiscard]] QString name() const { return m_name; }
    [[nodiscard]] static QStringList formats();
    [[nodiscard]] QVariantMap adjustments() const { return m_adjustments; }
    [[nodiscard]] bool canUndo() const { return !m_undo.isEmpty(); }
    [[nodiscard]] bool canRedo() const { return !m_redo.isEmpty(); }
    [[nodiscard]] bool codeMode() const { return m_codeMode; }
    [[nodiscard]] QVariantList codeThemes();
    [[nodiscard]] static QStringList codeLanguages();

    // Code mode: makes `code`, highlighted as `language` in `theme` under `title`, the picture.
    Q_INVOKABLE void setCode(const QString& code, const QString& language, const QString& theme,
                             const QString& title);

    // Changes of the picture itself. `markup` is what the window needs to come back to: {marks,
    // history}. restored() gives it back after undoEdit() and redoEdit().
    // Other light and colours; `values` are added to those there are.
    Q_INVOKABLE void adjust(const QVariantMap& values, const QVariantMap& markup);
    // One change of edited(). The marks become a part of the picture. False if it cannot.
    Q_INVOKABLE bool edit(const QString& change, const QVariantMap& options,
                          const QVariantMap& markup);
    Q_INVOKABLE void undoEdit(const QVariantMap& markup);
    Q_INVOKABLE void redoEdit(const QVariantMap& markup);

    // Asks the desktop's file chooser for a picture and opens it.
    Q_INVOKABLE void openFile();
    // Where the picture sits in the frame for `style`: {width, height, x, y}, in picture pixels.
    [[nodiscard]] Q_INVOKABLE static QVariantMap layout(const QVariantMap& style,
                                                        const QSize& picture);
    // The picture's colour at (x, y) as "#rrggbb", for the colour picker.
    [[nodiscard]] Q_INVOKABLE QString colorAt(qreal x, qreal y) const;
    // File choosers for an image mark (imageChosen) and a background picture (backgroundChosen).
    Q_INVOKABLE void chooseImage();
    Q_INVOKABLE void chooseBackground();
    // The finished image: markup painted on the picture, then framed at full size. copy() puts it
    // on the clipboard; save() writes it to the screenshot folder as `format` and returns the
    // path, or an empty string on failure.
    Q_INVOKABLE bool copy(const QVariantMap& style, const QVariantList& marks);
    Q_INVOKABLE QString save(const QVariantMap& style, const QVariantList& marks,
                             const QString& format);

    // Copies the text in the picture, without the markup; failed() then says so.
    Q_INVOKABLE void readText();

signals:
    void restored(const QVariantMap& markup);
    void pictureChanged();
    // What readText() found, unless it is only text.
    void pictureRead(const Reading& reading);
    // The window was opened with a new picture or for new code: start a new markup.
    void opened();
    void imageChosen(const QUrl& url);
    void backgroundChosen(const QString& path);
    // A message to show in the window, such as that a file is not a picture.
    void failed(const QString& message);

private:
    struct Step {
        QImage picture;
        QVariantMap adjustments;
        QVariantMap markup;
    };
    void remember(const QVariantMap& markup);
    void swapStep(QList<Step>& from, QList<Step>& to, const QVariantMap& markup);
    void draw();
    [[nodiscard]] QImage marked(const QVariantList& marks) const;
    [[nodiscard]] QImage finished(const QVariantMap& style, const QVariantList& marks) const;
    void activate();
    void setPicture(const QImage& picture);
    void show(const QString& activationToken);
    KSyntaxHighlighting::Repository& repository();

    QQmlEngine& m_engine;
    StudioImages* m_images; // Owned by the engine.
    QPointer<QQuickWindow> m_window;
    QImage m_original; // Before the adjustments.
    QVariantMap m_adjustments;
    QImage m_picture; // As it is shown.
    QList<Step> m_undo;
    QList<Step> m_redo;
    QString m_lastAdjusted;
    QElapsedTimer m_sinceAdjusted;
    int m_serial = 0;
    QString m_name;
    bool m_codeMode = false;
    std::unique_ptr<KSyntaxHighlighting::Repository> m_repository; // Loaded on first use.
};

} // namespace daylayer::app
