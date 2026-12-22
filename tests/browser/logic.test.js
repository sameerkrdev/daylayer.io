// SPDX-License-Identifier: GPL-3.0-or-later
// Run with: node --test tests/browser/*.test.js
import assert from "node:assert/strict";
import { readFileSync } from "node:fs";
import { test } from "node:test";
import { fileURLToPath } from "node:url";
import {
    MOST_TABS,
    MOST_TEXT,
    PROTOCOL,
    browserId,
    focusFrom,
    isBlocked,
    pageMessage,
    readPage,
    rulesFor,
    siteOf,
    tabsFor,
} from "../../extensions/browser/logic.js";

const file = (path) => readFileSync(fileURLToPath(new URL(`../../${path}`, import.meta.url)), "utf8");

test("names the browser", () => {
    const chrome = "Mozilla/5.0 (X11; Linux x86_64) AppleWebKit/537.36 (KHTML, like Gecko) Chrome/143.0.0.0 Safari/537.36";
    assert.equal(browserId("Mozilla/5.0 (X11; Linux x86_64; rv:146.0) Gecko/20100101 Firefox/146.0"), "firefox");
    assert.equal(browserId(chrome, [{ brand: "Google Chrome" }, { brand: "Chromium" }]), "chrome");
    assert.equal(browserId(chrome, [{ brand: "Chromium" }]), "chromium");
    assert.equal(browserId(`${chrome} Edg/143.0.0.0`, [{ brand: "Microsoft Edge" }]), "edge");
    assert.equal(browserId(chrome, [{ brand: "Brave" }], true), "brave");
});

test("takes only a focus message that makes sense", () => {
    const message = { type: "focus", mode: "block", sites: ["youtube.com", "a b", 7, "x/y", "-a.com"], goal: "Write", pause: 3 };
    assert.deepEqual(focusFrom(message), { mode: "block", sites: ["youtube.com"], goal: "Write", pause: 3 });
    assert.equal(focusFrom({ mode: "off", sites: ["a.com"] }), null);
    assert.equal(focusFrom({ mode: "allow", sites: [] }), null); // Else every page would be blocked.
    assert.equal(focusFrom({ mode: "block" }), null);
    assert.equal(focusFrom({ ...message, pause: "3", goal: 1 }).pause, 0);
});

test("knows which pages are blocked", () => {
    const block = focusFrom({ mode: "block", sites: ["youtube.com"] });
    assert.ok(isBlocked(block, "https://www.youtube.com/watch?v=1"));
    assert.ok(isBlocked(block, "http://youtube.com"));
    assert.ok(!isBlocked(block, "https://notyoutube.com/"));
    assert.ok(!isBlocked(block, "https://example.org/?to=youtube.com"));
    assert.ok(!isBlocked(null, "https://youtube.com"));
    const allow = focusFrom({ mode: "allow", sites: ["example.org"] });
    assert.ok(!isBlocked(allow, "https://docs.example.org/a"));
    assert.ok(isBlocked(allow, "https://youtube.com"));
    // Never the browser's own pages, nor the block page itself.
    assert.ok(!isBlocked(allow, "chrome://settings"));
    assert.ok(!isBlocked(allow, "chrome-extension://abc/blocked.html"));
    assert.ok(!isBlocked(allow, ""));
});

test("makes rules that only block pages in tabs", () => {
    assert.deepEqual(rulesFor(null), []);
    const [block] = rulesFor({ mode: "block", sites: ["a.com"] });
    assert.deepEqual(block.action, { type: "block" });
    assert.deepEqual(block.condition, { requestDomains: ["a.com"], resourceTypes: ["main_frame"] });
    const [allow] = rulesFor({ mode: "allow", sites: ["a.com"] });
    assert.deepEqual(allow.condition.excludedRequestDomains, ["a.com"]);
});

test("opens nothing but web pages from the block page", () => {
    assert.equal(siteOf("https://Example.org/a"), "example.org");
    for (const address of ["javascript:alert(1)", "data:text/html,x", "file:///etc/passwd", "", "x"]) {
        assert.equal(siteOf(address), "");
    }
});

test("lists tabs without private ones, the last used first", () => {
    const tabs = [
        { id: 1, windowId: 20, title: "Old", url: "https://a.com/", lastAccessed: 5.4, active: true },
        { id: 2, windowId: 10, title: "New", url: "https://b.com/", lastAccessed: 9, active: true },
        { id: 3, windowId: 10, title: "Secret", url: "https://c.com/", incognito: true },
        { id: 4, windowId: 10, title: "\ud800", url: `data:${"x".repeat(5000)}` },
    ];
    assert.deepEqual(tabsFor(tabs, 10), [
        { id: 2, window: 1, title: "New", url: "https://b.com/", front: true, used: 9 },
        { id: 1, window: 2, title: "Old", url: "https://a.com/", front: false, used: 5 },
        { id: 4, window: 1, title: "\ufffd", url: "", front: false, used: 0 },
    ]);
    const many = Array.from({ length: MOST_TABS + 5 }, (_, id) => ({ id, windowId: 1 }));
    assert.equal(tabsFor(many, 1).length, MOST_TABS);
});

test("reads the selection, else the main part, else the page", () => {
    const page = (selection, whole, parts) => {
        globalThis.window = { getSelection: () => selection };
        globalThis.location = { href: "https://a.com/" };
        globalThis.document = {
            title: "A",
            body: { innerText: whole },
            querySelectorAll: () => parts.map((innerText) => ({ innerText })),
        };
        return readPage();
    };
    assert.deepEqual(page(" picked ", "menu article", ["article"]), { title: "A", url: "https://a.com/", text: "picked", selection: true });
    assert.equal(page("", "menu article", ["art", "article"]).text, "article");
    assert.equal(page("", "a long page with a small part", ["part"]).text, "a long page with a small part");
    assert.equal(page(null, "all", []).text, "all");
    delete globalThis.window;
    delete globalThis.location;
    delete globalThis.document;
});

test("cuts what a page says and keeps its kind", () => {
    const message = pageMessage(4, { title: "T", url: "u", text: "x".repeat(MOST_TEXT + 1), selection: true, more: 1 });
    assert.equal(message.text.length, MOST_TEXT);
    assert.deepEqual(Object.keys(message), ["type", "request", "title", "url", "text", "selection"]);
    assert.deepEqual(pageMessage(1, { title: 5 }), { type: "page", request: 1, title: "", url: "", text: "", selection: false });
});

test("asks for no more than it needs", () => {
    const manifest = JSON.parse(file("extensions/browser/manifest.json"));
    assert.deepEqual(manifest.permissions, ["nativeMessaging", "tabs", "declarativeNetRequest", "activeTab", "scripting", "alarms"]);
    for (const none of ["host_permissions", "content_scripts", "externally_connectable", "web_accessible_resources"]) {
        assert.equal(manifest[none], undefined);
    }
    assert.equal(manifest.incognito, "not_allowed");
    assert.match(manifest.content_security_policy.extension_pages, /^default-src 'none'; script-src 'self';/);
    // The same on both sides of the link.
    assert.match(file("core/browser/browser_message.h"), new RegExp(`kBrowserProtocol = ${PROTOCOL};`));
    assert.match(file("core/browser/browser_setup.h"), new RegExp(manifest.browser_specific_settings.gecko.id));
});
