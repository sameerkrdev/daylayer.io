// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QColor>
#include <QQuickTextDocument>
#include <QSyntaxHighlighter>
#include <QtQmlIntegration>

namespace daylayer::app {

// Colours the placeholders in a text box while a snippet or quick link is written (CLP-060): ones
// that will be filled in, and ones with a mistake, which are underlined as well.
class PlaceholderHighlighter : public QSyntaxHighlighter {
    Q_OBJECT
    QML_ELEMENT
    // A TextEdit's textDocument.
    Q_PROPERTY(QQuickTextDocument* target READ target WRITE setTarget NOTIFY changed)
    // Whether a name in braces, such as {repo}, is a blank to fill in, as in a quick link.
    Q_PROPERTY(bool shorthand MEMBER m_shorthand NOTIFY changed)
    Q_PROPERTY(QColor valid MEMBER m_valid NOTIFY changed)
    Q_PROPERTY(QColor wrong MEMBER m_wrong NOTIFY changed)

public:
    explicit PlaceholderHighlighter(QObject* parent = nullptr);

    [[nodiscard]] QQuickTextDocument* target() const { return m_target; }
    void setTarget(QQuickTextDocument* target);

signals:
    void changed();

protected:
    // shortcut: line by line, so a placeholder broken over two lines gets no colour; go through
    // the whole text if people write such.
    void highlightBlock(const QString& text) override;

private:
    QQuickTextDocument* m_target = nullptr;
    bool m_shorthand = false;
    QColor m_valid;
    QColor m_wrong;
};

} // namespace daylayer::app
