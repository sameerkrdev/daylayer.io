// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "core/system/proc.h"

#include <QElapsedTimer>
#include <QList>
#include <QObject>
#include <QString>

#include <optional>

namespace daylayer::app {

// The numbers of this computer now (SYS-090), from /proc and /sys, without root. It has no timer:
// it reads when it is asked, and gives the same again when asked twice within a second, since
// rates need some time between two readings.
class Readings : public QObject {
    Q_OBJECT

public:
    struct Rate {
        QString name;
        double in = 0; // Bytes in a second.
        double out = 0;
    };
    struct Sensor {
        QString name;
        QString value;
    };
    struct Now {
        double processor = 0; // 0 to 1, as every share here.
        QList<double> cores;
        std::optional<double> temperature; // Of the processor, °C.
        core::Memory memory;
        QList<Rate> disks;
        QList<Rate> networks;
        Rate disk;    // All together.
        Rate network; // Without bridges and tunnels, which count the same bytes again.
        // Only after read(true).
        QList<double> clocks; // Of each core, MHz.
        std::optional<double> pressure;
        QList<core::Battery> batteries;
        QList<Sensor> sensors;
        QList<core::Graphics> graphics;
        QString load;
        qint64 uptime = 0;
    };

    using QObject::QObject;

    // `all` also reads what only the monitor's window shows.
    const Now& read(bool all);
    [[nodiscard]] const Now& now() const { return m_now; }
    // Asks NVIDIA's own program, which keeps the card awake: only while its page is open.
    void readNvidia();
    // Seconds since the computer started.
    [[nodiscard]] static qint64 uptime();
    // "4.2 MB".
    [[nodiscard]] static QString sizeText(double bytes);
    // A text file of the kernel; empty when it cannot be read.
    [[nodiscard]] static QByteArray fileText(const QString& path);

signals:
    void nvidiaRead();

private:
    void readDetails();
    [[nodiscard]] std::optional<double> processorTemperature();
    [[nodiscard]] QList<core::Graphics> readGraphics() const;

    Now m_now;
    QElapsedTimer m_age;     // Of m_now.
    QElapsedTimer m_details; // Of the part for the window.
    QList<core::CpuTimes> m_times;
    QList<core::Counts> m_disks;
    QList<core::Counts> m_networks;
    QString m_temperature; // The file with it.
    bool m_looked = false; // For that file.
    QList<core::Graphics> m_nvidia;
    bool m_asking = false;
};

} // namespace daylayer::app
