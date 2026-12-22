// SPDX-License-Identifier: GPL-3.0-or-later
#include "dictation/media_quiet.h"

#include "launcher/launch.h"
#include "program_job.h"

#include <QFile>
#include <QSettings>
#include <QStandardPaths>

#include <algorithm>
#include <chrono>

namespace daylayer::app {

using namespace Qt::StringLiterals;

namespace {

constexpr QLatin1StringView kKept("state/quietedForDictation");
constexpr int kShare = 20; // Percent of its volume: still there, and out of the way.
constexpr std::chrono::seconds kLimit{5};

QList<core::Quieted> kept() {
    return core::quietedIn(QSettings().value(kKept).toString());
}

void keep(const QList<core::Quieted>& list) {
    if (list.isEmpty()) {
        QSettings().remove(kKept);
    } else {
        QSettings().setValue(kKept, core::quietedText(list));
    }
}

} // namespace

MediaQuiet::MediaQuiet(QObject* parent) : QObject(parent) {
    restore(); // Daylayer may have ended during a dictation.
}

void MediaQuiet::look(const std::function<void(const QList<core::Stream>&)>& done) {
    runProgram({.command = {u"pw-dump"_s}, .input = {}, .limit = kLimit}, this,
               [done](const ProgramResult& result) {
                   if (result.ok) {
                       done(core::streamsOf(result.output));
                   }
               });
}

void MediaQuiet::lower() {
    if (std::exchange(m_wanted, true)) {
        return;
    }
    look([this](const QList<core::Stream>& streams) {
        if (!m_wanted) {
            return;
        }
        const QList<core::Quieted> old = kept();
        const QList<core::Quieted> list = core::quieted(streams, kShare, old);
        QList<core::Quieted> all = list;
        for (const core::Quieted& entry : old) { // Still to be put back from an earlier time.
            if (std::ranges::none_of(list, [&entry](const core::Quieted& other) {
                    return other.id == entry.id && other.app == entry.app;
                })) {
                all.append(entry);
            }
        }
        keep(all);
        QList<std::pair<int, int>> volumes;
        for (const core::Quieted& entry : list) {
            volumes.append({entry.id, entry.now});
        }
        setVolumes(volumes);
    });
}

void MediaQuiet::restore() {
    m_wanted = false;
    if (m_setting > 0 || kept().isEmpty()) {
        return; // setVolumes() comes back here when it is done.
    }
    look([this](const QList<core::Stream>& streams) {
        if (m_wanted) {
            return;
        }
        const core::Restored found = core::restored(kept(), streams);
        keep(found.left);
        setVolumes(found.volumes);
    });
}

void MediaQuiet::setVolumes(const QList<std::pair<int, int>>& volumes) {
    m_setting += static_cast<int>(volumes.size());
    for (const auto& [stream, percent] : volumes) {
        runProgram({.command = {u"wpctl"_s, u"set-volume"_s, QString::number(stream),
                                QString::number(percent) + u'%'},
                    .input = {},
                    .limit = kLimit},
                   this, [this](const ProgramResult&) {
                       if (--m_setting == 0 && !m_wanted) {
                           restore(); // The dictation was over before they were down.
                       }
                   });
    }
}

void playDictationSound(bool start) {
    const QString folder = QStandardPaths::writableLocation(QStandardPaths::RuntimeLocation);
    const QString path =
        folder + (start ? u"/daylayer-dictation-start.wav"_s : u"/daylayer-dictation-end.wav"_s);
    if (folder.isEmpty()) {
        return;
    }
    if (QFile file(path); !file.exists()) {
        if (!file.open(QIODevice::WriteOnly) || file.write(core::dictationSound(start)) < 0) {
            return;
        }
    }
    (void)launch::start({u"pw-play"_s, path});
}

} // namespace daylayer::app
