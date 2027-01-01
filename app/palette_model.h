// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "core/palette/fuzzy.h"
#include "core/palette/palette_store.h"
#include "launcher/palette_item.h"

#include <QAbstractListModel>
#include <QQmlEngine>
#include <QtQmlIntegration>

#include <cstdint>
#include <functional>
#include <vector>

namespace daylayer::app {

// What the palette shows: search results, or the home list (favourites, recent, commands, apps)
// when nothing is typed, or the items of a page. Sources in launcher/ supply the items.
class PaletteModel : public QAbstractListModel {
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("Created in C++")
    Q_PROPERTY(bool onPage READ onPage NOTIFY pageChanged)
    Q_PROPERTY(QVariantList filters READ filters NOTIFY pageChanged)
    Q_PROPERTY(QString filter READ filter WRITE setFilter NOTIFY pageChanged)
    Q_PROPERTY(bool takesSecret READ takesSecret NOTIFY pageChanged)
    Q_PROPERTY(bool grid READ isGrid NOTIFY pageChanged)
    Q_PROPERTY(bool previews READ previews NOTIFY pageChanged)
    Q_PROPERTY(bool tiles READ tiles NOTIFY pageChanged)
    Q_PROPERTY(QString pageTitle READ pageTitle NOTIFY pageChanged)
    Q_PROPERTY(QString placeholder READ placeholder NOTIFY pageChanged)
    Q_PROPERTY(QVariantMap cover READ cover NOTIFY pageChanged)
    // The cards above the empty palette: [{id, title, subtitle, icon, enterText}].
    Q_PROPERTY(QVariantList widgets READ widgets NOTIFY widgetsChanged)

public:
    static constexpr int kTitleRole = Qt::UserRole + 1;
    static constexpr int kSubtitleRole = Qt::UserRole + 2;
    static constexpr int kKindRole = Qt::UserRole + 3;
    static constexpr int kIconRole = Qt::UserRole + 4;
    static constexpr int kSectionRole = Qt::UserRole + 5;
    static constexpr int kAliasRole = Qt::UserRole + 6;
    static constexpr int kActionRole = Qt::UserRole + 7; // The first action's title.
    static constexpr int kKeysRole = Qt::UserRole + 8;   // Its shortcut, "Ctrl+Alt+E".
    // What to type beside the search: [{name, choices: [{label, value}], secret, optional}].
    static constexpr int kFieldsRole = Qt::UserRole + 9;
    static constexpr int kAskedRole = Qt::UserRole + 10;
    static constexpr int kOwnerRole = Qt::UserRole + 11;
    static constexpr int kRunningRole = Qt::UserRole + 12;

    enum class Home : std::uint8_t { Listed, SearchOnly };
    enum class Place : std::uint8_t {
        Home,   // At the top while nothing is typed.
        Recent, // After the recent commands while nothing is typed.
        BeforeResults,
        BeforeWeak, // Before the results that only have the letters somewhere.
        AfterResults,
    };
    using Source = std::function<QList<PaletteItem>(const QString& query)>;

    explicit PaletteModel(core::PaletteStore& store, QObject* parent = nullptr);

    [[nodiscard]] int rowCount(const QModelIndex& parent = {}) const override;
    [[nodiscard]] QVariant data(const QModelIndex& index, int role) const override;
    [[nodiscard]] QHash<int, QByteArray> roleNames() const override;

    [[nodiscard]] bool onPage() const { return !m_pages.empty(); }
    // The page's list to narrow it with: [{value, label}]; empty when it has none.
    [[nodiscard]] QVariantList filters() const;
    [[nodiscard]] QString filter() const;
    void setFilter(const QString& value);
    [[nodiscard]] bool takesSecret() const { return onPage() && m_pages.back().page.secret; }
    [[nodiscard]] bool isGrid() const { return onPage() && m_pages.back().page.grid; }
    [[nodiscard]] bool previews() const { return onPage() && m_pages.back().page.preview; }
    [[nodiscard]] bool tiles() const { return onPage() && m_pages.back().page.tiles; }
    [[nodiscard]] QString pageTitle() const { return onPage() ? m_pages.back().page.title : ""; }
    [[nodiscard]] QString placeholder() const;
    [[nodiscard]] QVariantMap cover() const {
        return onPage() ? m_pages.back().page.cover : QVariantMap();
    }
    // Something happened in the cover; see PalettePage. Gives a message for the user, or nothing.
    Q_INVOKABLE QString coverEvent(const QString& event, const QVariant& value);

