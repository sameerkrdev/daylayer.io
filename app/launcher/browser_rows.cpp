// SPDX-License-Identifier: GPL-3.0-or-later
// The browser extension in the palette (CMD-180 to CMD-185, AI-220 to AI-223): open tabs, a quick
// link from a tab, and pages for the AI. What the browser sends is shown as plain text.
#include "core/dictation/dictation.h"
#include "launch.h"
#include "launcher.h"
#include "palette.h"
#include "palette_model.h"
#include "preferences.h"
#include "sources.h"

#include <QUrl>

#include <algorithm>
#include <chrono>

namespace daylayer::app {

using namespace Qt::StringLiterals;

namespace {

using sources::item;
using After = PaletteAction::After;
using Tab = BrowserLink::Tab;

constexpr std::chrono::milliseconds kSettingsDelay{1000};
// The browser's window gets the title of the tab a moment after it shows it.
constexpr std::chrono::milliseconds kTitleDelay{200};

core::AiAttachment attachmentOf(const core::BrowserPage& page) {
    return {.kind = u"page"_s,
            .title = page.title.isEmpty() ? page.url : page.title,
            .text = page.text.trimmed().isEmpty()
                        ? QString()
                        : u"Address: "_s + page.url + u"\n\n"_s + page.text};
}

} // namespace

void Launcher::connectBrowser() {
    connect(&m_focus, &FocusTime::applied, this,
            [this] { m_browser.setFocus(m_focus.isWorking(), m_focus.goal()); });
    const auto tellAsks = [this] {
        m_browser.setAsks(preferences::extensionOn(u"ai"_s) && m_ai.available());
    };
    connect(&m_ai, &Ai::changed, this, tellAsks);
    connect(&m_ai, &Ai::pageWanted, this, [this](const QString& chat) {
        m_browser.readFront([this, chat](const core::BrowserPage& page, const QString& problem) {
            if (problem.isEmpty()) {
                m_ai.attach(chat, attachmentOf(page));
            } else {
                emit m_ai.message(problem);
            }
        });
    });
    connect(&m_browser, &BrowserLink::pageGiven, this, [this](const core::BrowserPage& page) {
        m_palette.show({});
        showPageChat(page, {});
    });
    m_browserLater.setSingleShot(true);
    m_browserLater.setInterval(kSettingsDelay);
    connect(&m_browserLater, &QTimer::timeout, this, [this, tellAsks] {
        tellAsks();
        m_browser.update();
    });
    if (m_preferences != nullptr) {
        for (const char* change :
             {SIGNAL(browserEnabledChanged()), SIGNAL(browserPagesChanged()),
              SIGNAL(browserSiteModeChanged()), SIGNAL(browserSitesChanged()),
              SIGNAL(focusSnoozeMinutesChanged()), SIGNAL(aiEnabledChanged())}) {
            connect(m_preferences, change, &m_browserLater, SLOT(start()));
        }
    }
    m_browserLater.start();
}

QList<PaletteItem> Launcher::browserCommands() {
    const auto command = [this](const QString& id, const QString& title, const QString& icon,
                                const QString& keywords, const std::function<QString()>& run) {
        PaletteItem result = item(
            u"page."_s + id, title, u"icon:"_s + icon,
            {{.title = tr("Run"),
              .icon = u"play"_s,
              .run = [this, run] { return m_browser.isLinked() ? run() : BrowserLink::help(); },
              .after = After::Stay}});
        result.keywords = {keywords};
        result.kind = tr("Command");
        return result;
    };
    QList<PaletteItem> result;
    if (preferences::browserTabs()) {
        result << command(u"browser-tabs"_s, tr("Open tabs"), u"grid"_s,
                          u"browser switch tab chrome firefox close"_s, [this] {
                              openTabsPage();
                              return QString();
                          });
        result << command(u"link-from-tab"_s, tr("New quick link from the browser's tab"),
                          u"link"_s, u"current page bookmark add save address"_s, [this] {
                              m_browser.tabs(true, [this](const QList<Tab>& front) {
                                  if (!m_palette.isVisible()) {
                                      return;
                                  }
                                  if (front.isEmpty() || front.first().tab.url.isEmpty()) {
                                      m_palette.setStatus(tr("No page is open in the browser."));
                                      return;
                                  }
                                  newLinkFrom(front.first());
                              });
                              return tr("Asking the browser...");
                          });
    }
    if (preferences::browserPages() && preferences::extensionOn(u"ai"_s) && m_ai.available()) {
        result << command(u"browser-ask"_s, tr("Ask AI about the page in the browser"),
                          u"callout"_s, u"website tab attach question read"_s,
                          [this] { return askAboutPage({}, {}); });
        PaletteItem summary =
            command(u"browser-summary"_s, tr("Summarise the page in the browser"), u"text"_s,
                    u"ai website tab summary tldr short read"_s, [this] {
                        return askAboutPage(
                            {}, tr("Summarise this page: first its point in one sentence, then "
                                   "the most important things in it as a short list."));
                    });
        summary.subtitle = m_ai.whereOf(m_ai.quickModel()); // It is sent at once.
        result << summary;
    }
    return result;
}

void Launcher::openTabsPage() {
    m_tabs.clear();
    m_tabsAsked = true;
    m_model.pushPage(
        {.title = tr("Open tabs"),
         .placeholder = tr("Search open tabs by title or address"),
         .items = [this](const QString&) {
             QList<PaletteItem> rows;
             for (const Tab& tab : std::as_const(m_tabs)) {
                 rows.append(tabItem(tab));
             }
             if (rows.isEmpty()) {
                 rows.append(item({},
                                  m_tabsAsked ? tr("Asking the browser...") : tr("No tab is open."),
                                  u"icon:info"_s, {}));
             }
             return rows;
         }});
    m_browser.tabs(false, [this](const QList<Tab>& tabs) {
        m_tabs = tabs;
        m_tabsAsked = false;
        m_model.refresh();
    });
}

PaletteItem Launcher::tabItem(const Tab& tab) {
    const QString url = tab.tab.url;
    const QString host = QUrl(url).host();
    PaletteItem row = item({}, tab.tab.title.isEmpty() ? url : tab.tab.title, u"icon:link"_s,
                           {{.title = tr("Go to the tab"), .icon = u"play"_s, .run = [this, tab] {
                                 switchToTab(tab);
                                 return QString();
                             }}});
    if (!url.isEmpty()) {
        row.actions.append(sources::copyAction(tr("Copy the address"), url));
        row.actions.append(
            {.title = tr("New quick link..."), .icon = u"plus"_s, .run = [this, tab] {
                 newLinkFrom(tab);
                 return QString();
             }});
    }
    if (preferences::browserPages() && preferences::extensionOn(u"ai"_s) && m_ai.available()) {
        row.actions.append({.title = tr("Ask AI about the page"),
                            .icon = u"callout"_s,
                            .run = [this, tab] { return askAboutPage(tab, {}); },
                            .after = After::Stay});
    }
    row.actions.append({.title = tr("Close the tab"),
                        .icon = u"close"_s,
                        .run =
                            [this, tab] {
                                m_browser.act(tab, u"close"_s, [this, tab](const QString& problem) {
                                    if (!problem.isEmpty()) {
                                        m_palette.setStatus(problem);
                                        return;
                                    }
                                    m_tabs.removeIf([&tab](const Tab& one) {
                                        return one.link == tab.link && one.tab.id == tab.tab.id;
                                    });
                                    m_model.refresh();
                                });
                                return QString();
                            },
                        .after = After::Stay});
    const QString window = tr("Window %1").arg(tab.tab.window);
    row.subtitle = host.isEmpty() ? window : host + u"  ·  "_s + window;
    row.kind = tab.browser;
    row.keywords = {url};
    row.text = url;
    return row;
}

// The browser shows the tab. On Wayland it cannot bring its own window to the front; the companion
// can, where it is on.
void Launcher::switchToTab(const Tab& tab) {
    m_browser.act(tab, u"switch"_s, [this, title = tab.tab.title](const QString& problem) {
        if (!problem.isEmpty()) {
            launch::notify(tr("The tab did not open"), problem);
            return;
        }
        if (title.isEmpty() || !Companion::isRunning()) {
            return;
        }
        QTimer::singleShot(kTitleDelay, this, [this, title] {
            m_companion.survey([title](const QList<Companion::Window>& windows, const auto&) {
                const auto window =
                    std::ranges::find_if(windows, [&title](const Companion::Window& one) {
                        return !BrowserLink::nameOf(one.appId).isEmpty() &&
                               one.title.simplified().startsWith(title);
                    });
                if (window != windows.end()) {
                    (void)Companion::act(window->id, u"activate"_s);
                }
            });
        });
    });
}

void Launcher::newLinkFrom(const Tab& tab) {
    editLink({}, {.name = tab.tab.title, .value = tab.tab.url});
}

QString Launcher::askAboutPage(const std::optional<Tab>& tab, const QString& question) {
    if (m_ai.whereOf(m_ai.quickModel()).isEmpty()) {
        return tr("Its model is gone. Choose another in Settings, AI answers.");
    }
    const auto show = [this, question](const core::BrowserPage& page, const QString& problem) {
        if (!m_palette.isVisible()) {
            return;
        }
        m_palette.setStatus(problem);
        if (problem.isEmpty()) {
            showPageChat(page, question);
        }
    };
    if (tab) {
        m_browser.read(*tab, show);
    } else {
        m_browser.readFront(show);
    }
    return tr("Reading the page...");
}

// As an attachment, which marks it as data that others wrote (ADR 0025), in a chat without tools
// (ADR 0026).
void Launcher::showPageChat(const core::BrowserPage& page, const QString& question) {
    const QString chat = m_ai.newQuickChat();
    m_palette.showAnswer(chat, u"show"_s);
    m_ai.attach(chat, attachmentOf(page));
    if (!question.isEmpty()) {
        (void)m_ai.send(chat, question);
    }
}

void Launcher::findWebsiteStyle(const QString& appId) {
    const QString browser = BrowserLink::nameOf(appId);
    if (!preferences::browserDictation() || browser.isEmpty() || !m_browser.isLinked()) {
        return;
    }
    m_browser.tabs(true, [this, browser](const QList<Tab>& front) {
        const auto tab = std::ranges::find(front, browser, &Tab::browser);
        if (tab == front.end()) {
            return;
        }
        // "mail.google.com", then "google.com".
        for (QString site = QUrl(tab->tab.url).host(); site.contains(u'.');
             site = site.section(u'.', 1)) {
            const QString style = core::dictationStyle(preferences::dictationStyles(), site, site);
            if (!style.isEmpty()) {
                m_dictationStyle = style;
                return;
            }
        }
    });
}

} // namespace daylayer::app
