// SPDX-License-Identifier: GPL-3.0-or-later
#include "year_store.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>

#include <algorithm>

namespace daylayer::core {

using namespace Qt::StringLiterals;

namespace {

QJsonObject read(const QString& path) {
    QFile file(path);
    return file.open(QIODevice::ReadOnly) ? QJsonDocument::fromJson(file.readAll()).object()
                                          : QJsonObject();
}

void add(QJsonObject& object, const QString& key, int amount) {
    object.insert(key, object.value(key).toInt() + amount);
}

} // namespace

template <typename Change> void YearStore::change(QDate day, const Change& apply) const {
    QJsonObject all = read(m_path);
    const QString key = QString::number(day.year());
    QJsonObject year = all.value(key).toObject();
    apply(year);
    all.insert(key, year);
    QSaveFile file(m_path);
    if (QDir().mkpath(QFileInfo(m_path).path()) && file.open(QIODevice::WriteOnly)) {
        file.setPermissions(QFile::ReadOwner | QFile::WriteOwner);
        file.write(QJsonDocument(all).toJson(QJsonDocument::Compact));
        file.commit();
    }
}

void YearStore::opened(QDate day) const {
    change(day, [day](QJsonObject& year) {
        add(year, u"opened"_s, 1);
        const QString today = day.toString(Qt::ISODate);
        if (year.value(u"lastDay"_s).toString() != today) {
            year.insert(u"lastDay"_s, today);
            add(year, u"days"_s, 1);
        }
    });
}

void YearStore::used(const QString& id, const QString& title, QDate day) const {
    change(day, [&](QJsonObject& year) {
        QJsonObject used = year.value(u"used"_s).toObject();
        QJsonObject one = used.value(id).toObject();
        one.insert(u"title"_s, title);
        add(one, u"count"_s, 1);
        used.insert(id, one);
        year.insert(u"used"_s, used);
    });
}

void YearStore::focused(int minutes, QDate day) const {
    change(day, [minutes](QJsonObject& year) {
        add(year, u"focusSessions"_s, 1);
        add(year, u"focusMinutes"_s, minutes);
    });
}

YearStore::Year YearStore::year(int number) const {
    const QJsonObject saved = read(m_path).value(QString::number(number)).toObject();
    Year year{.opened = saved.value(u"opened"_s).toInt(),
              .days = saved.value(u"days"_s).toInt(),
              .focusSessions = saved.value(u"focusSessions"_s).toInt(),
              .focusMinutes = saved.value(u"focusMinutes"_s).toInt(),
              .used = {}};
    const QJsonObject used = saved.value(u"used"_s).toObject();
    for (auto it = used.begin(); it != used.end(); ++it) {
        year.used.append({.id = it.key(),
                          .title = it.value()[u"title"].toString(),
                          .count = it.value()[u"count"].toInt()});
    }
    std::ranges::stable_sort(year.used, std::ranges::greater(), &Used::count);
    return year;
}

bool YearStore::clear() const {
    return !QFile::exists(m_path) || QFile::remove(m_path);
}

} // namespace daylayer::core
