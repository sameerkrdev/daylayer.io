// SPDX-License-Identifier: GPL-3.0-or-later
// Shown in place of a blocked website during focus time. It loads nothing.
import { isBlocked, siteOf } from "./logic.js";

const WAIT = 10; // Seconds to think it over before a pause; they count only while it is looked at.
const byId = (id) => document.getElementById(id);

let address = "";
try {
    address = decodeURIComponent(location.hash.slice(1));
} catch {
    // Not an address of ours.
}
const site = siteOf(address); // "" for anything but a web page, which is then never opened.
let left = WAIT;
let asked = false; // The user asked for a pause: go on as soon as it is there.
let state = { focus: null };

function show() {
    const over = !isBlocked(state.focus, address);
    if (over && asked && site) {
        location.replace(address);
        return;
    }
    const minutes = state.focus?.pause ?? 0;
    byId("title").textContent = over ? "You can go on" : "Not now";
    byId("goal").textContent = over ? "" : (state.focus.goal && `You are working on: ${state.focus.goal}`);
    byId("goal").hidden = byId("goal").textContent === "";
    byId("site").textContent = over ? site : `${site} rests until focus time is over.`;
    byId("open").hidden = !over || !site;
    byId("pause").hidden = over || minutes === 0;
    byId("pause").disabled = left > 0 || asked;
    const length = minutes === 1 ? "1 minute" : `${minutes} minutes`;
    byId("pause").textContent = left > 0 ? `Open it for ${length} (wait ${left})` : `Open it for ${length}`;
}

// The same tab may be used for another blocked website.
addEventListener("hashchange", () => location.reload());

const timer = setInterval(() => {
    if (document.hidden || byId("pause").hidden) return;
    left -= 1;
    if (left <= 0) clearInterval(timer);
    show();
}, 1000);
byId("pause").addEventListener("click", () => {
    asked = true;
    chrome.runtime.sendMessage({ type: "pause", site });
    show();
});
byId("open").addEventListener("click", () => location.replace(address));
chrome.runtime.onMessage.addListener((message) => {
    if (message?.type === "state") {
        state = message.state;
        show();
    }
});
state = await chrome.runtime.sendMessage({ type: "look" });
show();
