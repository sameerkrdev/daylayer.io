// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "tray_icon.h"

#include <QCoreApplication>
#include <QObject>
#include <QStringList>

#include <functional>
#include <map>
#include <memory>

namespace daylayer::app {

class Launcher;
struct Clip;

// The icons of single features in the panel (CMD-187), each with what one most often wants of it:
// the last copies, the recent notes, the computer's numbers, today's events and so on.
class BarIcons : public QObject {
    Q_OBJECT

public:
    using Run = std::function<void(const QString& id, const QString& token)>;

    // `run` runs a command or one of Daylayer's own shortcuts by its id.
    BarIcons(Launcher& launcher, Run run);

    // The ids of the features that can have one.
    [[nodiscard]] static QStringList features();
    // Shows those that are wanted now and hides the others. While the computer is kept awake
    // there is one for that too.
    void update();
    void updateAwake();

private:
    using Entry = TrayIcon::Entry;

    [[nodiscard]] QList<Entry> menuOf(const QString& feature);
    [[nodiscard]] QList<Entry> clipboard();
    [[nodiscard]] QList<Entry> notes();
    [[nodiscard]] QList<Entry> monitor();
    [[nodiscard]] QList<Entry> calendar();
    [[nodiscard]] QList<Entry> capture();
    [[nodiscard]] QList<Entry> look();
    [[nodiscard]] QList<Entry> focus();
    [[nodiscard]] QList<Entry> ai();
    [[nodiscard]] QList<Entry> widgets();
    // An entry that runs `id`.
    [[nodiscard]] Entry entry(const QString& title, const QString& id) const;
    void paste(const Clip& clip);

    Launcher& m_launcher;
    Run m_run;
    std::map<QString, std::unique_ptr<TrayIcon>> m_icons;
};

} // namespace daylayer::app
