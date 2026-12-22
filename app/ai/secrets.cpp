// SPDX-License-Identifier: GPL-3.0-or-later
#include "ai/secrets.h"

#include <QCoreApplication>
#include <QDBusArgument>
#include <QDBusConnection>
#include <QDBusError>
#include <QDBusMessage>
#include <QDBusMetaType>
#include <QDBusObjectPath>
#include <QDBusPendingCallWatcher>
#include <QDBusVariant>
#include <QMap>
#include <QTimer>

#include <utility>

namespace daylayer::app::secrets {

using namespace Qt::StringLiterals;

namespace {

using Attributes = QMap<QString, QString>;

// The Secret Service's (oayays).
struct Secret {
    QDBusObjectPath session;
    QByteArray parameters;
    QByteArray value;
    QString type;
};

QDBusArgument& operator<<(QDBusArgument& argument, const Secret& secret) {
    argument.beginStructure();
    argument << secret.session << secret.parameters << secret.value << secret.type;
    argument.endStructure();
    return argument;
}

const QDBusArgument& operator>>(const QDBusArgument& argument, Secret& secret) {
    argument.beginStructure();
    argument >> secret.session >> secret.parameters >> secret.value >> secret.type;
    argument.endStructure();
    return argument; // NOLINT(bugprone-return-const-ref-from-parameter): as Qt wants it.
}

} // namespace

// The answer to a question of the keyring's own, such as its password.
class Prompt : public QObject {
    Q_OBJECT

public:
    Prompt(const QDBusObjectPath& path, QObject* context, std::function<void(bool)> done);

private slots:
    void onCompleted(bool dismissed, const QDBusVariant& /*result*/) {
        m_done(!dismissed);
        deleteLater();
    }

private: // NOLINT(readability-redundant-access-specifiers)
    std::function<void(bool)> m_done;
};

namespace {

const QString kService = u"org.freedesktop.secrets"_s;
const QString kRoot = u"/org/freedesktop/secrets"_s;
const QString kInterface = u"org.freedesktop.Secret."_s;

using Reply = std::function<void(const QDBusMessage&)>;

QString tr(const char* text) {
    return QCoreApplication::translate("ai", text);
}

QDBusMessage message(const QString& path, const QString& interface, const QString& method) {
    return QDBusMessage::createMethodCall(kService, path, kInterface + interface, method);
}

void call(const QDBusMessage& request, QObject* context, const Reply& done) {
    if (!QDBusConnection::sessionBus().isConnected()) { // Such a call would never finish.
        QTimer::singleShot(0, context, [done] {
            done(QDBusMessage::createError(QDBusError::Disconnected, u"No session bus"_s));
        });
        return;
    }
    auto* watcher =
        new QDBusPendingCallWatcher(QDBusConnection::sessionBus().asyncCall(request), context);
    QObject::connect(watcher, &QDBusPendingCallWatcher::finished, context, [watcher, done] {
        watcher->deleteLater();
        done(watcher->reply());
    });
    // NOLINTNEXTLINE(clang-analyzer-cplusplus.NewDeleteLeaks): `context` owns the watcher.
}

bool failed(const QDBusMessage& reply) {
    return reply.type() != QDBusMessage::ReplyMessage;
}

QDBusObjectPath pathAt(const QDBusMessage& reply, qsizetype index) {
    return reply.arguments().value(index).value<QDBusObjectPath>();
}

QList<QDBusObjectPath> pathsAt(const QDBusMessage& reply, qsizetype index) {
    return qdbus_cast<QList<QDBusObjectPath>>(reply.arguments().value(index));
}

// Waits for the keyring's question, if there is one: "/" means none.
void answered(const QDBusObjectPath& prompt, QObject* context,
              const std::function<void(bool)>& done) {
    if (prompt.path().size() <= 1) {
        done(true);
    } else {
        new Prompt(prompt, context, done); // Deletes itself.
    }
}

Attributes attributesOf(const QString& server) {
    return {{u"application"_s, u"io.daylayer.Daylayer"_s}, {u"server"_s, server}};
}

void search(const QString& server, QObject* context, const Reply& done) {
    qDBusRegisterMetaType<Attributes>();
    qDBusRegisterMetaType<Secret>();
    QDBusMessage request = message(kRoot, u"Service"_s, u"SearchItems"_s);
    request << QVariant::fromValue(attributesOf(server));
    call(request, context, done);
}

void unlock(const QDBusObjectPath& object, QObject* context,
            const std::function<void(bool)>& done) {
    QDBusMessage request = message(kRoot, u"Service"_s, u"Unlock"_s);
    request << QVariant::fromValue(QList<QDBusObjectPath>{object});
    call(request, context, [context, done](const QDBusMessage& reply) {
        if (failed(reply)) {
            done(false);
        } else {
            answered(pathAt(reply, 1), context, done);
        }
    });
}

// A session in which secrets go as they are: the session bus is the user's own, and any program
// of the user's may ask the keyring for them anyway.
void openSession(QObject* context, const std::function<void(const QDBusObjectPath&)>& done) {
    QDBusMessage request = message(kRoot, u"Service"_s, u"OpenSession"_s);
    request << u"plain"_s << QVariant::fromValue(QDBusVariant(QString()));
    call(request, context, [done](const QDBusMessage& reply) {
        done(failed(reply) ? QDBusObjectPath() : pathAt(reply, 1));
    });
}

void closeSession(const QDBusObjectPath& session) {
    QDBusConnection::sessionBus().asyncCall(message(session.path(), u"Session"_s, u"Close"_s));
}

void readItem(const QDBusObjectPath& itemPath, QObject* context, const Found& done) {
    openSession(context, [itemPath, context, done](const QDBusObjectPath& session) {
        if (session.path().isEmpty()) {
            done({}, tr("The desktop's keyring did not answer."));
            return;
        }
        QDBusMessage request = message(itemPath.path(), u"Item"_s, u"GetSecret"_s);
        request << QVariant::fromValue(session);
        call(request, context, [session, done](const QDBusMessage& reply) {
            closeSession(session);
            if (failed(reply)) {
                done({}, tr("The desktop's keyring did not give the key."));
            } else {
                done(QString::fromUtf8(qdbus_cast<Secret>(reply.arguments().value(0)).value), {});
            }
        });
    });
}

} // namespace

Prompt::Prompt(const QDBusObjectPath& path, QObject* context, std::function<void(bool)> done)
    : QObject(context), m_done(std::move(done)) {
    QDBusConnection::sessionBus().connect(kService, path.path(), kInterface + u"Prompt"_s,
                                          u"Completed"_s, this,
                                          SLOT(onCompleted(bool, QDBusVariant)));
    QDBusMessage request = message(path.path(), u"Prompt"_s, u"Prompt"_s);
    request << QString(); // No parent window.
    call(request, this, [this](const QDBusMessage& reply) {
        if (failed(reply)) {
            onCompleted(true, QDBusVariant());
        }
    });
}

void read(const QString& server, QObject* context, const Found& done) {
    search(server, context, [context, done](const QDBusMessage& reply) {
        if (failed(reply)) {
            done({}, tr("The desktop has no keyring to read the key from."));
            return;
        }
        const QList<QDBusObjectPath> open = pathsAt(reply, 0);
        const QList<QDBusObjectPath> locked = pathsAt(reply, 1);
        if (!open.isEmpty()) {
            readItem(open.constFirst(), context, done);
        } else if (locked.isEmpty()) {
            done({}, {});
        } else {
            unlock(locked.constFirst(), context,
                   [itemPath = locked.constFirst(), context, done](bool unlocked) {
                       if (unlocked) {
                           readItem(itemPath, context, done);
                       } else {
                           done({}, tr("The keyring stayed locked."));
                       }
                   });
        }
    });
}

void store(const QString& server, const QString& key, QObject* context, const Done& done) {
    qDBusRegisterMetaType<Attributes>();
    qDBusRegisterMetaType<Secret>();
    const auto create = [server, key, context, done](const QDBusObjectPath& collection,
                                                     const QDBusObjectPath& session) {
        QDBusMessage request = message(collection.path(), u"Collection"_s, u"CreateItem"_s);
        const QVariantMap properties{
            {kInterface + u"Item.Label"_s, tr("Daylayer: key for %1").arg(server)},
            {kInterface + u"Item.Attributes"_s, QVariant::fromValue(attributesOf(server))}};
        request << properties
                << QVariant::fromValue(Secret{.session = session,
                                              .parameters = {},
                                              .value = key.toUtf8(),
                                              .type = u"text/plain; charset=utf8"_s})
                << true; // In place of the one before.
        call(request, context, [context, session, done](const QDBusMessage& reply) {
            closeSession(session);
            if (failed(reply)) {
                done(tr("The keyring did not take the key."));
                return;
            }
            answered(pathAt(reply, 1), context, [done](bool created) {
                done(created ? QString() : tr("The keyring did not take the key."));
            });
        });
    };
    QDBusMessage request = message(kRoot, u"Service"_s, u"ReadAlias"_s);
    request << u"default"_s;
    call(request, context, [context, done, create](const QDBusMessage& reply) {
        const QDBusObjectPath collection = failed(reply) ? QDBusObjectPath() : pathAt(reply, 0);
        if (collection.path().size() <= 1) {
            done(tr("The desktop has no keyring. Use an environment variable instead."));
            return;
        }
        unlock(collection, context, [context, done, create, collection](bool unlocked) {
            if (!unlocked) {
                done(tr("The keyring stayed locked."));
                return;
            }
            openSession(context, [done, create, collection](const QDBusObjectPath& session) {
                if (session.path().isEmpty()) {
                    done(tr("The desktop's keyring did not answer."));
                } else {
                    create(collection, session);
                }
            });
        });
    });
}

void remove(const QString& server, QObject* context, const Done& done) {
    search(server, context, [context, done](const QDBusMessage& reply) {
        const QList<QDBusObjectPath> items =
            failed(reply) ? QList<QDBusObjectPath>() : pathsAt(reply, 0) + pathsAt(reply, 1);
        if (items.isEmpty()) {
            done(failed(reply) ? tr("The desktop's keyring did not answer.") : QString());
            return;
        }
        // One at most: storing replaces.
        const QDBusMessage request = message(items.constFirst().path(), u"Item"_s, u"Delete"_s);
        call(request, context, [context, done](const QDBusMessage& deleted) {
            const QString problem = tr("The keyring did not delete the key.");
            if (failed(deleted)) {
                done(problem);
                return;
            }
            answered(pathAt(deleted, 0), context,
                     [done, problem](bool gone) { done(gone ? QString() : problem); });
        });
    });
}

void has(const QString& server, QObject* context, const std::function<void(bool)>& done) {
    search(server, context, [done](const QDBusMessage& reply) {
        done(!failed(reply) && !(pathsAt(reply, 0) + pathsAt(reply, 1)).isEmpty());
    });
}

} // namespace daylayer::app::secrets

Q_DECLARE_METATYPE(daylayer::app::secrets::Secret)

#include "secrets.moc"
