// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "core/ai/provider.h"

#include <QByteArray>
#include <QList>
#include <QString>
#include <QStringList>

namespace daylayer::core {

// A prompt of the user's (AI-050), with the placeholders of core/palette/snippet.h.
struct AiCommand {
    QString id;
    QString name;
    QString prompt;
    QString model;  // "provider/model"; empty for the one in Settings.
    QString output; // What becomes of the answer: "show", "copy" or "type".

    bool operator==(const AiCommand&) const = default;
};

// Instructions, and maybe a model, for chats started with it (AI-049).
struct AiPreset {
    QString id;
    QString name;
    QString instructions;
    QString model;

    bool operator==(const AiPreset&) const = default;
};

// The user's providers, AI commands, presets and what they said about themselves, in one private
// file. Never keys. Every change is saved at once.
class AiLibrary {
public:
    explicit AiLibrary(QString path);

    [[nodiscard]] const QList<AiProvider>& providers() const { return m_providers; }
    [[nodiscard]] const QList<AiCommand>& commands() const { return m_commands; }
    [[nodiscard]] const QList<AiPreset>& presets() const { return m_presets; }
    [[nodiscard]] const QString& profile() const { return m_profile; }
    [[nodiscard]] const QStringList& remembered() const { return m_remembered; }

    // Each replaces the entry with the same id, or adds one; without an id it gets a new one,
    // which is returned.
    QString setProvider(AiProvider provider);
    QString setCommand(AiCommand command);
    QString setPreset(AiPreset preset);
    // Removes the provider, command or preset that has this id.
    void remove(const QString& id);
    void setProfile(const QString& profile);
    void setRemembered(const QStringList& facts);

    // Commands and presets for another computer. Models are left out: they belong to this one's
    // providers, and a file from elsewhere must not choose where texts go.
    [[nodiscard]] QByteArray exported() const;
    // Adds those of a file: this format, or a list of {name or title, prompt or instructions}.
    // Says how many.
    qsizetype import(const QByteArray& data);

private:
    void load();
    void save() const;

    QString m_path;
    QList<AiProvider> m_providers;
    QList<AiCommand> m_commands;
    QList<AiPreset> m_presets;
    QString m_profile;
    QStringList m_remembered;
};

} // namespace daylayer::core
