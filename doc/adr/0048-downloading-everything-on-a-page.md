# 0048 — Downloading everything on a page, with the browser's sign-in

- **Status:** Proposed (asked for by the maintainer, 2027-01-01)
- **Date:** 2027-01-01
- **Deciders:** the maintainer

## Context

[ADR 0043](0043-one-media-app.md) allowed one video for each address, without sign-in and without cookies. The maintainer wants the downloader to take any video, playlist, story, post or picture. The user installs the programs that do it and is responsible for what they save.

yt-dlp knows videos, playlists and channels. It does not take posts that only have pictures. Stories, and what an account shares with some people only, need that the user is signed in.

## Options

- **A. Only yt-dlp, with playlists.** No new program, but no pictures.
- **B. gallery-dl as well, as an optional program.** It knows pictures, posts, stories and galleries of several hundred websites. GPL-2.0, run as a program of its own.
- **C. Own code for each website.** It breaks whenever a website changes.

For the sign-in: a password in Daylayer, a file with cookies, or the browser in which the user is signed in already. Both programs can read the last one by themselves.

## Decision

Option B, with the sign-in of a browser that the user chooses.

- This changes two rules. **Rule 7** (dependencies): gallery-dl is a new optional program, found in the path like yt-dlp, and never installed by Daylayer. **ADR 0043**: "one address, no sign-in and no cookies" no longer holds.
- An address with several things shows them as a list, all ticked. The user presses Download; nothing is saved before that. An address of a video that names a playlist as well stays one video until the user presses **The whole playlist**.
- yt-dlp is asked first. gallery-dl is asked if yt-dlp finds nothing, or if the user presses **Pictures of the post**.
- **No browser is chosen at first.** If the user chooses one, its name goes to the program as `--cookies-from-browser`. Only names from a fixed list are passed on. Daylayer itself never reads, keeps or logs a cookie. The programs read them on this computer and send each website only its own.
- Both programs still run without the user's own settings for them, which could start other programs (`--ignore-config`, `--config-ignore`). Lists and addresses are checked before they become arguments.
- What is saved from a list goes into a folder in Downloads with the name of the list. The same list later goes into the same folder, and what is there is not fetched again.
- No copy protection is removed.

## Consequences

- A website can limit or close an account that downloads a lot. The page says that the user is responsible.
- A list shows at most 500 videos or 100 pictures. With all ticked, the rest is saved too.
- Which websites work depends on the versions of the two programs. Some stop working until the user updates them.
