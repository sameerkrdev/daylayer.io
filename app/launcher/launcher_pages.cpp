// SPDX-License-Identifier: GPL-3.0-or-later
// The palette's own pages and commands.
#include "core/palette/quick_link.h"
#include "core/palette/snippet.h"
#include "launch.h"
#include "launcher.h"
#include "palette.h"
#include "palette_model.h"
#include "platform/linux/portal.h"
#include "preferences.h"
#include "preview.h"
#include "sources.h"
#include "text_page.h"
#include "web.h"

#include <QBuffer>
#include <QClipboard>
#include <QColor>
#include <QDBusArgument>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusReply>
#include <QDir>
#include <QFileInfo>
#include <QGuiApplication>
#include <QHash>
#include <QImage>
#include <QImageReader>
#include <QJSValue>
#include <QMimeData>
#include <QQmlEngine>
#include <QRegularExpression>
#include <QUrl>

#include <algorithm>
#include <chrono>

namespace daylayer::app {

using namespace Qt::StringLiterals;

namespace {

using sources::item;
using After = PaletteAction::After;

constexpr qsizetype kMaxClipSize = 100'000;

const QString kScreenSaver = u"org.freedesktop.ScreenSaver"_s;

// The extension (ADR 0012) of a palette command; empty for commands that are always there.
QString extensionOf(const QString& id) {
    static const QHash<QString, QString> table{
        {u"palette.translate"_s, u"translate"_s},
        {u"app.widgets"_s, u"widgets"_s},
        {u"palette.cards-shown"_s, u"widgets"_s},
        {u"page.browser-history"_s, u"web"_s},
        {u"page.browser-tabs"_s, u"browser"_s},
        {u"page.link-from-tab"_s, u"browser"_s},
        {u"page.browser-ask"_s, u"browser"_s},
        {u"page.browser-summary"_s, u"browser"_s},
        {u"page.old-captures"_s, u"screenshot"_s},
        {u"page.files"_s, u"files"_s},
        {u"page.inside-files"_s, u"files"_s},
        {u"page.recent-files"_s, u"files"_s},
        {u"page.collection"_s, u"files"_s},
        {u"palette.files-read-again"_s, u"files"_s},
        {u"palette.newest-screenshot"_s, u"screenshot"_s},
        {u"page.computer"_s, u"systemCommands"_s},
        {u"page.media"_s, u"systemCommands"_s},
        {u"page.sound"_s, u"systemCommands"_s},
        {u"page.wifi"_s, u"systemCommands"_s},
        {u"page.bluetooth"_s, u"systemCommands"_s},
        {u"page.drives"_s, u"systemCommands"_s},
        {u"page.set-volume"_s, u"systemCommands"_s},
        {u"page.calculations"_s, u"calculator"_s},
        {u"page.schedule"_s, u"calendar"_s},
        {u"page.new-event"_s, u"calendar"_s},
        {u"palette.free-times"_s, u"calendar"_s},
        {u"page.docker"_s, u"docker"_s},
        {u"page.install"_s, u"terminal"_s},
        {u"palette.scripts"_s, u"terminal"_s},
        {u"page.new-script"_s, u"terminal"_s},
        {u"page.text"_s, u"developer"_s},
        {u"page.copied"_s, u"developer"_s},
        {u"page.projects"_s, u"developer"_s},
        {u"page.processes"_s, u"developer"_s},
        {u"page.monitor"_s, u"monitor"_s},
        {u"page.ports"_s, u"developer"_s},
        {u"page.services"_s, u"developer"_s},
        {u"palette.pick-color"_s, u"colorPicker"_s},
        {u"mouse.find"_s, u"mouse"_s},
        {u"mouse.ring"_s, u"mouse"_s},
        {u"mouse.lines"_s, u"mouse"_s},
        {u"mouse.next-screen"_s, u"mouse"_s},
        {u"page.clipboard"_s, u"clipboard"_s},
        {u"page.windows"_s, u"windows"_s},
        {u"page.new-window-command"_s, u"windows"_s},
        {u"page.save-layout"_s, u"windows"_s},
        {u"page.new-layout"_s, u"windows"_s},
        {u"page.window-keys"_s, u"windows"_s},
        {u"page.workspaces"_s, u"windows"_s},
        {u"page.app-volume"_s, u"systemCommands"_s},
        {u"page.games"_s, u"systemCommands"_s},
        {u"page.year"_s, u"systemCommands"_s},
        {u"page.focus-snooze"_s, u"focus"_s},
        {u"page.new-link"_s, u"links"_s},
        {u"page.links"_s, u"links"_s},
        {u"page.export-links"_s, u"links"_s},
        {u"page.import-links"_s, u"links"_s},
        {u"page.new-site"_s, u"web"_s},
        {u"page.ask"_s, u"ai"_s},
        {u"page.emoji"_s, u"emoji"_s},
        {u"page.snippets"_s, u"snippets"_s},
        {u"page.new-snippet"_s, u"snippets"_s},
        {u"page.export-snippets"_s, u"snippets"_s},
        {u"page.import-snippets"_s, u"snippets"_s},
        {u"page.snippet-library"_s, u"snippets"_s},
        {u"page.reminders"_s, u"everyday"_s},
        {u"page.awake"_s, u"awake"_s},
        {u"palette.awake"_s, u"awake"_s},
        {u"page.focus"_s, u"focus"_s},
        {u"page.focus-session"_s, u"focus"_s},
        {u"page.focus-category"_s, u"focus"_s},
        {u"page.focus-categories"_s, u"focus"_s},
        {u"page.todo"_s, u"everyday"_s},
        {u"palette.notes"_s, u"everyday"_s},
        {u"notes.toggle"_s, u"notes"_s},
        {u"notes.new"_s, u"notes"_s},
        {u"notes.today"_s, u"notes"_s},
        {u"page.search-notes"_s, u"notes"_s},
        {u"page.deleted-notes"_s, u"notes"_s},
        {u"page.add-to-note"_s, u"notes"_s},
        {u"palette.dictate"_s, u"dictation"_s},
        {u"palette.dictate-note"_s, u"dictation"_s},
        {u"palette.dictate-cancel"_s, u"dictation"_s},
        {u"palette.dictate-ai"_s, u"dictation"_s},
        {u"palette.dictate-copy"_s, u"dictation"_s},
        {u"palette.dictate-word"_s, u"dictation"_s},
        {u"page.dictations"_s, u"dictation"_s},
    };
    return id.startsWith(u"palette.translate-") ? u"translate"_s : table.value(id);
}

QDBusMessage screenSaverCall(const QString& method) {
    return QDBusMessage::createMethodCall(kScreenSaver, u"/org/freedesktop/ScreenSaver"_s,
                                          kScreenSaver, method);
}

} // namespace

void Launcher::openPicker(const QString& page, const QString& activationToken) {
    if (m_palette.isVisible() && m_model.hasPage(page)) {
        m_palette.hide();
        return;
    }
    m_palette.show(activationToken);
    openListPage(page);
}

void Launcher::openListPage(const QString& id) {
    if (!preferences::extensionOn(id)) {
        m_model.pushPage({.title = tr("Off"),
                          .placeholder = tr("This feature is off"),
                          .items = [this, id](const QString&) { return offRows({}, id); }});
        return;
    }
    m_typingAnswer = false;
    m_picker.begin();
    if (id == u"emoji") {
        m_model.pushPage(emojiPage());
    } else if (id == u"snippets") {
        m_model.pushPage(snippetPage());
    } else if (id == u"links") {
        m_model.pushPage(linkPage());
    } else {
        m_model.pushPage(clipboardPage());
    }
}

// On GNOME Wayland the clipboard can be read only while a Daylayer window has the keyboard, so
// this catches what is on it whenever the palette opens. The companion extension, where there is
// one, reports every copy.
void Launcher::rememberClip() {
    const QMimeData* data = QGuiApplication::clipboard()->mimeData();
    // Password managers mark what they copy.
    if (data == nullptr || data->hasFormat(u"x-kde-passwordManagerHint"_s)) {
        return;
    }
    if (m_picker.isOwn(data->text().toUtf8(), false)) {
        return;
    }
    const QList<QUrl> urls = data->urls();
    if (!urls.isEmpty() && std::ranges::all_of(urls, &QUrl::isLocalFile)) {
        QStringList paths;
        for (const QUrl& url : urls) {
            paths.append(url.toLocalFile());
        }
        m_history.addFiles(paths);
    } else if (data->hasText()) {
        m_history.addText(data->text(), {}, data->html(),
                          QString::fromUtf8(data->data(u"text/rtf"_s)));
    } else if (data->hasImage()) {
        QByteArray png;
        QBuffer buffer(&png);
        buffer.open(QIODevice::WriteOnly);
        qvariant_cast<QImage>(data->imageData()).save(&buffer, "PNG");
        m_history.addImage(png);
    }
    m_picker.refresh();
}

QString Launcher::textPageTitle() {
    return tr("Use the selected text");
}

QList<PaletteItem> Launcher::textRows(bool selected) {
    const QClipboard* clipboard = QGuiApplication::clipboard();
    // Files copied in the file manager.
    QStringList files;
    const QMimeData* data = clipboard->mimeData();
    const QList<QUrl> urls = data == nullptr ? QList<QUrl>() : data->urls();
    for (const QUrl& url : urls) {
        if (url.isLocalFile() && QFileInfo::exists(url.toLocalFile())) {
            files << url.toLocalFile();
        }
    }
    QString text;
    if (selected && clipboard->supportsSelection()) {
        text = clipboard->text(QClipboard::Selection).left(kMaxClipSize);
    }
    const bool copied = text.trimmed().isEmpty();
    if (copied && !files.isEmpty()) {
        return fileTools(files);
    }
    if (copied) {
        text = clipboard->text().left(kMaxClipSize);
    }
    if (text.trimmed().isEmpty()) {
        return {item({}, tr("Select or copy some text in any app first."), u"icon:info"_s, {})};
    }
    constexpr qsizetype kShown = 120;
    PaletteItem first = item({}, text.left(kShown).simplified(), u"icon:text"_s,
                             {sources::copyAction(tr("Copy as plain text"), text)});
    sources::addUseIn(first.actions, u"text"_s, text);
    first.kind = copied ? tr("Copied") : tr("Selected");
    first.text = text;
    const auto present = [this](const QVariantMap& preview) { emit m_model.presented(preview); };
    const auto save = [this](const QString& value) { editSnippet({}, value); };
    QList<PaletteItem> result{first};
    if (preferences::extensionOn(u"notes"_s)) {
        result << item({}, tr("Add to a note"), u"icon:note"_s,
                       {{.title = tr("Choose the note"),
                         .icon = u"note"_s,
                         .run =
                             [this, text] {
                                 m_model.pushPage(addToNotePage(text));
                                 return QString();
                             },
                         .after = After::Stay}});
    }
    if (preferences::extensionOn(u"translate"_s)) {
        result << item({}, tr("Translate it..."), u"icon:text"_s,
                       {{.title = tr("Open"), .icon = u"play"_s, .run = [this, text] {
                             m_palette.hide();
                             m_translate.open(text);
                             return QString();
                         }}});
    }
    return result + withApps(textItems(text, present, save)) + askAboutRows(text);
}

QString Launcher::keepAwake(std::chrono::minutes length) {
    releaseAwake();
    QDBusMessage call = screenSaverCall(u"Inhibit"_s);
    call << u"Daylayer"_s << tr("Keep the computer awake");
    constexpr int kTimeoutMs = 500;
    const QDBusReply<uint> reply =
        QDBusConnection::sessionBus().call(call, QDBus::Block, kTimeoutMs);
    if (!reply.isValid()) {
        emit awakeChanged();
        return tr("The desktop does not let Daylayer keep the screen on.");
    }
    m_awake = reply.value();
    if (length.count() > 0) {
        m_awakeEnd.start(length);
    }
    launch::tellState(tr("Awake mode is on"), awakeUntil());
    emit awakeChanged();
    return {};
}

QString Launcher::awakeUntil() const {
    if (!m_awakeEnd.isActive()) {
        return tr("Until you turn it off or quit Daylayer");
    }
    const QDateTime end = QDateTime::currentDateTime().addMSecs(m_awakeEnd.remainingTime());
    return tr("Until %1").arg(QLocale().toString(end.time(), QLocale::ShortFormat));
}

void Launcher::letSleep() {
    if (m_awake) {
        releaseAwake();
        launch::tellState(tr("Awake mode is off"), tr("The computer may sleep again."));
        emit awakeChanged();
    }
}

void Launcher::releaseAwake() {
    m_awakeEnd.stop();
    if (m_awake) {
        QDBusMessage call = screenSaverCall(u"UnInhibit"_s);
        call << *m_awake;
        QDBusConnection::sessionBus().asyncCall(call);
        m_awake.reset();
    }
}

QList<PaletteItem> Launcher::awakeRows() {
    using namespace std::chrono_literals;
    QList<PaletteItem> result;
    const auto add = [&result](const QString& title, const QString& icon,
                               const std::function<QString()>& run) {
        result.append(item({}, title, u"icon:"_s + icon,
                           {{.title = tr("Choose"), .icon = u"check"_s, .run = run}}));
    };
    if (m_awake) {
        add(tr("Let it sleep again"), u"power"_s, [this] {
            letSleep();
            return QString();
        });
    }
    add(tr("Until I turn it off"), u"theme"_s, [this] { return keepAwake(0min); });
    for (const auto& [title, length] :
         {std::pair(tr("For 30 minutes"), 30min), std::pair(tr("For 1 hour"), 60min),
          std::pair(tr("For 2 hours"), 120min), std::pair(tr("For 8 hours"), 480min)}) {
        add(title, u"timer"_s, [this, length] { return keepAwake(length); });
    }
    return result;
}

QList<PaletteItem> Launcher::contentRows(const QString& query) {
    QList<PaletteItem> result;
    const QStringList paths = m_content.search(query);
    for (const QString& line : paths) {
        const QUrl url = QUrl::fromEncoded(line.toLatin1());
        if (url.isLocalFile()) {
            result.append(sources::file(url.toLocalFile(), false));
        }
    }
    return withApps(result);
}

// What can be typed; Enter types it.
QList<PaletteItem> Launcher::helpRows() {
    const QList<std::pair<QString, QString>> examples{
        {u"> ping daylayer.io"_s, tr("Run a command")},
        {u":rocket"_s, tr("Emoji. In Daylayer's own text boxes too")},
        {u"@"_s, tr("Ask the AI, with a tool when some are on")},
        {u"!yt lofi"_s, tr("Search a site; ! lists them")},
        {u"?? anything"_s, tr("Search the web")},
        {u"~/Documents"_s, tr("Browse folders; / starts at the top")},
        {u"cb"_s, tr("An alias: opens the clipboard history. Ctrl+K on a command gives it one")},
        {u"12% of 80"_s, tr("Calculate")},
        {u"10 km in miles"_s, tr("Convert units")},
        {u"20 usd in eur"_s, tr("Convert money")},
        {u"time in tokyo"_s, tr("The time elsewhere")},
        {u"days until 25 dec"_s, tr("Count days")},
        {u"#356ac3"_s, tr("A colour's codes")},
        {u"timer 10 min tea"_s, tr("Start a timer")},
        {u"remind me at 17:30 to call"_s, tr("Be reminded")},
        {u"ask why is the sky blue"_s, tr("Ask an AI, if one is installed")},
        {u"weather delhi"_s, tr("The weather")},
        {u"define serendipity"_s, tr("What a word means")},
        {u"todo buy milk"_s, tr("Add to the to-do list")},
        {u"note an idea"_s, tr("Write down a note")},
        {u"password 24"_s, tr("Make a password; also uuid, lorem, dice (2d6), coin, pick a, b")},
        {u"sha256 hello"_s, tr("Change a text; also base64, json, jwt, upper, snake, urlencode")},
        {u"unix 1700000000"_s, tr("Read a Unix time")}};
    QList<PaletteItem> result;
    for (const auto& [example, what] : examples) {
        PaletteItem row = item({}, example, u"icon:keyboard"_s,
                               {{.title = tr("Try it"),
                                 .icon = u"play"_s,
                                 .run =
                                     [this, text = example] {
                                         m_model.popPage();
                                         m_palette.search(text);
                                         return QString();
                                     },
                                 .after = After::Stay}});
        row.subtitle = what;
        result.append(row);
    }
    return result;
}

PaletteItem Launcher::pageCommand(const QString& id, const QString& icon,
                                  const QStringList& keywords, const PalettePage& page) {
    PaletteItem command = item(u"page."_s + id, page.title, u"icon:"_s + icon,
                               {{.title = tr("Open"),
                                 .icon = u"play"_s,
                                 .run =
                                     [this, page] {
                                         m_model.pushPage(page);
                                         return QString();
                                     },
                                 .after = After::Stay}});
    command.keywords = keywords;
    return command;
}

QList<PaletteItem> Launcher::commands() {
    const auto command = [](const QString& id, const QString& title, const QString& icon,
                            const QStringList& keywords, const std::function<QString()>& run,
                            After after) {
        PaletteItem result =
            item(id, title, u"icon:"_s + icon,
                 {{.title = tr("Run"), .icon = u"play"_s, .run = run, .after = after}});
        result.keywords = keywords;
        return result;
    };
    QList<PaletteItem> result;
    result << pageCommand(u"text"_s, u"text"_s,
                          {u"selection universal actions transform translate qr code case json"_s},
                          {.title = textPageTitle(),
                           .placeholder = tr("What to do with it"),
                           .items = [this](const QString&) { return textRows(true); }});
    result << pageCommand(u"copied"_s, u"clipboard"_s,
                          {u"clipboard paste transform translate qr code case json"_s},
                          {.title = tr("Use the copied text"),
                           .placeholder = tr("What to do with it"),
                           .items = [this](const QString&) { return textRows(false); }});
    result << pageCommand(u"files"_s, u"folder"_s, {u"find documents folders"_s}, fileSearchPage());
    result << command(
        u"palette.files-read-again"_s, tr("Read the file names again"), u"folder"_s,
        {u"reindex refresh rebuild file search index"_s},
        [this] {
            m_fileIndex.readAgain();
            return tr("Reading the file names again.");
        },
        After::Stay);
    result << command(
        u"palette.cards-shown"_s, tr("Hide or show the palette's cards"), u"layers"_s,
        {u"widgets toggle row"_s},
        [this] {
            setPreference(u"widgetsShown"_s, cardSetting("widgetsShown") == u"false");
            m_model.refreshWidgets();
            return QString();
        },
        After::Stay);
    if (m_content.isAvailable()) {
        result << pageCommand(u"inside-files"_s, u"search"_s,
                              {u"content full text grep documents"_s},
                              {.title = tr("Search inside files"),
                               .placeholder = tr("Type a word that is in the file"),
                               .items = [this](const QString& query) { return contentRows(query); },
                               .filtered = false});
    }
    result << pageCommand(
        u"recent-files"_s, u"folder"_s, {u"last opened downloads documents"_s},
        {.title = tr("Recent files"),
         .placeholder = tr("Search recent files"),
         .items = [this](const QString&) { return withApps(sources::recentFiles()); }});
    result << pageCommand(u"projects"_s, u"folder"_s, {u"git code repository editor vscode"_s},
                          {.title = tr("Projects"),
                           .placeholder = tr("Search Git projects"),
                           .items = [](const QString&) { return sources::projects(); }});
    // Their pages are made when they open, as what is in them and whether it can be pasted change.
    for (const auto& [id, title, icon, keywords] :
         {std::tuple{u"emoji"_s, tr("Emoji and symbols"), u"emoji"_s,
                     u"smiley symbols characters"_s},
          std::tuple{u"clipboard"_s, tr("Clipboard history"), u"clipboard"_s, u"paste copied"_s},
          std::tuple{u"snippets"_s, tr("Snippets"), u"text"_s, u"text templates canned"_s},
          std::tuple{u"links"_s, tr("Quick links"), u"link"_s,
                     u"quicklinks bookmarks search all hidden"_s}}) {
        PaletteItem opener = item(u"page."_s + id, title, u"icon:"_s + icon,
                                  {{.title = tr("Open"),
                                    .icon = u"play"_s,
                                    .run =
                                        [this, id] {
                                            openListPage(id);
                                            return QString();
                                        },
                                    .after = After::Stay}});
        opener.keywords = {keywords};
        result << opener;
    }
    result << pageCommand(u"processes"_s, u"grid"_s, {u"kill quit task manager running stop"_s},
                          {.title = tr("Running programs"),
                           .placeholder = tr("Search running programs"),
                           .items = [](const QString&) { return sources::processes(); }});
    result << pageCommand(u"ports"_s, u"link"_s,
                          {u"port localhost server listening kill network"_s},
                          {.title = tr("Network ports in use"),
                           .placeholder = tr("Search ports, such as 3000"),
                           .items = [](const QString&) { return sources::ports(); }});
    result << pageCommand(u"computer"_s, u"info"_s,
                          {u"system information memory cpu disk battery ip address uptime"_s},
                          {.title = tr("About this computer"),
                           .placeholder = tr("Search"),
                           .items = [](const QString&) { return sources::systemInfo(); }});
    result << pageCommand(u"reminders"_s, u"bell"_s, {u"alarm timer countdown"_s},
                          {.title = tr("Timers and reminders"),
                           .placeholder = tr("Search reminders"),
                           .items = [this](const QString&) { return m_reminders.list(); }});
    result << pageCommand(u"awake"_s, u"theme"_s, {u"caffeine coffee no sleep screen on"_s},
                          {.title = tr("Keep the computer awake"),
                           .placeholder = tr("For how long"),
                           .items = [this](const QString&) { return awakeRows(); }});
    result << pageCommand(u"help"_s, u"info"_s, {u"examples tips cheat sheet commands"_s},
                          {.title = tr("What can I type?"),
                           .placeholder = tr("Search examples"),
                           .items = [this](const QString&) { return helpRows(); }});
    result << pageCommand(u"calculations"_s, u"calculator"_s, {u"math history calculator"_s},
                          {.title = tr("Calculator history"),
                           .placeholder = tr("Calculate, convert or search past answers"),
                           .items = [this](const QString& query) { return calculationRows(query); },
                           .filtered = false});
    result += clipboardCommands();
    result += snippetCommands();
    result += noteCommands();
    result << command(
        u"page.monitor"_s, tr("Resource monitor"), u"monitor"_s,
        {u"system activity task manager processor cpu memory ram temperature network"_s},
        [this] {
            m_palette.hide();
            m_monitor.show();
            return QString();
        },
        After::Hide);
    result += desktopWidgetCommands();
    result += mouseCommands();
    result << command(
        u"palette.awake"_s,
        m_awake ? tr("Let the computer sleep again") : tr("Keep awake until I turn it off"),
        u"theme"_s, {u"caffeine coffee no sleep screen on toggle always"_s},
        [this] { return m_awake ? (letSleep(), QString()) : keepAwake({}); }, After::Hide);
    result += translateCommands();
    result << command(
        u"palette.scripts"_s, tr("Open the scripts folder"), u"folder"_s,
        {u"script commands custom"_s},
        [this] {
            const QString folder = sources::scriptFolder();
            if (!QDir().mkpath(folder)) {
                return tr("Could not create the folder.");
            }
            m_reload.start(); // Watches it from now on.
            return launch::open(QUrl::fromLocalFile(folder));
        },
        After::Hide);
    result << command(
        u"palette.pick-color"_s, tr("Pick a colour from the screen"), u"picker"_s,
        {u"color eyedropper hex"_s},
        [this] {
            pickColor();
            return QString();
        },
        After::Hide);
    result << newScriptCommand();
    result << pageCommand(u"uses"_s, u"search"_s,
                          {u"fallback commands order web search ai what you typed no results"_s},
                          usesPage());
    if (m_store.hasLearned()) {
        result << command(
            u"palette.forget-learned"_s, tr("Forget what I type to find things"), u"trash"_s,
            {u"clear learned ranking search history reset"_s},
            [this] {
                m_store.forgetLearned();
                return tr("Forgotten. The search learns anew from now on.");
            },
            After::Stay);
    }
    result << pageCommand(u"theme"_s, u"theme"_s,
                          {u"themes colours colors dark light appearance switch"_s},
                          {.title = tr("Switch theme"),
                           .placeholder = tr("Search themes"),
                           .items = [this](const QString&) { return themeRows(); }});
    result += toolCommands();
    result += browserCommands();
    result += calendarCommands();
    result.removeIf([](const PaletteItem& entry) {
        if (entry.id == u"page.captures") { // Belongs to both.
            return !preferences::screenshotEnabled() && !preferences::recordingEnabled();
        }
        // These two were part of a larger feature before they got their own.
        if ((entry.id == u"page.awake" && preferences::extensionOn(u"everyday"_s)) ||
            (entry.id == u"palette.pick-color" && preferences::extensionOn(u"developer"_s))) {
            return false;
        }
        const QString extension = extensionOf(entry.id);
        return !extension.isEmpty() && !preferences::extensionOn(extension);
    });
    return result;
}

// The widgets on the desktop; everything here can also be done with the mouse on them.
QList<PaletteItem> Launcher::desktopWidgetCommands() {
    if (!preferences::extensionOn(u"desktopWidgets"_s)) {
        return {};
    }
    const auto command = [](const QString& id, const QString& title, const QString& icon,
                            const QString& keywords, const std::function<QString()>& run) {
        PaletteItem result = item(id, title, u"icon:"_s + icon,
                                  {{.title = tr("Run"), .icon = u"play"_s, .run = run}});
        result.keywords = {keywords};
        return result;
    };
    const bool hidden = m_desktop.isHidden();
    const bool locked = m_desktop.isLocked();
    return {command(u"desk.edit"_s, tr("Edit widgets"), u"grid"_s, u"desktop add gallery move"_s,
                    [this] { return m_desktop.show(u"edit"_s); }),
            command(u"desk.peek"_s, tr("Show widgets above the windows"), u"layers"_s,
                    u"desktop peek front"_s, [this] { return m_desktop.show(u"peek"_s); }),
            command(u"desk.note"_s, tr("New sticky note on the desktop"), u"note"_s,
                    u"add memo post widget"_s,
                    [this] {
                        const QString problem = m_desktop.add(u"note"_s);
                        return problem.isEmpty() ? m_desktop.show(u"note"_s) : problem;
                    }),
            command(u"desk.hide"_s, hidden ? tr("Show the widgets again") : tr("Hide all widgets"),
                    u"layers"_s, u"desktop show hide"_s,
                    [this, hidden] {
                        m_desktop.setHidden(!hidden);
                        return QString();
                    }),
            command(u"desk.lock"_s, locked ? tr("Unlock the widgets") : tr("Lock the widgets"),
                    u"layers"_s, u"desktop move fixed"_s, [this, locked] {
                        m_desktop.setLocked(!locked);
                        launch::tellState(locked ? tr("The widgets can be moved")
                                                 : tr("The widgets are locked"));
                        return QString();
                    })};
}

QList<PaletteItem> Launcher::mouseCommands() {
    const auto command = [](const QString& id, const QString& title, const QString& icon,
                            const QString& keywords, const std::function<QString()>& run) {
        PaletteItem result = item(id, title, u"icon:"_s + icon,
                                  {{.title = tr("Run"), .icon = u"play"_s, .run = run}});
        result.keywords = {keywords};
        return result;
    };
    const auto once = [this](const QString& what, const QString& otherwise) {
        return [this, what, otherwise] {
            if (!Companion::isRunning()) {
                return m_desktopParts.missing();
            }
            m_companion.mouse(what, [otherwise](bool done) {
                if (!done) {
                    launch::notify(otherwise, {});
                }
            });
            return QString();
        };
    };
    const auto turn = [this](const char* name) {
        return [this, name] {
            if (!Companion::isRunning()) {
                return m_desktopParts.missing();
            }
            m_preferences->setProperty(name, !m_preferences->property(name).toBool());
            return QString();
        };
    };
    const QString old = tr("Log out and in once, so that GNOME loads the new extension.");
    return {command(u"mouse.find"_s, tr("Find my mouse"), u"search"_s,
                    u"pointer cursor locate spotlight light"_s, once(u"find"_s, old)),
            command(u"mouse.ring"_s, tr("Ring around the mouse, on or off"), u"marker"_s,
                    u"pointer cursor highlight click presentation"_s, turn("mouseRing")),
            command(u"mouse.lines"_s, tr("Lines through the mouse, on or off"), u"plus"_s,
                    u"pointer cursor crosshair"_s, turn("mouseLines")),
            command(u"mouse.next-screen"_s, tr("Mouse to the next screen"), u"monitor"_s,
                    u"pointer cursor jump display warp"_s,
                    once(u"next-screen"_s, tr("There is only one screen.")))};
}

PaletteItem Launcher::newScriptCommand() {
    PaletteItem command = item(
        u"page.new-script"_s, tr("New script"), u"icon:pen"_s,
        {{.title = tr("Open"),
          .icon = u"play"_s,
          .run =
              [this] {
                  ask(tr("New script"), tr("Type a name, then press Enter"),
                      [this](const QString& title) {
                          const auto choice = [title](const QString& name,
                                                      core::ScriptLanguage language) {
                              return item({}, name, u"icon:text"_s,
                                          {{.title = tr("Create and open"),
                                            .icon = u"check"_s,
                                            .run = [title, language] {
                                                return sources::newScript(title, language);
                                            }}});
                          };
                          m_model.pushPage(
                              {.title = tr("New script"),
                               .placeholder = tr("Which language"),
                               .items =
                                   [rows =
                                        QList<PaletteItem>{
                                            choice(tr("Shell"), core::ScriptLanguage::Shell),
                                            choice(tr("Python"), core::ScriptLanguage::Python)}](
                                       const QString&) { return rows; }});
                          m_reload.start(); // Watches a new folder from now on.
                          return QString();
                      });
                  return QString();
              },
          .after = After::Stay}});
    command.keywords = {u"create script command template bash python"_s};
    return command;
}

// Enter uses a theme and stays, to look at the next one.
QList<PaletteItem> Launcher::themeRows() {
    const auto single = [this](const char* name) {
        return m_palette.engine().singletonInstance<QObject*>("Daylayer", name);
    };
    QObject* preferences = single("Preferences");
    const QObject* catalog = single("ThemeCatalog");
    if (preferences == nullptr || catalog == nullptr) {
        return {};
    }
    QVariant themes = catalog->property("all");
    if (themes.canConvert<QJSValue>()) {
        themes = themes.value<QJSValue>().toVariant();
    }
    QList<PaletteItem> rows;
    const auto add = [&rows, preferences](const QString& title, const QString& name, bool dark) {
        const char* key = dark ? "themeDark" : "themeLight";
        const bool used = preferences->property(key).toString() == name;
        PaletteItem row = item({}, title, used ? u"icon:check"_s : u"icon:theme"_s,
                               {{.title = tr("Use"),
                                 .icon = u"check"_s,
                                 .run =
                                     [preferences, key, name, dark] {
                                         preferences->setProperty(key, name);
                                         return dark ? tr("Used while the desktop is dark.")
                                                     : tr("Used while the desktop is light.");
                                     },
                                 .after = After::Stay}});
        row.kind = dark ? tr("Dark") : tr("Light");
        rows.append(row);
    };
    add(tr("Daylayer light"), {}, false);
    add(tr("Daylayer dark"), {}, true);
    const QVariantList all = themes.toList();
    for (const QVariant& entry : all) {
        const QVariantMap theme = entry.toMap();
        const QString name = theme.value(u"name"_s).toString();
        add(name, name, theme.value(u"dark"_s).toBool());
    }
    return rows;
}

QString Launcher::featureOf(const QString& id) {
    if (id == u"capture.record") {
        return u"recording"_s;
    }
    if (id == u"capture.read-text") {
        return u"reader"_s;
    }
    if (id == u"capture.measure") {
        return u"ruler"_s;
    }
    static const QList<std::pair<QString, QString>> kPrefixes{
        {u"system."_s, u"systemCommands"_s},
        {u"window."_s, u"windows"_s},
        {u"look."_s, u"look"_s},
        {u"focus."_s, u"focus"_s},
        {u"capture."_s, u"screenshot"_s},
        {u"page.captures"_s, u"screenshot"_s},
        {u"page.ai."_s, u"ai"_s},
        {u"ai."_s, u"ai"_s},
        {u"app:"_s, u"apps"_s},
        {u"script:"_s, u"terminal"_s},
        {u"ssh:"_s, u"terminal"_s},
        {u"link:"_s, u"links"_s},
        {u"clipboard."_s, u"clipboard"_s},
        {u"ext:"_s, u"extensions"_s},
        {u"desk."_s, u"desktopWidgets"_s},
        {u"media."_s, u"media"_s},
        {u"dev.containers"_s, u"docker"_s},
        {u"dev."_s, u"developer"_s},
        {u"app.store"_s, u"extensions"_s},
    };
    for (const auto& [prefix, feature] : kPrefixes) {
        if (id.startsWith(prefix)) {
            return feature;
        }
    }
    return extensionOf(id);
}

bool Launcher::belongsTo(const QString& id, const QString& feature) {
    static const QRegularExpression desktops(
        u"^window\\.(workspace-(next|previous)|(next|previous)-workspace|overview|"
        "((follow-)?to-)?desktop-[1-9])$"_s);
    static const QRegularExpression gestures(
        u"^window\\.(workspace-(next|previous)|overview|apps|last-window|show-desktop|maximize|"
        "fullscreen|minimize|close|notifications|quick-settings)$"_s);
    return featureOf(id) == feature || (feature == u"desktops" && desktops.match(id).hasMatch()) ||
           (feature == u"gestures" && gestures.match(id).hasMatch());
}

void Launcher::pickColor() {
    m_palette.hide();
    auto* request = platform::PortalRequest::call(u"org.freedesktop.portal.Screenshot"_s,
                                                  u"PickColor"_s, {QString(), QVariantMap()});
    connect(request, &platform::PortalRequest::finished, this,
            [this](uint code, const QVariantMap& results) {
                if (code != 0) {
                    return;
                }
                const auto value = results.value(u"color"_s).value<QDBusArgument>();
                double red = 0;
                double green = 0;
                double blue = 0;
                value.beginStructure();
                value >> red >> green >> blue;
                value.endStructure();
                // The palette shows the colour's codes: the clipboard takes them only after a
                // key press.
                m_palette.show({});
                m_palette.search(QColor::fromRgbF(static_cast<float>(red),
                                                  static_cast<float>(green),
                                                  static_cast<float>(blue))
                                     .name());
            });
}

} // namespace daylayer::app
