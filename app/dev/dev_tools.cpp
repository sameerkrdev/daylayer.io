// SPDX-License-Identifier: GPL-3.0-or-later
#include "dev/dev_tools.h"

#include "core/dev/compare.h"
#include "core/dev/table.h"
#include "core/text/text_tools.h"
#include "launcher/launch.h"

#include <QDebug>
#include <QQmlComponent>
#include <QQmlEngine>
#include <QQuickWindow>
#include <QRegularExpression>

#include <algorithm>

namespace daylayer::app {

using namespace Qt::StringLiterals;

void DevTools::open(const QString& page, const QString& activationToken) {
    if (!page.isEmpty()) {
        setPage(page);
    }
    if (m_window.isNull()) {
        m_parts = std::make_unique<Parts>();
        QQmlComponent component(&m_engine, "Daylayer", "DevWindow");
        QObject* object =
            component.createWithInitialProperties({{u"backend"_s, QVariant::fromValue(this)}});
        m_window = qobject_cast<QQuickWindow*>(object);
        if (m_window.isNull()) {
            qWarning().noquote() << "Could not load the developer tools:"
                                 << component.errorString();
            delete object;
            return;
        }
        connect(m_window, &QQuickWindow::closing, this, [this] {
            // The window goes first: it looks at the rest.
            QObject* window = m_window;
            m_window = nullptr;
            connect(window, &QObject::destroyed, this, [this] {
                if (m_window.isNull()) {
                    m_parts.reset();
                }
            });
            window->deleteLater();
        });
    }
    if (!activationToken.isEmpty()) {
        qputenv("XDG_ACTIVATION_TOKEN", activationToken.toUtf8());
    }
    m_window->show();
    m_window->requestActivate();
}

void DevTools::setPage(const QString& page) {
    if (page != m_page) {
        m_page = page;
        emit pageChanged();
    }
}

QVariantList DevTools::textTools() {
    QVariantList result;
    for (const core::TextTool& tool : core::textTools()) {
        result << QVariantMap{{u"value"_s, tool.title}, {u"label"_s, tool.title}};
    }
    return result;
}

QString DevTools::changed(const QString& tool, const QString& text) {
    const auto found = std::ranges::find(core::textTools(), tool, &core::TextTool::title);
    return found == core::textTools().end() || text.isEmpty() ? QString() : found->apply(text);
}

QVariantMap DevTools::matches(const QString& pattern, const QString& text, bool anyCase,
                              const QString& replacement) {
    if (pattern.isEmpty()) {
        return {};
    }
    // A limit against patterns that would run for ever; PCRE2 counts its own steps.
    const QRegularExpression expression(u"(*LIMIT_MATCH=1000000)"_s + pattern,
                                        QRegularExpression::MultilineOption |
                                            (anyCase ? QRegularExpression::CaseInsensitiveOption
                                                     : QRegularExpression::NoPatternOption));
    if (!expression.isValid()) {
        return {{u"problem"_s, expression.errorString()}};
    }
    constexpr qsizetype kMost = 500;
    QVariantList found;
    for (const QRegularExpressionMatch& match : expression.globalMatch(text)) {
        if (!match.isValid() || found.size() == kMost) {
            break;
        }
        const QStringList groups = match.capturedTexts();
        found << QVariantMap{{u"text"_s, match.captured()},
                             {u"at"_s, match.capturedStart()},
                             {u"groups"_s, groups.size() > 1 ? groups.sliced(1) : QStringList()}};
    }
    QVariantMap result{{u"matches"_s, found}};
    if (!replacement.isEmpty()) {
        QString replaced = text;
        result.insert(u"replaced"_s, replaced.replace(expression, replacement));
    }
    return result;
}

QVariantList DevTools::compared(const QString& before, const QString& after) {
    QVariantList result;
    for (const core::ComparedLine& line : core::compareLines(before, after)) {
        QString kind = u"same"_s;
        if (line.kind != core::ComparedLine::Kind::Same) {
            kind = line.kind == core::ComparedLine::Kind::Gone ? u"gone"_s : u"new"_s;
        }
        result << QVariantMap{{u"kind"_s, kind}, {u"text"_s, line.text}};
    }
    return result;
}

void DevTools::copy(const QString& text) {
    launch::copy(text);
}

QString DevTools::tidied(const QString& text) {
    return core::tidiedJson(text);
}

} // namespace daylayer::app
