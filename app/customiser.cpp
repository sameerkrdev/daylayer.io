// SPDX-License-Identifier: GPL-3.0-or-later
#include "customiser.h"

#include "core/look/bar_order.h"
#include "core/look/look_settings.h"
#include "core/look/theme_scan.h"
#include "launcher/companion.h"
#include "launcher/launch.h"
#include "output_files.h"
#include "platform/linux/portal.h"

#include <QCryptographicHash>
#include <QDebug>
#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QImage>
#include <QImageReader>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QQmlComponent>
#include <QQmlEngine>
#include <QQuickWindow>
#include <QSaveFile>
#include <QSettings>
#include <QStandardPaths>
#include <QUrl>

#include <algorithm>
#include <chrono>
#include <utility>

namespace daylayer::app {

using namespace Qt::StringLiterals;
using namespace std::chrono_literals;

namespace {

constexpr auto kWrite = 80ms;      // Sliders change many times a second.
constexpr qint64 kSameStep = 1500; // Milliseconds in which changes of one setting are one step.
constexpr qsizetype kMostSteps = 200;
constexpr qsizetype kMostLooks = 50;
constexpr int kMostPictures = 400;

constexpr auto kColorScheme = "org.gnome.desktop.interface/color-scheme"_L1;
constexpr auto kAccent = "org.gnome.desktop.interface/accent-color"_L1;
constexpr auto kPicture = "org.gnome.desktop.background/picture-uri"_L1;
constexpr auto kPictureDark = "org.gnome.desktop.background/picture-uri-dark"_L1;
constexpr auto kPictureOptions = "org.gnome.desktop.background/picture-options"_L1;
constexpr auto kApp = "daylayer.app/"_L1; // Daylayer's own preferences, by their names.
constexpr auto kShellTheme = "daylayer.shell/theme"_L1;
constexpr auto kBarOrder = "daylayer.bar/order"_L1;
constexpr auto kClock = "daylayer.bar/clock"_L1;

const QStringList& pictureNames() {
    static const QStringList names{u"*.jpg"_s, u"*.jpeg"_s, u"*.png"_s, u"*.webp"_s};
    return names;
}

QByteArray toJson(const core::LookValues& values) {
    QJsonObject object;
    for (auto it = values.begin(); it != values.end(); ++it) {
        object.insert(it.key(), QJsonValue::fromVariant(it.value()));
    }
    return QJsonDocument(object).toJson(QJsonDocument::Compact);
}

// Only settings of the table. The values need not be allowed ones: GNOME had them.
core::LookValues fromJson(const QByteArray& json) {
    core::LookValues values;
    const QJsonObject object = QJsonDocument::fromJson(json).object();
    for (auto it = object.begin(); it != object.end(); ++it) {
        if (core::lookSetting(it.key()) != nullptr) {
            values.insert(it.key(), it.value().toVariant());
        }
    }
    return values;
}

QString homePath(const QString& path) {
    return QDir::homePath() + path;
}

// Schemas that an extension brings in its own folder, where `gsettings` needs to be told of them.
QHash<QString, QString> schemaFolders(const QStringList& active) {
    static const QHash<QString, QString> known{
        {u"gtk4-ding@smedius.gitlab.com"_s, u"org.gnome.shell.extensions.gtk4-ding"_s},
        {u"ding@rastersoft.com"_s, u"org.gnome.shell.extensions.ding"_s},
        {u"dash-to-dock@micxgx.gmail.com"_s, u"org.gnome.shell.extensions.dash-to-dock"_s}};
    QHash<QString, QString> result;
    for (const QString& uuid : active) {
        const QString schema = known.value(uuid);
        const QString folder =
            homePath(u"/.local/share/gnome-shell/extensions/%1/schemas"_s.arg(uuid));
        if (!schema.isEmpty() && QFile::exists(folder + u"/gschemas.compiled"_s)) {
            result.insert(schema, folder);
        }
    }
    return result;
}

// Extensions that change what this window does too.
QString nameOfOther(const QString& uuid) {
    static const QHash<QString, QString> known{
        {u"blur-my-shell@aunetx"_s, u"Blur my Shell"_s},
        {u"just-perfection-desktop@just-perfection"_s, u"Just Perfection"_s},
        {u"dash-to-panel@jderose9.github.com"_s, u"Dash to Panel"_s},
        {u"hidetopbar@mathieu.bidon.ca"_s, u"Hide Top Bar"_s},
        {u"openbar@neuromorph"_s, u"Open Bar"_s},
        {u"user-theme@gnome-shell-extensions.gcampax.github.com"_s, u"User Themes"_s},
        {u"kiwi@kemma"_s, u"Kiwi"_s},
        {u"unite@hardpixel.eu"_s, u"Unite"_s},
        {u"vertical-workspaces@G-dH.github.com"_s, u"V-Shell (Vertical Workspaces)"_s}};
    return known.value(uuid);
}

core::ThemeKind kindOf(const QString& kind) {
    if (kind == u"shell") {
        return core::ThemeKind::Shell;
    }
    if (kind == u"icons") {
        return core::ThemeKind::Icons;
    }
    if (kind == u"cursors") {
        return core::ThemeKind::Cursors;
    }
    return kind == u"sounds" ? core::ThemeKind::Sounds : core::ThemeKind::Gtk;
}

// Themes that a look names must be here; `missing` gets the names of those that are not.
bool isHere(const QString& id, const QString& value, QStringList& missing) {
    static const QHash<QString, core::ThemeKind> kinds{
        {u"org.gnome.desktop.interface/gtk-theme"_s, core::ThemeKind::Gtk},
        {u"org.gnome.desktop.interface/icon-theme"_s, core::ThemeKind::Icons},
        {u"org.gnome.desktop.interface/cursor-theme"_s, core::ThemeKind::Cursors},
        {u"org.gnome.desktop.sound/theme-name"_s, core::ThemeKind::Sounds},
        {QString(kShellTheme), core::ThemeKind::Shell}};
    const auto kind = kinds.constFind(id);
    const bool picture = id == kPicture || id == kPictureDark;
    if (value.isEmpty() || (kind == kinds.cend() && !picture)) {
        return true;
    }
    // GTK has themes of its own that are in no folder, so its names are not checked.
    if (picture ? QFile::exists(QUrl(value).toLocalFile())
                : *kind == core::ThemeKind::Gtk ||
                      core::themesIn(*kind, core::themeFolders(*kind, QDir::homePath()))
                          .contains(value)) {
        return true;
    }
    missing.append(picture ? QUrl(value).fileName() : value);
    return false;
}

} // namespace

Customiser::Customiser(QQmlEngine& engine, Companion& companion, QObject* parent)
    : QObject(parent), m_engine(engine), m_companion(companion),
      m_preferences(engine.singletonInstance<QObject*>("Daylayer", "Preferences")) {
    const QSettings settings;
    m_before = fromJson(settings.value(u"look/before"_s).toByteArray());
    const QJsonArray looks =
        QJsonDocument::fromJson(settings.value(u"look/looks"_s).toByteArray()).array();
    for (const QJsonValue look : looks) {
        const core::ReadLook read = core::lookFromJson(QJsonDocument(look.toObject()).toJson());
        if (read.error.isEmpty()) {
            m_looks.append(read.look);
        }
    }
    m_values = core::ownLookValues();
    const core::LookValues own = fromJson(settings.value(u"look/own"_s).toByteArray());
    for (auto it = own.begin(); it != own.end(); ++it) {
        const core::LookSetting& setting = *core::lookSetting(it.key());
        const std::optional<QVariant> value = core::lookValue(setting, it.value());
        if (setting.isOwn() && value) {
            m_values.insert(it.key(), *value);
        }
    }
    m_write.setSingleShot(true);
    m_write.setInterval(kWrite);
    connect(&m_write, &QTimer::timeout, this, &Customiser::writeNext);
    m_push.setSingleShot(true);
    m_push.setInterval(kWrite);
    connect(&m_push, &QTimer::timeout, this, &Customiser::push);
    connect(&m_companion, &Companion::came, this, [this] {
        m_pushed = false; // It starts with nothing.
        push();
    });
    if (m_preferences != nullptr) {
        connect(m_preferences, SIGNAL(lookEnabledChanged()), this, SLOT(push()));
    }
    QTimer::singleShot(0, this, &Customiser::push);
}

void Customiser::open(const QString& activationToken) {
    if (!activationToken.isEmpty()) {
        qputenv("XDG_ACTIVATION_TOKEN", activationToken.toUtf8());
    }
    look();
    if (!m_window.isNull()) {
        m_window->show();
        m_window->raise();
        m_window->requestActivate();
        return;
    }
    QQmlComponent component(&m_engine, "Daylayer", "LookWindow");
    QObject* object =
        component.createWithInitialProperties({{u"backend"_s, QVariant::fromValue(this)}});
    m_window = qobject_cast<QQuickWindow*>(object);
    if (m_window.isNull()) {
        qWarning().noquote() << "Could not load the customisation window:"
                             << component.errorString();
        delete object;
        return;
    }
    connect(m_window, &QQuickWindow::closing, m_window, &QObject::deleteLater);
    connect(m_window, &QWindow::activeChanged, this, [this] {
        if (!m_window.isNull() && m_window->isActive()) {
            read(); // GNOME's own settings may have been open meanwhile.
        }
    });
    m_window->show();
    m_window->requestActivate();
}

bool Customiser::isOn() const {
    return m_preferences != nullptr && m_preferences->property("lookEnabled").toBool();
}

void Customiser::say(const QString& message) {
    m_message = message;
    emit changed();
}

QVariantMap Customiser::values() const {
    QVariantMap result;
    for (auto it = m_values.begin(); it != m_values.end(); ++it) {
        result.insert(it.key(), it.value());
    }
    return result;
}

QString Customiser::missing() const {
    if (!Companion::isRunning()) {
        return tr("The top bar's look, blur, the shell theme, animation speed and the dock's "
                  "corners need Daylayer's GNOME extension. The rest works without it.");
    }
    return m_old ? Companion::oldExtension() : QString();
}

// Reading.

void Customiser::look() {
    launch::run({.command = {u"gnome-extensions"_s, u"list"_s, u"--active"_s},
                 .input = {},
                 .directory = {}},
                this, [this](const QString& text, bool ok) {
                    findExtensions(ok ? text.split(u'\n', Qt::SkipEmptyParts) : QStringList());
                });
}

void Customiser::findExtensions(const QStringList& active) {
    m_dock.clear();
    m_icons.clear();
    m_others.clear();
    for (const QString& raw : active) {
        const QString uuid = raw.trimmed();
        if (uuid == u"ubuntu-dock@ubuntu.com") {
            m_dock = u"Ubuntu Dock"_s;
        } else if (uuid == u"dash-to-dock@micxgx.gmail.com") {
            m_dock = u"Dash to Dock"_s;
        } else if (uuid == u"ding@rastersoft.com") {
            m_icons = u"org.gnome.shell.extensions.ding"_s;
        } else if (uuid == u"gtk4-ding@smedius.gitlab.com") {
            m_icons = u"org.gnome.shell.extensions.gtk4-ding"_s;
        } else if (const QString name = nameOfOther(uuid); !name.isEmpty()) {
            m_others.append(QVariantMap{{u"uuid"_s, uuid}, {u"name"_s, name}});
        }
    }
    m_folders = schemaFolders(active);
    emit extensionsChanged();
    read();
}

void Customiser::follow() {
    if (!m_window.isNull()) {
        read();
    }
}

void Customiser::read() {
    if (m_reading || m_writing || !m_queue.isEmpty()) {
        m_readAgain = true;
        return;
    }
    m_reading = true;
    m_readAgain = false;
    m_read.clear();
    m_toRead = m_folders.keys();
    launch::run({.command = {u"gsettings"_s, u"list-recursively"_s}, .input = {}, .directory = {}},
                this, [this](const QString& text, bool ok) {
                    if (ok) {
                        m_read = core::readLookValues(text);
                    } else {
                        say(tr("Could not read GNOME's settings: %1").arg(text.left(200)));
                    }
                    readNext();
                });
}

// The schemas in extensions' folders, then all of it is shown.
void Customiser::readNext() {
    if (!m_toRead.isEmpty()) {
        const QString schema = m_toRead.takeFirst();
        launch::run({.command = {u"gsettings"_s, u"--schemadir"_s, m_folders.value(schema),
                                 u"list-recursively"_s, schema},
                     .input = {},
                     .directory = {}},
                    this, [this](const QString& text, bool ok) {
                        if (ok) {
                            m_read.insert(core::readLookValues(text));
                        }
                        readNext();
                    });
        return;
    }
    m_reading = false;
    if (m_writing || !m_queue.isEmpty()) {
        m_readAgain = true; // Changed meanwhile: what was read is old.
        return;
    }
    for (auto it = m_values.begin(); it != m_values.end(); ++it) {
        if (core::lookSetting(it.key())->isOwn()) {
            m_read.insert(it.key(), it.value());
        }
    }
    m_values = m_read;
    if (m_preferences != nullptr) {
        for (const QString& id : {u"daylayer.app/theme"_s, u"daylayer.app/accentColor"_s}) {
            m_values.insert(id, m_preferences->property(id.sliced(kApp.size()).toLatin1()));
        }
    }
    emit changed();
    if (m_readAgain) {
        read();
    }
}

// Changing.

core::LookValues Customiser::allowed(const QVariantMap& values) {
    core::LookValues result;
    for (auto it = values.begin(); it != values.end(); ++it) {
        const core::LookSetting* setting = core::lookSetting(it.key());
        if (setting == nullptr || !m_values.contains(it.key())) {
            continue;
        }
        if (const std::optional<QVariant> value = core::lookValue(*setting, it.value())) {
            result.insert(it.key(), *value);
        }
    }
    return result;
}

void Customiser::change(const QString& id, const QVariant& value) {
    changeAll({{id, value}});
}

void Customiser::changeAll(const QVariantMap& values) {
    core::LookValues wanted = allowed(values);
    // The bar's order has the clock's place, too.
    if (wanted.contains(kClock) && !wanted.contains(kBarOrder)) {
        const core::BarOrder order =
            core::readBarOrder(m_values.value(kBarOrder).toString()).value_or(core::BarOrder());
        if (!order.isEmpty()) {
            wanted.insert(kBarOrder, core::writtenBarOrder(core::withClockIn(
                                         order, wanted.value(kClock).toString())));
        }
    }
    if (m_preferences != nullptr && m_preferences->property("lookFollow").toBool()) {
        // Daylayer has fewer accents than GNOME.
        static const QHash<QString, QString> accents{
            {u"blue"_s, u"blue"_s},     {u"teal"_s, u"teal"_s},     {u"green"_s, u"green"_s},
            {u"yellow"_s, u"orange"_s}, {u"orange"_s, u"orange"_s}, {u"red"_s, u"orange"_s},
            {u"pink"_s, u"pink"_s},     {u"purple"_s, u"purple"_s}, {u"slate"_s, u"blue"_s},
            {u"brown"_s, u"orange"_s}};
        if (wanted.contains(kAccent)) {
            wanted.insert(u"daylayer.app/accentColor"_s,
                          accents.value(wanted.value(kAccent).toString(), u"orange"_s));
        }
        if (wanted.contains(kColorScheme)) {
            wanted.insert(u"daylayer.app/theme"_s, u"system"_s);
        }
    }
    m_message.clear();
    apply(wanted, true);
}

void Customiser::apply(const core::LookValues& values, bool step) {
    core::LookValues before;
    for (auto it = values.begin(); it != values.end(); ++it) {
        if (m_values.contains(it.key()) && m_values.value(it.key()) != it.value()) {
            before.insert(it.key(), m_values.value(it.key()));
        }
    }
    if (before.isEmpty()) {
        emit changed();
        return;
    }
    const bool goesOn = !m_undo.isEmpty() && m_lastStep.isValid() &&
                        m_lastStep.elapsed() < kSameStep &&
                        m_undo.constLast().keys() == before.keys();
    if (step) {
        if (!goesOn) {
            m_undo.append(before);
        }
        if (m_undo.size() > kMostSteps) {
            m_undo.removeFirst();
        }
        m_lastStep.start();
    }
    for (auto it = before.begin(); it != before.end(); ++it) {
        if (!m_before.contains(it.key())) {
            m_before.insert(it.key(), it.value());
        }
    }
    saveBefore(); // Before anything is changed.
    for (auto it = before.begin(); it != before.end(); ++it) {
        const QVariant value = values.value(it.key());
        m_values.insert(it.key(), value);
        if (core::lookSetting(it.key())->isOwn()) {
            setOwn(it.key(), value);
        } else {
            m_queue.insert(it.key(), value);
        }
    }
    if (!m_queue.isEmpty() && !m_writing) {
        m_write.start();
    }
    emit changed();
}

void Customiser::saveBefore() const {
    QSettings settings;
    settings.setValue(u"look/before"_s, toJson(m_before));
    settings.sync();
}

void Customiser::setOwn(const QString& id, const QVariant& value) {
    if (id.startsWith(kApp)) {
        if (m_preferences != nullptr) {
            m_preferences->setProperty(id.sliced(kApp.size()).toLatin1(), value);
        }
        return;
    }
    core::LookValues own = m_values;
    own.removeIf([](const core::LookValues::iterator& entry) {
        return !entry.key().startsWith(u"daylayer.") || entry.key().startsWith(kApp);
    });
    QSettings().setValue(u"look/own"_s, toJson(own));
    m_push.start();
}

// One after the other: a dock that rebuilds itself does not like many changes at once.
void Customiser::writeNext() {
    if (m_writing) {
        return;
    }
    if (m_queue.isEmpty()) {
        if (m_readAgain) {
            read();
        }
        return;
    }
    const QString id = m_queue.firstKey();
    const QVariant value = m_queue.take(id);
    const QString schema = id.section(u'/', 0, 0);
    QStringList command{u"gsettings"_s};
    if (m_folders.contains(schema)) {
        command << u"--schemadir"_s << m_folders.value(schema);
    }
    command << u"set"_s << schema << id.section(u'/', 1)
            << core::writtenLookValue(*core::lookSetting(id), value);
    m_writing = true;
    launch::run(
        {.command = command, .input = {}, .directory = {}}, this,
        [this, id](const QString& text, bool ok) {
            m_writing = false;
            if (!ok) {
                m_readAgain = true; // To show what it is now.
                say(tr("GNOME did not change “%1”: %2").arg(id.section(u'/', 1), text.left(200)));
            }
            writeNext();
        });
}

void Customiser::undo() {
    if (m_undo.isEmpty()) {
        return;
    }
    m_message.clear();
    m_lastStep.invalidate();
    apply(m_undo.takeLast(), false);
}

void Customiser::putBack() {
    const core::LookValues before = m_before;
    m_lastStep.invalidate();
    apply(before, true);
    // What this desktop does not have now, such as the settings of a dock that is off, stays
    // noted.
    m_before.removeIf(
        [this](const core::LookValues::iterator& entry) { return m_values.contains(entry.key()); });
    saveBefore();
    say(m_before.isEmpty()
            ? tr("Everything is as it was before. Undo brings your changes back.")
            : tr("Back as before, but for things that are not there now, such as a dock that is "
                 "off."));
}

// The companion's part.

void Customiser::push() {
    QJsonObject config;
    if (isOn()) {
        for (auto it = m_values.begin(); it != m_values.end(); ++it) {
            if (!it.key().startsWith(u"daylayer.") || it.key().startsWith(kApp)) {
                continue;
            }
            const QString part = it.key().section(u'/', 0, 0).section(u'.', 1);
            QJsonObject values = config.value(part).toObject();
            if (it.key() == kShellTheme) {
                values.insert(u"file"_s,
                              core::shellThemeFile(
                                  it.value().toString(),
                                  core::themeFolders(core::ThemeKind::Shell, QDir::homePath())));
            } else {
                values.insert(it.key().section(u'/', 1), QJsonValue::fromVariant(it.value()));
            }
            config.insert(part, values);
        }
    } else if (!m_pushed) {
        return;
    }
    m_pushed = !config.isEmpty();
    m_companion.setLook(config, [this](bool known) {
        m_old = !known;
        emit changed();
        if (!m_window.isNull()) {
            readBar();
        }
    });
}

void Customiser::readBar() {
    m_companion.barItems([this](bool /*known*/, const QJsonArray& items) {
        if (const QVariantList now = items.toVariantList(); now != m_barItems) {
            m_barItems = now;
            emit barItemsChanged();
        }
    });
}

void Customiser::arrangeBar(const QVariantMap& boxes) {
    core::BarOrder shown;
    for (auto it = boxes.begin(); it != boxes.end(); ++it) {
        shown.insert(it.key(), it.value().toStringList());
    }
    QVariantMap values{{kBarOrder, QString()}};
    if (!shown.isEmpty()) {
        const core::BarOrder before =
            core::readBarOrder(m_values.value(kBarOrder).toString()).value_or(core::BarOrder());
        values.insert(kBarOrder, core::writtenBarOrder(core::withAbsent(shown, before)));
        if (const QString clock = core::clockBox(shown); !clock.isEmpty()) {
            values.insert(kClock, clock);
        }
    }
    changeAll(values);
}

// Looks.

QVariantList Customiser::looks() const {
    QVariantList result;
    const auto add = [&result](const core::Look& look, bool own) {
        QVariantMap values;
        for (auto it = look.values.begin(); it != look.values.end(); ++it) {
            values.insert(it.key(), it.value());
        }
        result.append(QVariantMap{{u"name"_s, look.name},
                                  {u"about"_s, look.about},
                                  {u"own"_s, own},
                                  {u"values"_s, values}});
    };
    for (const core::Look& look : core::builtInLooks()) {
        add(look, false);
    }
    for (const core::Look& look : m_looks) {
        add(look, true);
    }
    return result;
}

void Customiser::setLooks(const QList<core::Look>& looks) {
    m_looks = looks;
    QJsonArray array;
    for (const core::Look& look : looks) {
        array.append(QJsonDocument::fromJson(core::lookToJson(look)).object());
    }
    QSettings().setValue(u"look/looks"_s, QJsonDocument(array).toJson(QJsonDocument::Compact));
    emit looksChanged();
}

void Customiser::useLook(int index) {
    const QVariantMap look = looks().value(index).toMap();
    QVariantMap values = look.value(u"values"_s).toMap();
    QStringList missing;
    values.removeIf([&missing](const QVariantMap::iterator& entry) {
        return !isHere(entry.key(), entry.value().toString(), missing);
    });
    changeAll(values);
    missing.removeDuplicates();
    if (!missing.isEmpty()) {
        say(tr("Not on this computer, so left as it was: %1").arg(missing.join(u", "_s)));
    }
}

core::LookValues Customiser::current() const {
    core::LookValues result;
    for (auto it = m_values.begin(); it != m_values.end(); ++it) {
        const core::LookSetting& setting = *core::lookSetting(it.key());
        if (setting.inLook && core::lookValue(setting, it.value())) {
            result.insert(it.key(), it.value());
        }
    }
    return result;
}

void Customiser::saveLook(const QString& name) {
    const core::Look look{.name = name.trimmed(), .about = {}, .values = current()};
    const core::ReadLook read = core::lookFromJson(core::lookToJson(look));
    if (!read.error.isEmpty()) {
        say(read.error);
        return;
    }
    QList<core::Look> all = m_looks;
    all.removeIf([&look](const core::Look& other) { return other.name == look.name; });
    if (all.size() >= kMostLooks) {
        say(tr("There are %1 looks already. Delete one first.").arg(kMostLooks));
        return;
    }
    all.append(read.look);
    setLooks(all);
    say(tr("Saved “%1”.").arg(look.name));
}

void Customiser::deleteLook(int index) {
    const qsizetype own = index - core::builtInLooks().size();
    if (own < 0 || own >= m_looks.size()) {
        return;
    }
    QList<core::Look> all = m_looks;
    all.removeAt(own);
    setLooks(all);
}

void Customiser::exportLook() {
    core::LookValues values = current();
    const QString home = QDir::homePath() + u'/';
    bool left = false;
    for (const QString& id : {QString(kPicture), QString(kPictureDark)}) {
        if (QUrl(values.value(id).toString()).toLocalFile().startsWith(home)) {
            values.remove(id); // Its path tells the user's name, and nobody else has the picture.
            left = true;
        }
    }
    const QString path = outputPath({}, QStandardPaths::DownloadLocation, {}, u" look.json"_s);
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly) ||
        file.write(core::lookToJson({.name = tr("My look"), .about = {}, .values = values})) < 0 ||
        !file.commit()) {
        say(tr("Could not write %1.").arg(path));
        return;
    }
    say(left ? tr("Saved to %1, without the wallpaper from your home folder.").arg(path)
             : tr("Saved to %1.").arg(path));
}

