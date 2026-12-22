# The extension store's repository, prepared

This folder is the start of the public repository that will hold the source of every extension ([ADR 0010](../doc/adr/0010-community-extension-store.md)). **It is not published.** There is no such repository, no address and no key yet, and Daylayer downloads nothing until it has a key.

## What is where

| Path | What |
|---|---|
| `extensions/<id>/` | One extension: `daylayer.json`, `README.md`, `LICENSE`, its source, and up to six PNG files in `pictures/` |
| `withdrawn.json` | Extensions that must not run any more: `{"id": "why"}`. Their folder stays, so that the list still names them |
| `scripts/store.py` | Checks a folder or a pull request, packs the extensions and signs the list |
| `scripts/test_store.py` | Its tests, with a key that they make and throw away |
| `.github/workflows/store.yml` | Checks pull requests without secrets; packs, signs and publishes after a merge |
| `.github/PULL_REQUEST_TEMPLATE.md` | What authors fill in |
| `REVIEW.md` | What a reviewer looks at |

## What is published

All files are beside each other below one address:

| File | What |
|---|---|
| `index.json` | The list: format, serial number, date, and for each extension its whole manifest, package, pictures, source address, date and why it was withdrawn |
| `index.json.sig` | The Ed25519 signature of exactly those bytes, as base64 |
| `<id>-<version>.tar` | A plain tar, not compressed, with files only |
| `<id>-<version>-<n>.png` | Its pictures |

The serial number goes up with every list. Daylayer refuses a list that is older than the last one it saw.

## To open the store

Only the maintainer can do these steps.

1. Create the public repository and copy this folder into it.
2. Make a key on a computer you trust: `openssl genpkey -algorithm ed25519 -out key.pem`. Keep a copy offline. Never put it in a repository.
3. Create the environment `store` in the repository's settings with a required reviewer, and add the file's text as its secret `STORE_SIGNING_KEY`.
4. Protect `main`: pull requests only, one approval, and the check must pass.
5. Serve the branch `published` at an address, for example with GitHub Pages.
6. Put the address and the public key into `app/extensions/extension_store.cpp`. This prints the key as Daylayer wants it: `openssl pkey -in key.pem -pubout -outform DER | tail -c 32 | xxd -p -c 64`.
7. Release Daylayer.

A lost or stolen key needs a new Daylayer release with another public key.
