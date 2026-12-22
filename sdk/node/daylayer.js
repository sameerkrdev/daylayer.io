// SPDX-License-Identifier: MIT
// Talks to Daylayer for an extension written in JavaScript for Node.js. Copy this file into your
// extension.
//
//     const daylayer = require("./daylayer.js");
//     daylayer.command("hello", () => daylayer.list([daylayer.item("Hello")]));
//     daylayer.start();
//
// A function gets an event and returns a page, a promise of one, or nothing. console.log goes to
// the log of the extension. The protocol: site/store/protocol.md in Daylayer's
// repository.
"use strict";

const readline = require("node:readline");

const handlers = { open: {}, card: {}, query: {}, action: {}, submit: {} };
// So that console.log() does not end up between the messages.
console.log = console.error;

function send(message) {
    process.stdout.write(JSON.stringify(message) + "\n");
}

async function answer(message, opened) {
    const names = {
        open: opened.command,
        card: opened.command,
        query: message.page,
        action: message.action,
        submit: message.page,
    };
    if (!Object.hasOwn(names, message.type))
        return;
    const table = handlers[message.type];
    const name = names[message.type];
    let page;
    try {
        if (!Object.hasOwn(table, name))
            throw new Error(`The extension has no function for ${message.type} ${name}.`);
        // What the user did, with the command's arguments and the preferences.
        page = await table[name]({
            page: message.page ?? "",
            text: message.text ?? "", // Of a query.
            item: message.item ?? "", // The id of the row whose action it is.
            values: message.values ?? {}, // Of a form.
            command: opened.command,
            arguments: opened.arguments,
            preferences: opened.preferences,
            language: opened.language,
            theme: opened.theme,
        });
    } catch (problem) {
        console.error(problem); // The user reads it too, and the extension goes on.
        page = { type: "error", text: String(problem?.message || problem).slice(0, 2000) };
    }
    send({ ...(page ?? { type: "close" }), for: message.id });
}

module.exports = {
    // Which function answers what.
    command: (name, run) => { handlers.open[name] = run; },
    card: (name, run) => { handlers.card[name] = run; },
    action: (name, run) => { handlers.action[name] = run; },
    query: (run, page = "") => { handlers.query[page] = run; },
    form: (run, page = "") => { handlers.submit[page] = run; },

    // Pages. `more` of a list: title, placeholder, page, empty, grid, asks, sections; of a row:
    // id, subtitle, icon, keywords, accessories, preview, actions.
    list: (items, more = {}) => ({ type: "list", items, ...more }),
    section: (title, items) => ({ title, items }),
    item: (title, more = {}) => ({ title, ...more }),
    // `more`: title, page, actions, facts: [{label, value}].
    detail: (markdown, more = {}) => ({ type: "detail", markdown, ...more }),
    // A form. `more`: title, page, submit, problems.
    ask: (fields, more = {}) => ({ type: "form", fields, ...more }),
    // `more`: type ("text", "lines", "password", "choice", "switch"), choices, value, required.
    field: (name, title, more = {}) => ({ name, title, ...more }),
    showCard: (title, subtitle = "", more = {}) => ({ type: "card", title, subtitle, ...more }),
    error: (text) => ({ type: "error", text }),
    // Closes the palette; the text shows as a notification.
    close: (text = "") => ({ type: "close", text }),

    // Actions.
    copy: (title, text, more = {}) => ({ title, copy: text, ...more }),
    openLink: (title, address, more = {}) => ({ title, open: address, ...more }),
    run: (title, name, more = {}) => ({ title, run: name, ...more }),

    // To say at any time.
    toast: (text) => send({ type: "toast", text }),
    notify: (title, text = "") => send({ type: "notify", title, text }),

    // The only folder that the extension can always write to.
    dataFolder: () => process.env.DAYLAYER_DATA,

    // The last line of an extension: waits for Daylayer until it says goodbye.
    async start() {
        let opened = {};
        for await (const line of readline.createInterface({ input: process.stdin })) {
            const message = JSON.parse(line);
            if (message.type === "quit")
                break;
            if (message.type === "open")
                opened = message;
            // Not awaited, so that a slow answer does not hold up the next question.
            answer(message, message.type === "card" ? message : opened);
        }
        process.exit(0);
    },
};