void Customiser::importLook() {
    platform::chooseFile(this, tr("Choose a look"), false, [this](const QUrl& url) {
        QFile file(url.toLocalFile());
        if (!file.open(QIODevice::ReadOnly)) {
            say(tr("Could not read %1.").arg(file.fileName()));
            return;
        }
        const core::ReadLook read = core::lookFromJson(file.read(core::kLargestLook + 1));
        if (!read.error.isEmpty()) {
            say(read.error);
            return;
        }
        core::Look look = read.look;
        QList<core::Look> all = m_looks;
        const auto taken = [&all](const QString& name) {
            return std::ranges::any_of(
                all, [&name](const core::Look& other) { return other.name == name; });
        };
        const QString name = look.name.left(35);
        for (int i = 2; taken(look.name); ++i) {
            look.name = u"%1 %2"_s.arg(name).arg(i);
        }
        if (all.size() >= kMostLooks) {
            say(tr("There are %1 looks already. Delete one first.").arg(kMostLooks));
            return;
        }
        all.append(look);
        setLooks(all);
        say(tr("Added “%1”. Press it to use it.").arg(look.name));
    });
}

void Customiser::turnOff(const QString& uuid) {
    const auto found = std::ranges::find_if(m_others, [&uuid](const QVariant& other) {
        return other.toMap().value(u"uuid"_s) == uuid;
    });
    if (found == m_others.end()) {
        return;
    }
    const QString name = found->toMap().value(u"name"_s).toString();
    launch::run(
        {.command = {u"gnome-extensions"_s, u"disable"_s, uuid}, .input = {}, .directory = {}},
        this, [this, name](const QString& text, bool ok) {
            say(ok ? tr("%1 is off. You can turn it on again in GNOME's Extensions app.").arg(name)
                   : tr("Could not turn %1 off: %2").arg(name, text.left(200)));
            look();
        });
}

