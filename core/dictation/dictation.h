// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QByteArrayView>
#include <QList>
#include <QString>
#include <QStringList>

#include <cstdint>

// Dictation (AI-007, AI-026): what Whisper is asked, the models it needs, and tidying its answer.
namespace daylayer::core {

enum class SpeechProgram : std::uint8_t {
    WhisperCpp, // whisper-cli, of whisper.cpp
    Whisper,    // whisper, OpenAI's own in Python
};

// A model file, with where its makers publish it.
struct SpeechModel {
    QString id; // "base"
    SpeechProgram program = SpeechProgram::WhisperCpp;
    QString file; // Its name on this computer.
    QString url;
    qint64 size = 0;   // Bytes.
    QByteArray sha256; // In hexadecimal digits.
};
[[nodiscard]] const QList<SpeechModel>& speechModels();

struct Transcription {
    QString model;    // The model file's path.
    QString sound;    // The WAV file's path.
    QString folder;   // Where `whisper` may write its answer.
    QString language; // "en", or "auto".
    QString words;    // The user's vocabulary, one word or name per line.
};
// Arguments for the program. whisper-cli answers on its standard output; whisper writes a .txt file
// with the sound file's name into `folder`.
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

// How loud 16-bit samples are, from 0 (-60 dB or less) to 1.
[[nodiscard]] double soundLevel(QByteArrayView samples);

} // namespace daylayer::core
