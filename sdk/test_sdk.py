#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Talks to the templates and examples as Daylayer does. Needs python3 and, for the Node ones, node.
Run: python3 -I sdk/test_sdk.py"""

import json
import os
import pathlib
import shutil
import subprocess
import tempfile
import unittest

SDK = pathlib.Path(__file__).resolve().parent


def talk(folder, messages, data):
    """Sends all messages and gives the answers by the number they name."""
    run = json.loads((folder / "daylayer.json").read_text())["run"]
    lines = "".join(json.dumps(message) + "\n" for message in messages)
    done = subprocess.run(
        run, cwd=folder, input=lines, capture_output=True, text=True, timeout=20,
        env={**os.environ, "DAYLAYER_DATA": data, "PYTHONDONTWRITEBYTECODE": "1"},
    )
    if done.returncode != 0:
        raise AssertionError(done.stderr)
    return {answer["for"]: answer for answer in map(json.loads, done.stdout.splitlines())}


def opening(number, command, kind="open", **more):
    return {"type": kind, "id": number, "protocol": 1, "command": command, "arguments": {},
            "preferences": {}, "language": "en-GB", "theme": "dark", **more}


class Sdk(unittest.TestCase):
    def setUp(self):
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.data = folder.name

    def template(self, language, module):
        folder = pathlib.Path(self.data) / "extension"
        shutil.copytree(SDK / "templates" / language, folder)
        shutil.copy(SDK / language / module, folder)
        answers = talk(
            folder,
            [opening(1, "hello", arguments={"who": "Ann"}, preferences={"greeting": "Hi"}),
             opening(2, "nothing"), {"type": "later"}],
            self.data,
        )
        self.assertEqual(answers[1]["items"][0]["title"], "Hi, Ann!")
        self.assertEqual(answers[2]["type"], "error")

    def test_python_template(self):
        self.template("python", "daylayer.py")

    @unittest.skipUnless(shutil.which("node"), "node is not installed")
    def test_node_template(self):
        self.template("node", "daylayer.js")

    @unittest.skipUnless(shutil.which("node"), "node is not installed")
    def test_branch_name(self):
        answers = talk(
            SDK / "examples/branch-name",
            [opening(1, "make", preferences={"prefix": "fix"}),
             {"type": "query", "id": 2, "page": "", "text": "Café: crash on start!"}],
            self.data,
        )
        self.assertEqual(answers[1]["items"], [])
        self.assertEqual(answers[2]["items"][0]["title"], "fix/cafe-crash-on-start")

    def test_reading_list(self):
        def submit(number, link):
            return {"type": "submit", "id": number, "page": "",
                    "values": {"link": link, "title": "One", "note": "Why"}}

        link = "https://example.org/"
        answers = talk(
            SDK / "examples/reading-list",
            [opening(1, "add"), submit(2, "nonsense"), submit(3, link), opening(4, "show"),
             {"type": "action", "id": 5, "page": "", "action": "note", "item": link},
             opening(6, "show", "card"),
             {"type": "action", "id": 7, "page": "", "action": "remove", "item": link},
             {"type": "quit"}],
            self.data,
        )
        self.assertIn("link", answers[2]["problems"])
        self.assertEqual(answers[3]["type"], "close")
        self.assertEqual(answers[4]["items"][0]["title"], "One")
        self.assertEqual(answers[5]["markdown"], "Why")
        self.assertEqual(answers[6]["title"], "1 to read")
        self.assertEqual(answers[7]["items"], [])

    def test_copies_are_the_same(self):
        for copy, original in (("examples/reading-list/daylayer.py", "python/daylayer.py"),
                               ("examples/branch-name/daylayer.js", "node/daylayer.js")):
            self.assertEqual((SDK / copy).read_bytes(), (SDK / original).read_bytes())


if __name__ == "__main__":
    unittest.main()