// Wallpaper.

QStringList Customiser::wallpapers() {
    QStringList files;
    for (const QString& folder :
         {homePath(u"/.local/share/backgrounds"_s), u"/usr/share/backgrounds"_s}) {
        QDirIterator all(folder, pictureNames(), QDir::Files, QDirIterator::Subdirectories);
        while (all.hasNext() && files.size() < kMostPictures) {
            files.append(QUrl::fromLocalFile(all.next()).toString(QUrl::FullyEncoded));
        }
    }
    files.sort(Qt::CaseInsensitive);
    return files;
}

void Customiser::setPicture(const QString& url, const QString& where) {
    QVariantMap values;
    if (where != u"dark") {
        values.insert(kPicture, url);
    }
    if (where != u"light") {
        values.insert(kPictureDark, url);
    }
    if (m_values.value(kPictureOptions) == u"none"_s) {
        values.insert(kPictureOptions, u"zoom"_s);
    }
    changeAll(values);
}

void Customiser::useAsWallpaper(const QString& path) {
    connect(
        this, &Customiser::changed, this,
        [this, path] {
            if (m_values.contains(kPicture)) {
                setPicture(QUrl::fromLocalFile(path).toString(QUrl::FullyEncoded), u"both"_s);
            }
        },
        Qt::SingleShotConnection);
    read();
}

