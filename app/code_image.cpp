// SPDX-License-Identifier: GPL-3.0-or-later
#include "code_image.h"

#include <QAbstractTextDocumentLayout>
#include <QFontDatabase>
#include <QFontMetricsF>
#include <QPainter>
#include <QTextBlock>
#include <QTextDocument>

#include <KSyntaxHighlighting/Definition>
#include <KSyntaxHighlighting/Repository>
#include <KSyntaxHighlighting/SyntaxHighlighter>
#include <KSyntaxHighlighting/Theme>
#include <algorithm>
#include <cmath>

namespace daylayer::app {

namespace {

using KSyntaxHighlighting::Theme;

constexpr qreal kScale = 2; // Image pixels per screen pixel.
constexpr int kCodePixels = 15;
constexpr int kTitlePixels = 13;
constexpr qreal kPad = 24;
constexpr qreal kBar = 44; // Title bar height.
constexpr qreal kDot = 6;  // Title bar dot radius.
constexpr qreal kDotGap = 8;
constexpr qreal kGutterGap = 20; // Between line numbers and code.
constexpr qreal kMinWidth = 360;
constexpr int kTabWidth = 4;

QColor colorOf(QRgb rgba) {
    return QColor::fromRgba(rgba);
}

} // namespace

QVariantList codeThemes(KSyntaxHighlighting::Repository& repository) {
    QVariantList result;
    for (const char* name : {"GitHub Light", "Solarized Light", "Catppuccin Latte", "GitHub Dark",
                             "Dracula", "Nord"}) {
        const Theme theme = repository.theme(QString::fromLatin1(name));
        if (!theme.isValid()) {
            continue;
        }
        const QColor background =
            colorOf(theme.editorColor(Theme::EditorColorRole::BackgroundColor));
        result.append(QVariantMap{{QStringLiteral("name"), theme.name()},
                                  {QStringLiteral("background"), background.name()},
                                  {QStringLiteral("dark"), background.lightnessF() < 0.5}});
    }
    return result;
}

QStringList codeLanguages() {
    return {QStringLiteral("Plain text"), QStringLiteral("Bash"), QStringLiteral("C"),
            QStringLiteral("C++"),        QStringLiteral("C#"),   QStringLiteral("CSS"),
            QStringLiteral("Go"),         QStringLiteral("HTML"), QStringLiteral("Java"),
            QStringLiteral("JavaScript"), QStringLiteral("JSON"), QStringLiteral("Python"),
            QStringLiteral("Rust"),       QStringLiteral("SQL"),  QStringLiteral("TypeScript"),
            QStringLiteral("YAML")};
}

QImage renderCode(KSyntaxHighlighting::Repository& repository, const QString& code,
                  const QString& language, const QString& themeName, const QString& title) {
    const Theme theme = repository.theme(themeName);
    const QColor background = colorOf(theme.editorColor(Theme::EditorColorRole::BackgroundColor));
    const QColor muted = colorOf(theme.editorColor(Theme::EditorColorRole::LineNumbers));

    QFont font = QFontDatabase::systemFont(QFontDatabase::FixedFont);
    font.setPixelSize(static_cast<int>(kCodePixels * kScale));
    const QFontMetricsF metrics(font);
    QTextDocument document;
    document.setDefaultFont(font);
    document.setDocumentMargin(0);
    QTextOption option;
    option.setWrapMode(QTextOption::NoWrap);
    option.setTabStopDistance(kTabWidth * metrics.horizontalAdvance(u' '));
    document.setDefaultTextOption(option);
    QString text = code;
    while (text.endsWith(u'\n')) {
        text.chop(1);
    }
    document.setPlainText(text);
    // An unknown name (such as "Plain text") gives an invalid definition: no colours.
    KSyntaxHighlighting::SyntaxHighlighter highlighter(&document);
    highlighter.setTheme(theme);
    highlighter.setDefinition(repository.definitionForName(language));
    highlighter.rehighlight();

    const qreal pad = kPad * kScale;
    const qreal bar = kBar * kScale;
    const qreal gutter =
        metrics.horizontalAdvance(QString::number(document.blockCount())) + (kGutterGap * kScale);
    const QSizeF codeSize = document.size();
    const qreal width = std::max(kMinWidth * kScale, (2 * pad) + gutter + codeSize.width());
    const qreal height = bar + codeSize.height() + pad;
    QImage image(static_cast<int>(std::ceil(width)), static_cast<int>(std::ceil(height)),
                 QImage::Format_ARGB32_Premultiplied);
    image.fill(background);

    QPainter painter(&image);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setRenderHint(QPainter::TextAntialiasing);
    // Title bar: three dots and the title.
    painter.setPen(Qt::NoPen);
    QColor dot = muted;
    dot.setAlphaF(0.6F);
    painter.setBrush(dot);
    for (int i = 0; i < 3; ++i) {
        const qreal radius = kDot * kScale;
        painter.drawEllipse(
            QPointF(pad + radius + (i * ((2 * radius) + (kDotGap * kScale))), bar / 2), radius,
            radius);
    }
    if (!title.isEmpty()) {
        QFont titleFont = QFontDatabase::systemFont(QFontDatabase::GeneralFont);
        titleFont.setPixelSize(static_cast<int>(kTitlePixels * kScale));
        painter.setFont(titleFont);
        painter.setPen(muted);
        const qreal side = pad + (8 * kDot * kScale);
        painter.drawText(
            QRectF(side, 0, width - (2 * side), bar), Qt::AlignCenter,
            QFontMetricsF(titleFont).elidedText(title, Qt::ElideRight, width - (2 * side)));
    }
    // Line numbers.
    painter.setFont(font);
    painter.setPen(muted);
    QAbstractTextDocumentLayout* layout = document.documentLayout();
    int number = 1;
    for (QTextBlock block = document.begin(); block.isValid(); block = block.next(), ++number) {
        const QRectF line = layout->blockBoundingRect(block);
        painter.drawText(
            QRectF(pad, bar + line.top(), gutter - (kGutterGap * kScale), metrics.height()),
            Qt::AlignRight | Qt::AlignTop, QString::number(number));
    }
    // Code.
    painter.translate(pad + gutter, bar);
    QAbstractTextDocumentLayout::PaintContext context;
    context.palette.setColor(QPalette::Text, colorOf(theme.textColor(Theme::TextStyle::Normal)));
    layout->draw(&painter, context);
    return image;
}

} // namespace daylayer::app
