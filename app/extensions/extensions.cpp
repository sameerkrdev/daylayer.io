// SPDX-License-Identifier: GPL-3.0-or-later
#include "extensions/extensions.h"

#include "ai/answer_html.h"
#include "ai/secrets.h"
#include "core/extensions/package.h"
#include "extensions/extension_process.h"
#include "extensions/extension_texts.h"
#include "extensions/sandbox.h"
#include "launcher/launch.h"
#include "launcher/sources.h"
#include "palette.h"
#include "palette_model.h"
#include "platform/linux/portal.h"
#include "preferences.h"

#include <QColor>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QGuiApplication>
#include <QLocale>
#include <QSettings>
#include <QStandardPaths>
#include <QStyleHints>
#include <QUrl>

#include <algorithm>
#include <chrono>
#include <memory>
#include <utility>

namespace daylayer::app {

using namespace Qt::StringLiterals;
using namespace std::chrono_literals;

namespace {

using After = PaletteAction::After;
using Kind = core::ExtensionPage::Kind;
using Values = QHash<QString, QString>;

constexpr auto kManifest = "daylayer.json"_L1;
constexpr auto kFolders = "extensionDevelopment/folders"_L1;
constexpr auto kTypingPause = 150ms;
constexpr auto kReloadPause = 300ms;
constexpr auto kCardAge = 5min;
constexpr auto kNotifyPause = 10s;

QString dataRoot() {
    return QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation) + u"/daylayer/"_s;
}

QString dataFolder(const QString& id) {
    return dataRoot() + u"extension-data/"_s + id;
}

// Not under "preferences/", so a backup leaves it out: where an extension comes from, and that the
// user trusts it, holds for this computer.
QString key(const QString& id, const QString& name) {
    return u"storeExtensions/"_s + id + u'/' + name;
}

QString preferenceKey(const QString& id, const QString& name) {
    return key(id, u"preferences/"_s + name);
}

QString passwordKey(const QString& id, const QString& name) {
    return u"extension:"_s + id + u':' + name;
}

// What allowUnboxed() remembers: this version, or this folder.
QString trusted(const Extensions::Found& found) {
    return found.developing ? u"folder:"_s + found.folder : found.manifest.version;
}

QString commandId(const Extensions::Found& found, const core::ExtensionCommand& command) {
    return u"ext:"_s + found.manifest.id + u'.' + command.id;
}

const core::ExtensionCommand* commandOf(const Extensions::Found& found, const QString& id) {
    const auto command =
        std::ranges::find(found.manifest.commands, id, &core::ExtensionCommand::id);
    return command == found.manifest.commands.end() ? nullptr : &*command;
}

QString commandIcon(const core::ExtensionCommand& command) {
    return command.icon.isEmpty() ? u"icon:grid"_s : command.icon;
}

// The fields that must be filled in and are not.
QList<core::ExtensionField> missing(const QList<core::ExtensionField>& fields,
                                    const Values& values) {
    QList<core::ExtensionField> result;
    for (const core::ExtensionField& field : fields) {
        if (field.required && field.type != core::FieldType::Switch &&
            values.value(field.name).isEmpty()) {
            result.append(field);
        }
    }
    return result;
}

QStringList developed() {
    return QSettings().value(kFolders).toStringList();
}

} // namespace

QString Extensions::root() {
    return dataRoot() + u"extensions"_s;
}

QString Extensions::sandboxProblem() {
    return sandbox::problem();
}

Extensions::Extensions(Palette& palette) : m_palette(palette), m_model(palette.model()) {
    m_typing.setSingleShot(true);
    m_typing.setInterval(kTypingPause);
    connect(&m_typing, &QTimer::timeout, this, [this] {
        const auto view = m_views.constFind(m_typingView);
        if (view == m_views.cend()) {
            return;
        }
        say(view->extension,
            ask(m_typingView, [page = view->page.name, typed = view->typed](int number) {
                return core::queryMessage(number, page, typed);
            }));
    });
    m_reload.setSingleShot(true);
    m_reload.setInterval(kReloadPause);
    connect(&m_reload, &QTimer::timeout, this, [this] {
        const QList<Found> before = m_found;
        for (const Found& found : before) {
            if (found.developing) {
                delete m_processes.take(found.manifest.id);
            }
        }
        load();
    });
    connect(&m_watcher, &QFileSystemWatcher::directoryChanged, &m_reload,
            qOverload<>(&QTimer::start));
    connect(&m_watcher, &QFileSystemWatcher::fileChanged, &m_reload, qOverload<>(&QTimer::start));
    connect(&m_model, &PaletteModel::pageChanged, this, [this] { tidy(m_palette.isVisible()); });
    connect(&palette, &Palette::aboutToShow, this, [this] { tidy(true); });
    connect(&palette, &Palette::hidden, this, [this] { tidy(false); });
    core::mendFolders(root());
    load();
}