    Q_INVOKABLE void setQuery(const QString& query);
    // Leaves all pages and starts an empty search; for when the palette opens.
    Q_INVOKABLE void reset();
    Q_INVOKABLE void popPage();
    // The rows as lines of tiles, a heading before each section: [{heading, count}] and [{first,
    // icons, titles}], `first` being the row of the first one.
    [[nodiscard]] Q_INVOKABLE QVariantList tileLines(int columns) const;
    // The actions of a row: [{title, icon, confirm, deletes, keys, section, more, input, prompt,
    // typed, fills}]. The row's own come first. `more`: it has actions of its own, subActions().
    // `fills`: it uses the row's fields, runFields().
    [[nodiscard]] Q_INVOKABLE QVariantList actions(int row);
    [[nodiscard]] Q_INVOKABLE QVariantList subActions(int row, int action);
    // Runs one of those, as run() does.
    Q_INVOKABLE QVariantMap runSub(int row, int action, int sub);
    // Runs one of them. {message: text for the user, hide: the palette should close}.
    Q_INVOKABLE QVariantMap run(int row, int action);
    // Runs one with what was typed into the row's fields.
    Q_INVOKABLE QVariantMap runFields(int row, const QStringList& values, int action = 0);
    // Runs one that asks for a text.
    Q_INVOKABLE QVariantMap runTyped(int row, int action, const QString& text);
    // The same for a card of `widgets`.
    [[nodiscard]] Q_INVOKABLE QVariantList widgetActions(int widget) const;
    Q_INVOKABLE QVariantMap runWidget(int widget, int action);
    Q_INVOKABLE void toggleFavorite(int row);
    // Another subtitle for a command, such as "On", without making its row anew.
    void setSubtitle(const QString& id, const QString& subtitle);
    [[nodiscard]] QStringList shownIds() const;
    Q_INVOKABLE void forgetLearned() { m_store.forgetLearned(); }
    Q_INVOKABLE void runCommand(const QString& id) { runById(id); }
    Q_INVOKABLE static void copy(const QString& text);

    // Shortcuts and aliases, for the palette and the settings window.
    // Keys as text, "Ctrl+Alt+E"; empty for ones that cannot be a shortcut.
    [[nodiscard]] Q_INVOKABLE static QString keysText(int key, int modifiers);
    // The same for a second step, which may be a plain letter; and whether it needs a first one.
    [[nodiscard]] Q_INVOKABLE static QString stepText(int key, int modifiers);
    [[nodiscard]] Q_INVOKABLE static bool standsAlone(const QString& step);
    // While a box waits for keys, Daylayer's own shortcuts rest: the box gets them instead.
    Q_INVOKABLE void setRecordingKeys(bool on);
    [[nodiscard]] bool recordingKeys() const { return m_recordingKeys; }
    // Runs the command that has these keys. {found, hide, message}.
    Q_INVOKABLE QVariantMap runKeys(int key, int modifiers);
    // The command in a row, and its alias and keys.
    [[nodiscard]] Q_INVOKABLE QString idOf(int row) const;
    [[nodiscard]] Q_INVOKABLE QString aliasOf(const QString& id) const { return m_store.alias(id); }
    [[nodiscard]] Q_INVOKABLE QString keysOf(const QString& id) const;
    // Why `id` cannot simply have these keys, as SettingsWindow::keyClash().
    [[nodiscard]] Q_INVOKABLE QVariantMap keyClash(const QString& id, const QString& keys) const;
    Q_INVOKABLE void setKeys(const QString& id, const QString& keys);
    Q_INVOKABLE void setAlias(const QString& id, const QString& alias);
    // Commands that fit `query`, those with keys or an alias first:
    // [{id, title, kind, alias, keys, enabled}].
    static constexpr int kMostCommands = 40;
    [[nodiscard]] Q_INVOKABLE QVariantList commands(const QString& query, int most = kMostCommands,
                                                    bool everything = false) const;
    // Lists and finds a command, or not. Its keys rest while it is off.
    Q_INVOKABLE void setCommandEnabled(const QString& id, bool enabled);
    // The first row of the next (`step` 1) or this or the previous (`step` -1) section, for
    // Ctrl+Down and Ctrl+Up; `row` when there is none.
    [[nodiscard]] Q_INVOKABLE int sectionStart(int row, int step) const;
    // For Tab and Shift+Tab while a path such as ~/Documents/ is typed: the path of the folder in
    // `row` to go into, or (`up`) the folder above the typed one. Empty when no path is typed or
    // the row is not a folder.
    [[nodiscard]] Q_INVOKABLE QString pathStep(int row, bool up) const;
    // Puts the favourite in `row` one place up (`step` -1) or down (1). False when the row is not a
    // favourite or is at the end; otherwise rowWanted() follows.
    Q_INVOKABLE bool moveFavorite(int row, int step);
    // The first rows of the home list that are favourites, for the compact palette: [{title,
    // icon}].
    [[nodiscard]] Q_INVOKABLE QVariantList favorites() const;
    // The name of a command, or nothing when there is none with this id.
    [[nodiscard]] QString titleOf(const QString& id) const;
    // A look at a row, for PalettePreview.qml, with what is in its fields.
    [[nodiscard]] Q_INVOKABLE QVariantMap preview(int row, const QStringList& values = {}) const;

