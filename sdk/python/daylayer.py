# SPDX-License-Identifier: MIT
"""Talks to Daylayer for an extension written in Python. Copy this file into your extension.

    import daylayer

    @daylayer.command("hello")
    def hello(event):
        return daylayer.list([daylayer.item("Hello", actions=[daylayer.copy("Copy", "Hello")])])

    daylayer.start()

A function gets an event and returns a page, or None. `print` goes to the log of the extension.
The protocol: site/store/protocol.md in Daylayer's repository.
"""

import json
import os
import sys

_commands = {}
_actions = {}
_queries = {}
_forms = {}
_cards = {}
_out = sys.stdout
sys.stdout = sys.stderr  # So that print() does not end up between the messages.


class Event:
    """What the user did. The fields that do not belong to it are empty."""

    def __init__(self, message, opened):
        self.number = message.get("id", 0)
        self.page = message.get("page", "")
        self.text = message.get("text", "")  # Of a query.
        self.item = message.get("item", "")  # The id of the row whose action it is.
        self.values = message.get("values", {})  # Of a form.
        self.command = opened.get("command", "")
        self.arguments = opened.get("arguments", {})
        self.preferences = opened.get("preferences", {})
        self.language = opened.get("language", "")
        self.theme = opened.get("theme", "")


def _keep(table, name):
    def keep(function):
        table[name] = function
        return function

    return keep


def command(name):
    """The function that opens the command with this id."""
    return _keep(_commands, name)


def action(name):
    """The function for actions made with run(title, name)."""
    return _keep(_actions, name)


def query(page=""):
    """The function that is asked for what is typed on a list with asks=True."""
    return _keep(_queries, page)


def form(page=""):
    """The function that gets the values of the form on this page."""
    return _keep(_forms, page)


def card(name):
    """The function that fills the card of the command with this id."""
    return _keep(_cards, name)


def _without_none(fields):
    return {key: value for key, value in fields.items() if value is not None}


# Pages: what a function returns.


def list(items=None, sections=None, **more):
    """more: title, placeholder, page, empty, grid=True, asks=True."""
    return _without_none({"type": "list", "items": items, "sections": sections, **more})


def section(title, items):
    return {"title": title, "items": items}


def item(title, **more):
    """more: id, subtitle, icon, keywords, accessories, preview, actions."""
    return _without_none({"title": title, **more})


def detail(markdown, facts=None, **more):
    """facts: a dict. more: title, page, actions."""
    rows = None if facts is None else [{"label": k, "value": str(v)} for k, v in facts.items()]
    return _without_none({"type": "detail", "markdown": markdown, "facts": rows, **more})


def ask(fields, **more):
    """A form. more: title, page, submit, problems (a dict from a field's name to what is wrong)."""
    return _without_none({"type": "form", "fields": fields, **more})


def field(name, title, **more):
    """more: type ("text", "lines", "password", "choice", "switch"), choices, value, required."""
    return _without_none({"name": name, "title": title, **more})


def show_card(title, subtitle="", icon=None):
    return _without_none({"type": "card", "title": title, "subtitle": subtitle, "icon": icon})


def error(text):
    return {"type": "error", "text": text}


def close(text=""):
    """Closes the palette; the text shows as a notification."""
    return {"type": "close", "text": text}


# Actions of a row or a detail page.


def copy(title, text, **more):
    return {"title": title, "copy": text, **more}


def open_link(title, address, **more):
    return {"title": title, "open": address, **more}


def run(title, name, **more):
    """Calls the function that action(name) marks."""
    return {"title": title, "run": name, **more}


# To say at any time.


def toast(text):
    _send({"type": "toast", "text": text})


def notify(title, text=""):
    _send({"type": "notify", "title": title, "text": text})


def data_folder():
    """The only folder that the extension can always write to."""
    return os.environ["DAYLAYER_DATA"]


def _send(message):
    _out.write(json.dumps(message, ensure_ascii=False) + "\n")
    _out.flush()


def _answer(message, opened):
    kind = message.get("type")
    event = Event(message, opened)
    tables = {
        "open": (_commands, event.command),
        "card": (_cards, event.command),
        "query": (_queries, event.page),
        "action": (_actions, message.get("action")),
        "submit": (_forms, event.page),
    }
    if kind not in tables:
        return
    table, name = tables[kind]
    if name not in table:
        page = error(f"The extension has no function for {kind} {name}.")
    else:
        try:
            page = table[name](event)
        except Exception as problem:  # The user reads it, and the extension goes on.
            import traceback

            traceback.print_exc()
            page = error(f"{type(problem).__name__}: {problem}"[:2000])
    _send({**(page or {"type": "close"}), "for": event.number})


def start():
    """The last line of an extension: waits for Daylayer until it says goodbye."""
    opened = {}
    for line in sys.stdin:
        message = json.loads(line)
        if message.get("type") == "quit":
            break
        if message.get("type") == "open":
            opened = message
        _answer(message, message if message.get("type") == "card" else opened)
