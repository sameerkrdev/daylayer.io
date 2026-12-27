// SPDX-License-Identifier: GPL-3.0-or-later
#include "palette_model.h"

#include "core/files/file_search.h"
#include "core/palette/fuzzy.h"
#include "core/palette/suggest_keys.h"
#include "launcher/preview.h"
#include "preferences.h"
#include "shortcut_owner.h"

#include <QClipboard>
#include <QDir>
#include <QFileInfo>
#include <QGuiApplication>
#include <QKeySequence>
#include <QRegularExpression>
#include <QSet>

#include <algorithm>
#include <optional>
#include <ranges>
#include <utility>

namespace daylayer::app {

using namespace Qt::StringLiterals;

namespace {

constexpr int kMaxRecent = 5;
constexpr std::size_t kMaxResults = 40;
constexpr int kAliasScore = 1000;
constexpr int kAliasStartScore = 120;

// How well the query fits one item, ignoring how much it is used.
int textScore(const QString& query, const PaletteItem& item, core::Match match) {
    int best = core::matchScore(query, item.title, match);
    const auto consider = [&](const QString& text, int percent) {
        best = std::max(best, core::matchScore(query, text, core::Match::Strict) * percent / 100);
    };
    consider(item.subtitle, 80);
    for (const QString& keyword : item.keywords) {
        consider(keyword, 70);
    }
    if (best == 0) {
        // Terms may be spread: "firefox private", "gnome sound".
        consider(item.title + u' ' + item.subtitle + u' ' + item.keywords.join(u' '), 50);
    }
    return best;
}

core::Match matchSetting() {
    const QString setting = preferences::paletteMatching();
    if (setting == u"exact") {
        return core::Match::Strict;
    }
    return setting == u"loose" ? core::Match::Loose : core::Match::Fuzzy;
}

QVariantList listed(const QList<PaletteField>& fields) {
    QVariantList list;
    for (const PaletteField& field : fields) {
        QVariantList choices;
        for (const auto& [label, value] : field.choices) {
            choices.append(QVariantMap{{u"label"_s, label}, {u"value"_s, value}});
        }
        list.append(QVariantMap{{u"name"_s, field.name},
                                {u"choices"_s, choices},
                                {u"secret"_s, field.secret},
                                {u"optional"_s, field.optional}});
    }
    return list;
}

QString favoritesHeading() {
    return PaletteModel::tr("Favourites");
}

} // namespace

PaletteModel::PaletteModel(core::PaletteStore& store, QObject* parent)
    : QAbstractListModel(parent), m_store(store) {}

int PaletteModel::rowCount(const QModelIndex& parent) const {
    return parent.isValid() ? 0 : static_cast<int>(m_rows.size());
}

QVariant PaletteModel::data(const QModelIndex& index, int role) const {
    if (!checkIndex(index, CheckIndexOption::IndexIsValid | CheckIndexOption::ParentIsInvalid)) {
        return {};
    }
    const Row& row = m_rows.at(static_cast<std::size_t>(index.row()));
    switch (role) {
    case Qt::DisplayRole:
    case kTitleRole:
        return row.item.title;
    case kSubtitleRole:
        return row.item.subtitle;
    case kKindRole:
        return row.item.kind;
    case kKeysRole:
        return app::keysOf(m_store, row.item.id);
    case kIconRole:
        return row.item.icon;
    case kSectionRole:
        return row.section;
    case kAliasRole:
        return m_store.alias(row.item.id);
    case kFieldsRole:
        return listed(row.item.fields);
    case kActionRole:
        return row.item.actions.isEmpty() ? QString() : row.item.actions.constFirst().title;
    default:
        return {};
    }
}

QHash<int, QByteArray> PaletteModel::roleNames() const {
    return {{kTitleRole, "title"},      {kSubtitleRole, "subtitle"}, {kKindRole, "kind"},
            {kIconRole, "icon"},        {kSectionRole, "section"},   {kAliasRole, "alias"},
            {kActionRole, "enterText"}, {kKeysRole, "keys"},         {kFieldsRole, "fields"}};
}

int PaletteModel::sectionStart(int row, int step) const {
    const auto count = static_cast<int>(m_rows.size());
    if (row < 0 || row >= count) {
        return row;
    }
    const auto sectionAt = [this](int i) { return m_rows.at(static_cast<std::size_t>(i)).section; };
    const auto startOf = [&sectionAt](int i) {
        while (i > 0 && sectionAt(i - 1) == sectionAt(i)) {
            --i;
        }
        return i;
    };
    if (step > 0) {
        int next = row;
        while (next < count && sectionAt(next) == sectionAt(row)) {
            ++next;
        }
        return next < count ? next : row;
    }
    // Up: to the start of this section, or from its start to the previous one's.
    const int start = startOf(row);
    if (start < row) {
        return start;
    }
    return start > 0 ? startOf(start - 1) : row;
}

QString PaletteModel::placeholder() const {
    return onPage() ? m_pages.back().page.placeholder
                    : tr("Search apps, files and commands, or type a calculation");
}

void PaletteModel::setQuery(const QString& query) {
    m_query = query;
    rebuild();
}

void PaletteModel::reset() {
    m_pages.clear();
    m_query.clear();
    rebuild();
    emit pageChanged();
    emit pageOpened();
}

void PaletteModel::refresh() {
    if (onPage() && m_pages.back().page.filtered) {
        m_pages.back().items = m_pages.back().page.items({});
    }
    rebuild();
}

void PaletteModel::pushPage(const PalettePage& page) {
    m_pages.push_back({.page = page,
                       .items = page.filtered ? page.items({}) : QList<PaletteItem>(),
                       .query = m_query});
    m_query.clear();
    rebuild();
    emit pageChanged();
    emit pageOpened();
}

void PaletteModel::popPage() {
    if (m_pages.empty()) {
        return;
    }
    m_pages.pop_back();
    m_query.clear();
    refresh(); // The page below may have changed meanwhile.
    emit pageChanged();
    emit pageOpened();
}

bool PaletteModel::hasPage(const QString& id) const {
    return std::ranges::any_of(m_pages, [&id](const OpenPage& open) { return open.page.id == id; });
}

bool PaletteModel::replacePage(const PalettePage& page) {
    const auto open = std::ranges::find_if(
        m_pages, [&page](const OpenPage& one) { return one.page.id == page.id; });
    if (open == m_pages.end()) {
        return false;
    }
    open->page = page;
    open->items = page.filtered ? page.items({}) : QList<PaletteItem>();
    if (&*open == &m_pages.back()) {
        rebuild();
        emit pageChanged();
    }
    return true;
}

QString PaletteModel::coverEvent(const QString& event, const QVariant& value) {
    // A copy: it may close the page.
    const auto happened = onPage() ? m_pages.back().page.onCover : nullptr;
    return happened ? happened(event, value) : QString();
}

void PaletteModel::setGroup(const QString& heading, const QList<PaletteItem>& items, Home home) {
    const auto it = std::ranges::find(m_groups, heading, &Group::heading);
    if (it != m_groups.end()) {
        it->items = items;
    } else {
        m_groups.push_back({.heading = heading, .items = items, .home = home});
    }
    rebuild();
}

void PaletteModel::addSource(const QString& heading, Place place, const Source& source) {
    m_sources.push_back({.heading = heading, .prefix = {}, .place = place, .source = source});
}

void PaletteModel::addPrefix(const QString& prefix, const QString& heading, const Source& source) {
    m_sources.push_back({.heading = heading, .prefix = prefix, .place = {}, .source = source});
}

void PaletteModel::rebuild() {
    m_match = matchSetting();
    beginResetModel();
    if (onPage()) {
        m_rows = pageRows();
    } else {
        m_rows = m_query.trimmed().isEmpty() ? homeRows() : resultRows();
    }
    endResetModel();
}

std::vector<PaletteModel::Row> PaletteModel::homeRows() const {
    std::vector<Row> rows;
    QSet<QString> shown;
    const auto add = [&](const QString& id, const QString& section) {
        const PaletteItem* item = m_store.isHidden(id) ? nullptr : find(id);
        if (item != nullptr) {
            shown.insert(id);
            rows.push_back({.item = *item, .section = section});
        }
        return item != nullptr;
    };
    appendSources(rows, Place::Home);
    for (const QString& id : m_store.favorites()) {
        add(id, favoritesHeading());
    }
    int recent = 0;
    const QStringList used = m_store.recent();
    for (const QString& id : used) {
        if (recent < kMaxRecent && !m_store.favorites().contains(id) && add(id, tr("Recent"))) {
            ++recent;
        }
    }
    appendSources(rows, Place::Recent);
    for (const Group& group : m_groups) {
        if (group.home == Home::Listed) {
            for (const PaletteItem& item : group.items) {
                if (!m_store.isHidden(item.id) && !shown.contains(item.id)) {
                    rows.push_back({.item = item, .section = group.heading});
                }
            }
        }
    }
    return rows;
}

int PaletteModel::scoreOf(const PaletteItem& item, const QDateTime& now) const {
    const QString query = m_query.simplified();
    const QString alias = m_store.alias(item.id);
    if (!alias.isEmpty() && alias.compare(query, Qt::CaseInsensitive) == 0) {
        return kAliasScore;
    }
    int score = textScore(query, item, m_match);
    if (!alias.isEmpty() && alias.startsWith(query, Qt::CaseInsensitive)) {
        score = std::max(score, kAliasStartScore);
    }
    return score == 0
               ? 0
               : score + m_store.useScore(item.id, now) + m_store.learnedScore(query, item.id);
}

std::vector<PaletteModel::Row> PaletteModel::resultRows() const {
    std::vector<Row> rows;
    for (const DynamicSource& source : m_sources) {
        if (!source.prefix.isEmpty() && m_query.startsWith(source.prefix)) {
            const QList<PaletteItem> items = source.source(m_query.sliced(source.prefix.size()));
            for (const PaletteItem& item : items) {
                rows.push_back({.item = item, .section = source.heading});
            }
            return rows;
        }
    }
    appendSources(rows, Place::BeforeResults);

    // "volume 50" sets any level; the commands for some levels come only when a number is typed.
    static const QRegularExpression digit(u"\\d"_s);
    const bool hasNumber = m_query.contains(digit);
    std::vector<std::pair<int, const PaletteItem*>> ranked;
    const QDateTime now = QDateTime::currentDateTime();
    for (const Group& group : m_groups) {
        for (const PaletteItem& item : group.items) {
            if (const int score = scoreOf(item, now);
                score > 0 && !m_store.isHidden(item.id) &&
                (hasNumber || !item.id.startsWith(u"system.volume-"))) {
                ranked.emplace_back(score, &item);
            }
        }
    }
    std::ranges::stable_sort(ranked, std::ranges::greater(),
                             &std::pair<int, const PaletteItem*>::first);
    if (ranked.size() > kMaxResults) {
        ranked.resize(kMaxResults);
    }
    std::vector<Row> between;
    appendSources(between, Place::BeforeWeak);
    if (!between.empty()) {
        // Clear matches first; the others keep their order behind what comes between.
        const QString query = m_query.simplified();
        const auto weak = std::ranges::stable_partition(ranked, [&](const auto& entry) {
            const PaletteItem& item = *entry.second;
            return core::startsWords(query, item.title) || !m_store.alias(item.id).isEmpty() ||
                   m_store.learnedScore(query, item.id) > 0;
        });
        for (auto it = ranked.begin(); it != weak.begin(); ++it) {
            rows.push_back({.item = *it->second, .section = tr("Results")});
        }
        rows.insert(rows.end(), between.begin(), between.end());
        ranked.erase(ranked.begin(), weak.begin());
    }
    for (const auto& entry : ranked) {
        rows.push_back({.item = *entry.second,
                        .section = between.empty() ? tr("Results") : tr("More results")});
    }
    appendSources(rows, Place::AfterResults);
    return rows;
}

void PaletteModel::appendSources(std::vector<Row>& rows, Place place) const {
    for (const DynamicSource& source : m_sources) {
        if (source.prefix.isEmpty() && source.place == place) {
            const QList<PaletteItem> items = source.source(m_query);
            for (const PaletteItem& item : items) {
                rows.push_back({.item = item, .section = source.heading});
            }
        }
    }
}

std::vector<PaletteModel::Row> PaletteModel::pageRows() const {
    const OpenPage& open = m_pages.back();
    std::vector<Row> rows;
    const QString query = m_query.simplified();
    if (!open.page.filtered || query.isEmpty()) {
        const QList<PaletteItem> items = open.page.filtered ? open.items : open.page.items(query);
        for (const PaletteItem& item : items) {
            rows.push_back({.item = item, .section = item.section});
        }
        return rows;
    }
    std::vector<std::pair<int, const PaletteItem*>> ranked;
    for (const PaletteItem& item : open.items) {
        if (const int score = textScore(query, item, m_match); score > 0) {
            ranked.emplace_back(score, &item);
        }
    }
    std::ranges::stable_sort(ranked, std::ranges::greater(),
                             &std::pair<int, const PaletteItem*>::first);
    for (const auto& entry : ranked) {
        rows.push_back({.item = *entry.second, .section = {}});
    }
    return rows;
}

const PaletteItem* PaletteModel::find(const QString& id) const {
    for (const Group& group : m_groups) {
        const auto it = std::ranges::find(group.items, id, &PaletteItem::id);
        if (it != group.items.end()) {
            return &*it;
        }
    }
    return nullptr;
}

PaletteAction PaletteModel::aliasAction(const QString& id, const QString& title) {
    const auto items = [this, id](const QString& query) {
        const PaletteAction save{.title = tr("Save"),
                                 .icon = u"check"_s,
                                 .run =
                                     [this, id, query] {
                                         m_store.setAlias(id, query);
                                         emit shortcutsChanged();
                                         popPage();
                                         return QString();
                                     },
                                 .after = PaletteAction::After::Stay};
        PaletteItem row;
        row.title = query.isEmpty() ? tr("No short name") : tr("Use “%1”").arg(query);
        row.icon = u"icon:text"_s;
        row.actions = {save};
        return QList<PaletteItem>{row};
    };
    const PalettePage page{.title = tr("Short name for %1").arg(title),
                           .placeholder = tr("Type a short name, then press Enter"),
                           .items = items,
                           .filtered = false};
    return {.title = m_store.alias(id).isEmpty() ? tr("Set a short name...")
                                                 : tr("Change the short name..."),
            .icon = u"text"_s,
            .run =
                [this, page] {
                    pushPage(page);
                    return QString();
                },
            .after = PaletteAction::After::Stay};
}

PaletteAction PaletteModel::keysAction(const QString& id, const QString& title) {
    return {.title = app::keysOf(m_store, id).isEmpty()
                         ? tr("Set a keyboard shortcut...")
                         : tr("Change the shortcut (%1)...").arg(app::keysOf(m_store, id)),
            .icon = u"keyboard"_s,
            .run = {},
            .submenu = [this, id, title] { return keysActions(id, title); }};
}

QList<PaletteAction> PaletteModel::keysActions(const QString& id, const QString& title) {
    const auto items = [this, id](const QString& query) {
        const QString keys =
            QKeySequence(query, QKeySequence::PortableText).toString(QKeySequence::PortableText);
        PaletteItem row;
        row.icon = u"icon:keyboard"_s;
        const bool clear = query.isEmpty();
        if (clear && app::keysOf(m_store, id).isEmpty()) {
            row.title = tr("Press the keys together, such as Ctrl+Alt+E");
            return QList<PaletteItem>{row};
        }
        row.title = clear ? tr("Remove %1").arg(app::keysOf(m_store, id)) : tr("Use %1").arg(keys);
        if (const auto other = shortcutOwner(m_store, keys, id)) {
            if (other->clash != core::KeyClash::Same) {
                row.title = tr("%1 cannot be used").arg(keys);
                row.subtitle = tr("“%1” starts with these keys. Press others.").arg(other->title);
                return QList<PaletteItem>{row};
            }
            row.subtitle = tr("Takes it from “%1”").arg(other->title);
        }
        row.actions = {{.title = tr("Save"),
                        .icon = u"check"_s,
                        .run =
                            [this, id, keys] {
                                popPage();
                                setKeys(id, keys);
                                return keys.isEmpty()
                                           ? QString()
                                           : tr("Saved. It works here now; the desktop may ask "
                                                "you to allow it everywhere.");
                            },
                        .after = PaletteAction::After::Stay}};
        return QList<PaletteItem>{row};
    };
    const PalettePage page{.title = tr("Shortcut for %1").arg(title),
                           .placeholder = tr("Press the keys; they are saved after a moment"),
                           .items = items,
                           .filtered = false,
                           .keys = true};
    QList<PaletteAction> actions{{.title = tr("Press the keys..."),
                                  .icon = u"keyboard"_s,
                                  .run =
                                      [this, page] {
                                          pushPage(page);
                                          return QString();
                                      },
                                  .after = PaletteAction::After::Stay}};
    const auto take = [this, id](const QString& label, const QString& icon, const QString& keys,
                                 const QString& message) {
        return PaletteAction{.title = label,
                             .icon = icon,
                             .run =
                                 [this, id, keys, message] {
                                     setKeys(id, keys);
                                     refresh();
                                     return message;
                                 },
                             .after = PaletteAction::After::Stay};
    };
    QStringList taken = usedKeys(m_store);
    constexpr int kOffered = 3;
    for (int i = 0; i < kOffered; ++i) {
        const QString keys = core::suggestKeys(title, taken);
        if (keys.isEmpty()) {
            break;
        }
        taken << keys;
        actions.append(
            take(tr("Use %1").arg(keys), u"plus"_s, keys,
                 tr("%1 runs it now; the desktop may ask you to allow it everywhere.").arg(keys)));
    }
    if (const QString now = app::keysOf(m_store, id); !now.isEmpty()) {
        actions.append(take(tr("Remove %1").arg(now), u"close"_s, {}, tr("Removed.")));
    }
    return actions;
}

QString PaletteModel::stepText(int key, int modifiers) {
    const auto held =
        Qt::KeyboardModifiers::fromInt(static_cast<unsigned int>(modifiers)) &
        (Qt::ControlModifier | Qt::AltModifier | Qt::ShiftModifier | Qt::MetaModifier);
    // Compose and the dead keys, which only begin a letter.
    constexpr int kFirstInput = 0x01001100;
    constexpr int kLastInput = 0x010012ff;
    const bool noKey = (key >= Qt::Key_Shift && key <= Qt::Key_ScrollLock) ||
                       (key >= kFirstInput && key <= kLastInput) || key == Qt::Key_Super_L ||
                       key == Qt::Key_Super_R || key == Qt::Key_Hyper_L || key == Qt::Key_Hyper_R ||
                       key == 0 || key == Qt::Key_unknown;
    if (noKey) {
        return {};
    }
    // Qt has no modifier for Hyper; KeyField.qml says it with this one.
    const bool hyperHeld = (static_cast<unsigned int>(modifiers) & Qt::GroupSwitchModifier) != 0;
    return (hyperHeld ? u"Hyper+"_s : QString()) +
           QKeySequence(key | static_cast<int>(held.toInt())).toString(QKeySequence::PortableText);
}

bool PaletteModel::standsAlone(const QString& step) {
    return core::standsAlone(step);
}

void PaletteModel::setRecordingKeys(bool on) {
    if (std::exchange(m_recordingKeys, on) != on) {
        emit recordingKeysChanged();
    }
}

QString PaletteModel::keysText(int key, int modifiers) {
    const QString step = stepText(key, modifiers);
    return !step.isEmpty() && core::standsAlone(step) ? step : QString();
}

QVariantMap PaletteModel::runKeys(int key, int modifiers) {
    const QString keys = keysText(key, modifiers);
    if (keys.isEmpty()) {
        return {};
    }
    if (onPage() && m_pages.back().page.onKeys) {
        if (const std::optional<QString> message = m_pages.back().page.onKeys(keys)) {
            refresh();
            return {{u"found"_s, true}, {u"message"_s, *message}};
        }
    }
    QList<core::PaletteStore::Shortcut> all = m_store.shortcuts();
    for (const preferences::BuiltInShortcut& builtIn : preferences::builtInShortcuts()) {
        if (!builtIn.command.isEmpty()) {
            all.append({.id = builtIn.command,
                        .title = builtIn.description,
                        .keys = preferences::shortcutKeys(builtIn)});
        }
    }
    for (const core::PaletteStore::Shortcut& shortcut : std::as_const(all)) {
        if (shortcut.keys != keys || m_store.isHidden(shortcut.id)) {
            continue;
        }
        const PaletteItem* found = find(shortcut.id);
        if (found == nullptr || found->actions.isEmpty()) {
            return {{u"found"_s, true}, {u"message"_s, tr("“%1” is gone.").arg(shortcut.title)}};
        }
        // Copies: running it may rebuild the rows.
        const PaletteAction action = found->actions.constFirst();
        if (action.asks()) {
            return {{u"found"_s, true},
                    {u"message"_s, tr("“%1” asks first: search for it.").arg(found->title)}};
        }
        m_store.recordUse(shortcut.id, QDateTime::currentDateTime());
        emit used(shortcut.id, found->title);
        const QString message = action.run();
        return {{u"found"_s, true},
                {u"message"_s, message},
                {u"hide"_s, action.after == PaletteAction::After::Hide && message.isEmpty()}};
    }
    return {};
}

void PaletteModel::setKeys(const QString& id, const QString& keys) {
    const PaletteItem* found = find(id);
    setKeysOf(m_store, id, found == nullptr ? id : found->title, keys);
    emit shortcutsChanged();
}

void PaletteModel::setAlias(const QString& id, const QString& alias) {
    m_store.setAlias(id, alias.trimmed());
    refresh();
}

void PaletteModel::copy(const QString& text) {
    QGuiApplication::clipboard()->setText(text);
}

void PaletteModel::setCommandEnabled(const QString& id, bool enabled) {
    m_store.setHidden(id, !enabled);
    emit shortcutsChanged();
    refresh();
}

QVariantList PaletteModel::commands(const QString& query, int most, bool everything) const {
    const QString wanted = query.simplified();
    std::vector<std::pair<int, const PaletteItem*>> ranked;
    for (const Group& group : m_groups) {
        for (const PaletteItem& item : group.items) {
            if (item.id.isEmpty()) {
                continue;
            }
            constexpr int kChanged = 500;
            const bool changed =
                !app::keysOf(m_store, item.id).isEmpty() || !m_store.alias(item.id).isEmpty();
            const int score = wanted.isEmpty() ? 1 : textScore(wanted, item, m_match);
            // Apps have a key only if the user looks for one.
            if (score > 0 &&
                (changed || everything || !wanted.isEmpty() || group.home == Home::Listed)) {
                ranked.emplace_back(score + (changed ? kChanged : 0), &item);
            }
        }
    }
    std::ranges::stable_sort(ranked, std::ranges::greater(),
                             &std::pair<int, const PaletteItem*>::first);
    QVariantList list;
    for (const auto& [score, item] : ranked | std::views::take(most)) {
        list.append(QVariantMap{{u"id"_s, item->id},
                                {u"title"_s, item->title},
                                {u"kind"_s, item->kind},
                                {u"alias"_s, m_store.alias(item->id)},
                                {u"keys"_s, app::keysOf(m_store, item->id)},
                                {u"enabled"_s, !m_store.isHidden(item->id)}});
    }
    return list;
}

void PaletteModel::addToGroup(const QString& name, const QString& id) {
    QStringList ids = m_store.groups().value(name);
    ids.removeAll(id);
    m_store.setGroup(name, ids << id);
    popPage();
    emit groupsChanged();
}

PaletteAction PaletteModel::groupAction(const QString& id, const QString& title) {
    const auto items = [this, id](const QString& query) {
        QStringList names = m_store.groups().keys();
        names.removeIf([&](const QString& name) {
            return !query.isEmpty() && !name.contains(query, Qt::CaseInsensitive);
        });
        if (!query.isEmpty() && !names.contains(query, Qt::CaseInsensitive)) {
            names.prepend(query); // A new one.
        }
        QList<PaletteItem> rows;
        for (const QString& name : std::as_const(names)) {
            PaletteItem row;
            row.title = m_store.groups().contains(name) ? name : tr("New group “%1”").arg(name);
            row.icon = u"icon:layers"_s;
            row.actions = {
                {.title = tr("Add"),
                 .icon = u"plus"_s,
                 .run =
                     [this, id, name] {
                         addToGroup(name, id);
                         return tr("Added. Search for “%1” to start all of it.").arg(name);
                     },
                 .after = PaletteAction::After::Stay}};
            rows.append(row);
        }
        return rows;
    };
    const PalettePage page{.title = tr("Add %1 to a group").arg(title),
                           .placeholder = tr("Type the group's name, such as Work"),
                           .items = items,
                           .filtered = false};
    return {.title = tr("Add to a group..."),
            .icon = u"layers"_s,
            .run =
                [this, page] {
                    pushPage(page);
                    return QString();
                },
            .after = PaletteAction::After::Stay};
}

bool PaletteModel::moveFavorite(int row, int step) {
    const auto isFavorite = [this](int at) {
        return !onPage() && at >= 0 && at < rowCount() &&
               m_rows.at(static_cast<std::size_t>(at)).section == favoritesHeading();
    };
    const int place = row + step;
    if (!isFavorite(row) || !isFavorite(place)) {
        return false;
    }
    m_store.moveFavorite(m_rows.at(static_cast<std::size_t>(row)).item.id,
                         m_rows.at(static_cast<std::size_t>(place)).item.id);
    refresh();
    emit rowWanted(place);
    return true;
}

QVariantList PaletteModel::favorites() const {
    QVariantList list;
    if (onPage()) {
        return list;
    }
    for (const Row& row : m_rows) {
        if (row.section != favoritesHeading()) {
            break;
        }
        list.append(QVariantMap{{u"title"_s, row.item.title}, {u"icon"_s, row.item.icon}});
    }
    return list;
}

QString PaletteModel::titleOf(const QString& id) const {
    const PaletteItem* found = find(id);
    return found == nullptr ? QString() : found->title;
}

QList<PaletteAction> PaletteModel::moveActions(const QString& id) {
    using After = PaletteAction::After;
    QList<PaletteAction> actions;
    const auto at = std::ranges::find_if(m_rows, [&id](const Row& row) {
        return row.section == favoritesHeading() && row.item.id == id;
    });
    if (at != m_rows.end() && !onPage()) {
        const auto row = static_cast<int>(at - m_rows.begin());
        const auto move = [this, row](const QString& title, const QString& icon,
                                      const QString& keys, int step) {
            return PaletteAction{.title = title,
                                 .icon = icon,
                                 .run =
                                     [this, row, step] {
                                         return moveFavorite(row, step)
                                                    ? QString()
                                                    : tr("It is at the end already.");
                                     },
                                 .after = After::Stay,
                                 .keys = keys};
        };
        actions.append(move(tr("Move up"), u"forward"_s, u"Ctrl+Shift+Up"_s, -1));
        actions.append(move(tr("Move down"), u"backward"_s, u"Ctrl+Shift+Down"_s, 1));
    }
    return actions;
}

QList<PaletteAction> PaletteModel::manageActions(const QString& id) {
    using After = PaletteAction::After;
    QList<PaletteAction> actions;
    if (find(id) == nullptr) {
        return actions; // Not a command, but a row of a page.
    }
    if (id != u"app.settings") { // Without it there is no way back.
        actions.append({.title = tr("Hide from the palette"),
                        .icon = u"close"_s,
                        .run =
                            [this, id] {
                                setCommandEnabled(id, false);
                                return tr("Hidden. Settings, Shortcuts brings it back.");
                            },
                        .after = After::Stay,
                        .keys = u"Ctrl+Shift+D"_s});
    }
    actions.append({.title = tr("Open its settings"),
                    .icon = u"sliders"_s,
                    .run =
                        [this, id] {
                            emit settingsWanted(id);
                            return QString();
                        },
                    .keys = u"Ctrl+Shift+,"_s});
    return actions;
}

QList<PaletteAction> PaletteModel::actionsOf(const PaletteItem& item) {
    QList<PaletteAction> actions = item.actions;
    const QString id = item.id;
    if (id.isEmpty()) {
        return actions;
    }
    const auto add = [&actions](const QString& section, PaletteAction action) {
        action.section = section;
        actions.append(std::move(action));
    };
    const QString manage = tr("Manage");
    const bool favorite = m_store.favorites().contains(id);
    add(favoritesHeading(),
        {.title = favorite ? tr("Remove from favourites") : tr("Add to favourites"),
         .icon = u"star"_s,
         .run =
             [this, id, favorite] {
                 m_store.setFavorite(id, !favorite);
                 refresh();
                 return QString();
             },
         .after = PaletteAction::After::Stay});
    for (const PaletteAction& action : moveActions(id)) {
        add(favoritesHeading(), action);
    }
    const QString configure = tr("Configure");
    add(configure, aliasAction(id, item.title));
    add(configure, keysAction(id, item.title));
    if (!id.startsWith(u"group:") && !id.startsWith(u"page.")) {
        add(configure, groupAction(id, item.title));
    }
    for (const PaletteAction& action : manageActions(id)) {
        add(manage, action);
    }
    // Only for an id that a shell reads as one plain word.
    static const QRegularExpression plain(u"^[A-Za-z0-9._:@+-]+$"_s);
    if (plain.match(id).hasMatch()) {
        add(manage, {.title = tr("Copy as a command"),
                     .icon = u"keyboard"_s,
                     .run =
                         [id] {
                             QGuiApplication::clipboard()->setText(u"daylayer run "_s + id);
                             return tr("Copied. Run it from a terminal, a script or the "
                                       "desktop's own shortcuts.");
                         },
                     .after = PaletteAction::After::Stay});
    }
    if (m_store.recent().contains(id)) {
        add(manage, {.title = tr("Forget that I used it"),
                     .icon = u"close"_s,
                     .run =
                         [this, id] {
                             m_store.forgetUse(id);
                             refresh();
                             return QString();
                         },
                     .after = PaletteAction::After::Stay});
    }
    return actions;
}

namespace {

QVariantList listed(const QList<PaletteAction>& actions) {
    QVariantList list;
    for (const PaletteAction& action : actions) {
        list.append(QVariantMap{{u"title"_s, action.title},
                                {u"icon"_s, action.icon},
                                {u"confirm"_s, action.asks()},
                                {u"deletes"_s, action.after == PaletteAction::After::Delete},
                                {u"keys"_s, action.keys},
                                {u"section"_s, action.section},
                                {u"more"_s, static_cast<bool>(action.submenu)}});
    }
    return list;
}

QVariantMap ranAction(const PaletteAction& action) {
    if (!action.run) {
        return {}; // One that only has others under it.
    }
    const QString message = action.run();
    return {{u"message"_s, message},
            {u"hide"_s, action.after != PaletteAction::After::Stay && message.isEmpty()}};
}

} // namespace

QVariantList PaletteModel::actions(int row) {
    if (row < 0 || row >= rowCount()) {
        return {};
    }
    return listed(actionsOf(m_rows.at(static_cast<std::size_t>(row)).item));
}

QList<PaletteAction> PaletteModel::subActionsOf(const PaletteItem& item, int action) {
    const PaletteAction parent = actionsOf(item).value(action);
    return parent.submenu ? parent.submenu() : QList<PaletteAction>();
}

QVariantList PaletteModel::subActions(int row, int action) {
    if (row < 0 || row >= rowCount()) {
        return {};
    }
    return listed(subActionsOf(m_rows.at(static_cast<std::size_t>(row)).item, action));
}

QVariantMap PaletteModel::runSub(int row, int action, int sub) {
    if (row < 0 || row >= rowCount()) {
        return {};
    }
    // Copies: running it may rebuild the rows.
    const PaletteItem item = m_rows.at(static_cast<std::size_t>(row)).item;
    const PaletteAction chosen = subActionsOf(item, action).value(sub);
    if (!chosen.run) {
        return {};
    }
    if (!item.id.isEmpty() && action < item.actions.size()) {
        countUse(item);
    }
    return ranAction(chosen);
}

QVariantList PaletteModel::widgetActions(int widget) const {
    return listed(m_widgets.value(widget).actions);
}

QVariantMap PaletteModel::runWidget(int widget, int action) {
    // Copies: running it may make the cards anew.
    const QList<PaletteAction> actions = m_widgets.value(widget).actions;
    return action < 0 || action >= actions.size() ? QVariantMap() : ranAction(actions.at(action));
}

void PaletteModel::refreshWidgets() {
    m_widgets = m_widgetSource ? m_widgetSource() : QList<PaletteItem>();
    QVariantList list;
    for (const PaletteItem& widget : std::as_const(m_widgets)) {
        list.append(QVariantMap{{u"id"_s, widget.id},
                                {u"title"_s, widget.title},
                                {u"subtitle"_s, widget.subtitle},
                                {u"icon"_s, widget.icon},
                                {u"enterText"_s, widget.actions.isEmpty()
                                                     ? QString()
                                                     : widget.actions.constFirst().title}});
    }
    if (list != m_widgetList) {
        m_widgetList = list;
        emit widgetsChanged();
    }
}

QVariantMap PaletteModel::run(int row, int action) {
    if (row < 0 || row >= rowCount()) {
        return {};
    }
    // Copies: running it may rebuild the rows.
    const PaletteItem item = m_rows.at(static_cast<std::size_t>(row)).item;
    const QList<PaletteAction> actions = actionsOf(item);
    if (action < 0 || action >= actions.size()) {
        return {};
    }
    const PaletteAction& chosen = actions.at(action);
    if (!item.id.isEmpty() && action < item.actions.size()) {
        countUse(item);
    }
    return ranAction(chosen);
}

void PaletteModel::countUse(const PaletteItem& item) {
    m_store.recordUse(item.id, QDateTime::currentDateTime());
    // Only of the palette's own commands and apps: a row of a page, or a file, is not learned.
    if (!onPage() && find(item.id) != nullptr) {
        m_store.learn(m_query, item.id);
    }
    emit used(item.id, item.title);
}

QVariantMap PaletteModel::runFields(int row, const QStringList& values) {
    if (row < 0 || row >= rowCount()) {
        return {};
    }
    // Copies: running it may rebuild the rows.
    const PaletteItem item = m_rows.at(static_cast<std::size_t>(row)).item;
    if (!item.runFields || values.size() != item.fields.size()) {
        return {};
    }
    if (!item.id.isEmpty()) {
        countUse(item);
    }
    const QString message = item.runFields(values);
    return {{u"message"_s, message}, {u"hide"_s, message.isEmpty() && !item.fieldsStay}};
}

void PaletteModel::toggleFavorite(int row) {
    if (row < 0 || row >= rowCount()) {
        return;
    }
    const QString id = m_rows.at(static_cast<std::size_t>(row)).item.id;
    if (!id.isEmpty()) {
        m_store.setFavorite(id, !m_store.favorites().contains(id));
        refresh();
    }
}

QVariantMap PaletteModel::preview(int row) const {
    return row < 0 || row >= rowCount()
               ? QVariantMap()
               : preview::of(m_rows.at(static_cast<std::size_t>(row)).item);
}

QString PaletteModel::pathStep(int row, bool up) const {
    if (onPage() || !(m_query.startsWith(u"~/"_s) || m_query.startsWith(u'/'))) {
        return {};
    }
    if (up) {
        return core::folderUp(m_query, QDir::homePath());
    }
    if (row < 0 || row >= rowCount()) {
        return {};
    }
    const QString& file = m_rows.at(static_cast<std::size_t>(row)).item.file;
    return !file.isEmpty() && QFileInfo(file).isDir()
               ? core::homeShortened(file, QDir::homePath()) + u'/'
               : QString();
}

bool PaletteModel::runById(const QString& id) {
    const PaletteItem* found = find(id);
    if (found == nullptr || found->actions.isEmpty() || found->actions.constFirst().asks()) {
        return false;
    }
    const PaletteAction action = found->actions.constFirst();
    m_store.recordUse(id, QDateTime::currentDateTime());
    emit used(id, found->title);
    return action.run().isEmpty();
}

QString PaletteModel::runWith(const QString& id, const QMap<QString, QString>& arguments,
                              const std::function<void()>& show) {
    const PaletteItem* found = find(id);
    if (found == nullptr) {
        return tr("There is no such command now.");
    }
    if (!found->runFields) {
        return tr("This command takes nothing more.");
    }
    QMap<QString, QString> left;
    for (const auto& [name, value] : arguments.asKeyValueRange()) {
        left.insert(name.simplified().toLower(), value);
    }
    QStringList values;
    for (const PaletteField& field : found->fields) {
        QString value = left.take(field.name.simplified().toLower());
        if (value.isEmpty() && !field.optional) {
            return tr("“%1” is missing.").arg(field.name);
        }
        if (!value.isEmpty() && !field.choices.isEmpty()) {
            QStringList labels;
            QString chosen;
            for (const auto& [label, choice] : field.choices) {
                labels << label;
                if (label == value || choice == value) {
                    chosen = choice;
                }
            }
            if (chosen.isEmpty()) {
                return tr("“%1” is one of: %2").arg(field.name, labels.join(u", "_s));
            }
            value = chosen;
        }
        values << value;
    }
    if (!left.isEmpty()) {
        return tr("It has no “%1”.").arg(left.firstKey());
    }
    // A copy: showing the palette rebuilds the items.
    const PaletteItem item = *found;
    if (item.fieldsStay) {
        show();
    }
    m_store.recordUse(id, QDateTime::currentDateTime());
    emit used(id, item.title);
    return item.runFields(values);
}

} // namespace daylayer::app
