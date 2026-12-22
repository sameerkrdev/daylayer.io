# 0032 — What Daylayer fetches from websites once it is turned on

- **Status:** Accepted
- **Date:** 2026-12-22
- **Deciders:** maintainer (asked for the features); the details below are open for review

## Context

Raycast shows website icons, previews of links and translations while typing. Each contacts a website without a key press for that one request. Rule 5 forbids network calls the user did not start.

## Decision

Rule 5 stays as it is. Each of the three is off, and has its own switch that says what goes where. Turning it on is the user's start.

| Switch | Contacts | Sends |
|---|---|---|
| Icons of websites | The site of a quick link or bookmark that stays on the screen for 0.7 seconds | The request for its icon, or for its first page to find it |
| Title and picture of links | The site of the link that stays chosen for 0.6 seconds, in the clipboard history or the palette's preview | The request for that page, then for its picture |
| Translate while I type | MyMemory, 1.5 seconds after typing stops, up to 500 letters | The text and the languages |

For icons and previews (`app/web_pictures.cpp`, `core/web/site_rules.cpp`):

- https on the usual port only, and only the site itself or a name under it. No icon service. A picture on another host is left out.
- The host's addresses are looked up first. If any is private, loopback, link-local or otherwise not public, nothing is fetched. The connection goes to the address that was checked, and the certificate has to be the site's. Redirects, four at most, stay on the site and are checked the same way.
- No cookies, no login, no referrer, a general User-Agent. 10 seconds; 512 kB for a page or an icon, 3 MB for a picture.
- Pictures are recognised by their bytes: PNG, JPEG, GIF, WebP and ICO, at most 4096 pixels a side, never SVG. They are kept as small PNG files that Daylayer draws itself.
- The cache is for the user only, holds 600 files for 30 days, has names that say nothing, and one button empties it. It is **not encrypted**, also when the clipboard history is.
- Links that look private are left alone: words such as `token`, `reset`, `invite` or `share`, or long random values. This is a guess. The history has no mark for private clips; copies of password managers and of ignored apps never get into it.
- With a proxy nothing is fetched, because the address could not be checked.

**Offline translation** uses Argos Translate, an optional program (MIT/CC0), for which nothing is sent. The user chooses it or MyMemory. It never falls back to MyMemory. The text goes to it on its standard input, and it runs with the address of a proxy that is not there, because it may otherwise download a small model on first use. While typing it works without a switch.

## Consequences

- A site sees the user's address, the time, and for previews the link. The host's name is also seen by the DNS server, even for a name that turns out to be private.
- Many sites keep their pictures on another host, so some previews have only a title.
- Pictures are decoded in Daylayer's own process, with limits. A helper process would be safer against a flaw in a decoder.
- If Argos Translate needs that small model and does not have it, translating fails and says so. The user has to run it once in a terminal.
- Unit tested; not tried with a real site or Argos Translate.