// --- What there is ------------------------------------------------------------------------------

void Extensions::load(const QString& replaced) {
    delete m_processes.take(replaced);
    m_cards.remove(replaced);
    m_found.clear();
    const QStringList folders = developed();
    for (const QString& folder : folders) {
        loadFolder(folder, true); // First: it takes the place of the installed one.
    }
    const QStringList names =
        QDir(root()).entryList(QDir::Dirs | QDir::NoDotAndDotDot | QDir::NoSymLinks);
    for (const QString& name : names) {
        if (core::isExtensionId(name)) {
            loadFolder(root() + u'/' + name, false);
        }
    }
    watchFolders();
    emit changed();
}

void Extensions::loadFolder(const QString& folder, bool developing) {
    Found found{.manifest = {}, .folder = folder, .developing = developing, .problem = {}};
    const QString name = QFileInfo(folder).fileName();
    QFile file(folder + u'/' + kManifest);
    if (!file.open(QIODevice::ReadOnly)) {
        found.problem = tr("It has no daylayer.json that can be read.");
    } else if (const auto manifest =
                   core::parseManifest(file.read(core::kLargestManifest + 1), found.problem)) {
        found.manifest = *manifest;
        if (!developing && manifest->id != name) {
            found.problem = tr("It is not the extension that its folder is named after.");
            found.manifest.id = name;
        }
    } else {
        found.problem = tr("Its daylayer.json is not right: %1").arg(found.problem);
    }
    if (found.manifest.id.isEmpty()) {
        found.manifest.name = name;
        // Something to find it by in the settings.
        found.manifest.id = developing ? QString() : name;
    }
    const bool there = std::ranges::any_of(m_found, [&found](const Found& other) {
        return !found.manifest.id.isEmpty() && other.manifest.id == found.manifest.id;
    });
    if (!there) {
        m_found.append(found);
    }
}

// The files of the folders being developed. QFileSystemWatcher does not look into folders.
void Extensions::watchFolders() {
    constexpr qsizetype kMostWatched = 300;
    QStringList paths;
    for (const Found& found : std::as_const(m_found)) {
        QStringList folders{found.developing ? found.folder : QString()};
        while (!folders.isEmpty() && paths.size() < kMostWatched) {
            const QString folder = folders.takeFirst();
            if (folder.isEmpty()) {
                continue;
            }
            paths << folder;
            const QFileInfoList entries = QDir(folder).entryInfoList(
                QDir::Files | QDir::Dirs | QDir::NoDotAndDotDot | QDir::NoSymLinks);
            for (const QFileInfo& entry : entries) {
                const QString name = entry.fileName();
                if (entry.isFile()) {
                    paths << entry.filePath();
                } else if (name != u"node_modules" && name != u"__pycache__") {
                    folders << entry.filePath();
                }
            }
        }
    }
    const QStringList before = m_watcher.files() + m_watcher.directories();
    if (!before.isEmpty()) {
        m_watcher.removePaths(before);
    }
    if (!paths.isEmpty()) {
        m_watcher.addPaths(paths.first(std::min(paths.size(), kMostWatched)));
    }
}

const Extensions::Found* Extensions::find(const QString& id) const {
    const auto found =
        std::ranges::find_if(m_found, [&id](const Found& one) { return one.manifest.id == id; });
    return id.isEmpty() || found == m_found.end() ? nullptr : &*found;
}

bool Extensions::isOn(const Found& found) {
    const QSettings settings;
    const QString& id = found.manifest.id;
    return found.problem.isEmpty() && !settings.value(key(id, u"off"_s)).toBool() &&
           (found.developing || settings.value(key(id, u"withdrawn"_s)).toString().isEmpty());
}

bool Extensions::isAllowed(const Found& found) {
    return sandboxProblem().isEmpty() ||
           QSettings().value(key(found.manifest.id, u"unboxed"_s)).toString() == trusted(found);
}

