# 0043 — One media app that runs FFmpeg and yt-dlp

- **Status:** Proposed (asked for by the maintainer, 2026-12-22)
- **Date:** 2026-12-23
- **Deciders:** the maintainer

## Context

The maintainer asked for a video and file converter, a downloader and a video editor, in one app with the image editor, so that a file can go from one to the next. The app process draws with software ([ADR 0006](0006-software-rendering.md)) and links no video libraries; only the recorder does ([ADR 0007](0007-capture-and-recording-engine.md)).

## Options

- **A. Qt Multimedia and libavfilter in the app.** A smooth preview, but large dependencies in the resident process, and a broken video could bring it down.
- **B. Run the FFmpeg program for everything.** Preview and export use the same filter graph, so they look alike. A crash stays in FFmpeg. Each jump in the preview starts a program.
- **C. A web page in a browser view.** Another engine. Refused by [ADR 0001](0001-stack.md).

## Decision

Option B.

- `core/media/` makes the arguments and the filter graph. It runs nothing and is tested against the real FFmpeg.
- FFmpeg, yt-dlp, Poppler and Ghostscript are optional programs found in the path. Daylayer does not bring or install them; a tool says what is missing.
- Programs get an argument list. Files are given as `file:...` or full paths. The text of a video is given in a file, not in the graph.
- yt-dlp runs with `--ignore-config`, for one `http` or `https` address, only when the user presses Download. No sign-in and no cookies. (Changed by [ADR 0048](0048-downloading-everything-on-a-page.md): lists, pictures, and the sign-in of a browser that the user chooses.)
- The preview is small (432 lines, 25 pictures a second). FFmpeg sends pictures through a local socket and the sound to the sound server.
- Results are new files. A job deletes its unfinished file only if that file was not there before.
- The image editor keeps its window, with the same tabs.

## Consequences

- Sound and picture of the preview follow two clocks and can drift apart by parts of a second. The export is exact.
- Large files and many effects make the preview slow.
- Which formats work depends on the FFmpeg of the distribution.

## Later — 2026-12-23

- Before a download, yt-dlp is asked what the address has. That happens when the user presses the button, and the preview picture is fetched from the address yt-dlp gave, only over a web address that is allowed for icons ([ADR 0032](0032-fetching-from-websites.md)).
- yt-dlp needs a JavaScript runtime for some websites. Daylayer gives it Deno, Node or Bun if one is installed.
- AVIF, JPEG XL, GIF and HEIC pictures go through FFmpeg. The changes to a picture in the image editor are Daylayer's own code. There is no background removal by AI.

## Later — 2027-01-01

The maintainer asked for tools that feel like separate apps. The downloader, the file tools and the video editor each have a window, an app ID and an entry in the app list now, instead of tabs in one window. It is still one process and one feature switch. **Use in...** takes a file from one to the next.
