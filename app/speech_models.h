// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "core/dictation/dictation.h"

#include <QCryptographicHash>
#include <QFile>
#include <QNetworkAccessManager>
#include <QObject>
#include <QPointer>
#include <QString>
#include <QVariantList>
#include <QtQmlIntegration>

#include <optional>

class QNetworkReply;

namespace daylayer::app {

// The speech models on this computer, for every program that can use one, and getting one (AI-017).
// A model is downloaded only when the user presses the button that says how large it is, from where
// its makers publish it, and is used only when its checksum is right.
class SpeechModels : public QObject {
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON
    // The program of the chosen model if it is there, or else any: "whisper-cli", "whisper" or
    // "tinyasr"; empty when there is none.
    Q_PROPERTY(QString program READ program NOTIFY changed)
    // [{id, program, runs: whether its program is there, size (text), there, own, languages}].
    // Those of OpenAI's `whisper` only without whisper-cli, which has the same ones.
    Q_PROPERTY(QVariantList models READ models NOTIFY changed)
    Q_PROPERTY(QString downloading READ downloading NOTIFY changed) // A model's id.
    Q_PROPERTY(double progress READ progress NOTIFY progressChanged)
    Q_PROPERTY(QString problem READ problem NOTIFY changed)

public:
    explicit SpeechModels(QObject* parent = nullptr);
    ~SpeechModels() override;
    Q_DISABLE_COPY_MOVE(SpeechModels)

    struct Choice {
        core::SpeechModel model;
        QString path;      // Empty when the file is not on this computer.
        QString finder;    // For TinyASR.
        bool runs = false; // Its program is there.
        [[nodiscard]] bool ready() const { return runs && !path.isEmpty(); }
    };
    // What the user chose in the settings: a model's id, or the path of a file for whisper-cli.
    [[nodiscard]] static Choice chosen();
    [[nodiscard]] static QString program();

    [[nodiscard]] static QVariantList models();
    [[nodiscard]] QString downloading() const { return m_model.id; }
    [[nodiscard]] double progress() const { return m_progress; }
    [[nodiscard]] QString problem() const { return m_problem; }

    Q_INVOKABLE void download(const QString& id);
    // Any other model file that whisper-cli can read.
    Q_INVOKABLE void chooseFile();
    void downloadModel(const core::SpeechModel& model);
    Q_INVOKABLE void cancel();
    // Deletes a model that Daylayer downloaded.
    Q_INVOKABLE void remove(const QString& id);
    // Looks again for the program.
    Q_INVOKABLE void refresh() { emit changed(); }

signals:
    void changed();
    void progressChanged();
    void fileChosen(const QString& path);

private:
    void take();
    void end(const QString& problem);

    QNetworkAccessManager m_network;
    QPointer<QNetworkReply> m_reply;
    core::SpeechModel m_model; // Being downloaded.
    QFile m_part;
    QCryptographicHash m_hash{QCryptographicHash::Sha256};
    double m_progress = 0;
    QString m_problem;
};

} // namespace daylayer::app