QString Extensions::refusal(const Found& found) {
    if (!isOn(found)) {
        return tr("%1 is turned off.").arg(found.manifest.name);
    }
    if (!isAllowed(found)) {
        return tr("%1 did not start: %2 Settings, Extension store says what you can do.")
            .arg(found.manifest.name, sandboxProblem());
    }
    return {};
}

QVariantList Extensions::installed() const {
    QVariantList result;
    const QSettings settings;
    for (const Found& found : m_found) {
        const core::ExtensionManifest& manifest = found.manifest;
        QVariantList commands;
        for (const core::ExtensionCommand& command : manifest.commands) {
            commands.append(QVariantMap{{u"title"_s, command.title},
                                        {u"description"_s, command.description},
                                        {u"icon"_s, commandIcon(command)}});
        }
        QList<core::ExtensionField> fields = manifest.preferences;
        for (core::ExtensionField& field : fields) {
            field.value =
                settings.value(preferenceKey(manifest.id, field.name), field.value).toString();
        }
        result.append(QVariantMap{
            {u"id"_s, manifest.id},
            {u"name"_s, manifest.name},
            {u"description"_s, manifest.description},
            {u"version"_s, manifest.version},
            {u"author"_s, manifest.author},
            {u"license"_s, manifest.license},
            {u"folder"_s, found.folder},
            {u"developing"_s, found.developing},
            {u"problem"_s, found.problem},
            {u"on"_s, isOn(found)},
            {u"withdrawn"_s, found.developing
                                 ? QString()
                                 : settings.value(key(manifest.id, u"withdrawn"_s)).toString()},
            {u"permissions"_s, permissionTexts(manifest.permissions)},
            {u"commands"_s, commands},
            {u"preferences"_s, fieldMaps(fields)},
            {u"needsConsent"_s, found.problem.isEmpty() && !isAllowed(found)}});
    }
    return result;
}

QVariantList Extensions::cards() const {
    QVariantList result;
    for (const Found& found : m_found) {
        for (const core::ExtensionCommand& command : found.manifest.commands) {
            if (command.card && isOn(found)) {
                result.append(QVariantMap{{u"id"_s, commandId(found, command)},
                                          {u"title"_s, command.title},
                                          {u"name"_s, found.manifest.name}});
            }
        }
    }
    return result;
}

void Extensions::setOn(const QString& id, bool on) {
    QSettings().setValue(key(id, u"off"_s), !on);
    if (!on) {
        delete m_processes.take(id);
    }
    emit changed();
}

void Extensions::allowUnboxed(const QString& id) {
    if (const Found* found = find(id)) {
        QSettings().setValue(key(id, u"unboxed"_s), trusted(*found));
        emit changed();
    }
}

void Extensions::setWithdrawn(const QHash<QString, QString>& reasons) {
    QSettings settings;
    for (const Found& found : std::as_const(m_found)) {
        const QString& id = found.manifest.id;
        if (found.developing) {
            continue;
        }
        settings.setValue(key(id, u"withdrawn"_s), reasons.value(id));
        if (!reasons.value(id).isEmpty()) {
            delete m_processes.take(id);
        }
    }
    emit changed();
}

void Extensions::setPreference(const QString& id, const QString& name, const QString& value) {
    const Found* found = find(id);
    if (found == nullptr) {
        return;
    }
    const auto field =
        std::ranges::find(found->manifest.preferences, name, &core::ExtensionField::name);
    if (field == found->manifest.preferences.end()) {
        return;
    }
    if (field->type != core::FieldType::Password) {
        QSettings().setValue(preferenceKey(id, name), value);
    } else {
        const auto done = [this](const QString& problem) {
            if (!problem.isEmpty()) {
                emit failed(problem);
            }
        };
        if (value.isEmpty()) {
            secrets::remove(passwordKey(id, name), this, done);
        } else {
            secrets::store(passwordKey(id, name), value, this, done);
        }
    }
    // It gets the new ones when it starts again.
    delete m_processes.take(id);
}