    // Runs the first action of the item `id` as Enter would. False when there is no such item or
    // it wants to be confirmed.
    // `problem` gets what the command answered when it could not do its work.
    bool runById(const QString& id, QString* problem = nullptr);
    // Runs an item that has fields with these values, by the fields' names (CMD-145). A message
    // when it has no such field, one that it needs is missing or a choice is none of its own.
    // `show` opens the palette for one that answers there.
    QString runWith(const QString& id, const QMap<QString, QString>& arguments,
                    const std::function<void()>& show);

    // The apps with a window, as ids of commands: their rows have a dot.
    void setRunning(const QSet<QString>& ids);
    // Items found by search, as a group with a heading on the home list. Replaces the group.
    // Gives the feature a command belongs to, an ExtensionCatalog.qml id, to show beside it.
    void setOwners(std::function<QString(const QString& id)> ownerOf) {
        m_ownerOf = std::move(ownerOf);
    }
    void setGroup(const QString& heading, const QList<PaletteItem>& items, Home home);
    // Items worked out from the query: before the results (answers) or after (files).
    void addSource(const QString& heading, Place place, const Source& source);
    // Where the cards come from; their id is their kind, such as "clock".
    void setWidgets(const std::function<QList<PaletteItem>()>& source) { m_widgetSource = source; }
    [[nodiscard]] QVariantList widgets() const { return m_widgetList; }
    Q_INVOKABLE void refreshWidgets();
    // Queries that start with `prefix` go to `source` alone, without the prefix.
    void addPrefix(const QString& prefix, const QString& heading, const Source& source);
    void pushPage(const PalettePage& page);
    // Puts `page` in the place of the open one with the same id. What is typed stays. False when
    // there is none.
    bool replacePage(const PalettePage& page);
    [[nodiscard]] bool hasPage(const QString& id) const;
    // Asks the sources or the page again, for example when a file search has finished.
    Q_INVOKABLE void refresh();

signals:
    void pageChanged();
    // Another page is in front, or none: what was typed belonged to the last one.
    void pageOpened();
    void widgetsChanged();
    // Show this over the palette, until a key is pressed (see launcher/preview.h).
    void presented(const QVariantMap& preview);
    // Choose this row: what was in the chosen one has moved there.
    void rowWanted(int row);
    // Open the settings page of the feature that has this command.
    void settingsWanted(const QString& id);
    // The store's groups have changed.
    void groupsChanged();
    // The user ran a command or started an app.
    void used(const QString& id, const QString& title);
    // The store's shortcuts have changed.
    void recordingKeysChanged();
    void shortcutsChanged();

private:
    std::function<QString(const QString& id)> m_ownerOf;
    QSet<QString> m_running;
    struct Row {
        PaletteItem item;
        QString section;
    };
    struct Group {
        QString heading;
        QList<PaletteItem> items;
        Home home = Home::Listed;
    };
    struct DynamicSource {
        QString heading;
        QString prefix; // Not empty: only for queries that start with it.
        Place place = Place::BeforeResults;
        Source source;
    };
    struct OpenPage {
        PalettePage page;
        QList<PaletteItem> items; // Of a filtered page.
        QString query;            // What was typed before the page opened.
    };

    void rebuild();
    // Chooses the row of a page that an action was for again, or the one that took its place.
    void stayAt(const PaletteItem& item, int row);
    [[nodiscard]] std::vector<Row> homeRows() const;
    [[nodiscard]] std::vector<Row> resultRows() const;
    [[nodiscard]] std::vector<Row> pageRows() const;
    void appendSources(std::vector<Row>& rows, Place place) const;
    [[nodiscard]] int scoreOf(const PaletteItem& item, const QDateTime& now) const;
    [[nodiscard]] const PaletteItem* find(const QString& id) const;
    // Counts a use, and what was typed for it.
    void countUse(const PaletteItem& item);
    [[nodiscard]] QList<PaletteAction> actionsOf(const PaletteItem& item);
    [[nodiscard]] QList<PaletteAction> subActionsOf(const PaletteItem& item, int action);
    // Moving a favourite.
    [[nodiscard]] QList<PaletteAction> moveActions(const QString& id);
    // Hiding a command, opening its settings.
    [[nodiscard]] QList<PaletteAction> manageActions(const QString& id);
    // Alias, shortcut and group, under one action.
    [[nodiscard]] PaletteAction configureAction(const QString& id, const QString& title);
    [[nodiscard]] PaletteAction groupAction(const QString& id, const QString& title);
    void addToGroup(const QString& name, const QString& id);

    bool m_recordingKeys = false;
    core::PaletteStore& m_store;
    std::vector<Group> m_groups;
    std::vector<DynamicSource> m_sources;
    std::vector<OpenPage> m_pages;
    std::function<QList<PaletteItem>()> m_widgetSource;
    QList<PaletteItem> m_widgets;
    QVariantList m_widgetList; // For QML.
    std::vector<Row> m_rows;
    QString m_query;
    core::Match m_match = core::Match::Fuzzy; // As the settings say.
};

} // namespace daylayer::app
