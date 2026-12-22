# 0035 — An optional browser extension

- **Status:** Accepted
- **Date:** 2026-12-22
- **Deciders:** @sameerkrdev

## Context

A browser shows its open tabs, and the text of a page, only to its own extensions. Blocking a website without one needs root, a proxy that reads all traffic, or a hidden hook, which rule 2 of [AGENTS.md](../../AGENTS.md) forbids. The maintainer wants all three: tabs in the palette, websites that rest in focus time, and pages for the AI.

What a browser sends may have been written by any website. An extension with broad rights is also a target: whoever controls it sees everything the user reads.

## Options

- **A. No extension.** Nothing of the above.
- **B. The browser's debugging port.** No extension, but any program on the computer gets full control of the browser while it is open.
- **C. An extension that talks to Daylayer over HTTP or WebSocket on this computer.** Every website can try to reach such a port, so it needs tokens and origin checks.
- **D. An extension with native messaging.** The browser itself starts the program and says which extension asked. It needs one file per browser that names the program.

## Decision

Option D, in `extensions/browser`, one code base in plain JavaScript for Chromium browsers and Firefox (Manifest V3), without a build step or dependencies.

**The link.** The browser starts `daylayer` with its own arguments; the file cannot name a command, so Daylayer knows such a start by those arguments (`daylayer browser-host` does the same by hand). It goes on only for the fixed id of Daylayer's extension. This process only passes bytes between the browser and the socket `$XDG_RUNTIME_DIR/daylayer/browser.sock` of the running app. The socket exists only while the Browser feature is on, and takes only the same user, as the others do ([ADR 0003](0003-process-model.md)).

**The file for the browser** (`io.daylayer.browser.json`) is written only when the user presses Connect for that browser, and removed by Disconnect. It allows the fixed id only.

**Messages.** Each has a type out of a short list, a size limit (4 MB; 200,000 characters of a page; 1000 tabs) and fields that must all be there and of the right kind. Anything else ends the link. The first message has the protocol's number; another number ends the talk with a hint to load the extension again. No message runs a program, opens an address in Daylayer, or changes a setting.

**Permissions.** The extension has these and no others:

| Permission | For |
|---|---|
| `nativeMessaging` | The link |
| `tabs` | Titles and addresses, and the page shown in place of a blocked one |
| `declarativeNetRequest` | Blocking, without reading requests |
| `activeTab`, `scripting` | The text of the page in front, after a press on the extension's button |
| `alarms` | Looking for Daylayer once a minute while it is not there |
| All websites, optional | The text of a page when asked from the palette. Not there until the user allows it from the extension's window; it can be taken away there |

There are no content scripts, no code from elsewhere, no analytics, and the security policy of its pages allows no network at all. No page of the web can send it a message. Text of pages is put on screen as text only.

**Tabs** are asked for when the user opens the page Open tabs, makes a quick link from a tab, or asks about a page. They stay in memory while they are shown. `incognito` is `not_allowed`: the browser itself keeps the extension out of private windows.

**Websites in focus time.** Daylayer sends the list, and the browser blocks by itself through rules of the session. They go when a round, a break or a pause changes that, when the link ends (Daylayer quits or crashes, or the feature is turned off), and when the browser closes. A blocked page is replaced by a page of the extension, which loads nothing. A tab that was open before the round is never replaced, because the user may have written something in it; the page opens in a tab next to it. It can ask for a pause after ten seconds; Daylayer keeps the time, and learns the name of that site.

**Pages for the AI.** Only when the user asks: from the palette, from "+" in a chat, or with the extension's button. The page becomes an attachment ([ADR 0025](0025-attachments-screen-and-memory.md)): framed as data, shown as a card before it is sent. "Summarise the page" sends it at once, and its row says to whom. A chat with a page holds text from outside, so "always allow" does not count in it ([ADR 0026](0026-ai-tools-and-permissions.md)), and chats in the palette have no tools.

No rule of `AGENTS.md` changes.

## Threats

| Threat | What stands against it | What remains |
|---|---|---|
| A page tells the AI what to do | It is data in a frame; no tools in the palette; changes ask each time | A wrong answer |
| Another extension uses the link | The browser checks the id, and so does Daylayer | An unpacked extension that the user loads with a copy of the public key has the same id |
| Another program of the user connects to the socket | It must be the same user | It can pretend to be a browser: see the focus list, and hand over a page, which waits as a card. It cannot reach the browser or anything else of Daylayer's |
| A website floods or breaks the link | Limits on both sides, strict messages | The link ends and comes back a minute later |
| The extension's rights are misused after an update | It comes with Daylayer and does not update by itself | Trust in Daylayer's releases |
| A blocked site stays blocked | Rules of the session, removed when the link ends | Up to a minute, if the browser had put the extension to sleep |

## Consequences

- It is in no browser store. Users load it unpacked. Firefox keeps an unsigned one only until it closes, so for daily use there it needs Mozilla's signature.
- The key in `manifest.json` is only the public half; the private half was not kept. A store may give the extension another id: then add that id to `core/browser/browser_setup.h` and the manifests.
- Flatpak and Snap browsers may not start a program outside their box. Settings says so.
- Focus time does not cover private windows, and a user can turn the extension off. It is a help, not a lock.
- On Wayland a browser cannot raise its own window. The GNOME companion does it after a switch, found by the window's title; without the companion GNOME may only say that the window is ready.
- Only the logic was tested. No browser has loaded the extension yet.
