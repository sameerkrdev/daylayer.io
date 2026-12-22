// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QString>

#include <functional>

class QObject;

// Keys for AI services in the desktop's keyring (GNOME Keyring, KWallet), through the Secret
// Service over D-Bus (AI-044). A key belongs to a server, so that a changed address never gets the
// key of another one. The desktop asks for the keyring's password itself when it is locked.
// Nothing calls back once `context` is gone.
namespace daylayer::app::secrets {

// `key` is empty when there is none; `problem` says why it could not be read.
using Found = std::function<void(const QString& key, const QString& problem)>;
using Done = std::function<void(const QString& problem)>;

void read(const QString& server, QObject* context, const Found& done);
void store(const QString& server, const QString& key, QObject* context, const Done& done);
void remove(const QString& server, QObject* context, const Done& done);
// Whether there is one, without opening the keyring.
void has(const QString& server, QObject* context, const std::function<void(bool)>& done);

} // namespace daylayer::app::secrets
