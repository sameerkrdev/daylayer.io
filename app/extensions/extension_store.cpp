// SPDX-License-Identifier: GPL-3.0-or-later
#include "extensions/extension_store.h"

#include "core/extensions/package.h"
#include "extensions/extension_texts.h"
#include "launcher/launch.h"
#include "preferences.h"

#include <QLocale>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QSettings>
#include <QUrl>

#include <algorithm>
#include <chrono>
#include <memory>
#include <utility>

namespace daylayer::app {

using namespace Qt::StringLiterals;
using namespace std::chrono_literals;

namespace {

// The two things to fill in when the store opens (store/README.md): where its files are, and the
// Ed25519 key that signs the list, as 64 hexadecimal digits. Without a key nothing is downloaded.
// ".invalid" is a name that nobody can register.
constexpr auto kStore = "https://store.daylayer.invalid/v1/"_L1;
constexpr auto kPublicKey = ""_L1;

constexpr auto kSerial = "extensionStore/serial"_L1;
constexpr auto kAge = 5min;
constexpr auto kPatience = 60s;
constexpr int kLargestSide = 4'000; // Of a picture.

QByteArray publicKey() {
    return QByteArray::fromHex(QByteArray(kPublicKey.data(), kPublicKey.size()));
}

} // namespace

ExtensionStore::ExtensionStore(Extensions& extensions, QObject* parent)
    : QObject(parent), m_extensions(extensions) {
    connect(&extensions, &Extensions::changed, this, &ExtensionStore::changed);
}

bool ExtensionStore::exists() {
    return !kPublicKey.isEmpty();
}

QString ExtensionStore::address() {
    return QUrl(kStore).host();
}

const core::StoreEntry* ExtensionStore::find(const QString& id) const {
    if (!m_index) {
        return nullptr;
    }
    const auto entry = std::ranges::find_if(
        m_index->entries, [&id](const core::StoreEntry& one) { return one.manifest.id == id; });
    return entry == m_index->entries.end() ? nullptr : &*entry;
}

QVariantList ExtensionStore::entries() const {
    QVariantList result;
    if (!m_index) {
        return result;
    }
    for (const core::StoreEntry& entry : m_index->entries) {
        const core::ExtensionManifest& manifest = entry.manifest;
        const Extensions::Found* own = m_extensions.find(manifest.id);
        const bool update =
            own != nullptr && !own->developing && entry.withdrawn.isEmpty() &&
            (core::isNewer(manifest.version, own->manifest.version) || !own->problem.isEmpty());
        QVariantList commands;
        for (const core::ExtensionCommand& command : manifest.commands) {
            commands.append(QVariantMap{{u"title"_s, command.title},
                                        {u"description"_s, command.description},
                                        {u"icon"_s, command.icon}});
        }
        result.append(
            QVariantMap{{u"id"_s, manifest.id},
                        {u"name"_s, manifest.name},
                        {u"description"_s, manifest.description},
                        {u"version"_s, manifest.version},
                        {u"author"_s, manifest.author},
                        {u"license"_s, manifest.license},
                        {u"source"_s, entry.source},
                        {u"published"_s, QLocale().toString(entry.published, QLocale::ShortFormat)},
                        {u"pictures"_s, entry.pictures.size()},
                        {u"permissions"_s, permissionTexts(manifest.permissions)},
                        {u"added"_s, update ? permissionTexts(core::addedPermissions(
                                                  own->manifest.permissions, manifest.permissions))
                                            : QStringList()},
                        {u"commands"_s, commands},
                        {u"installed"_s, own == nullptr ? QString() : own->manifest.version},
                        {u"developing"_s, own != nullptr && own->developing},
                        {u"update"_s, update},
                        {u"withdrawn"_s, entry.withdrawn}});
    }
    std::ranges::sort(result, [](const QVariant& a, const QVariant& b) {
        return a.toMap().value(u"name"_s).toString().localeAwareCompare(
                   b.toMap().value(u"name"_s).toString()) < 0;
    });
    return result;
}

void ExtensionStore::end(const QString& problem) {
    m_loading = false;
    m_installing.clear();
    m_problem = problem;
    emit changed();
}

void ExtensionStore::download(const QString& name, qint64 most,
                              const std::function<void(const QByteArray&, const QString&)>& done) {
    if (!exists() || !preferences::extensionOn(u"extensions"_s)) {
        done({}, tr("The store is not open yet."));
        return;
    }
    QNetworkRequest request(QUrl(kStore + name));
    request.setHeader(QNetworkRequest::UserAgentHeader, u"Daylayer"_s);
    // Only this server: it hosts everything itself.
    request.setAttribute(QNetworkRequest::RedirectPolicyAttribute,
                         QNetworkRequest::ManualRedirectPolicy);
    request.setAttribute(QNetworkRequest::CookieLoadControlAttribute, QNetworkRequest::Manual);
    request.setAttribute(QNetworkRequest::CookieSaveControlAttribute, QNetworkRequest::Manual);
    request.setTransferTimeout(kPatience);
    QNetworkReply* reply = m_network.get(request);
    const auto data = std::make_shared<QByteArray>();
    const auto take = [reply, data, most] {
        *data += reply->read(most + 1 - data->size());
        if (data->size() > most) {
            reply->abort();
        }
    };
    connect(reply, &QNetworkReply::readyRead, this, take);
    connect(reply, &QNetworkReply::finished, this, [reply, data, most, take, done] {
        reply->deleteLater();
        const bool well = reply->error() == QNetworkReply::NoError;
        if (well && data->size() <= most) {
            take();
        }
        const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        if (data->size() > most) {
            done({}, tr("The store sent more than it should."));
        } else if (!well) {
            done({}, tr("The store cannot be reached: %1").arg(reply->errorString()));
        } else if (constexpr int kFine = 200; status != kFine) {
            done({}, tr("The store gave an answer that is no file (%1).").arg(status));
        } else {
            done(*data, {});
        }
    });
}

void ExtensionStore::open() {
    if (!exists() || m_loading || (m_index && m_age.durationElapsed() < kAge)) {
        return;
    }
    m_loading = true;
    m_problem.clear();
    emit changed();
    download(u"index.json"_s, core::kLargestIndex,
             [this](const QByteArray& list, const QString& problem) {
                 if (!problem.isEmpty()) {
                     end(problem);
                     return;
                 }
                 constexpr qint64 kLargestSignature = 200;
                 download(u"index.json.sig"_s, kLargestSignature,
                          [this, list](const QByteArray& signature, const QString& wrong) {
                              if (wrong.isEmpty()) {
                                  takeList(list, signature);
                              } else {
                                  end(wrong);
                              }
                          });
             });
}

void ExtensionStore::takeList(const QByteArray& list, const QByteArray& signature) {
    // Before anything in it is read.
    if (!core::isSigned(list, QByteArray::fromBase64(signature.trimmed()), publicKey())) {
        end(tr("The store's list is not signed by Daylayer, so it was thrown away."));
        return;
    }
    QString problem;
    std::optional<core::StoreIndex> index = core::parseIndex(list, problem);
    if (!index) {
        end(tr("The store's list cannot be read: %1").arg(problem));
        return;
    }
    QSettings settings;
    if (index->serial < settings.value(kSerial, 0).toInt()) {
        // An old list with a good signature could hide that something was withdrawn.
        end(tr("The store's list is older than the last one, so it was thrown away."));
        return;
    }
    settings.setValue(kSerial, index->serial);
    m_index = std::move(index);
    m_age.start();
    m_extensions.setWithdrawn(m_index->withdrawn);
    end({});
}

void ExtensionStore::install(const QString& id) {
    const core::StoreEntry* entry = find(id);
    if (entry == nullptr || !entry->withdrawn.isEmpty() || !m_installing.isEmpty()) {
        return;
    }
    m_installing = id;
    m_problem.clear();
    emit changed();
    download(entry->package.name, entry->package.size,
             [this, chosen = *entry](const QByteArray& package, const QString& problem) {
                 end(problem.isEmpty() ? unpack(chosen, package) : problem);
             });
}

QString ExtensionStore::unpack(const core::StoreEntry& entry, const QByteArray& package) {
    if (!entry.package.isRight(package)) {
        return tr("The file is not the one that the store lists, so it was thrown away.");
    }
    QString problem;
    const auto files = core::readPackage(package, problem);
    if (!files) {
        return problem;
    }
    const auto described = std::ranges::find(*files, u"daylayer.json"_s, &core::PackageFile::path);
    const auto manifest =
        described == files->end() ? std::nullopt : core::parseManifest(described->data, problem);
    // The user was shown the list's, with its permissions.
    if (!manifest || *manifest != entry.manifest) {
        return tr("The file does not hold what the store says, so it was thrown away.");
    }
    const QString& id = entry.manifest.id;
    const QString fresh = Extensions::root() + u"/.new-"_s + id;
    core::mendFolders(Extensions::root());
    problem = core::writePackage(*files, fresh);
    if (problem.isEmpty()) {
        problem = core::swapFolder(fresh, Extensions::root() + u'/' + id);
    }
    m_extensions.load(id);
    return problem;
}

void ExtensionStore::loadPictures(const QString& id) {
    const core::StoreEntry* entry = find(id);
    if (entry == nullptr) {
        return;
    }
    const QList<core::StoreFile> pictures = entry->pictures;
    for (int i = 0; i < pictures.size(); ++i) {
        const core::StoreFile& picture = pictures.at(i);
        download(picture.name, picture.size,
                 [this, id, i, picture](const QByteArray& data, const QString& problem) {
                     // Checked before a decoder sees it.
                     if (problem.isEmpty() && picture.isRight(data) &&
                         core::isSmallPng(data, kLargestSide)) {
                         emit pictureReady(id, i,
                                           u"data:image/png;base64,"_s +
                                               QString::fromLatin1(data.toBase64()));
                     }
                 });
    }
}

void ExtensionStore::openSource(const QString& id) {
    const core::StoreEntry* entry = find(id);
    if (entry != nullptr) {
        (void)launch::open(QUrl(entry->source)); // An https address; see parseIndex().
    }
}

} // namespace daylayer::app
