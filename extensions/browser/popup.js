// SPDX-License-Identifier: GPL-3.0-or-later
// The button's window: whether Daylayer is there, and the page for the AI.
const ORIGINS = { origins: ["http://*/*", "https://*/*"] };
const PROBLEMS = {
    permission: "The browser did not allow it. Close this and press the button again.",
    unreadable: "This page has no text that can be read.",
    gone: "Daylayer did not get the page. Is it running?",
};
const byId = (id) => document.getElementById(id);

function show(state) {
    const focus = state.focus ? " Focus time is on." : "";
    byId("link").textContent = {
        none: "Not connected. Start Daylayer, then press Connect for this browser in its settings, Browser.",
        old: "Daylayer and this extension do not fit. Load the extension again.",
        ready: `Connected.${focus}`,
    }[state.link];
    byId("ask").disabled = !state.asks;
    byId("note").textContent =
        state.link === "ready" && !state.asks
            ? "To use it, turn on AI answers, and pages for the AI under Browser, in Daylayer's settings."
            : "Daylayer opens with the selected text, or the text of the page. You see it before it is sent.";
}

function showAllowed(allowed) {
    byId("allow").textContent = allowed ? "Take the access away" : "Let Daylayer's palette ask too";
    byId("allow").dataset.allowed = allowed ? "yes" : "";
}

byId("ask").addEventListener("click", async () => {
    byId("ask").disabled = true;
    const problem = await chrome.runtime.sendMessage({ type: "ask" });
    if (problem === "") {
        window.close();
        return;
    }
    byId("ask").disabled = false;
    byId("problem").textContent = PROBLEMS[problem] ?? PROBLEMS.gone;
    byId("problem").hidden = false;
});
byId("allow").addEventListener("click", async () => {
    // At once: the browser takes the question only from a press.
    if (byId("allow").dataset.allowed) {
        await chrome.permissions.remove(ORIGINS);
    } else {
        await chrome.permissions.request(ORIGINS);
    }
    showAllowed(await chrome.permissions.contains(ORIGINS));
});
chrome.runtime.onMessage.addListener((message) => {
    if (message?.type === "state") show(message.state);
});
show(await chrome.runtime.sendMessage({ type: "look" }));
showAllowed(await chrome.permissions.contains(ORIGINS));
