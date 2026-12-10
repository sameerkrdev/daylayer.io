# Security policy

## Supported versions

Daylayer has no releases yet. Until 1.0, only the latest commit on `main` and the latest release (once one exists) receive security fixes.

## Reporting a vulnerability

Report privately through GitHub: [open a security advisory](https://github.com/sameerkrdev/daylayer.io/security/advisories/new). Do not open a public issue, discussion or pull request for a vulnerability.

Include what you can:

- the affected component (module ID, app process, worker, helper, CLI, packaging) and commit or version;
- the platform and session (for example Ubuntu GNOME Wayland);
- steps to reproduce or a proof of concept;
- the impact you expect.

The maintainer aims to acknowledge a report within 7 days and to agree a disclosure date with you. Fixes are released before details are published. Reporters are credited unless they ask not to be.

## In scope

Anything that breaks the promises in [doc/10-security-governance.md](doc/10-security-governance.md), for example:

- reading or keeping clipboard, screen, audio or file content without the user's consent;
- the local IPC socket accepting requests from another user or an unauthorised process;
- command injection through file names, URLs, media metadata or automation recipes;
- a redacted export that still contains the original pixels or metadata;
- a file operation that overwrites or deletes data without the documented confirmation and undo.

## Out of scope

- Malware already running as the same user (Daylayer does not claim protection from it).
- Vulnerabilities in upstream projects (Qt, FFmpeg, yt-dlp and others) unless Daylayer uses them unsafely. Report those upstream; tell us too if Daylayer ships an affected version.
