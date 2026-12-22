// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QObject>
#include <QString>
#include <QStringList>
#include <QVariantMap>
#include <QtQmlIntegration>

namespace daylayer::app {

// Reading, checking and writing colour themes (core/theme/theme.h) for the themes page. The
// themes themselves are in qml/ThemeCatalog.qml.
class ThemeFiles : public QObject {
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON
    // The names of the colours, in the order the editor lists them.
    Q_PROPERTY(QStringList colorNames READ colorNames CONSTANT)

public:
    explicit ThemeFiles(QObject* parent = nullptr) : QObject(parent) {}

    [[nodiscard]] static QStringList colorNames();
    // {name, dark, colors}, or {error}.
    [[nodiscard]] Q_INVOKABLE static QVariantMap read(const QString& json);
    [[nodiscard]] Q_INVOKABLE static QString write(const QVariantMap& theme);
    // Pairs that are hard to read: [{front, back, ratio}]. `colors` has every colour.
    [[nodiscard]] Q_INVOKABLE static QVariantList problems(const QVariantMap& colors);
    // Writes a file into Downloads: {path}, or {error}.
    [[nodiscard]] Q_INVOKABLE static QVariantMap save(const QVariantMap& theme);
    // Opens the file chooser; chosen() follows with what read() says of the file.
    Q_INVOKABLE void choose();

signals:
    void chosen(const QVariantMap& theme);
};

} // namespace daylayer::app
