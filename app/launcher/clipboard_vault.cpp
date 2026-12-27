// SPDX-License-Identifier: GPL-3.0-or-later
#include "clipboard_vault.h"

#include "ai/secrets.h"
#include "clipboard_history.h"
#include "core/crypto/sealed.h"
#include "launch.h"
#include "preferences.h"

#include <QJSEngine>
#include <QPointer>

namespace daylayer::app {

using namespace Qt::StringLiterals;

namespace {

constexpr QLatin1StringView kName("clipboard-history"); // In the keyring.

QPointer<ClipboardVault>& theOne() {
    static QPointer<ClipboardVault> vault;
    return vault;
}

} // namespace

ClipboardVault::ClipboardVault(ClipboardHistory* history, QObject* parent)
    : QObject(parent), m_history(history) {
    theOne() = this;
}

ClipboardVault* ClipboardVault::create(QQmlEngine* /*engine*/, QJSEngine* scripts) {
    ClipboardVault* vault = theOne();
    if (vault == nullptr) {
        vault = new ClipboardVault(nullptr, scripts);
    }
    QJSEngine::setObjectOwnership(vault, QJSEngine::CppOwnership);
    return vault;
}

void ClipboardVault::say(const QString& problem, bool lost) {
    if (problem == m_problem && lost == m_lost) {
        return;
    }
    m_problem = problem;
    m_lost = lost;
    emit changed();
    if (!problem.isEmpty()) {
        launch::notify(tr("Clipboard history"), problem);
    }
}

void ClipboardVault::check() {
    if (m_history == nullptr || m_asking) {
        return;
    }
    m_history->update();
    if (!m_history->needsKey()) {
        say(m_history->isSaved() ? QString()
                                 : tr("The history could not be saved. New copies are in memory "
                                      "only, until Daylayer ends."));
        return;
    }
    if (!m_problem.isEmpty()) {
        return; // The keyring's question once, not each time the palette opens.
    }
    m_asking = true;
    secrets::read(kName, this, [this](const QString& key, const QString& problem) {
        m_asking = false;
        if (!problem.isEmpty()) {
            say(tr("%1 It has the key of the clipboard history, so copies are kept in memory "
                   "only, until Daylayer ends. What was saved before is still there, encrypted.")
                    .arg(problem));
        } else if (!key.isEmpty()) {
            useKey(key);
        } else if (ClipboardHistory::hasVault()) {
            say(tr("The key of the saved clipboard history is not in the desktop's keyring any "
                   "more, so nobody can read that history. It was left where it is. Copies are "
                   "kept in memory only, until Daylayer ends or you start a new one."),
                true);
        } else {
            makeKey();
        }
    });
}

void ClipboardVault::useKey(const QString& stored) {
    using Opened = ClipboardHistory::Opened;
    const Opened opened = m_history->openVault(QByteArray::fromBase64(stored.toLatin1()));
    if (opened == Opened::Unreadable) {
        say(tr("The saved clipboard history cannot be read: it is damaged, or was made with "
               "another key. It was left where it is. Copies are kept in memory only, until "
               "Daylayer ends or you start a new one."),
            true);
        return;
    }
    if (opened == Opened::PlainLeft) {
        say(tr("The clipboard history is encrypted now, but the unencrypted one from before could "
               "not be moved. It is still in ~/.local/share/daylayer/clipboard, and Daylayer "
               "tries again when it starts next."));
    } else if (opened == Opened::Failed) {
        say(tr("The history could not be saved. New copies are in memory only, until Daylayer "
               "ends."));
    } else {
        say({});
    }
    emit this->opened();
}

void ClipboardVault::makeKey() {
    const QString key = QString::fromLatin1(core::newSealKey().toBase64());
    if (key.isEmpty()) {
        say(tr("The system gave no random numbers for a key. Copies are kept in memory only."));
        return;
    }
    m_asking = true;
    const auto failed = [this] {
        m_asking = false;
        say(tr("The desktop's keyring did not take a key for the clipboard history, so copies are "
               "kept in memory only, until Daylayer ends. Nothing was saved."));
    };
    secrets::store(kName, key, this, [this, key, failed](const QString& problem) {
        if (!problem.isEmpty()) {
            failed();
            return;
        }
        // Read back: a history whose key was not kept would be lost.
        secrets::read(kName, this, [this, key, failed](const QString& kept, const QString&) {
            if (kept != key) {
                failed();
                return;
            }
            m_asking = false;
            useKey(key);
        });
    });
}

void ClipboardVault::tryAgain() {
    say({});
    check();
}

void ClipboardVault::forgetAll() {
    m_history->forgetAll();
    say({});
    if (preferences::paletteClipboard()) {
        check();
    }
}

void ClipboardVault::startAnew() {
    if (!m_lost || m_history == nullptr) {
        return;
    }
    const QString aside = ClipboardHistory::putVaultAside();
    if (aside.isEmpty()) {
        say(tr("The old history could not be moved, so nothing was changed."), true);
        return;
    }
    m_problem.clear();
    m_lost = false;
    m_asking = false;
    emit changed();
    makeKey(); // In place of one that did not fit.
}

} // namespace daylayer::app
