# SPDX-License-Identifier: MIT
"""A list with actions, a form with a check, a text page, a card and a file of its own."""

import json
import pathlib

import daylayer

STORE = pathlib.Path(daylayer.data_folder()) / "links.json"


def load():
    return json.loads(STORE.read_text()) if STORE.exists() else []


def save(entries):
    STORE.write_text(json.dumps(entries))


def show():
    rows = [
        daylayer.item(
            entry["title"],
            id=entry["link"],
            subtitle=entry["link"],
            icon="link",
            actions=[
                daylayer.open_link("Open in the browser", entry["link"]),
                daylayer.run("Show the note", "note", keys="Ctrl+Shift+N"),
                daylayer.copy("Copy the link", entry["link"]),
                daylayer.run("Remove", "remove", confirm=True),
            ],
        )
        for entry in reversed(load())
    ]
    return daylayer.list(rows, title="Reading list", empty="Nothing to read. Add a link first.")


def form(values=None, problems=None):
    values = values or {}
    return daylayer.ask(
        [
            daylayer.field("link", "Link", required=True, value=values.get("link", "")),
            daylayer.field("title", "Title", value=values.get("title", "")),
            daylayer.field("note", "Note", type="lines", value=values.get("note", "")),
        ],
        title="Add to the reading list",
        submit="Add",
        problems=problems,
    )


@daylayer.command("show")
def on_show(event):
    return show()


@daylayer.command("add")
def on_add(event):
    return form()


@daylayer.form()
def on_form(event):
    link = event.values["link"].strip()
    if not link.startswith(("https://", "http://")):
        return form(event.values, {"link": "Start it with https://"})
    entries = [entry for entry in load() if entry["link"] != link]
    title = event.values["title"].strip() or link
    save(entries + [{"link": link, "title": title[:200], "note": event.values["note"]}])
    return daylayer.close(f"Added: {title[:150]}")


@daylayer.action("remove")
def on_remove(event):
    save([entry for entry in load() if entry["link"] != event.item])
    return show()


@daylayer.action("note")
def on_note(event):
    entry = next(entry for entry in load() if entry["link"] == event.item)
    return daylayer.detail(
        entry["note"] or "*No note.*",
        facts={"Link": entry["link"][:200]},
        page="note",
        title=entry["title"],
        actions=[daylayer.open_link("Open in the browser", entry["link"])],
    )


@daylayer.card("show")
def on_card(event):
    count = len(load())
    return daylayer.show_card(f"{count} to read" if count else "Nothing to read", "Reading list")


daylayer.start()
