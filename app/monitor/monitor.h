// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "core/system/proc.h"
#include "process_table.h"
#include "readings.h"

#include <QHash>
#include <QObject>
#include <QPointer>
#include <QTimer>
#include <QVariantList>
#include <QVariantMap>
#include <QtQmlIntegration>

class QQmlEngine;
class QQuickWindow;

namespace daylayer::app {

class Companion;

// The resource monitor (SYS-090 to SYS-109): its window, its numbers in GNOME's top bar, and the
// warnings. It reads only while its window is in sight, or the user has turned one of the other
// two on; otherwise it has no timer.
class Monitor : public QObject {
    Q_OBJECT
    QML_NAMED_ELEMENT(MonitorBackend)
    QML_UNCREATABLE("Created in C++")
    // Changes with each reading; name it in a binding that calls a function here.
    Q_PROPERTY(int reading READ reading NOTIFY read)
    // The page that is shown; it decides what is read.
    Q_PROPERTY(QString page READ page WRITE setPage NOTIFY pageChanged)
    // {processor, temperature, memory, swap, disk, network, graphics, load, uptime, clock, name}:
    // texts for people, and "...Part" from 0 to 1.
    Q_PROPERTY(QVariantMap now READ now NOTIFY read)
    Q_PROPERTY(QVariantList cores READ cores NOTIFY read)
    Q_PROPERTY(QVariantList memory READ memory NOTIFY read)
    Q_PROPERTY(QVariantList graphics READ graphics NOTIFY read)
    Q_PROPERTY(QVariantList disks READ disks NOTIFY read)
    Q_PROPERTY(QVariantList volumes READ volumes NOTIFY read)
    Q_PROPERTY(QVariantList networks READ networks NOTIFY read)
    Q_PROPERTY(QVariantList batteries READ batteries NOTIFY read)
    Q_PROPERTY(QVariantList sensors READ sensors NOTIFY read)
    Q_PROPERTY(daylayer::app::ProcessTable* processes READ processes CONSTANT)
    // Why the numbers are not in the top bar though they are on; empty when they are.
    Q_PROPERTY(QString barProblem READ barProblem NOTIFY barChanged)

public:
    Monitor(QQmlEngine& engine, Companion& companion);

    // Opens its window, or brings it to the front, on `page` if there is one.
    void open(const QString& page, const QString& activationToken);
    // Of the settings page.
    Q_INVOKABLE void show() { open({}, {}); }

    // The numbers, read now unless they are young; for the widgets.
    const Readings::Now& readNow();

    [[nodiscard]] int reading() const { return m_reading; }
    [[nodiscard]] QString page() const { return m_page; }
    void setPage(const QString& page);
    [[nodiscard]] QVariantMap now() const;
    [[nodiscard]] QVariantList cores() const;
    [[nodiscard]] QVariantList memory() const;
    [[nodiscard]] QVariantList graphics() const;
    [[nodiscard]] QVariantList disks() const;
    [[nodiscard]] static QVariantList volumes();
    [[nodiscard]] QVariantList networks() const;
    [[nodiscard]] QVariantList batteries() const;
    [[nodiscard]] QVariantList sensors() const;
    [[nodiscard]] ProcessTable* processes() { return &m_processes; }
    [[nodiscard]] QString barProblem() const { return m_barProblem; }

    // For a graph: "processor", "memory", "swap", "temperature", "graphics", "down", "up", "read"
    // or "write" of the last `minutes`, as `parts` numbers; -1 where nothing was recorded.
    Q_INVOKABLE [[nodiscard]] QList<double> history(const QString& name, int minutes,
                                                    int parts) const;
    // "4.2 MB/s" for the top of a graph of bytes.
    Q_INVOKABLE [[nodiscard]] static QString rateText(double bytes);

signals:
    void read();
    void pageChanged();
    void barChanged();

private slots:
    void onSettings();

private: // NOLINT(readability-redundant-access-specifiers)
    void tick();
    // How soon to read again; 0 for never.
    [[nodiscard]] int pace() const;
    void setPace();
    void record();
    void showInBar();
    void warn();
    [[nodiscard]] bool isInSight() const;
    [[nodiscard]] static bool isInBar();
    [[nodiscard]] static bool hasLimit();
    // [{icon, text, words}] for the top bar.
    [[nodiscard]] QJsonArray barReadings() const;

    QQmlEngine& m_engine;
    Companion& m_companion;
    Readings m_readings{this};
    ProcessTable m_processes{this};
    QTimer m_timer;
    QPointer<QQuickWindow> m_window;
    QHash<QString, core::History> m_history;
    QHash<QString, core::LimitWatch> m_limits;
    QString m_page = QStringLiteral("overview");
    QString m_shown; // In the top bar.
    QString m_barProblem;
    int m_reading = 0;
    int m_ticks = 0;
    bool m_barSeen = true; // Not behind a window that fills the screen.
};

} // namespace daylayer::app