void Customiser::choosePicture(const QString& where) {
    platform::chooseFile(this, tr("Choose a picture"), false, [this, where](const QUrl& url) {
        if (!QImageReader(url.toLocalFile()).canRead()) {
            say(tr("%1 is not a picture.").arg(url.fileName()));
            return;
        }
        setPicture(url.toString(QUrl::FullyEncoded), where);
    });
}

void Customiser::chooseSlideshow(int minutes) {
    platform::chooseFile(
        this, tr("Choose a folder of pictures"), true, [this, minutes](const QUrl& url) {
            const QDir folder(url.toLocalFile());
            QStringList pictures;
            const QStringList names = folder.entryList(pictureNames(), QDir::Files, QDir::Name);
            for (const QString& name :
                 names.first(std::min<qsizetype>(names.size(), kMostPictures))) {
                pictures.append(folder.filePath(name));
            }
            if (pictures.isEmpty()) {
                say(tr("This folder has no JPEG, PNG or WebP pictures."));
                return;
            }
            const QByteArray xml = core::slideshowXml(pictures, std::clamp(minutes, 1, 1440) * 60);
            const QDir data(QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation) +
                            u"/daylayer"_s);
            // A name of its own for each: GNOME reads a file only when its name changes, and Undo
            // finds the one before.
            const QString path = data.filePath(u"slideshow-%1.xml"_s.arg(QString::fromLatin1(
                QCryptographicHash::hash(xml, QCryptographicHash::Sha256).toHex().first(12))));
            QSaveFile file(path);
            if (!data.mkpath(u"."_s) || !file.open(QIODevice::WriteOnly) || file.write(xml) < 0 ||
                !file.commit()) {
                say(tr("Could not write %1.").arg(path));
                return;
            }
            setPicture(QUrl::fromLocalFile(path).toString(QUrl::FullyEncoded), u"both"_s);
        });
}

