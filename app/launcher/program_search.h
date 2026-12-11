// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QObject>
#include <QPointer>
#include <QProcess>
#include <QStringList>
#include <QTimer>

namespace daylayer::app {

// Search with another program, such as GNOME's index of what is in files, while the user types.
class ProgramSearch : public QObject {
    Q_OBJECT

public:
    // `command` gets the query as its last argument and writes one result per line.
    explicit ProgramSearch(QStringList command);

    [[nodiscard]] bool isAvailable() const;
    // The lines found so far for `query`; found() tells when there are more.
    [[nodiscard]] QStringList search(const QString& query);

signals:
    void found();

private:
    void start();

    QStringList m_command;
    QTimer m_delay;
    QPointer<QProcess> m_process;
    QString m_query;
    QStringList m_lines;
};

} // namespace daylayer::app
