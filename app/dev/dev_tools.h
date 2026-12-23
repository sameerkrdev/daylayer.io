// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "dev/containers.h"
#include "dev/databases.h"
#include "dev/web_requests.h"

#include <QObject>
#include <QPointer>
#include <QString>
#include <QVariantList>
#include <QtQmlIntegration>

#include <memory>

class QQmlEngine;
class QQuickWindow;

namespace daylayer::app {

// The window for developers: databases, web requests, Docker, Kubernetes and texts. What it needs
// is made when it opens and gone when it closes.
class DevTools : public QObject {
    Q_OBJECT
    QML_NAMED_ELEMENT(DevTools)
    QML_UNCREATABLE("Created in C++")
    // "data", "requests", "containers", "cluster" or "text".
    Q_PROPERTY(QString page READ page WRITE setPage NOTIFY pageChanged)
    Q_PROPERTY(daylayer::app::Databases* databases READ databases CONSTANT)
    Q_PROPERTY(daylayer::app::WebRequests* requests READ requests CONSTANT)
    Q_PROPERTY(daylayer::app::Containers* containers READ containers CONSTANT)
    Q_PROPERTY(daylayer::app::Containers* cluster READ cluster CONSTANT)
    Q_PROPERTY(QVariantList textTools READ textTools CONSTANT) // [{value, label}]

public:
    explicit DevTools(QQmlEngine& engine) : m_engine(engine) {}

    void open(const QString& page, const QString& activationToken);

    [[nodiscard]] QString page() const { return m_page; }
    void setPage(const QString& page);
    [[nodiscard]] Databases* databases() const { return m_parts->databases.get(); }
    [[nodiscard]] WebRequests* requests() const { return m_parts->requests.get(); }
    [[nodiscard]] Containers* containers() const { return m_parts->containers.get(); }
    [[nodiscard]] Containers* cluster() const { return m_parts->cluster.get(); }
    [[nodiscard]] static QVariantList textTools();

    Q_INVOKABLE [[nodiscard]] static QString changed(const QString& tool, const QString& text);
    // {problem, matches: [{text, at, groups}], replaced}; at most 500 matches.
    Q_INVOKABLE [[nodiscard]] static QVariantMap
    matches(const QString& pattern, const QString& text, bool anyCase, const QString& replacement);
    // [{kind: "same", "gone" or "new", text}]
    Q_INVOKABLE [[nodiscard]] static QVariantList compared(const QString& before,
                                                           const QString& after);
    Q_INVOKABLE static void copy(const QString& text);
    // JSON with its lines set out; the same text if it is none.
    Q_INVOKABLE [[nodiscard]] static QString tidied(const QString& text);

signals:
    void pageChanged();

private:
    struct Parts {
        std::unique_ptr<Databases> databases = std::make_unique<Databases>();
        std::unique_ptr<WebRequests> requests = std::make_unique<WebRequests>();
        std::unique_ptr<Containers> containers = std::make_unique<Containers>(false);
        std::unique_ptr<Containers> cluster = std::make_unique<Containers>(true);
    };

    QQmlEngine& m_engine;
    std::unique_ptr<Parts> m_parts;
    QPointer<QQuickWindow> m_window;
    QString m_page = QStringLiteral("data");
};

} // namespace daylayer::app
