// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QElapsedTimer>
#include <QObject>
#include <QPointer>
#include <QString>
#include <QTimer>

#include <cstdint>
#include <functional>

class QProcess;

namespace daylayer::app {

// Speech to text on this computer (AI-007, AI-026, ADR 0022): pw-record writes what the microphone
// hears to a file in memory (/run/user) that only the user can read, Whisper writes it down, simple
// rules tidy it, and the file is deleted. The recording ends by itself after 20 minutes. The owner
// shows the state (changed()) and does something with the text.
class Dictation : public QObject {
    Q_OBJECT

public:
    enum class State : std::uint8_t { Idle, Recording, Transcribing };
    using Use = std::function<void(const QString& text)>;
    // Where an AI model can rewrite what was dictated, such as in another style: it gets the
    // tidied text and calls `done` once with what to use, or with the text as it was if it fails.
    using Rewriter =
        std::function<void(const QString& text, const std::function<void(const QString&)>& done)>;

    explicit Dictation(QObject* parent = nullptr);
    ~Dictation() override;
    Q_DISABLE_COPY_MOVE(Dictation)

    // What keeps it from working: "pw-record", "whisper-cli", "tinyasr" or "model"; empty when
    // nothing does.
    [[nodiscard]] static QString missing();
    void setRewriter(const Rewriter& rewriter) { m_rewriter = rewriter; }

    // Listens; `use` gets the text in the end, unless it is cancelled or fails.
    void start(const Use& use);
    // Stops listening and writes it down.
    void finish();
    // Stops, and throws away what was heard.
    void cancel();

    [[nodiscard]] State state() const { return m_state; }
    [[nodiscard]] double level() const { return m_level; } // 0 to 1.
    // The words so far, while it listens and writes them down (AI-224); they may still change.
    [[nodiscard]] QString liveText() const { return m_liveText; }
    [[nodiscard]] int seconds() const;
    [[nodiscard]] int spokenSeconds() const { return m_spoken; } // Of the last recording.

signals:
    void changed();
    void failed(const QString& problem);

private:
    // Asks PipeWire which of the user's microphones are there, then records.
    void findMicrophone(const QStringList& wanted);
    void record(const QString& microphone);
    void listen();
    void measure(); // How loud the last tenth of a second was.
    void preview(); // Writes down what is new, for liveText().
    void transcribe();
    void written(const QString& text);
    // Back to idle, without the file.
    void end();
    void fail(const QString& problem);

    State m_state = State::Idle;
    Use m_use;
    Rewriter m_rewriter;
    QPointer<QProcess> m_process; // pw-record, then Whisper.
    QPointer<QProcess> m_live;    // Whisper, for liveText().
    QString m_liveText;
    QString m_settled;      // Whisper's words for what is before m_liveFrom.
    qint64 m_liveFrom = 0;  // In the file; only what follows is still looked at again.
    qint64 m_liveEnd = 0;   // The size of the file that liveText() was made from.
    double m_liveLevel = 0; // The loudest since then.
    QTimer m_listening;
    QElapsedTimer m_time;
    double m_level = 0;
    double m_loudest = 0;
    int m_spoken = 0;
    int m_run = 0; // Which dictation this is, for a rewriter that answers late.
};

} // namespace daylayer::app
