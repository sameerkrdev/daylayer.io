// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QList>
#include <QString>
#include <QStringList>
#include <QVariantMap>

namespace daylayer::core {

// A request to a web service, as the window has it: {id, name, method, url, body, auth ("none",
// "bearer" or "basic"), user, headers: [{name, value, on}]}. The token or password is not in it.

// `text` with each {{name}} replaced by its value; a name that is not known stays.
[[nodiscard]] QString filledIn(const QString& text, const QVariantMap& values);
// The {{names}} in it that `values` does not have.
[[nodiscard]] QStringList missingNames(const QString& text, const QVariantMap& values);
// The words of a command as a shell reads them, without doing anything a shell does with them.
[[nodiscard]] QStringList shellWords(const QString& command);
// Reads a curl command, as browsers and manuals give it. Empty if it is none. `secret` is what
// -u or a bearer header had.
[[nodiscard]] QVariantMap requestFromCurl(const QString& command, QString& secret);
// The other way round. The secret is not in it, but a name to fill in.
[[nodiscard]] QString curlOf(const QVariantMap& request);

} // namespace daylayer::core
