// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "dev/table_rows.h"

#include <QHash>
#include <QObject>
#include <QPointer>
#include <QProcess>
#include <QStringList>
#include <QStringListModel>
#include <QTimer>
#include <QtQmlIntegration>

namespace daylayer::app {

// What runs in Docker or in a Kubernetes cluster, through the programs docker and kubectl. It
// reads only in refresh(), which the window calls while it is in sight.
class Containers : public QObject {
    Q_OBJECT
    QML_NAMED_ELEMENT(Containers)
    QML_UNCREATABLE("Created in C++")
    Q_PROPERTY(bool cluster READ isCluster CONSTANT)
    // "containers", "images", "volumes" or "networks"; or a kind of kubectl, such as "pods".
    Q_PROPERTY(QString kind READ kind WRITE setKind NOTIFY placeChanged)
    Q_PROPERTY(QStringList contexts READ contexts NOTIFY placesChanged)
    Q_PROPERTY(QString context READ context WRITE setContext NOTIFY placeChanged)
    Q_PROPERTY(QStringList namespaces READ namespaces NOTIFY placesChanged)
    Q_PROPERTY(QString space READ space WRITE setSpace NOTIFY placeChanged) // Empty for all.
    Q_PROPERTY(daylayer::app::TableRows* rows READ rows CONSTANT)
    Q_PROPERTY(QString problem READ problem NOTIFY changed)
    Q_PROPERTY(bool busy READ busy NOTIFY changed)
    // What one of them says: its log, which goes on, or all about it.
    Q_PROPERTY(QAbstractItemModel* lines READ lines CONSTANT)
    Q_PROPERTY(QString linesTitle READ linesTitle NOTIFY linesChanged)
    Q_PROPERTY(bool following READ following NOTIFY linesChanged)

public:
    Containers(bool cluster, QObject* parent = nullptr);

    [[nodiscard]] bool isCluster() const { return m_cluster; }
    [[nodiscard]] QString kind() const { return m_kind; }
    void setKind(const QString& kind);
    [[nodiscard]] QStringList contexts() const { return m_contexts; }
    [[nodiscard]] QString context() const { return m_context; }
    void setContext(const QString& context);
    [[nodiscard]] QStringList namespaces() const { return m_namespaces; }
    [[nodiscard]] QString space() const { return m_space; }
    void setSpace(const QString& space);
    [[nodiscard]] TableRows* rows() { return &m_rows; }
    [[nodiscard]] QString problem() const { return m_problem; }
    [[nodiscard]] bool busy() const { return !m_reading.isNull(); }
    [[nodiscard]] QAbstractItemModel* lines() { return &m_lines; }
    [[nodiscard]] QString linesTitle() const { return m_linesTitle; }
    [[nodiscard]] bool following() const { return !m_follower.isNull(); }

    Q_INVOKABLE void refresh();
    // What can be done with that row: [{id, title, icon, asks}].
    Q_INVOKABLE [[nodiscard]] QVariantList actions(int row) const;
    Q_INVOKABLE void act(int row, const QString& action);
    Q_INVOKABLE void closeLines();
    Q_INVOKABLE void copyLines() const;

signals:
    void placeChanged();
    void placesChanged();
    void changed();
    void linesChanged();

private:
    void start(); // Reads the kind anew, from an empty table.
    void readPlaces();
    void readUse(); // Processor and memory of what runs; it takes Docker two seconds.
    void show(core::Table table);
    // The command with the context and the row's namespace.
    [[nodiscard]] QStringList command(const QStringList& arguments, const QString& space) const;
    void follow(const QString& title, const QStringList& command);
    void takeLines();

    bool m_cluster;
    QString m_kind;
    QStringList m_contexts;
    QString m_context;
    QStringList m_namespaces;
    QString m_space;
    TableRows m_rows;
    core::Table m_plain;               // Without the use.
    QHash<QString, QStringList> m_use; // {processor, memory} by name or namespace/name.
    QString m_problem;
    QPointer<QProcess> m_reading;
    QPointer<QProcess> m_readingUse;
    QPointer<QProcess> m_follower;
    QStringListModel m_lines;
    QString m_linesTitle;
    QByteArray m_waiting; // Of the log, not shown yet.
    QTimer m_soon;
};

} // namespace daylayer::app
