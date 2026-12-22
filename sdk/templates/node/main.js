"use strict";

const daylayer = require("./daylayer.js");

daylayer.command("hello", (event) => {
    const text = `${event.preferences.greeting}, ${event.arguments.who || "world"}!`;
    return daylayer.list([
        daylayer.item(text, {
            subtitle: "Enter copies it",
            icon: "👋",
            actions: [daylayer.copy("Copy", text)],
        }),
    ]);
});

daylayer.start();