void Extensions::uninstall(const QString& id) {
    const Found* found = find(id);
    if (found == nullptr || found->developing || !core::isExtensionId(id)) {
        return;
    }
    for (const core::ExtensionField& field : found->manifest.preferences) {
        if (field.type == core::FieldType::Password) {
            secrets::remove(passwordKey(id, field.name), this, [](const QString&) {});
        }
    }
    delete m_processes.take(id);
    const bool gone =
        QDir(root() + u'/' + id).removeRecursively() && QDir(dataFolder(id)).removeRecursively();
    QSettings().remove(u"storeExtensions/"_s + id);
    if (!gone) {
        emit failed(tr("Some of its files could not be deleted."));
    }
    load(id);
}

void Extensions::addFolder() {
    platform::chooseFile(this, tr("The folder with daylayer.json"), true, [this](const QUrl& url) {
        const QString folder = QFileInfo(url.toLocalFile()).canonicalFilePath();
        QStringList folders = developed();
        if (!folder.isEmpty() && !folders.contains(folder)) {
            QSettings().setValue(kFolders, folders << folder);
        }
        load();
    });
}

void Extensions::removeFolder(const QString& folder) {
    QStringList folders = developed();
    folders.removeAll(folder);
    QSettings().setValue(kFolders, folders);
    const auto found = std::ranges::find(m_found, folder, &Found::folder);
    load(found == m_found.end() ? QString() : QString(found->manifest.id));
}

QString Extensions::log(const QString& id) const {
    const ExtensionProcess* running = m_processes.value(id);
    return running == nullptr ? QString() : running->log().join(u'\n');
}

// --- Commands and cards -------------------------------------------------------------------------

QList<PaletteItem> Extensions::commands() {
    QList<PaletteItem> result;
    for (const Found& found : std::as_const(m_found)) {
        if (!isOn(found)) {
            continue;
        }
        const QString id = found.manifest.id;
        for (const core::ExtensionCommand& command : found.manifest.commands) {
            PaletteItem row =
                sources::item(commandId(found, command), command.title, commandIcon(command),
                              {{.title = tr("Open"),
                                .icon = u"play"_s,
                                .run = [this, id, name = command.id] { return open(id, name, {}); },
                                .after = After::Stay}});
            row.subtitle = command.description;
            row.kind = found.manifest.name;
            row.keywords = command.keywords;
            for (const core::ExtensionField& argument : command.arguments) {
                PaletteField field{.name = argument.title,
                                   .secret = argument.type == core::FieldType::Password,
                                   .optional = !argument.required};
                for (const core::FieldChoice& choice : argument.choices) {
                    field.choices.append({choice.title, choice.value});
                }
                row.fields.append(field);
            }
            if (!row.fields.isEmpty()) {
                row.fieldsStay = true;
                row.runFields = [this, id, command](const QStringList& typed) {
                    Values values;
                    for (qsizetype i = 0; i < typed.size(); ++i) {
                        values.insert(command.arguments.at(i).name, typed.at(i));
                    }
                    return open(id, command.id, values);
                };
            }
            result.append(row);
        }
    }
    return result;
}

PaletteItem Extensions::card(const QString& id) {
    for (const Found& found : std::as_const(m_found)) {
        for (const core::ExtensionCommand& command : found.manifest.commands) {
            if (!command.card || !isOn(found) || commandId(found, command) != id) {
                continue;
            }
            PaletteItem card = m_cards.value(id).item;
            if (card.title.isEmpty()) {
                card = sources::item({}, command.title, commandIcon(command), {});
                card.subtitle = found.manifest.name;
            }
            card.actions = {{.title = tr("Open"),
                             .icon = u"play"_s,
                             .run = [this, extension = found.manifest.id,
                                     name = command.id] { return open(extension, name, {}); },
                             .after = After::Stay}};
            return card;
        }
    }
    return {};
}

void Extensions::refreshCards(const QStringList& ids) {
    const QList<Found> all = m_found; // A copy: starting one may end it.
    for (const Found& found : all) {
        for (const core::ExtensionCommand& command : found.manifest.commands) {
            const QString id = commandId(found, command);
            if (!command.card || !ids.contains(id) || !refusal(found).isEmpty()) {
                continue;
            }
            Card& card = m_cards[id];
            if (card.age.isValid() && card.age.durationElapsed() < kCardAge) {
                continue;
            }
            card.age.start();
            readPreferences(found, [this, extension = found.manifest.id, id, name = command.id](
                                       const Values& preferences, const QString& problem) {
                const Found* now = find(extension);
                if (now == nullptr || !problem.isEmpty() ||
                    !missing(now->manifest.preferences, preferences).isEmpty()) {
                    return; // It asks when it is opened.
                }
                ExtensionProcess* program = process(*now);
                const int number = program->nextNumber();
                m_cards[id].asked = number;
                program->ask(core::openMessage(number, opening(name, {}, preferences, true)));
            });
        }
    }
}

