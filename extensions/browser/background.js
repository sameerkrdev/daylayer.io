// SPDX-License-Identifier: GPL-3.0-or-later
// The link to the Daylayer app (ADR 0035). Everything here happens because Daylayer or the user
// asked for it; nothing goes anywhere but to the app on this computer.
import { PROTOCOL, browserId, focusFrom, isBlocked, pageMessage, readPage, rulesFor, tabsFor } from "./logic.js";

const HOST = "io.daylayer.browser";
const RETRY = "connect"; // An alarm: this script may sleep, and Daylayer may start later.

let port = null;
// What the popup and the block page show. `link` is "none", "old" (another protocol) or "ready".
let state = { link: "none", asks: false, focus: null };

function change(news) {
    state = { ...state, ...news };
    // Nobody may be listening.
    chrome.runtime.sendMessage({ type: "state", state }).catch(() => {});
}

function connect() {
    if (port) return;
    const opened = chrome.runtime.connectNative(HOST);
    port = opened;
    opened.onMessage.addListener((message) => {
        if (port === opened) receive(message);
    });
    opened.onDisconnect.addListener(() => {
        void chrome.runtime.lastError; // Read, so that the browser does not log it: Daylayer is off.
        if (port !== opened) return;
        port = null;
        change({ link: "none", asks: false });
        block(null); // Without Daylayer nothing is blocked.
    });
    opened.postMessage({
        type: "hello",
        protocol: PROTOCOL,
        version: chrome.runtime.getManifest().version,
        browser: browserId(navigator.userAgent, navigator.userAgentData?.brands, Boolean(navigator.brave)),
    });
}

function receive(message) {
    switch (message?.type) {
        case "welcome":
            if (message.protocol !== PROTOCOL) {
                change({ link: "old", asks: false });
                block(null);
            } else {
                change({ link: "ready", asks: message.asks === true });
            }
            break;
        case "focus":
            block(focusFrom(message));
            break;
        case "tabs":
            answer(message, () => sendTabs(message));
            break;
        case "switch":
            answer(message, async () => {
                const tab = await chrome.tabs.update(message.tab, { active: true });
                await chrome.windows.update(tab.windowId, { focused: true });
                return done(message);
            });
            break;
        case "close":
            answer(message, async () => {
                await chrome.tabs.remove(message.tab);
                return done(message);
            });
            break;
        case "read":
            answer(message, async () => pageMessage(message.request, await read(message.tab)));
            break;
    }
}

function done(message, problem = "") {
    return { type: "done", request: message.request, problem };
}

async function answer(message, work) {
    const asked = port;
    let reply;
    try {
        reply = await work();
    } catch (error) {
        reply = done(message, error?.problem ?? "gone");
    }
    if (port === asked) asked?.postMessage(reply);
}

async function sendTabs(message) {
    const front = await chrome.windows.getLastFocused().catch(() => null);
    const tabs = tabsFor(await chrome.tabs.query({}), front?.id);
    return { type: "tabs", request: message.request, tabs: message.front ? tabs.filter((tab) => tab.front) : tabs };
}

// The page of one tab. The browser allows it after a press on the button, or with the permission
// that the popup asks for.
async function read(tabId) {
    const tab = await chrome.tabs.get(tabId);
    if (tab.incognito) throw { problem: "unreadable" };
    let results;
    try {
        results = await chrome.scripting.executeScript({ target: { tabId }, func: readPage });
    } catch {
        const allowed = await chrome.permissions.contains({ origins: ["http://*/*", "https://*/*"] });
        throw { problem: allowed ? "unreadable" : "permission" };
    }
    if (!results?.[0]?.result) throw { problem: "unreadable" };
    return results[0].result;
}

// Focus time. The rules last until the browser ends at most. One change after the other.
let changing = Promise.resolve();

function block(focus) {
    changing = changing.then(async () => {
        const old = await chrome.declarativeNetRequest.getSessionRules();
        await chrome.declarativeNetRequest.updateSessionRules({
            removeRuleIds: old.map((rule) => rule.id),
            addRules: rulesFor(focus),
        });
        change({ focus });
        const tabs = focus ? await chrome.tabs.query({}) : [];
        openBefore = new Set(tabs.filter((tab) => isBlocked(focus, tab.url || "")).map((tab) => tab.id));
        tabs.filter((tab) => tab.active).forEach(guard);
    }).catch((error) => console.error("Could not change what is blocked.", error));
}

// Tabs that had a blocked website open when the block began. The user may have written something
// there, so they are never replaced.
let openBefore = new Set();

// Shows Daylayer's own page: in place of a blocked one that is opened now, or in a tab in front of
// one that was open before.
function guard(tab) {
    const address = tab.pendingUrl || tab.url || "";
    if (!isBlocked(state.focus, address)) {
        openBefore.delete(tab.id);
        return;
    }
    const page = `${chrome.runtime.getURL("blocked.html")}#${encodeURIComponent(address)}`;
    // It may be closed by now.
    if (!openBefore.has(tab.id)) {
        chrome.tabs.update(tab.id, { url: page }).catch(() => {});
    } else if (tab.active) {
        cover(tab, page).catch(() => {});
    }
}

// One such tab for a window is enough.
async function cover(tab, page) {
    const own = chrome.runtime.getURL("blocked.html");
    const there = (await chrome.tabs.query({ windowId: tab.windowId }))
        .find((other) => (other.pendingUrl || other.url || "").startsWith(own));
    if (there) await chrome.tabs.update(there.id, { url: page, active: true });
    else await chrome.tabs.create({ windowId: tab.windowId, index: tab.index + 1, url: page });
}

chrome.tabs.onUpdated.addListener((_id, news, tab) => {
    if (news.url || news.status) guard(tab);
});
chrome.tabs.onRemoved.addListener((id) => openBefore.delete(id));
chrome.tabs.onActivated.addListener(({ tabId }) => {
    chrome.tabs.get(tabId).then(guard, () => {});
});

// From the popup and the block page only: no page of the web can send here.
chrome.runtime.onMessage.addListener((message, sender, reply) => {
    if (sender.id !== chrome.runtime.id) return false;
    if (message?.type === "ask") {
        ask().then(() => reply(""), (error) => reply(error?.problem ?? "gone"));
        return true;
    }
    if (message?.type === "look") {
        connect();
        reply(state);
    } else if (message?.type === "pause" && port && typeof message.site === "string") {
        port.postMessage({ type: "pause", site: message.site });
    }
    return false;
});

// The popup's button: the page in front goes to Daylayer, which shows it before it is sent on.
async function ask() {
    const [tab] = await chrome.tabs.query({ active: true, lastFocusedWindow: true });
    if (!tab || !port || !state.asks) throw { problem: "gone" };
    const page = await read(tab.id);
    if (!page.text.trim()) throw { problem: "unreadable" };
    port.postMessage(pageMessage(0, page));
}

chrome.alarms.onAlarm.addListener(connect);
chrome.runtime.onStartup.addListener(connect);
chrome.alarms.create(RETRY, { periodInMinutes: 1 });
connect();
