// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QByteArray>
#include <QLatin1StringView>
#include <QList>
#include <QString>
#include <QStringList>

#include <cstdint>

namespace daylayer::core {

// The names that Daylayer and its browser extension know each other by. The first id follows from
// "key" in extensions/browser/manifest.json; the second is written there.
inline constexpr QLatin1StringView kBrowserHost{"io.daylayer.browser"};
inline constexpr QLatin1StringView kChromiumExtension{"khanhikfmaemfcghgpcbnegechhnblcm"};
inline constexpr QLatin1StringView kFirefoxExtension{"browser@daylayer.io"};

// A browser that can start Daylayer for the extension, and where on Linux it looks.
struct BrowserPlace {
    QString id; // As the extension names it in its first message.
    QString name;
    bool firefox = false;
    QStringList profiles; // One of these folders is there when the browser was used.
    QStringList confined; // The same for its Flatpak or Snap.
    QString hosts;        // The folder for the files that allow a program to be started.
    QStringList apps;     // Its .desktop files.

    [[nodiscard]] QString manifest() const {
        return hosts + u'/' + QString(kBrowserHost) + QStringLiteral(".json");
    }
};
// `home` is the home folder and `config` the folder for settings, usually ~/.config.
[[nodiscard]] QList<BrowserPlace> browserPlaces(const QString& home, const QString& config);

// The file that lets the browser start `program` for Daylayer's extension and for no other.
[[nodiscard]] QByteArray hostManifest(bool firefox, const QString& program);
// The program in such a file; empty when it cannot be read.
[[nodiscard]] QString hostProgram(const QByteArray& manifest);

// A browser starts the program of that file with arguments of its own: Chromium with the
// extension's address, Firefox with the file and the extension's id.
enum class BrowserCall : std::uint8_t { None, Ours, Refused };
// `arguments` are those of the program, without its name.
[[nodiscard]] BrowserCall browserCall(const QStringList& arguments);

} // namespace daylayer::core
