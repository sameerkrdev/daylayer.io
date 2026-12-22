// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "core/extensions/manifest.h"

#include <QProcessEnvironment>
#include <QString>
#include <QStringList>

// How the program of an extension is started (ADR 0034): in a box made by bubblewrap, or with the
// user's rights when the user allowed that.
namespace daylayer::app::sandbox {

// Why bubblewrap cannot be used here, or nothing when it can. Tries it once and remembers.
[[nodiscard]] QString problem();

struct Start {
    QStringList command; // The program, then its arguments; empty when `problem` says why not.
    QProcessEnvironment environment;
    QString problem;
};
// `folder` holds the extension, `data` is its own folder and exists. `boxed`: in bubblewrap.
[[nodiscard]] Start prepare(const core::ExtensionManifest& manifest, const QString& folder,
                            const QString& data, bool boxed);

} // namespace daylayer::app::sandbox
