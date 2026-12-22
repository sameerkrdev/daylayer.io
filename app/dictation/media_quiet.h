// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "core/dictation/quiet.h"

#include <QByteArray>
#include <QList>
#include <QObject>

#include <functional>
#include <utility>

namespace daylayer::app {

// Turns down what other apps play while the user dictates, and up again afterwards (AI-201), with
// PipeWire's pw-dump and WirePlumber's wpctl. What was turned down is written down first, so that
// it is put back even when Daylayer ended meanwhile.
class MediaQuiet : public QObject {
    Q_OBJECT

public:
    explicit MediaQuiet(QObject* parent = nullptr);

    void lower();
    void restore();

private:
    void look(const std::function<void(const QList<core::Stream>&)>& done);
    void setVolumes(const QList<std::pair<int, int>>& volumes);

    bool m_wanted = false;
    int m_setting = 0; // How many wpctl run.
};

// The sound at the start or the end of a dictation (AI-200); nothing without pw-play.
void playDictationSound(bool start);

} // namespace daylayer::app
