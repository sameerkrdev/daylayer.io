// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/extensions/protocol.h"

#include "core/extensions/field_reader.h"

#include <QJsonDocument>
#include <QRegularExpression>
#include <QUrl>

#include <algorithm>
#include <array>

namespace daylayer::core {

using namespace Qt::StringLiterals;

namespace {

using Need = FieldReader::Need;

constexpr qsizetype kLongestTitle = 200; // What is longer is cut.
constexpr qsizetype kLongestText = 2'000;
constexpr qsizetype kLongestId = 2'000;
constexpr qsizetype kLongestCopy = 100'000;
constexpr qsizetype kLongestMarkdown = 100'000;
constexpr qsizetype kMostRows = 500; // In all sections together.
constexpr qsizetype kMostSections = 50;
constexpr qsizetype kMostActions = 20;
constexpr qsizetype kMostAccessories = 3;
constexpr qsizetype kMostKeywords = 10;
constexpr qsizetype kMostFacts = 20;
constexpr qsizetype kMostFormFields = 20;

// A line to show. A long one is no mistake of the extension's: titles come from elsewhere too.
QString cutLine(const QString& line) {
    return line.size() > kLongestTitle ? line.left(kLongestTitle - 1) + u'\u2026' : line;
}

QString shownLine(FieldReader& reader, QLatin1StringView name, Need need = Need::Optional) {
    return cutLine(reader.line(name, kLongestText, need));
}

ExtensionAction parseAction(const QJsonObject& object, const QString& where, QString& problem) {
    FieldReader reader(object, where, problem);
    ExtensionAction action;
    action.title = shownLine(reader, "title"_L1, Need::Required);
    const QString icon = iconSource(reader.line("icon"_L1, kLongestId));
    action.icon = icon.startsWith(u"icon:") ? icon.sliced(5) : QString();
    const int kinds = (reader.has("run"_L1) ? 1 : 0) + (reader.has("copy"_L1) ? 1 : 0) +
                      (reader.has("open"_L1) ? 1 : 0);
    if (kinds != 1) {
        reader.fail(u"must have one of: run, copy, open"_s);
    }
    if (reader.has("copy"_L1)) {
        action.kind = ExtensionAction::Kind::Copy;
        action.value = reader.raw("copy"_L1, kLongestCopy, Need::Required);
    } else if (reader.has("open"_L1)) {
        action.kind = ExtensionAction::Kind::Open;
        action.value = reader.raw("open"_L1, kLongestText, Need::Required);
        const QUrl address(action.value, QUrl::StrictMode);
        if (!mayOpen({u"*"_s}, address)) {
            reader.failField("open"_L1, u"must be a web address"_s);
        }
    } else {
        action.value = reader.raw("run"_L1, kLongestId, Need::Required);
    }
    action.confirm = reader.flag("confirm"_L1);
    action.keys = reader.raw("keys"_L1, kLongestId);
    static const QRegularExpression keys(u"^Ctrl\\+Shift\\+[A-Z0-9]$"_s);
    if (!action.keys.isEmpty() && !keys.match(action.keys).hasMatch()) {
        reader.failField("keys"_L1, u"must be like Ctrl+Shift+E"_s);
    }
    reader.finish();
    return action;
}

QList<ExtensionAction> parseActions(FieldReader& reader, QString& problem) {
    QList<ExtensionAction> result;
    const QJsonArray actions = reader.array("actions"_L1, kMostActions);
    for (qsizetype i = 0; i < actions.size(); ++i) {
        result.append(
            parseAction(actions.at(i).toObject(), reader.placeOf("actions"_L1, i), problem));
    }
    return result;
}

QStringList shownTexts(FieldReader& reader, QLatin1StringView name, qsizetype most) {
    QStringList texts = reader.texts(name, most, kLongestText);
    for (QString& text : texts) {
        // Through a reader of its own, to be cleaned as every line is.
        QString ignored;
        FieldReader one(QJsonObject{{u"text"_s, text}}, {}, ignored);
        text = shownLine(one, "text"_L1);
    }
    return texts;
}

ExtensionRow parseRow(const QJsonObject& object, const QString& where, const QString& section,
                      QString& problem) {
    FieldReader reader(object, where, problem);
    ExtensionRow row;
    row.id = reader.raw("id"_L1, kLongestId);
    row.title = shownLine(reader, "title"_L1, Need::Required);
    row.subtitle = shownLine(reader, "subtitle"_L1);
    row.icon = iconSource(reader.line("icon"_L1, kLongestId));
    row.keywords = reader.texts("keywords"_L1, kMostKeywords, kLongestTitle);
    row.accessories = shownTexts(reader, "accessories"_L1, kMostAccessories);
    row.preview = reader.text("preview"_L1, kLongestMarkdown);
    row.actions = parseActions(reader, problem);
    row.section = section;
    reader.finish();
    return row;
}

void parseRows(FieldReader& reader, const QString& section, QList<ExtensionRow>& rows,
               QString& problem) {
    const QJsonArray items = reader.array("items"_L1, kMostRows);
    if (rows.size() + items.size() > kMostRows) {
        reader.fail(u"has more than %1 rows"_s.arg(kMostRows));
        return;
    }
    for (qsizetype i = 0; i < items.size() && problem.isEmpty(); ++i) {
        rows.append(
            parseRow(items.at(i).toObject(), reader.placeOf("items"_L1, i), section, problem));
    }
}

void parseList(FieldReader& reader, ExtensionPage& page, QString& problem) {
    page.placeholder = shownLine(reader, "placeholder"_L1);
    page.grid = reader.flag("grid"_L1);
    page.asks = reader.flag("asks"_L1);
    page.empty = shownLine(reader, "empty"_L1);
    parseRows(reader, {}, page.rows, problem);
    const QJsonArray sections = reader.array("sections"_L1, kMostSections);
    for (qsizetype i = 0; i < sections.size() && problem.isEmpty(); ++i) {
        FieldReader section(sections.at(i).toObject(), reader.placeOf("sections"_L1, i), problem);
        const QString title = shownLine(section, "title"_L1, Need::Required);
        parseRows(section, title, page.rows, problem);
        section.finish();
    }
}

void parseDetail(FieldReader& reader, ExtensionPage& page, QString& problem) {
    page.markdown = reader.text("markdown"_L1, kLongestMarkdown, Need::Required);
    const QJsonArray facts = reader.array("facts"_L1, kMostFacts);
    for (qsizetype i = 0; i < facts.size(); ++i) {
        FieldReader fact(facts.at(i).toObject(), reader.placeOf("facts"_L1, i), problem);
        const QString label = shownLine(fact, "label"_L1, Need::Required);
        page.facts.append({label, shownLine(fact, "value"_L1, Need::Required)});
        fact.finish();
    }
    page.actions = parseActions(reader, problem);
}

void parseForm(FieldReader& reader, ExtensionPage& page, QString& problem) {
    page.submit = shownLine(reader, "submit"_L1);
    page.fields = parseFields(reader.array("fields"_L1, kMostFormFields), u"fields"_s, problem);
    if (page.fields.isEmpty()) {
        reader.failField("fields"_L1, u"must have one at least"_s);
    }
    const QJsonObject problems = reader.object("problems"_L1);
    FieldReader wrong(problems, u"problems"_s, problem);
    for (const ExtensionField& field : std::as_const(page.fields)) {
        const QString text = wrong.line(QLatin1StringView(field.name.toLatin1()), kLongestTitle);
        if (!text.isEmpty()) {
            page.problems.insert(field.name, text);
        }
    }
    wrong.finish();
}

void parsePage(FieldReader& reader, ExtensionMessage& message, QString& problem) {
    ExtensionPage& page = message.page;
    page.name = reader.raw("page"_L1, kLongestId);
    page.title = shownLine(reader, "title"_L1);
    switch (page.kind) {
    case ExtensionPage::Kind::List:
        parseList(reader, page, problem);
        break;
    case ExtensionPage::Kind::Detail:
        parseDetail(reader, page, problem);
        break;
    case ExtensionPage::Kind::Form:
        parseForm(reader, page, problem);
        break;
    }
}

QByteArray lineOf(const QJsonObject& object) {
    return QJsonDocument(object).toJson(QJsonDocument::Compact) + '\n';
}

QJsonObject objectOf(const QHash<QString, QString>& values) {
    QJsonObject object;
    for (auto it = values.cbegin(); it != values.cend(); ++it) {
        object.insert(it.key(), it.value());
    }
    return object;
}

} // namespace

std::optional<ExtensionMessage> parseExtensionMessage(const QByteArray& line, QString& problem) {
    using Kind = ExtensionMessage::Kind;
    problem.clear();
    const std::optional<QJsonObject> object = readObject(line, kLongestMessage, problem);
    if (!object) {
        return std::nullopt;
    }
    static constexpr std::array<QLatin1StringView, 9> kTypes{""_L1,       "list"_L1,  "detail"_L1,
                                                             "form"_L1,   "error"_L1, "toast"_L1,
                                                             "notify"_L1, "card"_L1,  "close"_L1};
    FieldReader reader(*object, {}, problem);
    const qsizetype type = reader.oneOf("type"_L1, kTypes);
    ExtensionMessage message;
    if (reader.has("for"_L1)) {
        message.answers = reader.number("for"_L1, 0, 1'000'000'000);
    }
    switch (type) {
    case 1:
    case 2:
    case 3:
        message.kind = Kind::Page;
        message.page.kind = static_cast<ExtensionPage::Kind>(type - 1);
        parsePage(reader, message, problem);
        break;
    case 4:
        message.kind = Kind::Error;
        message.text = reader.text("text"_L1, kLongestText, Need::Required);
        break;
    case 5:
        message.kind = Kind::Toast;
        message.text = shownLine(reader, "text"_L1, Need::Required);
        break;
    case 6:
        message.kind = Kind::Notify;
        message.title = shownLine(reader, "title"_L1, Need::Required);
        message.text = reader.text("text"_L1, kLongestText);
        break;
    case 7:
        message.kind = Kind::Card;
        message.title = shownLine(reader, "title"_L1, Need::Required);
        message.text = shownLine(reader, "subtitle"_L1);
        message.icon = iconSource(reader.line("icon"_L1, kLongestId));
        break;
    case 8:
        message.kind = Kind::Close;
        message.text = shownLine(reader, "text"_L1);
        break;
    default:
        reader.fail(u"type is missing"_s);
    }
    reader.finish();
    if (problem.isEmpty() && (type <= 4 || type == 7) && message.answers == 0) {
        problem = u"for is missing: the id of the message that this answers"_s;
    }
    return problem.isEmpty() ? std::optional(message) : std::nullopt;
}

QByteArray openMessage(int number, const ExtensionOpening& opening) {
    return lineOf({{u"type"_s, opening.card ? u"card"_s : u"open"_s},
                   {u"id"_s, number},
                   {u"protocol"_s, kExtensionProtocol},
                   {u"command"_s, opening.command},
                   {u"arguments"_s, objectOf(opening.arguments)},
                   {u"preferences"_s, objectOf(opening.preferences)},
                   {u"language"_s, opening.language},
                   {u"theme"_s, opening.dark ? u"dark"_s : u"light"_s}});
}

QByteArray queryMessage(int number, const QString& page, const QString& text) {
    return lineOf(
        {{u"type"_s, u"query"_s}, {u"id"_s, number}, {u"page"_s, page}, {u"text"_s, text}});
}

QByteArray actionMessage(int number, const QString& page, const QString& action,
                         const QString& item) {
    return lineOf({{u"type"_s, u"action"_s},
                   {u"id"_s, number},
                   {u"page"_s, page},
                   {u"action"_s, action},
                   {u"item"_s, item}});
}

QByteArray submitMessage(int number, const QString& page, const QHash<QString, QString>& values) {
    return lineOf({{u"type"_s, u"submit"_s},
                   {u"id"_s, number},
                   {u"page"_s, page},
                   {u"values"_s, objectOf(values)}});
}

QByteArray quitMessage() {
    return lineOf({{u"type"_s, u"quit"_s}});
}

bool FloodGuard::take(qint64 now, int messages, qint64 bytes) {
    if (now - m_since > kWindowMs) {
        m_since = now;
        m_messages = 0;
        m_bytes = 0;
    }
    m_messages += messages;
    m_bytes += bytes;
    return m_messages <= kMostMessages && m_bytes <= kMostBytes;
}

} // namespace daylayer::core