void Extensions::showCard(const QString& extension, const core::ExtensionMessage& message) {
    for (auto card = m_cards.begin(); card != m_cards.end(); ++card) {
        if (card->asked == message.answers && card.key().startsWith(u"ext:"_s + extension + u'.')) {
            card->asked = 0;
            card->item = sources::item({}, message.title,
                                       message.icon.isEmpty() ? u"icon:grid"_s : message.icon, {});
            card->item.subtitle = message.text;
            emit cardsChanged();
            return;
        }
    }
}

// --- Opening ------------------------------------------------------------------------------------

QString Extensions::open(const QString& id, const QString& command, const Values& arguments) {
    const Found* found = find(id);
    const core::ExtensionCommand* chosen = found == nullptr ? nullptr : commandOf(*found, command);
    if (chosen == nullptr) {
        return tr("This extension is gone.");
    }
    if (const QString problem = refusal(*found); !problem.isEmpty()) {
        return problem;
    }
    for (const core::ExtensionField& argument : chosen->arguments) {
        const QString value = arguments.value(argument.name);
        if (const QString wrong = core::fieldProblem(argument, value);
            !value.isEmpty() && !wrong.isEmpty()) {
            return argument.title + u' ' + wrong;
        }
    }
    if (const auto fields = missing(chosen->arguments, arguments); !fields.isEmpty()) {
        askFor(*found, chosen->title, fields, [this, id, command, arguments](const Values& more) {
            Values all = arguments;
            all.insert(more);
            say(id, open(id, command, all));
        });
        return {};
    }
    readPreferences(
        *found, [this, id, command, arguments](const Values& preferences, const QString& problem) {
            const Found* now = find(id);
            if (now == nullptr || !m_palette.isVisible()) {
                return;
            }
            if (!problem.isEmpty()) {
                say(id, problem);
                return;
            }
            const auto fields = missing(now->manifest.preferences, preferences);
            if (fields.isEmpty()) {
                start(id, command, arguments, preferences);
                return;
            }
            askFor(*now, tr("%1 needs this first").arg(now->manifest.name), fields,
                   [this, id, command, arguments, preferences](const Values& more) {
                       for (auto it = more.cbegin(); it != more.cend(); ++it) {
                           setPreference(id, it.key(), it.value());
                       }
                       emit changed();
                       Values all = preferences;
                       all.insert(more);
                       start(id, command, arguments, all);
                   });
        });
    return {};
}

void Extensions::readPreferences(const Found& found,
                                 const std::function<void(const Values&, const QString&)>& done) {
    struct Reading {
        Values values;
        QString problem;
        int left = 1; // The passwords, and this function itself.
    };
    const auto reading = std::make_shared<Reading>();
    const auto finish = [reading, done] {
        if (--reading->left == 0) {
            done(reading->values, reading->problem);
        }
    };
    const QSettings settings;
    const QString id = found.manifest.id;
    const QList<core::ExtensionField> fields = found.manifest.preferences;
    for (const core::ExtensionField& field : fields) {
        if (field.type == core::FieldType::Password) {
            ++reading->left;
            secrets::read(passwordKey(id, field.name), this,
                          [reading, finish, name = field.name](const QString& password,
                                                               const QString& problem) {
                              reading->values.insert(name, password);
                              if (!problem.isEmpty()) {
                                  reading->problem = problem;
                              }
                              finish();
                          });
        } else {
            const QString value =
                settings.value(preferenceKey(id, field.name), field.value).toString();
            // The choices may be others since an update.
            reading->values.insert(
                field.name, core::fieldProblem(field, value).isEmpty() ? value : field.value);
        }
    }
    finish();
}

core::ExtensionOpening Extensions::opening(const QString& command, const Values& arguments,
                                           const Values& preferences, bool card) {
    return {.command = command,
            .arguments = arguments,
            .preferences = preferences,
            .language = QLocale().bcp47Name(),
            .dark = QGuiApplication::styleHints()->colorScheme() == Qt::ColorScheme::Dark,
            .card = card};
}