QString Customiser::suggestedAccent() {
    const bool dark = m_values.value(kColorScheme) == u"prefer-dark"_s;
    const QString file =
        QUrl(m_values.value(dark ? kPictureDark : kPicture).toString()).toLocalFile();
    QImageReader reader(file);
    constexpr int kSide = 64;
    reader.setScaledSize({kSide, kSide});
    const QImage picture = reader.read().convertToFormat(QImage::Format_ARGB32);
    if (picture.isNull()) {
        say(tr("The wallpaper is not one picture whose colours could be read."));
        return {};
    }
    QList<quint32> pixels;
    pixels.reserve(qsizetype{picture.width()} * picture.height());
    for (int y = 0; y < picture.height(); ++y) {
        for (int x = 0; x < picture.width(); ++x) {
            pixels.append(picture.pixel(x, y));
        }
    }
    say({});
    return core::accentOf(pixels);
}

QString Customiser::accentHex(const QString& name) {
    return core::accentHex(name);
}

// Themes and fonts.

QStringList Customiser::themes(const QString& kind) const {
    static const QHash<QString, QString> settings{
        {u"gtk"_s, u"org.gnome.desktop.interface/gtk-theme"_s},
        {u"shell"_s, QString(kShellTheme)},
        {u"icons"_s, u"org.gnome.desktop.interface/icon-theme"_s},
        {u"cursors"_s, u"org.gnome.desktop.interface/cursor-theme"_s},
        {u"sounds"_s, u"org.gnome.desktop.sound/theme-name"_s}};
    const core::ThemeKind which = kindOf(kind);
    QStringList result = core::themesIn(which, core::themeFolders(which, QDir::homePath()));
    if (which == core::ThemeKind::Gtk) {
        result << u"Adwaita"_s << u"HighContrast"_s; // In GTK itself.
    }
    const QString now = m_values.value(settings.value(kind)).toString();
    if (!now.isEmpty()) {
        result << now;
    }
    result.removeDuplicates();
    result.sort(Qt::CaseInsensitive);
    return result;
}

QStringList Customiser::iconsOf(const QString& theme) {
    QStringList result;
    const QStringList folders = core::themeFolders(core::ThemeKind::Icons, QDir::homePath());
    for (const QString& icon :
         {u"folder"_s, u"user-home"_s, u"user-trash"_s, u"text-x-generic"_s}) {
        const QString file = core::themeIcon(theme, icon, folders);
        if (!file.isEmpty()) {
            result.append(QUrl::fromLocalFile(file).toString(QUrl::FullyEncoded));
        }
    }
    return result;
}

QVariantMap Customiser::fontOf(const QString& written) {
    const core::FontChoice font = core::fontFrom(written);
    return {{u"family"_s, font.family}, {u"size"_s, font.size}};
}

QString Customiser::fontText(const QString& family, double size) {
    return core::writtenFont({.family = family, .size = size});
}

void Customiser::openSettings(const QString& page) {
    static const QStringList pages{u"mouse"_s, u"sound"_s, u"display"_s, u"background"_s};
    if (!pages.contains(page)) {
        return;
    }
    const QString problem = launch::start({u"gnome-control-center"_s, page});
    if (!problem.isEmpty()) {
        say(problem);
    }
}

} // namespace daylayer::app
