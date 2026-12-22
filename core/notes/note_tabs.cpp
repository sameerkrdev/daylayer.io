// SPDX-License-Identifier: GPL-3.0-or-later
#include "note_tabs.h"

#include "note_kind.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <QUuid>

#include <algorithm>

namespace daylayer::core {

using namespace Qt::StringLiterals;

namespace {

constexpr qsizetype kMostClosed = 20;

QJsonObject jsonOf(const NoteTab& tab) {
    QJsonArray folds;
    for (const int line : tab.folds) {
        folds.append(line);
    }
    return {{u"file"_s, tab.file}, {u"folder"_s, tab.folder}, {u"ending"_s, tab.ending},
            {u"view"_s, tab.view}, {u"path"_s, tab.path},     {u"draft"_s, tab.draft},
            {u"hash"_s, tab.hash}, {u"cursor"_s, tab.cursor}, {u"folds"_s, folds}};
}

NoteTab tabOf(const QJsonObject& object) {
    NoteTab tab{.file = object.value(u"file"_s).toString(),
                .folder = object.value(u"folder"_s).toString(),
                .ending = object.value(u"ending"_s).toString(),
                .view = object.value(u"view"_s).toString(),
                .path = object.value(u"path"_s).toString(),
                .draft = object.value(u"draft"_s).toString(),
                .hash = object.value(u"hash"_s).toString(),
                .cursor = std::max(0, object.value(u"cursor"_s).toInt()),
                .folds = {}};
    if (!isNoteFile(u"new."_s + tab.ending)) {
        tab.ending = u"md"_s;
    }
    if (!isDraftName(tab.draft)) {
        tab.draft.clear();
    }
    const QJsonArray folds = object.value(u"folds"_s).toArray();
    for (const QJsonValue line : folds) {
        tab.folds.append(line.toInt());
    }
    return tab;
}

} // namespace

qsizetype NoteTabs::find(const NoteTab& tab) const {
    if (tab.isNew()) {
        return -1;
    }
    const auto same = std::ranges::find_if(
        m_all, [&tab](const NoteTab& one) { return one.file == tab.file && one.path == tab.path; });
    return same == m_all.end() ? -1 : same - m_all.begin();
}

void NoteTabs::choose(qsizetype at) {
    m_at = std::clamp<qsizetype>(at, 0, m_all.size() - 1);
}

void NoteTabs::add(const NoteTab& tab) {
    m_all.insert(++m_at, tab);
}

void NoteTabs::close(qsizetype at) {
    if (at < 0 || at >= m_all.size()) {
        return;
    }
    const NoteTab tab = m_all.takeAt(at);
    if (!tab.isNew()) {
        m_closed.removeAll(tab);
        m_closed.append(tab);
        m_closed.last().draft.clear(); // Saved or thrown away by now.
        m_closed.last().hash.clear();
        if (m_closed.size() > kMostClosed) {
            m_closed.removeFirst();
        }
    }
    if (m_all.isEmpty()) {
        m_all.append(NoteTab());
    }
    choose(at < m_at ? m_at - 1 : m_at);
}

void NoteTabs::move(qsizetype from, qsizetype to) {
    if (from < 0 || from >= m_all.size() || to < 0 || to >= m_all.size() || from == to) {
        return;
    }
    m_all.move(from, to);
    if (m_at == from) {
        m_at = to;
    } else if (from < m_at && to >= m_at) {
        --m_at;
    } else if (from > m_at && to <= m_at) {
        ++m_at;
    }
}

bool NoteTabs::reopen() {
    if (m_closed.isEmpty()) {
        return false;
    }
    const NoteTab tab = m_closed.takeLast();
    if (const qsizetype open = find(tab); open >= 0) {
        choose(open);
    } else {
        add(tab);
    }
    return true;
}

void NoteTabs::renamed(const QString& from, const QString& to) {
    for (QList<NoteTab>* tabs : {&m_all, &m_closed}) {
        for (NoteTab& tab : *tabs) {
            if (!from.isEmpty() && tab.file == from) {
                tab.file = to;
            }
        }
    }
}

QByteArray NoteTabs::toJson() const {
    QJsonArray tabs;
    for (const NoteTab& tab : m_all) {
        tabs.append(jsonOf(tab));
    }
    return QJsonDocument(QJsonObject{{u"tabs"_s, tabs}, {u"at"_s, m_at}})
        .toJson(QJsonDocument::Compact);
}

NoteTabs NoteTabs::fromJson(const QByteArray& json) {
    const QJsonObject object = QJsonDocument::fromJson(json).object();
    NoteTabs result;
    QList<NoteTab> tabs;
    const QJsonArray saved = object.value(u"tabs"_s).toArray();
    for (const QJsonValue tab : saved) {
        tabs.append(tabOf(tab.toObject()));
    }
    if (!tabs.isEmpty()) {
        result.m_all = tabs;
        result.choose(object.value(u"at"_s).toInteger());
    }
    return result;
}

bool isDraftName(const QString& name) {
    static const QRegularExpression pattern(u"^[0-9a-f-]{36}\\.txt$"_s);
    return pattern.match(name).hasMatch();
}

QString newDraftName() {
    return QUuid::createUuid().toString(QUuid::WithoutBraces) + u".txt"_s;
}

} // namespace daylayer::core