ExtensionProcess* Extensions::process(const Found& found) {
    const QString id = found.manifest.id;
    ExtensionProcess*& program = m_processes[id];
    if (program == nullptr) {
        program = new ExtensionProcess({.manifest = found.manifest,
                                        .folder = found.folder,
                                        .data = dataFolder(id),
                                        .boxed = sandboxProblem().isEmpty()},
                                       this);
        connect(program, &ExtensionProcess::said, this,
                [this, id](const core::ExtensionMessage& message) { heard(id, message); });
        connect(program, &ExtensionProcess::ended, this,
                [this, id](const QString& problem) { ended(id, problem); });
        connect(program, &ExtensionProcess::logChanged, this, [this, id] { emit logChanged(id); });
    }
    return program;
}

void Extensions::start(const QString& id, const QString& command, const Values& arguments,
                       const Values& preferences) {
    const Found* found = find(id);
    const core::ExtensionCommand* chosen = found == nullptr ? nullptr : commandOf(*found, command);
    if (chosen == nullptr || !refusal(*found).isEmpty()) {
        return;
    }
    ExtensionProcess* program = process(*found);
    View view;
    view.extension = id;
    view.page.title = chosen->title;
    view.asked = program->nextNumber();
    const int number = view.asked;
    (void)pushView(view);
    program->setInUse(true);
    program->ask(core::openMessage(number, opening(command, arguments, preferences, false)));
}

// --- Pages --------------------------------------------------------------------------------------

QString Extensions::pushView(const View& view) {
    const QString id = u"ext-page-"_s + QString::number(++m_lastView);
    m_views.insert(id, view);
    m_model.pushPage(pageOf(id));
    return id;
}

void Extensions::askFor(const Found& found, const QString& title,
                        const QList<core::ExtensionField>& fields,
                        const std::function<void(const Values&)>& filled) {
    View view;
    view.extension = found.manifest.id;
    view.loaded = true;
    view.page.kind = Kind::Form;
    view.page.title = title;
    view.page.fields = fields;
    view.page.submit = tr("Continue");
    view.filled = filled;
    (void)pushView(view);
}

PalettePage Extensions::pageOf(const QString& view) {
    const View shown = m_views.value(view);
    const core::ExtensionPage& page = shown.page;
    const bool list = page.kind == Kind::List;
    PalettePage result{
        .title = page.title,
        .placeholder = page.placeholder,
        .items = [this, view](const QString& query) { return rows(view, query); },
        .filtered = shown.loaded && list && !page.asks,
        .grid = list && page.grid,
        .id = view,
        .onCover = [this, view](const QString& event,
                                const QVariant& value) { return happened(view, event, value); }};
    if (!shown.loaded) {
        result.placeholder = shown.asked == 0 ? tr("Nothing came.") : tr("Loading...");
    } else if (list && page.rows.isEmpty() && !page.empty.isEmpty()) {
        result.placeholder = page.empty;
    } else if (page.kind == Kind::Detail) {
        QVariantList facts;
        for (const auto& [label, value] : page.facts) {
            facts.append(QVariantMap{{u"label"_s, label}, {u"value"_s, value}});
        }
        // Pictures and links in it load nothing, and a link that is chosen comes back here.
        constexpr QColor kLink(0x2F, 0x7D, 0xE1);
        result.cover = {{u"kind"_s, u"detail"_s},
                        {u"title"_s, page.title},
                        {u"html"_s, answerHtml(page.markdown, kLink)},
                        {u"facts"_s, facts}};
    } else if (page.kind == Kind::Form) {
        result.cover = {{u"kind"_s, u"form"_s},
                        {u"title"_s, page.title},
                        {u"fields"_s, fieldMaps(page.fields, page.problems)},
                        {u"submit"_s, page.submit.isEmpty() ? tr("Send") : page.submit}};
    }
    return result;
}

PaletteAction Extensions::action(const QString& view, const core::ExtensionAction& action,
                                 const QString& row) {
    After after = action.kind == core::ExtensionAction::Kind::Run ? After::Stay : After::Hide;
    if (action.confirm) {
        after = After::Confirm;
    }
    return {.title = action.title,
            .icon = action.icon.isEmpty() ? u"play"_s : action.icon,
            .run = [this, view, action, row] { return act(view, action, row); },
            .after = after,
            .keys = action.keys};
}

