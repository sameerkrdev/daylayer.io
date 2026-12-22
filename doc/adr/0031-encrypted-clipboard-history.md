# 0031 — Encrypting the saved clipboard history

- **Status:** Accepted
- **Date:** 2026-12-22
- **Deciders:** maintainer (asked for the feature and approved a library); the details below are open for review

## Context

"Keep it after a restart" saved the history as plain files that only the user could read. A stolen disk, a backup or another program of the user could read them too. Qt has no ciphers, and we do not write our own. Rule 7 asks for approval of a dependency.

## Options

- **OpenSSL's libcrypto:** Apache-2.0, compatible with GPL-3.0-or-later, in every distribution. A large interface, used here through one small file.
- **libsodium:** a smaller interface, but one more library that is not on the system already.
- **GnuPG, as for backups:** a program run at every copy. Too slow, and it asks for a passphrase.

## Decision

OpenSSL's libcrypto, AES-256-GCM through EVP (`core/crypto/sealed.cpp`).

- **Key:** 256 random bits, made once. It is only in the desktop's keyring (Secret Service, name `clipboard-history`) and in Daylayer's memory. After it is stored it is read back before anything is encrypted with it.
- **File:** a mark with the format's version, a fresh random nonce of 12 bytes, the encrypted bytes and a tag of 16 bytes. The mark and what the file is are associated data, so one file cannot stand in for another.
- **What is encrypted:** the list with all texts, names and sources, and each picture. A picture's file name is an HMAC, so nobody can look for a picture they know. How many pictures there are, their sizes and times stay visible.
- **Pictures in use** are files in `/run/user/<id>`, which is memory, as they are for a history that is not kept. The index of text in clipboard pictures stays in memory.
- **No key** (no keyring, locked, refused): the history is in memory only and a notification and the settings say so. It never falls back to plain files.
- **Cannot be read** (lost key, damaged): the file is left where it is. "Start a new history" moves it to a folder beside it and makes a new key. Nothing is deleted.
- **A plain history from before:** the encrypted copy is written, read back and compared; only then are the plain files removed. If that fails they stay, and the user is told.
- **Turning off** the history or "Keep it after a restart" deletes the saved copy, as before. That is the user's own choice.
- **Backups:** the copy that a restore makes first no longer holds clips. A backup with clips is encrypted only with a passphrase, and says so.

## Consequences

- A new build and run-time dependency (`libssl-dev`, `libssl3`).
- Without the key nobody can read the history, not even the user. The settings say so.
- It does not protect from a program that runs as the user while the keyring is open: that one can ask for the key too.
- Deleted plain files may be found on the disk for a while, as with any deleted file.
- An older copy of the file put back in place is not noticed.
- All pictures are decrypted at start, which takes memory.
- The known answer in the tests was compared with Python's `cryptography`. Moving a history, a locked keyring and a damaged file were tried with GNOME Keyring in a private session on 2026-12-22, not with KWallet.
