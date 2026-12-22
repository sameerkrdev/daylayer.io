// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "core/extensions/manifest.h"
#include "core/extensions/protocol.h"
#include "launcher/palette_item.h"

#include <QElapsedTimer>
#include <QFileSystemWatcher>
#include <QHash>
#include <QObject>
#include <QString>
#include <QTimer>
#include <QVariantList>
#include <QtQmlIntegration>

#include <functional>

namespace daylayer::app {

class ExtensionProcess;
class Palette;
class PaletteModel;

// The extensions that are installed or loaded from a folder: their commands in the palette, the
// pages they fill, their settings and their programs (ADR 0033). Nothing of an extension runs
// before the user opens one of its commands or has put its card in the palette.
class Extensions : public QObject {
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("Created in C++")
    // [{id, name, description, version, author, license, folder, developing, problem, on,
    // withdrawn, permissions: [text], commands: [{title, description}], preferences,
    // needsConsent}].
    Q_PROPERTY(QVariantList installed READ installed NOTIFY changed)
    // For the palette's cards: [{id, title, name}].
    Q_PROPERTY(QVariantList cards READ cards NOTIFY changed)
    // Why there is no sandbox here; empty when there is one.
    Q_PROPERTY(QString sandboxProblem READ sandboxProblem CONSTANT)

public:
    struct Found {
        core::ExtensionManifest manifest;
        QString folder;
        bool developing = false; // From a folder of the user, not from the store.
        QString problem;         // Its manifest cannot be used.
    };

    explicit Extensions(Palette& palette);

    // For the palette: "ext:<id>.<command>".
    [[nodiscard]] QList<PaletteItem> commands();
    // The card "ext:<id>.<command>"; without a title when there is none.
    [[nodiscard]] PaletteItem card(const QString& id);
    // Asks for these cards again, those older than a few minutes.
    void refreshCards(const QStringList& ids);

    [[nodiscard]] QVariantList installed() const;
    [[nodiscard]] QVariantList cards() const;
    [[nodiscard]] static QString sandboxProblem();
    [[nodiscard]] const Found* find(const QString& id) const;
    // Where those from the store are.
    [[nodiscard]] static QString root();
    // Reads all manifests again, and stops the program of `replaced`.
    void load(const QString& replaced = {});
    // Those that the store has taken out, with why. They are off until it lists them again.
    void setWithdrawn(const QHash<QString, QString>& reasons);

    Q_INVOKABLE void setOn(const QString& id, bool on);
    // Lets it run without a sandbox, with the user's rights: this version only.
    Q_INVOKABLE void allowUnboxed(const QString& id);
    // Saves one of its preferences; a password goes to the keyring. An empty one is removed.
    Q_INVOKABLE void setPreference(const QString& id, const QString& name, const QString& value);
    // Deletes it with its data, settings and passwords.
    Q_INVOKABLE void uninstall(const QString& id);

    // While developing (AUT-040): a folder that stays where it is and is read again on a change.
    Q_INVOKABLE void addFolder();
    Q_INVOKABLE void removeFolder(const QString& folder);
    // What its program wrote and how it went, since Daylayer started.
    [[nodiscard]] Q_INVOKABLE QString log(const QString& id) const;

signals:
    void changed();
    void cardsChanged();
    void logChanged(const QString& id);
    void failed(const QString& message);

private:
    using Values = QHash<QString, QString>;
    // One page in the palette.
    struct View {
        QString extension;
        core::ExtensionPage page;
        bool loaded = false; // The extension has answered.
        int asked = 0;       // The message whose answer it waits for; 0 for none.
        QString typed;
        Values values;                             // Sent with the form.
        std::function<void(const Values&)> filled; // For a form of Daylayer's own.
    };
    struct Card {
        PaletteItem item;
        int asked = 0;
        QElapsedTimer age;
    };

    void loadFolder(const QString& folder, bool developing);
    void watchFolders();
    [[nodiscard]] static bool isOn(const Found& found);
    [[nodiscard]] static bool isAllowed(const Found& found);
    // Why it does not run, for the user; empty when it does.
    [[nodiscard]] static QString refusal(const Found& found);
    [[nodiscard]] QString open(const QString& id, const QString& command, const Values& arguments);
    // `done` gets its preferences with the passwords, or a problem.
    void readPreferences(const Found& found,
                         const std::function<void(const Values&, const QString&)>& done);
    void start(const QString& id, const QString& command, const Values& arguments,
               const Values& preferences);
    [[nodiscard]] ExtensionProcess* process(const Found& found);
    [[nodiscard]] static core::ExtensionOpening
    opening(const QString& command, const Values& arguments, const Values& preferences, bool card);

    [[nodiscard]] QString pushView(const View& view);
    // A form of Daylayer's own, for what is missing.
    void askFor(const Found& found, const QString& title, const QList<core::ExtensionField>& fields,
                const std::function<void(const Values&)>& filled);
    [[nodiscard]] PalettePage pageOf(const QString& view);
    [[nodiscard]] QList<PaletteItem> rows(const QString& view, const QString& query);
    [[nodiscard]] PaletteAction action(const QString& view, const core::ExtensionAction& action,
                                       const QString& row);
    [[nodiscard]] QString act(const QString& view, const core::ExtensionAction& action,
                              const QString& row);
    [[nodiscard]] QString happened(const QString& view, const QString& event,
                                   const QVariant& value);
    [[nodiscard]] QString submit(const QString& view, const QVariantMap& values);
    [[nodiscard]] static QString openLink(const Found& found, const QString& link);
    // Sends what `message` makes of a new number, and waits for its answer in this page.
    [[nodiscard]] QString ask(const QString& view, const std::function<QByteArray(int)>& message);
    [[nodiscard]] QString viewAsking(const QString& extension, int number) const;

    void heard(const QString& extension, const core::ExtensionMessage& message);
    void showPage(const QString& extension, const core::ExtensionMessage& message);
    void showCard(const QString& extension, const core::ExtensionMessage& message);
    void notify(const Found& found, const core::ExtensionMessage& message);
    void ended(const QString& extension, const QString& problem);
    // Forgets the pages that are closed, and lets programs without one rest.
    void tidy(bool visible);
    void say(const QString& extension, const QString& text);

    Palette& m_palette;
    PaletteModel& m_model;
    QList<Found> m_found;
    QHash<QString, ExtensionProcess*> m_processes;
    QHash<QString, View> m_views; // By the id of their page.
    int m_lastView = 0;
    QHash<QString, Card> m_cards;
    QHash<QString, QElapsedTimer> m_notified;
    QTimer m_typing;
    QString m_typingView;
    QFileSystemWatcher m_watcher; // Of the folders being developed.
    QTimer m_reload;
};

} // namespace daylayer::app
