// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QByteArrayView>
#include <QList>
#include <QString>
#include <QStringList>

#include <cstdint>

// Dictation (AI-007, AI-026): what a speech program is asked, the models it needs, and tidying its
// answer. For another program, add it to SpeechProgram, its models to speechModels() and its
// arguments to speechArguments().
namespace daylayer::core {

enum class SpeechProgram : std::uint8_t {
    WhisperCpp, // whisper-cli, of whisper.cpp
    Whisper,    // whisper, OpenAI's own in Python
    TinyAsr,    // tinyasr, which runs Telegram's TinyASR models
};
// The name of its program.
[[nodiscard]] QString speechProgramName(SpeechProgram program);

// A model file, with where its makers publish it.
struct SpeechModel {
    QString id; // "base"
    SpeechProgram program = SpeechProgram::WhisperCpp;
    QString file; // Its name on this computer.
    QString url;
    qint64 size = 0;         // Bytes.
    QByteArray sha256;       // In hexadecimal digits.
    QStringList languages{}; // The only ones it knows, as speechLanguages(); empty for all.
};
[[nodiscard]] const QList<SpeechModel>& speechModels();
// What TinyASR finds speech with; all its models need it.
[[nodiscard]] const SpeechModel& speechFinder();
// The language to ask a model for, when the user has chosen `wanted` or "auto".
[[nodiscard]] QString speechLanguage(const SpeechModel& model, const QString& wanted);

struct Transcription {
    QString model;    // The model file's path.
    QString finder{}; // The path of speechFinder(), for tinyasr.
    QString sound;    // The WAV file's path.
    QString folder;   // Where `whisper` may write its answer.
    QString language; // "en", or "auto".
    QString words;    // The user's vocabulary, one word or name per line.
    // A quick look at up to 15 seconds, while the user still speaks; whisper-cli only.
    bool live = false;
    // Short lines with their times, as subtitles.srt in `folder` for a sound named subtitles.wav.
    // Not from tinyasr, which tells no times.
    bool subtitles = false;
};
// Arguments for the program. whisper-cli and tinyasr answer on their standard output; whisper
// writes a .txt file with the sound file's name into `folder`.
[[nodiscard]] QStringList speechArguments(SpeechProgram program, const Transcription& what);
// The languages to choose from, as Whisper's codes.
[[nodiscard]] QStringList speechLanguages();

// The vocabulary's words, without empty lines and repetitions.
[[nodiscard]] QStringList vocabulary(const QString& lines);
// The transcribed text by simple rules: one line of text, no notes such as "[Music]", no "um" and
// "uh" (by language, as "um" is a word in German), spaces and capitals put right, and the
// vocabulary's words as the user writes them.
[[nodiscard]] QString tidySpeech(const QString& text, const QString& language,
                                 const QStringList& words);
// Only on one line and without the notes, for those who want every word.
[[nodiscard]] QString plainSpeech(const QString& text);

// The line of `styles` for an app, without its name (AI-151). A line is "Slack: short and
// friendly"; the name is the app's, or its .desktop file's. Empty when there is none.
[[nodiscard]] QString dictationStyle(const QString& styles, const QString& app,
                                     const QString& appId);
struct Rewriting {
    bool strong = false;  // Otherwise only grammar and slips.
    QString instructions; // The user's own.
    QString style;        // For this app.
    QStringList words;    // The user's vocabulary.
};
// What an AI model is asked, to rewrite what was dictated (AI-150).
[[nodiscard]] QString rewritingPrompt(const Rewriting& how, const QString& text);
// The model's answer as text to use, or `text` as it was when the answer is empty or so long that
// it cannot be the same text.
[[nodiscard]] QString rewritten(const QString& answer, const QString& text);

// How loud 16-bit samples are, from 0 (-60 dB or less) to 1.
[[nodiscard]] double soundLevel(QByteArrayView samples);
// Where to cut a long piece of speech in two, in bytes: the middle of the quietest fifth of a
// second from `from` on, which is seldom inside a word.
[[nodiscard]] qsizetype quietSpot(QByteArrayView samples, qsizetype from);

} // namespace daylayer::core