QList<PaletteItem> Extensions::rows(const QString& view, const QString& query) {
    const auto shown = m_views.find(view);
    if (shown == m_views.end()) {
        return {};
    }
    const core::ExtensionPage& page = shown->page;
    if (page.asks && query != shown->typed) {
        shown->typed = query;
        m_typingView = view;
        m_typing.start();
    }
    QList<PaletteItem> result;
    if (page.kind == Kind::Detail) {
        // A row under the cover, so that Enter and Ctrl+K have the page's actions.
        PaletteItem item = sources::item({}, page.title, {}, {});
        for (const core::ExtensionAction& one : page.actions) {
            item.actions.append(action(view, one, {}));
        }
        return {item};
    }
    result.reserve(page.rows.size());
    for (const core::ExtensionRow& row : page.rows) {
        PaletteItem item = sources::item({}, row.title, row.icon, {});
        item.subtitle = row.subtitle;
        item.kind = row.accessories.join(u" · "_s);
        item.keywords = row.keywords;
        item.section = row.section;
        item.text = row.preview;
        for (const core::ExtensionAction& one : row.actions) {
            item.actions.append(action(view, one, row.id));
        }
        result.append(item);
    }
    return result;
}

QString Extensions::act(const QString& view, const core::ExtensionAction& action,
                        const QString& row) {
    using ActionKind = core::ExtensionAction::Kind;
    const auto shown = m_views.constFind(view);
    const Found* found = shown == m_views.cend() ? nullptr : find(shown->extension);
    if (found == nullptr) {
        return tr("This extension is gone.");
    }
    switch (action.kind) {
    case ActionKind::Copy:
        if (!found->manifest.permissions.clipboard) {
            return tr("Not copied: its daylayer.json does not ask for the clipboard.");
        }
        launch::copy(action.value);
        return {};
    case ActionKind::Open:
        return openLink(*found, action.value);
    case ActionKind::Run:
        break;
    }
    const QString problem = ask(view, [&](int number) {
        return core::actionMessage(number, shown->page.name, action.value, row);
    });
    // Something to say keeps the palette open after a question.
    return problem.isEmpty() && action.confirm ? tr("Working on it...") : problem;
}

QString Extensions::openLink(const Found& found, const QString& link) {
    const QUrl address(link, QUrl::StrictMode);
    const core::ExtensionPermissions& may = found.manifest.permissions;
    if (!core::mayOpen(may.links + may.hosts, address)) {
        return tr("Not opened, because its daylayer.json does not name this site: %1")
            .arg(address.toDisplayString(QUrl::RemoveUserInfo).left(200));
    }
    return launch::open(address);
}

QString Extensions::happened(const QString& view, const QString& event, const QVariant& value) {
    const auto shown = m_views.constFind(view);
    const Found* found = shown == m_views.cend() ? nullptr : find(shown->extension);
    if (found == nullptr) {
        return tr("This extension is gone.");
    }
    if (event == u"link") {
        return openLink(*found, value.toString());
    }
    return event == u"submit" ? submit(view, value.toMap()) : QString();
}

QString Extensions::submit(const QString& view, const QVariantMap& values) {
    View& shown = m_views[view];
    shown.values.clear();
    shown.page.problems.clear();
    for (core::ExtensionField& field : shown.page.fields) {
        const QString value = values.value(field.name).toString();
        const QString wrong = core::fieldProblem(field, value);
        if (!wrong.isEmpty()) {
            shown.page.problems.insert(field.name, wrong);
        }
        field.value = value; // To be there when the form comes back with a problem.
        shown.values.insert(field.name, value);
    }
    if (!shown.page.problems.isEmpty()) {
        m_model.replacePage(pageOf(view));
        return {};
    }
    const Values sent = shown.values;
    if (const auto filled = shown.filled) {
        m_model.popPage(); // Forgets the view.
        filled(sent);
        return {};
    }
    const QString problem = ask(view, [name = shown.page.name, sent](int number) {
        return core::submitMessage(number, name, sent);
    });
    return problem.isEmpty() ? tr("Sending...") : problem;
}

QString Extensions::ask(const QString& view, const std::function<QByteArray(int)>& message) {
    const auto shown = m_views.find(view);
    if (shown == m_views.end()) {
        return {};
    }
    ExtensionProcess* program = m_processes.value(shown->extension);
    if (program == nullptr || !program->isRunning()) {
        return tr("It has ended. Open the command again.");
    }
    const int number = program->nextNumber();
    shown->asked = number;
    const QByteArray line = message(number);
    program->ask(line); // May end it, and change the pages.
    return {};
}

