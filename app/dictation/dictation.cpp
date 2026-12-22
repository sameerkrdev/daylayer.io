// SPDX-License-Identifier: GPL-3.0-or-later
#include "dictation/dictation.h"

#include "core/desktop/streams.h"
#include "core/dictation/dictation.h"
#include "core/dictation/quiet.h"
#include "preferences.h"
#include "program_job.h"
#include "speech_models.h"

#include <QDir>
#include <QFile>
#include <QProcess>
#include <QStandardPaths>

#include <sys/prctl.h>

#include <algorithm>
#include <chrono>
#include <csignal>
#include <utility>

namespace daylayer::app {

using namespace Qt::StringLiterals;
using namespace std::chrono_literals;

namespace {

constexpr auto kLongest = 20min;
constexpr auto kLook = 100ms;     // Between looks at how loud it is.
constexpr auto kFindTime = 3s;    // For pw-dump.
constexpr auto kStopTime = 3s;    // For pw-record to finish the file.
constexpr auto kWritingTime = 1h; // For Whisper; a slow computer takes longer than the talk.
constexpr qint64 kHeader = 44;    // Of a WAV file.
constexpr qint64 kChunk = 16000 * 2 / 10; // Bytes of a tenth of a second.
constexpr double kSilence = 0.08;         // About -55 dB: the microphone is muted, or not there.
constexpr qint64 kMsPerSecond = 1000;

QString folder() {
    const QString runtime = QStandardPaths::writableLocation(QStandardPaths::RuntimeLocation);
    return (runtime.isEmpty() ? QDir::tempPath() : runtime) + u"/daylayer-dictation"_s;
}

QString soundFile() {
    return folder() + u"/speech.wav"_s;
}

} // namespace

Dictation::Dictation(QObject* parent) : QObject(parent) {
    QDir(folder()).removeRecursively(); // If Daylayer ended while it listened.
    m_listening.setInterval(kLook);
    connect(&m_listening, &QTimer::timeout, this, &Dictation::listen);
}

Dictation::~Dictation() {
    if (m_process != nullptr) {
        m_process->disconnect(this);
        delete m_process;
    }
    if (m_state != State::Idle) {
        QDir(folder()).removeRecursively();
    }
}

QString Dictation::missing() {
    if (QStandardPaths::findExecutable(u"pw-record"_s).isEmpty()) {
        return u"pw-record"_s;
    }
    const auto program = SpeechModels::found();
    if (!program) {
        return u"whisper-cli"_s;
    }
    return SpeechModels::pathOf(*program, preferences::dictationModel()).isEmpty() ? u"model"_s
                                                                                   : QString();
}

int Dictation::seconds() const {
    return m_state == State::Recording ? static_cast<int>(m_time.elapsed() / kMsPerSecond) : 0;
}

void Dictation::start(const Use& use) {
    if (m_state != State::Idle) {
        return;
    }
    QDir(folder()).removeRecursively();
    constexpr auto kOnlyUser =
        QFileDevice::ReadOwner | QFileDevice::WriteOwner | QFileDevice::ExeOwner;
    if (!QDir().mkdir(folder(), kOnlyUser)) {
        emit failed(tr("Could not make a private folder for the sound."));
        return;
    }
    m_use = use;
    m_state = State::Recording;
    m_level = 0;
    m_loudest = 0;
    ++m_run;
    m_time.start();
    const QStringList wanted = preferences::dictationMicrophones();
    if (wanted.size() > 1 && !QStandardPaths::findExecutable(u"pw-dump"_s).isEmpty()) {
        findMicrophone(wanted);
    } else {
        record(wanted.value(0));
    }
    emit changed();
}

void Dictation::findMicrophone(const QStringList& wanted) {
    m_process = runProgram(
        {.command = {u"pw-dump"_s}, .input = {}, .limit = kFindTime}, this,
        [this, wanted](const ProgramResult& result) {
            m_process.clear();
            if (m_state != State::Recording) {
                fail(tr("No words were heard.")); // Finished before it began.
                return;
            }
            // Without an answer the first one, as if it were the only one.
            record(result.ok ? core::firstMicrophone(wanted, core::soundSources(result.output))
                             : wanted.constFirst());
        });
}

void Dictation::record(const QString& microphone) {
    QStringList arguments{u"--rate"_s, u"16000"_s,    u"--channels"_s,
                          u"1"_s,      u"--format"_s, u"s16"_s};
    if (!microphone.isEmpty()) {
        arguments << u"--target"_s << microphone;
    }
    arguments << soundFile();

    auto* process = new QProcess(this);
    m_process = process;
    // It never goes on listening without Daylayer, which shows that it listens.
    process->setChildProcessModifier(
        [] { ::prctl(PR_SET_PDEATHSIG, SIGTERM); }); // NOLINT(cppcoreguidelines-pro-type-vararg)
    connect(process, &QProcess::finished, this, [this, process] {
        process->deleteLater();
        m_process.clear();
        if (m_state == State::Transcribing) {
            transcribe();
        } else {
            fail(tr("The microphone could not be used."));
        }
    });
    connect(process, &QProcess::errorOccurred, this, [this, process](QProcess::ProcessError error) {
        if (error == QProcess::FailedToStart) {
            process->deleteLater();
            m_process.clear();
            fail(tr("The microphone could not be used."));
        }
    });
    m_listening.start();
    process->start(u"pw-record"_s, arguments, QIODevice::ReadOnly);
}

void Dictation::measure() {
    QFile file(soundFile());
    if (file.open(QIODevice::ReadOnly) && file.size() > kHeader) {
        // Whole samples: the header and every sample have an even number of bytes.
        const qint64 end = file.size() - (file.size() % 2);
        file.seek(std::max(kHeader, end - kChunk));
        m_level = core::soundLevel(file.read(kChunk));
        m_loudest = std::max(m_loudest, m_level);
    }
}

void Dictation::listen() {
    measure();
    if (m_time.durationElapsed() >= kLongest) {
        finish();
        return;
    }
    emit changed();
}

void Dictation::finish() {
    if (m_state != State::Recording || m_process == nullptr) {
        return;
    }
    m_listening.stop();
    m_spoken = seconds();
    m_state = State::Transcribing;
    measure(); // The end of it; all there is of a very short one.
    m_process->terminate();
    QTimer::singleShot(kStopTime, m_process, &QProcess::kill);
    emit changed();
}

void Dictation::transcribe() {
    const auto program = SpeechModels::found();
    QString model;
    if (program) {
        model = SpeechModels::pathOf(*program, preferences::dictationModel());
    }
    if (!program || model.isEmpty()) {
        fail(tr("Whisper or its model is gone. See Dictation in Daylayer's settings."));
        return;
    }
    if (m_loudest < kSilence) {
        fail(tr("Nothing was heard. Is the microphone muted?"));
        return;
    }
    const bool cpp = *program == core::SpeechProgram::WhisperCpp;
    const core::Transcription what{.model = model,
                                   .sound = soundFile(),
                                   .folder = folder(),
                                   .language = preferences::dictationLanguage(),
                                   .words = preferences::dictationVocabulary()};
    m_process =
        runProgram({.command = QStringList{cpp ? u"whisper-cli"_s : u"whisper"_s} +
                               core::speechArguments(*program, what),
                    .input = {},
                    .limit = kWritingTime},
                   this, [this, cpp](const ProgramResult& result) {
                       m_process.clear();
                       QByteArray text = result.output;
                       if (!cpp) {
                           QFile file(folder() + u"/speech.txt"_s);
                           text = file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
                       }
                       QDir(folder()).removeRecursively(); // The sound is not needed any more.
                       if (!result.ok) {
                           fail(tr("Whisper could not write it down."));
                           return;
                       }
                       written(QString::fromUtf8(text));
                   });
}

void Dictation::written(const QString& text) {
    const QString tidied =
        preferences::dictationTidy()
            ? core::tidySpeech(text, preferences::dictationLanguage(),
                               core::vocabulary(preferences::dictationVocabulary()))
            : core::plainSpeech(text);
    if (tidied.isEmpty()) {
        fail(tr("No words were heard."));
        return;
    }
    const auto use = [this, run = m_run](const QString& result) {
        if (run != m_run || m_state != State::Transcribing) {
            return; // Cancelled meanwhile.
        }
        const Use taker = std::exchange(m_use, {});
        end();
        taker(result);
    };
    if (m_rewriter) {
        m_rewriter(tidied, use);
    } else {
        use(tidied);
    }
}

void Dictation::cancel() {
    if (m_state != State::Idle) {
        end();
    }
}

void Dictation::end() {
    m_listening.stop();
    if (QProcess* process = m_process; process != nullptr) {
        m_process.clear();
        process->disconnect(this);
        process->kill();
        process->deleteLater();
    }
    QDir(folder()).removeRecursively();
    m_state = State::Idle;
    m_level = 0;
    emit changed();
}

void Dictation::fail(const QString& problem) {
    end();
    emit failed(problem);
}

} // namespace daylayer::app
