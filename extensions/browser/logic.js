// SPDX-License-Identifier: GPL-3.0-or-later
// What needs no browser to be tested: tests/browser/logic.test.js.

// Of Daylayer's messages; core/browser/browser_message.h has the same number and limits.
export const PROTOCOL = 1;
export const MOST_TEXT = 200_000; // Characters of a page.
export const MOST_TABS = 1000;
const MOST_TITLE = 300;
const MOST_ADDRESS = 2000;
const MOST_SITES = 500;
const DOMAIN = /^[a-z0-9]([a-z0-9-]*[a-z0-9])?(\.[a-z0-9]([a-z0-9-]*[a-z0-9])?)*$/;

// Which browser this is, as Daylayer names them. Vivaldi may call itself Chrome.
export function browserId(agent, brands = [], isBrave = false) {
    const has = (word) => agent.includes(word) || brands.some((brand) => brand.brand.includes(word));
    if (has("Firefox")) return "firefox";
    if (isBrave || has("Brave")) return "brave";
    if (has("Edg")) return "edge";
    if (has("Vivaldi")) return "vivaldi";
    if (brands.length > 0 && !has("Google Chrome")) return "chromium";
    return "chrome";
}

// {mode, sites, goal, pause} out of Daylayer's message, or null while no site is blocked.
export function focusFrom(message) {
    const sites = Array.isArray(message.sites)
        ? message.sites.filter((site) => typeof site === "string" && site.length <= 253 && DOMAIN.test(site)).slice(0, MOST_SITES)
        : [];
    if ((message.mode !== "block" && message.mode !== "allow") || sites.length === 0) return null;
    return {
        mode: message.mode,
        sites,
        goal: typeof message.goal === "string" ? message.goal.slice(0, MOST_TITLE) : "",
        pause: Number.isInteger(message.pause) && message.pause > 0 ? message.pause : 0,
    };
}

// The site of a web page, "" for anything else.
export function siteOf(address) {
    try {
        const url = new URL(address);
        return url.protocol === "http:" || url.protocol === "https:" ? url.hostname : "";
    } catch {
        return "";
    }
}

// Whether a page may not be shown now. A site stands for those below it, as in the rules.
export function isBlocked(focus, address) {
    const site = siteOf(address);
    if (!focus || site === "") return false;
    const listed = focus.sites.some((one) => site === one || site.endsWith(`.${one}`));
    return focus.mode === "block" ? listed : !listed;
}

// The rules for declarativeNetRequest: only pages in tabs, not what they load.
export function rulesFor(focus) {
    if (!focus) return [];
    const sites = focus.mode === "block" ? { requestDomains: focus.sites } : { excludedRequestDomains: focus.sites };
    return [{ id: 1, priority: 1, action: { type: "block" }, condition: { ...sites, resourceTypes: ["main_frame"] } }];
}

// The tabs as Daylayer gets them, without private ones, the last used first. `inFront` is the id of
// the window used last. Windows are numbered from 1 in the order they were opened.
export function tabsFor(tabs, inFront) {
    const open = tabs.filter((tab) => !tab.incognito && Number.isInteger(tab.id));
    const windows = [...new Set(open.map((tab) => tab.windowId))].sort((a, b) => a - b);
    return open
        .map((tab) => {
            const address = tab.url || tab.pendingUrl || "";
            return {
                id: tab.id,
                window: windows.indexOf(tab.windowId) + 1,
                title: (tab.title || "").slice(0, MOST_TITLE).toWellFormed(),
                url: address.length > MOST_ADDRESS ? "" : address, // Half an address is of no use.
                front: tab.active === true && tab.windowId === inFront,
                used: Math.max(0, Math.round(tab.lastAccessed || 0)),
            };
        })
        .sort((a, b) => b.used - a.used)
        .slice(0, MOST_TABS);
}

// Runs inside the page when the user asks for it, so it may use nothing from this file: the
// selection, or else the text of the main part, as it is shown.
export function readPage() {
    const selection = String(window.getSelection() ?? "").trim();
    const whole = document.body?.innerText ?? "";
    let main = "";
    for (const part of document.querySelectorAll("main, article, [role=main]")) {
        const text = part.innerText ?? "";
        if (text.length > main.length) main = text;
    }
    // A main part that holds little is a wrong guess.
    const text = main.length * 4 > whole.length ? main : whole;
    return { title: document.title, url: location.href, text: selection || text, selection: selection !== "" };
}

// The message for what readPage() gave; "" as its text when there was none.
export function pageMessage(request, page) {
    const text = (value, most) => (typeof value === "string" ? value.slice(0, most).toWellFormed() : "");
    return {
        type: "page",
        request,
        title: text(page?.title, MOST_TITLE),
        url: text(page?.url, MOST_ADDRESS),
        text: text(page?.text, MOST_TEXT),
        selection: page?.selection === true,
    };
}
