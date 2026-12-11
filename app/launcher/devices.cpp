// SPDX-License-Identifier: GPL-3.0-or-later
// Wi-Fi networks, Bluetooth devices and sound devices, through the programs that manage them.
#include "launch.h"
#include "sources.h"

#include <QRegularExpression>

namespace daylayer::app::sources {

using namespace Qt::StringLiterals;

namespace {

using After = PaletteAction::After;

// The lines a program wrote, or none if it failed.
QStringList linesOf(const QStringList& command) {
    bool ok = false;
    const QString text = launch::output(command, ok);
    return ok ? text.split(u'\n', Qt::SkipEmptyParts) : QStringList();
}

// The fields of a line that nmcli wrote with --terse: "a:b\:c" is "a" and "b:c".
QStringList terseFields(const QString& line) {
    QStringList fields{QString()};
    bool escaped = false;
    for (const QChar c : line) {
        if (!escaped && c == u'\\') {
            escaped = true;
        } else if (!escaped && c == u':') {
            fields.append(QString());
        } else {
            fields.last().append(c);
            escaped = false;
        }
    }
    return fields;
}

QList<PaletteItem> orNothing(QList<PaletteItem> items, const QString& text) {
    if (items.isEmpty()) {
        items.append(item({}, text, u"icon:info"_s, {}));
    }
    return items;
}

} // namespace

QList<PaletteItem> wifiNetworks() {
    QStringList known;
    const QStringList connections =
        linesOf({u"nmcli"_s, u"--terse"_s, u"--fields"_s, u"NAME"_s, u"connection"_s, u"show"_s});
    for (const QString& line : connections) {
        known << terseFields(line).constFirst();
    }
    const QStringList lines =
        linesOf({u"nmcli"_s, u"--terse"_s, u"--fields"_s, u"IN-USE,SIGNAL,SECURITY,SSID"_s,
                 u"device"_s, u"wifi"_s, u"list"_s, u"--rescan"_s, u"no"_s});
    QList<PaletteItem> result;
    QStringList listed; // A network may have several senders; nmcli lists the strongest first.
    for (const QString& line : lines) {
        const QStringList fields = terseFields(line);
        const QString name = fields.value(3);
        if (name.isEmpty() || listed.contains(name)) {
            continue;
        }
        listed << name;
        QStringList command{u"nmcli"_s, u"device"_s, u"wifi"_s, u"connect"_s, name};
        QString title = tr("Connect");
        if (known.contains(name)) {
            command = {u"nmcli"_s, u"connection"_s, u"up"_s, u"id"_s, name};
        } else if (!fields.value(2).isEmpty()) {
            // The desktop asks for the password, not Daylayer.
            command = {u"gnome-control-center"_s, u"wifi"_s};
            title = tr("Connect in the desktop's settings");
        }
        const bool inUse = fields.constFirst() == u"*";
        if (inUse) {
            command = {u"nmcli"_s, u"connection"_s, u"down"_s, u"id"_s, name};
            title = tr("Disconnect");
        }
        PaletteItem row = item({}, name, u"icon:link"_s,
                               {{.title = title,
                                 .icon = u"play"_s,
                                 .run = [command] { return launch::start(command); },
                                 .after = inUse ? After::Confirm : After::Hide}});
        if (inUse) {
            row.subtitle = tr("Connected");
        } else if (known.contains(name)) {
            row.subtitle = tr("Saved");
        }
        row.kind = u"%1 %"_s.arg(fields.value(1));
        result.append(row);
    }
    return orNothing(result, tr("No Wi-Fi networks were found."));
}

QList<PaletteItem> bluetoothDevices() {
    static const QRegularExpression device(u"^Device ([0-9A-F:]{17}) (.+)$"_s);
    const auto addresses = [](const QString& filter) {
        QList<std::pair<QString, QString>> found;
        const QStringList lines = linesOf({u"bluetoothctl"_s, u"devices"_s, filter});
        for (const QString& line : lines) {
            if (const auto match = device.match(line); match.hasMatch()) {
                found.append({match.captured(1), match.captured(2)});
            }
        }
        return found;
    };
    const auto connected = addresses(u"Connected"_s);
    const auto paired = addresses(u"Paired"_s);
    QList<PaletteItem> result;
    for (const auto& [address, name] : paired) {
        const bool on = connected.contains(std::pair(address, name));
        const QStringList command{u"bluetoothctl"_s, on ? u"disconnect"_s : u"connect"_s, address};
        PaletteItem row = item({}, name, u"icon:sound"_s,
                               {{.title = on ? tr("Disconnect") : tr("Connect"),
                                 .icon = u"play"_s,
                                 .run = [command] { return launch::start(command); }},
                                copyAction(tr("Copy the address"), address)});
        row.subtitle = on ? tr("Connected") : QString();
        result.append(row);
    }
    return orNothing(result, tr("No paired Bluetooth devices. Pair one in the settings first."));
}

QList<PaletteItem> soundDevices() {
    // " │  *   52. Ryzen HD Audio Controller Analog Stereo [vol: 1.00]"
    static const QRegularExpression device(u"^[^\\d\\w*]*(\\*)?\\s*(\\d+)\\. (.+?)\\s*\\[vol"_s);
    static const QRegularExpression heading(u"^\\W*(\\w[\\w ]*):?$"_s);
    QString section;
    QList<PaletteItem> result;
    const QStringList lines = linesOf({u"wpctl"_s, u"status"_s});
    for (const QString& line : lines) {
        if (const auto match = heading.match(line); match.hasMatch()) {
            section = match.captured(1);
        }
        const auto match = device.match(line);
        if (!match.hasMatch() || (section != u"Sinks" && section != u"Sources")) {
            continue;
        }
        const QStringList command{u"wpctl"_s, u"set-default"_s, match.captured(2)};
        PaletteItem row = item({}, match.captured(3), u"icon:sound"_s,
                               {{.title = tr("Use it"), .icon = u"check"_s, .run = [command] {
                                     return launch::start(command);
                                 }}});
        row.subtitle = section == u"Sinks" ? tr("Speaker") : tr("Microphone");
        row.kind = match.hasCaptured(1) ? tr("In use") : QString();
        result.append(row);
    }
    return orNothing(result, tr("No sound devices were found."));
}

QList<PaletteItem> containers() {
    const QStringList lines =
        linesOf({u"docker"_s, u"ps"_s, u"--all"_s, u"--format"_s,
                 u"{{.ID}}\t{{.Names}}\t{{.Image}}\t{{.State}}\t{{.Status}}"_s});
    QList<PaletteItem> result;
    for (const QString& line : lines) {
        const QStringList fields = line.split(u'\t');
        if (fields.size() < 5) {
            continue;
        }
        const QString& id = fields.at(0);
        const bool running = fields.at(3) == u"running";
        const auto docker = [id](const QString& title, const QString& icon, const QString& verb,
                                 After after) {
            return PaletteAction{
                .title = title,
                .icon = icon,
                .run = [id, verb] { return launch::start({u"docker"_s, verb, id}); },
                .after = after};
        };
        QList<PaletteAction> actions{{.title = tr("Show its log"), .icon = u"text"_s, .run = [id] {
                                          return launch::inTerminal(
                                              {u"docker"_s, u"logs"_s, u"--follow"_s, id}, true);
                                      }}};
        if (running) {
            actions << PaletteAction{.title = tr("Open a shell in it"),
                                     .icon = u"keyboard"_s,
                                     .run =
                                         [id] {
                                             return launch::inTerminal(
                                                 {u"docker"_s, u"exec"_s, u"-it"_s, id, u"sh"_s},
                                                 true);
                                         }}
                    << docker(tr("Restart"), u"play"_s, u"restart"_s, After::Confirm)
                    << docker(tr("Stop"), u"close"_s, u"stop"_s, After::Confirm);
        } else {
            actions.prepend(docker(tr("Start"), u"play"_s, u"start"_s, After::Hide));
        }
        actions << copyAction(tr("Copy the id"), id);
        PaletteItem row = item({}, fields.at(1), u"icon:layers"_s, actions);
        row.subtitle = fields.at(2);
        row.kind = fields.at(4);
        result.append(row);
    }
    return orNothing(result, tr("No containers, or Docker is not running."));
}

QList<PaletteItem> services() {
    const QStringList lines =
        linesOf({u"systemctl"_s, u"--user"_s, u"list-units"_s, u"--type=service"_s, u"--all"_s,
                 u"--plain"_s, u"--no-legend"_s, u"--no-pager"_s});
    QList<PaletteItem> result;
    for (const QString& line : lines) {
        const QStringList fields = line.simplified().split(u' ');
        if (fields.size() < 4) {
            continue;
        }
        const QString& unit = fields.at(0);
        const auto control = [unit](const QString& title, const QString& icon,
                                    const QString& verb) {
            return PaletteAction{
                .title = title,
                .icon = icon,
                .run = [unit,
                        verb] { return launch::start({u"systemctl"_s, u"--user"_s, verb, unit}); },
                .after = After::Confirm};
        };
        PaletteItem row =
            item({}, unit.section(u".service"_s, 0, 0), u"icon:sliders"_s,
                 {{.title = tr("Show its log"),
                   .icon = u"text"_s,
                   .run =
                       [unit] {
                           return launch::inTerminal(
                               {u"journalctl"_s, u"--user"_s, u"--unit"_s, unit, u"--pager-end"_s},
                               true);
                       }},
                  control(tr("Start"), u"play"_s, u"start"_s),
                  control(tr("Restart"), u"play"_s, u"restart"_s),
                  control(tr("Stop"), u"close"_s, u"stop"_s)});
        row.subtitle = fields.sliced(4).join(u' ');
        row.kind = fields.at(3);
        result.append(row);
    }
    return orNothing(result, tr("No services were found."));
}

} // namespace daylayer::app::sources
