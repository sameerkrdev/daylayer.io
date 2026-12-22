// SPDX-License-Identifier: MIT
// An offline extension with a list that follows what is typed (asks: true).
"use strict";

const daylayer = require("./daylayer.js");

const words = (text) => text.normalize("NFD").toLowerCase().match(/[a-z0-9]+/g) ?? [];

function page(text, prefix) {
    const start = prefix === "none" ? "" : prefix + "/";
    const all = words(text);
    const names = [...new Set([all.join("-"), all.slice(0, 5).join("-"), all.join("_")])];
    const rows = all.length === 0 ? [] : names.map((name) =>
        daylayer.item(start + name, {
            icon: "code",
            accessories: [`${(start + name).length} characters`],
            actions: [
                daylayer.copy("Copy the name", start + name),
                daylayer.copy("Copy the git command", `git switch -c ${start + name}`),
            ],
        }));
    return daylayer.list(rows, {
        placeholder: "Type the title of your task",
        empty: "Type the title of your task",
        asks: true,
    });
}

daylayer.command("make", (event) => page("", event.preferences.prefix));
daylayer.query((event) => page(event.text, event.preferences.prefix));
daylayer.start();
