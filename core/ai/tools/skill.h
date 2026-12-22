// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QList>
#include <QString>
#include <QStringList>

namespace daylayer::core {

// A folder with a SKILL.md: how to do something, for a model to read (AI-133). Only read.
struct Skill {
    QString name; // Letters, digits, "-" and "_"; the folder's name when the file gives no other.
    QString description;
    QString folder; // Without links.
};

// Its name and description, from the lines between two "---" at the top.
[[nodiscard]] Skill parseSkill(const QString& text, const QString& folder);
// The skills in these folders, one level deep, by name. The first of two with the same name
// counts.
[[nodiscard]] QList<Skill> skillsIn(const QStringList& folders);
// A file of the skill, "SKILL.md" if `file` is empty; nothing for one outside its folder.
[[nodiscard]] QString skillText(const Skill& skill, const QString& file);

} // namespace daylayer::core