QString Extensions::viewAsking(const QString& extension, int number) const {
    for (auto view = m_views.cbegin(); view != m_views.cend(); ++view) {
        if (number > 0 && view->asked == number && view->extension == extension) {
            return view.key();
        }
    }
    return {};
}

void Extensions::tidy(bool visible) {
    for (auto view = m_views.begin(); view != m_views.end();) {
        view = m_model.hasPage(view.key()) ? std::next(view) : m_views.erase(view);
    }
    for (auto it = m_processes.cbegin(); it != m_processes.cend(); ++it) {
        it.value()->setInUse(visible && std::ranges::any_of(m_views, [&it](const View& view) {
                                 return view.extension == it.key();
                             }));
    }
}

void Extensions::say(const QString& extension, const QString& text) {
    const Found* found = find(extension);
    if (!text.isEmpty() && found != nullptr && m_palette.isVisible()) {
        m_palette.setStatus(found->manifest.name + u": "_s + text);
    }
}

// --- What an extension says ---------------------------------------------------------------------

void Extensions::heard(const QString& extension, const core::ExtensionMessage& message) {
    using Said = core::ExtensionMessage::Kind;
    const Found* found = find(extension);
    if (found == nullptr) {
        return;
    }
    const QString view = viewAsking(extension, message.answers);
    switch (message.kind) {
    case Said::Page:
        showPage(extension, message);
        break;
    case Said::Card:
        showCard(extension, message);
        break;
    case Said::Error:
        if (!view.isEmpty()) {
            m_views[view].asked = 0;
            m_model.replacePage(pageOf(view));
            say(extension, message.text);
        }
        break;
    case Said::Toast:
        if (std::ranges::any_of(m_views,
                                [&](const View& open) { return open.extension == extension; })) {
            say(extension, message.text);
        }
        break;
    case Said::Notify:
        notify(*found, message);
        break;
    case Said::Close:
        // Only in answer to something the user did, so once each time; an extension that is not
        // asked cannot close the palette or show anything this way.
        if (!view.isEmpty()) {
            m_views[view].asked = 0;
            const QString name = found->manifest.name;
            m_palette.hide();
            if (!message.text.isEmpty()) {
                launch::notify(name, message.text);
            }
        }
        break;
    }
}

void Extensions::notify(const Found& found, const core::ExtensionMessage& message) {
    if (!found.manifest.permissions.notifications) {
        return;
    }
    QElapsedTimer& last = m_notified[found.manifest.id];
    if (last.isValid() && last.durationElapsed() < kNotifyPause) {
        return;
    }
    last.start();
    launch::notify(found.manifest.name + u": "_s + message.title, message.text);
}

void Extensions::showPage(const QString& extension, const core::ExtensionMessage& message) {
    const QString id = viewAsking(extension, message.answers);
    if (id.isEmpty()) {
        return; // The page is closed, or asked for something newer meanwhile.
    }
    View& view = m_views[id];
    view.asked = 0;
    m_palette.setStatus({}); // "Sending..." is over.
    core::ExtensionPage page = message.page;
    if (page.title.isEmpty()) {
        page.title = view.page.title;
    }
    if (view.loaded && page.name != view.page.name) {
        View next;
        next.extension = extension;
        next.page = page;
        next.loaded = true;
        (void)pushView(next);
        return;
    }
    if (page.kind == Kind::Form && !page.problems.isEmpty()) {
        for (core::ExtensionField& field : page.fields) {
            field.value = view.values.value(field.name, field.value);
        }
    }
    view.page = page;
    view.loaded = true;
    m_model.replacePage(pageOf(id));
}

void Extensions::ended(const QString& extension, const QString& problem) {
    for (auto card = m_cards.begin(); card != m_cards.end(); ++card) {
        if (card.key().startsWith(u"ext:"_s + extension + u'.')) {
            card->asked = 0;
        }
    }
    const QStringList open = m_views.keys();
    for (const QString& id : open) {
        const auto view = m_views.find(id);
        if (view == m_views.end() || view->extension != extension || view->asked == 0) {
            continue;
        }
        view->asked = 0;
        m_model.replacePage(pageOf(id));
    }
    say(extension, problem);
}

} // namespace daylayer::app
