// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/ai/tools/skill.h"

#include "core/ai/tools/tool.h"
#include "core/ai/tools/tool_files.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>

#include <algorithm>

namespace daylayer::core {

using namespace Qt::StringLiterals;

namespace {

constexpr qint64 kMaxFile = 200'000;
constexpr qsizetype kMaxDescription = 600;
constexpr qsizetype kMaxSkills = 200;

QString withoutQuotes(const QString& value) {
    const bool quoted = value.size() >= 2 && value.front() == value.back() &&
                        (value.front() == u'"' || value.front() == u'\'');
    return quoted ? value.sliced(1, value.size() - 2) : value;
}

} // namespace

Skill parseSkill(const QString& text, const QString& folder) {
    Skill skill{.name = {}, .description = {}, .folder = folder};
    const QStringList lines = text.split(u'\n');
    if (lines.constFirst().trimmed() == u"---") {
        QString key;
        for (qsizetype i = 1; i < lines.size() && lines.at(i).trimmed() != u"---"; ++i) {
            const QString& line = lines.at(i);
            QString value = line.trimmed();
            // Indented lines go on with the value above, as after "description: >".
            if (!line.startsWith(u' ') && !line.startsWith(u'\t')) {
                key = line.section(u':', 0, 0).trimmed();
                value = withoutQuotes(line.section(u':', 1).trimmed());
                if (value.startsWith(u'>') || value.startsWith(u'|')) {
                    value.clear();
                }
            }
            if (key == u"name") {
                skill.name += value;
            } else if (key == u"description" && !value.isEmpty()) {
                skill.description += (skill.description.isEmpty() ? u""_s : u" "_s) + value;
            }
        }
    }
    skill.name = shortName(skill.name.isEmpty() ? QFileInfo(folder).fileName() : skill.name);
    skill.description = skill.description.left(kMaxDescription);
    return skill;
}

QList<Skill> skillsIn(const QStringList& folders) {
    QList<Skill> result;
    for (const QString& root : folders) {
        const QFileInfoList entries =
            QDir(root).entryInfoList(QDir::Dirs | QDir::NoDotAndDotDot, QDir::Name);
        for (const QFileInfo& entry : entries) {
            const QString folder = entry.canonicalFilePath();
            const QString text = skillText({.name = {}, .description = {}, .folder = folder}, {});
            if (text.isEmpty() || result.size() >= kMaxSkills) {
                continue;
            }
            const Skill skill = parseSkill(text, folder);
            if (std::ranges::find(result, skill.name, &Skill::name) == result.end()) {
                result.append(skill);
            }
        }
    }
    std::ranges::sort(result, {}, &Skill::name);
    return result;
}

QString skillText(const Skill& skill, const QString& file) {
    if (skill.folder.isEmpty()) {
        return {};
    }
    const auto read = readAllowed(skill.folder + u'/' + (file.isEmpty() ? u"SKILL.md"_s : file),
                                  {skill.folder}, kMaxFile);
    return read ? QString::fromUtf8(read->data) : QString();
}

} // namespace daylayer::core
