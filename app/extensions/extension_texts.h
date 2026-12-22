// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "core/extensions/manifest.h"

#include <QHash>
#include <QList>
#include <QString>
#include <QStringList>
#include <QVariantList>

namespace daylayer::app {

// What an extension with these permissions may do, one plain sentence each. What of
// it the sandbox keeps is in ADR 0034.
[[nodiscard]] QStringList permissionTexts(const core::ExtensionPermissions& permissions);

// For ExtensionFields.qml: [{name, title, description, type, choices: [{value, label}], value,
// required, problem}].
[[nodiscard]] QVariantList fieldMaps(const QList<core::ExtensionField>& fields,
                                     const QHash<QString, QString>& problems = {});

} // namespace daylayer::app
