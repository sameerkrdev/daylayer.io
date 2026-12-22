#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Run: python3 store/scripts/test_store.py. Makes a repository and a key that live as long as the
test; needs git and openssl."""

import base64
import hashlib
import json
import os
import pathlib
import subprocess
import tarfile
import tempfile
import unittest

import store

MANIFEST = {
    "id": "a-test", "name": "A test", "description": "Shows that the store works.",
    "version": "1.0.0", "protocol": 1, "author": "A Person", "license": "MIT",
    "owners": ["ann"], "run": ["python3", "main.py"],
    "commands": [{"id": "show", "title": "Show"}],
}


class StoreTest(unittest.TestCase):
    def setUp(self):
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.root = pathlib.Path(folder.name) / "repository"
        self.extension = self.root / "extensions" / "a-test"
        self.extension.mkdir(parents=True)
        store.ROOT = self.root
        self.write(MANIFEST)
        for name in ("README.md", "LICENSE", "main.py"):
            (self.extension / name).write_text("text\n")
        (self.root / "withdrawn.json").write_text("{}")
        self.git("init", "-q", "-b", "main")
        self.commit()

    def write(self, manifest):
        (self.extension / "daylayer.json").write_text(json.dumps(manifest))

    def git(self, *arguments):
        # Without the settings of the user who runs this.
        subprocess.run(["git", "-c", "user.name=T", "-c", "user.email=t@example.org",
                        "-c", "commit.gpgsign=false", *arguments], cwd=self.root, check=True,
                       env={**os.environ, "GIT_CONFIG_GLOBAL": "/dev/null"}, capture_output=True)

    def commit(self):
        self.git("add", "-A")
        self.git("commit", "-q", "-m", "x")

    def refuses(self, text):
        with self.assertRaisesRegex(store.Problem, text):
            store.check(self.extension)

    def test_a_right_one(self):
        manifest, package, pictures = store.check(self.extension)
        self.assertEqual(manifest["id"], "a-test")
        self.assertEqual(package, store.check(self.extension)[1])  # The same each time.
        self.assertEqual(pictures, [])

    def test_mistakes(self):
        for change, text in (({"titel": 1}, "not known"), ({"license": "Secret"}, "license"),
                             ({"id": "other"}, "name of its folder"), ({"version": "1"}, "1.2.3"),
                             ({"owners": []}, "owners"),
                             ({"permissions": {"everything": True}}, "permissions")):
            self.write({**MANIFEST, **change})
            self.refuses(text)

    def test_files_that_nobody_can_read(self):
        (self.extension / "tool").write_bytes(b"\x7fELF...")
        self.refuses("a program")

    def test_links_and_hidden_files(self):
        (self.extension / "link").symlink_to("/etc/passwd")
        self.refuses("is a link")
        (self.extension / "link").unlink()
        (self.extension / ".env").write_text("x")
        self.refuses("hidden")

    def test_changes(self):
        self.write({**MANIFEST, "owners": ["eve"]})
        self.commit()
        with self.assertRaisesRegex(store.Problem, "version must go up"):
            store.check_change("HEAD~1", "eve")
        self.write({**MANIFEST, "version": "1.0.1"})
        self.commit()
        self.assertEqual(store.check_change("HEAD~2", "ann"), "extensions/a-test")
        (self.root / "scripts").mkdir()
        (self.root / "scripts" / "store.py").write_text("x")
        self.commit()
        with self.assertRaisesRegex(store.Problem, "nothing else"):
            store.check_change("HEAD~1", "ann")

    def test_index_and_signature(self):
        folder = self.root.parent
        key = folder / "throwaway.pem"
        public = folder / "public.pem"
        subprocess.run(["openssl", "genpkey", "-algorithm", "ed25519", "-out", str(key)],
                       check=True, capture_output=True)
        subprocess.run(["openssl", "pkey", "-in", str(key), "-pubout", "-out", str(public)],
                       check=True, capture_output=True)
        (self.root / "withdrawn.json").write_text('{"a-test": "Too curious."}')
        out = folder / "out"
        store.make_index(out, 3, "https://example.org/extensions", key)
        index = json.loads((out / "index.json").read_text())
        entry = index["extensions"][0]
        self.assertEqual(index["serial"], 3)
        self.assertEqual(entry["withdrawn"], "Too curious.")
        package = (out / entry["package"]["name"]).read_bytes()
        self.assertEqual(hashlib.sha256(package).hexdigest(), entry["package"]["sha256"])
        with tarfile.open(out / entry["package"]["name"]) as tar:
            self.assertEqual(sorted(tar.getnames()),
                             ["LICENSE", "README.md", "daylayer.json", "main.py"])
        signature = folder / "signature"
        signature.write_bytes(base64.b64decode((out / "index.json.sig").read_bytes()))
        subprocess.run(["openssl", "pkeyutl", "-verify", "-rawin", "-pubin", "-inkey", str(public),
                        "-in", str(out / "index.json"), "-sigfile", str(signature)],
                       check=True, capture_output=True)


if __name__ == "__main__":
    unittest.main()
