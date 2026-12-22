#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Checks, packs and lists the extensions of the store. Only Python's own library, git and openssl.

  store.py check <extension folder>...
  store.py change --base <commit> --author <name on GitHub>
  store.py index <output folder> --serial <number> --source <https address> --key <private key>

`check` looks at the folders. `change` says whether a pull request may be merged by the rules that a
machine can check. `index` packs all extensions and writes the signed list. Nothing of an extension
is ever run. Daylayer checks manifests again, more strictly, with core/extensions/manifest.cpp;
`daylayer extension check` runs that on a folder.
"""

import argparse
import base64
import datetime
import hashlib
import io
import json
import pathlib
import re
import subprocess
import sys
import tarfile

ROOT = pathlib.Path.cwd()
EXTENSIONS = "extensions"
MOST_BYTES = 10_000_000  # As kLargestPackage in Daylayer; the packed file must fit.
MOST_FILES = 1_000
MOST_PICTURES = 6
MOST_PICTURE = 1_000_000
LICENSES = {
    "0BSD", "Apache-2.0", "BSD-2-Clause", "BSD-3-Clause", "GPL-3.0-only", "GPL-3.0-or-later",
    "ISC", "LGPL-3.0-or-later", "MIT", "MPL-2.0", "Unlicense", "Zlib",
}
FIELDS = {"id", "name", "description", "version", "protocol", "author", "license", "owners", "run",
          "commands", "preferences", "permissions"}
NEEDED = FIELDS - {"preferences", "permissions"}
PERMISSIONS = {"hosts", "links", "folders", "programs", "clipboard", "notifications"}
# The first bytes of programs and archives, which a person cannot read.
UNREADABLE = (b"\x7fELF", b"MZ", b"PK\x03\x04", b"\x1f\x8b", b"\xca\xfe\xba\xbe", b"\0asm",
              b"\xcf\xfa\xed\xfe", b"7z\xbc\xaf", b"\xfd7zXZ")


class Problem(Exception):
    """Something that the author must change."""


def require(holds, text):
    if not holds:
        raise Problem(text)


def git(*arguments):
    done = subprocess.run(["git", *arguments], cwd=ROOT, capture_output=True, check=True)
    return done.stdout


def version(text):
    require(isinstance(text, str) and re.fullmatch(r"(0|[1-9][0-9]{0,5})(\.(0|[1-9][0-9]{0,5})){2}", text),
            "version must be like 1.2.3")
    return tuple(map(int, text.split(".")))


def read_manifest(data):
    def once(pairs):
        names = [name for name, _ in pairs]
        require(len(names) == len(set(names)), "a field is there twice")
        return dict(pairs)

    require(len(data) <= 64 * 1024, "daylayer.json is too large")
    try:
        manifest = json.loads(data, object_pairs_hook=once)
    except (ValueError, RecursionError) as problem:
        raise Problem(f"daylayer.json is not JSON: {problem}") from problem
    require(isinstance(manifest, dict), "daylayer.json is not an object")
    require(not manifest.keys() - FIELDS, f"not known: {sorted(manifest.keys() - FIELDS)}")
    require(not NEEDED - manifest.keys(), f"missing: {sorted(NEEDED - manifest.keys())}")
    version(manifest["version"])
    require(manifest["protocol"] == 1, "protocol must be 1")
    require(manifest["license"] in LICENSES, f"license must be one of {sorted(LICENSES)}")
    owners = manifest["owners"]
    require(isinstance(owners, list) and owners and all(isinstance(o, str) for o in owners),
            "owners must hold a name on GitHub")
    allowed = manifest.get("permissions", {})
    require(isinstance(allowed, dict) and not allowed.keys() - PERMISSIONS,
            "permissions has something that is not known")
    return manifest


def files_of(folder):
    """What goes into the package: path to bytes and whether it may be started."""
    files = {}
    taken = set()
    for path in sorted(folder.rglob("*")):
        name = path.relative_to(folder).as_posix()
        require(not path.is_symlink(), f"{name} is a link")
        require(not any(part.startswith(".") for part in name.split("/")), f"{name} is hidden")
        require(re.fullmatch(r"[A-Za-z0-9._+/ -]+", name) and len(name) < 100,
                f"{name}: use a shorter, plain name")
        if path.is_dir():
            continue
        require(path.is_file(), f"{name} is no file")
        require(name.lower() not in taken, f"{name} is there twice but for its case")
        taken.add(name.lower())
        require(len(taken) <= MOST_FILES, "too many files")
        if name.startswith("pictures/"):
            continue
        data = path.read_bytes()
        require(not data.startswith(UNREADABLE), f"{name} is a program or an archive")
        files[name] = (data, bool(path.stat().st_mode & 0o100))
    return files


def pictures_of(folder):
    pictures = []
    place = folder / "pictures"
    for path in sorted(place.iterdir()) if place.is_dir() else []:
        require(path.is_file(), f"pictures/{path.name} is no file")
        data = path.read_bytes()
        require(data.startswith(b"\x89PNG\r\n\x1a\n") and len(data) <= MOST_PICTURE,
                f"{path.name} must be a PNG of at most 1 MB")
        pictures.append(data)
    require(len(pictures) <= MOST_PICTURES, f"at most {MOST_PICTURES} pictures")
    return pictures


def pack(files):
    """A plain tar that is the same for the same files."""
    out = io.BytesIO()
    with tarfile.open(fileobj=out, mode="w", format=tarfile.USTAR_FORMAT) as tar:
        for name in sorted(files):
            data, runs = files[name]
            entry = tarfile.TarInfo(name)
            entry.size = len(data)
            entry.mode = 0o755 if runs else 0o644
            tar.addfile(entry, io.BytesIO(data))
    require(len(out.getvalue()) <= MOST_BYTES, "larger than 10 MB")
    return out.getvalue()


def check(folder):
    """The manifest, the package and the pictures of an extension that is right."""
    require(folder.is_dir() and not folder.is_symlink(), "is no folder")
    files = files_of(folder)
    for needed in ("daylayer.json", "README.md", "LICENSE"):
        require(needed in files, f"{needed} is missing")
    manifest = read_manifest(files["daylayer.json"][0])
    require(manifest["id"] == folder.name, "its id is not the name of its folder")
    require(re.fullmatch(r"[a-z0-9]+(-[a-z0-9]+)*", folder.name) and len(folder.name) <= 40,
            "its id must be small letters, digits and hyphens")
    return manifest, pack(files), pictures_of(folder)


def check_change(base, author):
    """One extension, a higher version, and by an owner if it is there already. Gives its folder."""
    names = git("diff", "--name-only", "--no-renames", "-z", f"{base}...HEAD").decode().split("\0")
    names = [name for name in names if name]
    touched = {"/".join(name.split("/")[:2]) for name in names}
    require(len(touched) == 1 and all(name.startswith(EXTENSIONS + "/") for name in names),
            "a pull request changes one folder in extensions/ and nothing else")
    folder = touched.pop()
    try:
        before = read_manifest(git("show", f"{base}:{folder}/daylayer.json"))
    except subprocess.CalledProcessError:
        before = None  # A new one.
    if before is not None:
        # As the owners were before the change, so that nobody adds themselves.
        owners = {owner.lower() for owner in before["owners"]}
        if author.lower() not in owners:
            print(f"{author} is no owner: one of {sorted(owners)} must approve.")
    if (ROOT / folder).exists():
        after = check(ROOT / folder)[0]  # All of it, before a link in it could be followed.
        require(before is None or version(after["version"]) > version(before["version"]),
                "the version must go up")
    return folder


def entry_for(folder, output, source):
    manifest, package, pictures = check(folder)
    day = git("log", "-1", "--format=%cs", "--", f"{EXTENSIONS}/{folder.name}").decode().strip()

    def publish(name, data):
        (output / name).write_bytes(data)
        return {"name": name, "size": len(data), "sha256": hashlib.sha256(data).hexdigest()}

    name = f"{manifest['id']}-{manifest['version']}"
    return {
        "manifest": manifest,
        "package": publish(f"{name}.tar", package),
        "pictures": [publish(f"{name}-{i}.png", data) for i, data in enumerate(pictures)],
        "source": f"{source.rstrip('/')}/{folder.name}",
        "published": day,
    }


def sign(data_file, key, signature_file):
    """Ed25519 over the bytes of the file, as base64. The key stays in its own file."""
    done = subprocess.run(
        ["openssl", "pkeyutl", "-sign", "-rawin", "-inkey", str(key), "-in", str(data_file)],
        capture_output=True, check=True)
    require(len(done.stdout) == 64, "the key is not an Ed25519 key")
    signature_file.write_bytes(base64.b64encode(done.stdout) + b"\n")


def make_index(output, serial, source, key):
    require(source.startswith("https://"), "--source must be an https address")
    output.mkdir(parents=True)
    withdrawn = json.loads((ROOT / "withdrawn.json").read_text())
    entries = []
    for folder in sorted((ROOT / EXTENSIONS).iterdir()):
        if not folder.is_dir():
            continue
        entry = entry_for(folder, output, source)
        if folder.name in withdrawn:
            entry["withdrawn"] = withdrawn[folder.name]
        entries.append(entry)
    listed = {entry["manifest"]["id"] for entry in entries}
    # Daylayer turns off only what the list names, so the folder of one that is withdrawn stays.
    require(not withdrawn.keys() - listed, "withdrawn.json names something without a folder")
    index = {"format": 1, "serial": serial, "made": datetime.date.today().isoformat(),
             "extensions": entries}
    path = output / "index.json"
    path.write_text(json.dumps(index, ensure_ascii=False, separators=(",", ":")), encoding="utf-8")
    sign(path, key, output / "index.json.sig")
    print(f"{len(entries)} extension(s), serial {serial}")


def main(typed):
    parser = argparse.ArgumentParser(description=__doc__,
                                     formatter_class=argparse.RawDescriptionHelpFormatter)
    tools = parser.add_subparsers(dest="tool", required=True)
    one = tools.add_parser("check")
    one.add_argument("folders", nargs="+", type=pathlib.Path)
    two = tools.add_parser("change")
    two.add_argument("--base", required=True)
    two.add_argument("--author", required=True)
    three = tools.add_parser("index")
    three.add_argument("output", type=pathlib.Path)
    three.add_argument("--serial", required=True, type=int)
    three.add_argument("--source", required=True)
    three.add_argument("--key", required=True, type=pathlib.Path)
    given = parser.parse_args(typed)
    folder = ""
    try:
        if given.tool == "check":
            for folder in given.folders:
                check(folder.resolve())
                print(f"{folder}: fine")
        elif given.tool == "change":
            folder = check_change(given.base, given.author)
            print(f"{folder}: fine")
        else:
            make_index(given.output, given.serial, given.source, given.key)
    except Problem as problem:
        print(f"{folder}: {problem}" if folder else problem, file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
