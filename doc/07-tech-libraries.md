# Stack and dependency strategy

## Decision

Accepted in [ADR 0001](adr/0001-stack.md): C++20 + Qt 6 Quick/QML (minimum Qt 6.10, the Ubuntu 26.04 version), CMake + Ninja. Portals are called directly over QtDBus; libportal is not used. Background below is the original comparison.

C++20/23 + Qt 6 Quick/QML, CMake + Ninja. Qt provides native rendering via its own UI toolkit (not a webview, not necessarily OS-native widgets), mature cross-platform primitives and DBus/IPC. Consider Qt Widgets for legacy-style text/tools if QML costs outweigh benefits. Rust + Qt bindings (CXX-Qt) is an alternative for core memory safety, with additional FFI complexity; Rust + GTK4/libadwaita is excellent Linux-first but less suited for shared future macOS/Windows UI. Tauri is a webview stack, not the recommended fully native rendering option. No Electron. Make a measured prototype before freezing the stack.

| Dependency | Use | License indication / review |
|---|---|---|
| [Qt 6](https://doc.qt.io/qt-6/licensing.html) Core/Quick/GUI/DBus/Network/SQL, QtCore QML module (`Settings`, used for preferences) | Native UI and system integration | LGPL-3.0/GPL/commercial; some modules GPL-only, review exact modules |
| [KSyntaxHighlighting](https://invent.kde.org/frameworks/syntax-highlighting) (KF6) | Code screenshots (CAP-027): syntax highlighting and colour themes, linked by the app on Linux; approved by the maintainer 2026-12-11 | MIT library; the bundled syntax definitions are data files under several licenses (MIT, LGPL, GPL and others), loaded at run time |
| [OpenSSL](https://openssl-library.org/) libcrypto, 3.0 or newer (Debian package `libssl-dev`) | AES-256-GCM for the saved clipboard history (CLP-072, [ADR 0031](adr/0031-encrypted-clipboard-history.md)), linked by `core`; approved by the maintainer 2026-12-22 | Apache-2.0, compatible with GPL-3.0-or-later |
| [Argos Translate](https://github.com/argosopentech/argos-translate) (`argos-translate`, `argospm`; PyPI `argostranslate`) | Optional, found at run time: translation on this computer (CMD-157, [ADR 0032](adr/0032-fetching-from-websites.md)). Not linked or bundled; the user installs it and its language packages | MIT or CC0; each language package has its own licence |
| [CMake](https://cmake.org/) / [Ninja](https://ninja-build.org/) | Build | BSD-3-Clause / Apache-2.0 |
| [Figtree](https://github.com/erikdkennedy/figtree) | The interface font, `data/fonts/Figtree.ttf`, built into the app; approved by the maintainer 2026-12-11 | SIL OFL 1.1; copy in `data/fonts/LICENSE.Figtree` |
| [Unicode emoji data](https://unicode.org/Public/emoji/16.0/) and [CLDR](https://cldr.unicode.org/) English annotations | Emoji picker (CMD-012): `data/emoji/emoji.tsv`, made from both, built into the app | Unicode License V3; copy in `data/emoji/LICENSE.Unicode` |
| [CLDR](https://cldr.unicode.org/) 48 annotations in 15 languages | Emoji search in other languages (CMD-127): `data/emoji/words/*.tsv`, made from `common/annotations/<language>.xml` (names and keywords of the emoji in `emoji.tsv`), built into the app | Unicode License V3, the same file |
| Qt SQL drivers `QPSQL` (Debian package `libqt6sql6-psql`, with libpq) and `QMYSQL` (`libqt6sql6-mysql`, with libmysqlclient) | Optional, found at run time by the developer tools ([ADR 0044](adr/0044-developer-tools.md)). The app links Qt SQL, a part of Qt that this table already had; the drivers and their libraries are the distribution's | Drivers LGPL-3.0/GPL; libpq PostgreSQL License; libmysqlclient GPL-2.0 with the Universal FOSS Exception: review before Daylayer is ever packaged with it |
| Qt image format plugins (Debian package `qt6-image-formats-plugins`, with libwebp and libtiff) | Optional, found at run time: WebP and TIFF in the picture converter. Without them it says that this computer cannot make such a picture. | LGPL-3.0 (Qt), BSD-3-Clause (libwebp), libtiff licence |
| `docker`, `kubectl`, `mongosh` and Kafka's command line tools | Optional programs started by the developer tools ([ADR 0044](adr/0044-developer-tools.md)). Not shipped and not linked | Apache-2.0 |
| `sqlite3` program (Debian package `sqlite3`) | Optional, found at run time: reads a copy of the browsers' history files (CMD-119) and Lutris's list of games (SYS-072). Without it the page says what to install | Public domain; not shipped |
| [SQLite](https://sqlite.org/) / FTS5 | Local persistence/search | Public domain; check extensions |
| [XDG Desktop Portal](https://flatpak.github.io/xdg-desktop-portal/docs/) | Permissioned OS IPC | System service, called over QtDBus; libportal not used (Ubuntu 26.04 ships 0.9.1, without GlobalShortcuts) |
| [Evolution data server](https://gitlab.gnome.org/GNOME/evolution-data-server) | Calendars (CMD-060), optional | LGPL system service, called over QtDBus and not linked; without it only `.ics` files are read. `xdg-mime` (xdg-utils, MIT) finds the calendar app; without it New event only adds to a calendar |
| [PipeWire](https://pipewire.org/) (libpipewire-0.3) | Screen/audio streams; linked by `daylayer-recorder` ([ADR 0007](adr/0007-capture-and-recording-engine.md)) | MIT core, audit selected components |
| `pw-dump` and `wpctl` (PipeWire and WirePlumber tools) | Optional programs started at run time: the volume of each app (SYS-060), and whether an unused app plays or records before it is asked to close (SYS-058); for dictation, which microphones are there and turning other sound down (AI-201, AI-202). Without them the page is missing and nothing is quit | MIT |
| [wayland](https://wayland.freedesktop.org/) / [XCB](https://xcb.freedesktop.org/) | Supported protocol adapters | MIT-style; verify generated protocol code |
| [FFmpeg](https://ffmpeg.org/legal.html) libavcodec/libavformat/libavutil/libswscale + ffprobe | Recording encode and mux in `daylayer-recorder` ([ADR 0007](adr/0007-capture-and-recording-engine.md)); conversion/probe | LGPL-2.1-or-later default; GPL/nonfree flags alter redistribution, review codecs/patents |
| [OpenSSL](https://openssl-library.org/) libcrypto | Checks the Ed25519 signature of the extension store's list ([ADR 0010](adr/0010-community-extension-store.md), `core/extensions/store_index.cpp`); approved by the maintainer 2026-12-22 | Apache-2.0 (3.0 and later) |
| [bubblewrap](https://github.com/containers/bubblewrap) (`bwrap`, found at run time) | Optional: the sandbox of extensions ([ADR 0034](adr/0034-extension-sandbox.md)). Not linked and not a build dependency; without it an extension runs only after the user allows it | LGPL-2.0-or-later; run as a separate program |
| [GnuPG](https://gnupg.org/) (`gpg`, found at run time) | Optional: locks a backup with a passphrase (CMD-083, `app/encryption.cpp`). Not linked and not a build dependency; without it the setting says that it is missing | GPL-3.0-or-later; run as a separate program |
| [libvips](https://www.libvips.org/) | Low-memory image processing | LGPL-2.1-or-later |
| [OpenCV](https://opencv.org/) | Stitching/vision operations if necessary | Apache-2.0 for modern releases; audit contrib/codecs |
| [yt-dlp](https://github.com/yt-dlp/yt-dlp) | Downloader subprocess | Unlicense source; distributed binaries may contain different dependency licenses; verify selected distribution |
| [gallery-dl](https://github.com/mikf/gallery-dl) | Pictures, posts, stories and galleries for the downloader ([ADR 0048](adr/0048-downloading-everything-on-a-page.md)): the `gallery-dl` program, optional, run if installed; not linked or bundled | GPL-2.0-only |
| [Tesseract](https://github.com/tesseract-ocr/tesseract) | Text in pictures ([ADR 0022](adr/0022-local-reading-and-dictation.md)): the `tesseract` program, optional, run if installed; not linked or bundled | Apache-2.0 |
| [Poppler's `pdftotext`](https://poppler.freedesktop.org/) | Text of a PDF for the AI ([ADR 0029](adr/0029-documents-and-project-notes.md)): optional, run if installed; not linked or bundled | GPL-2.0-only OR GPL-3.0-only |
| [Info-ZIP `unzip`](https://infozip.sourceforge.net/UnZip.html) | Text of office documents for the AI ([ADR 0029](adr/0029-documents-and-project-notes.md)): optional, run if installed; not linked or bundled | Info-ZIP |
| [nvidia-smi](https://docs.nvidia.com/deploy/nvidia-smi/index.html) | How busy, warm and full an NVIDIA card is (SYS-093): NVIDIA's own program, optional, run if installed and only while the monitor shows it; not linked or bundled | Proprietary, comes with the driver |
| [ZBar](https://github.com/mchehab/zbar) | QR codes and barcodes in pictures (ADR 0022): the `zbarimg` program, optional, run if installed; not linked or bundled | LGPL-2.1-or-later |
| [whisper.cpp](https://github.com/ggml-org/whisper.cpp), or [OpenAI Whisper](https://github.com/openai/whisper) | Dictation (ADR 0022): the `whisper-cli` or `whisper` program, optional, run if installed; not linked or bundled. The model is downloaded on request and checked | MIT, both programs and the models |
| [TinyASR](https://github.com/dkaraush/tinyasr) models, run by [tinyasr-python](https://github.com/yshalsager/tinyasr-python) | Dictation ([ADR 0022](adr/0022-local-reading-and-dictation.md)): the `tinyasr` program, optional, run if installed; not linked or bundled. A model is downloaded on request from huggingface.co and checked | Models Apache-2.0; the program GPL-3.0-or-later |
| [PipeWire](https://pipewire.org/) `pw-record` | Dictation (ADR 0022): records the microphone; optional, run if installed. `pw-play`, the same program, plays the sounds at its start and end (AI-200) | MIT |
| [MCP](https://modelcontextprotocol.io/) servers | Optional tools for the AI ([ADR 0026](adr/0026-ai-tools-and-permissions.md)): programs and addresses that the user adds. The protocol is written in `core/ai/tools/mcp.cpp`, without a library | Each server has its own licence; none is shipped or suggested |
| Brave Search, Tavily and [SearXNG](https://docs.searxng.org/) | Optional web search for the AI (AI-136), with the user's own key or server | Online services with their own terms; SearXNG is AGPL-3.0 and only spoken to over HTTP |
| [llama.cpp](https://github.com/ggml-org/llama.cpp) | Optional local LLM/VLM | MIT engine; model licenses vary |
| [ONNX Runtime](https://onnxruntime.ai/) | Image classifier, embeddings, segmentation | MIT; provider/model licensing separate; repo fetch failed in this research |
| [Exiv2](https://exiv2.org/) | Optional metadata | GPL-2.0-or-later; prefer libvips/ExifTool subprocess if license policy requires |
| [Poppler](https://poppler.freedesktop.org/) | Optional PDF preview/render | GPL-family, review integration; alternative OS preview |
| [libarchive](https://www.libarchive.org/) | Archive inspection | BSD-2-Clause plus components |
| [libsodium](https://libsodium.org/) | Optional encryption and signed manifest verification | ISC |
| [Ollama](https://ollama.com), other servers with the OpenAI-compatible API, [Claude Code](https://claude.com/claude-code) | AI answers ([ADR 0017](adr/0017-ai-providers.md)); found at run time, never bundled or installed by Daylayer. `ollama serve` is started when a question needs it ([ADR 0025](adr/0025-attachments-screen-and-memory.md)) | Separate programs and services with their own terms; Ollama is MIT, models have their own licenses |
| Secret Service over QtDBus | Keys for AI services | Desktop service (GNOME Keyring, KWallet), called directly; libsecret not used |
| [libsecret](https://gnome.pages.gitlab.gnome.org/libsecret/) | Desktop credential store | LGPL-2.1-or-later, verify |
| [NVML](https://developer.nvidia.com/management-library-nvml) | Optional NVIDIA stats via dynamic availability | Vendor API/driver terms; not a mandatory proprietary dependency in app distribution |
| [GoogleTest](https://github.com/google/googletest) / Qt Test | Unit/UI test | BSD-3-Clause / Qt terms |
| [Lucide](https://lucide.dev/) | Optional icons | ISC/MIT depending on icon origin |

License entries are preliminary, not a completed legal audit or pinned build. Dependency versions, vulnerability scan, exact licenses, notice files, model redistribution and source obligations must be verified for each release. Avoid pulling entire stacks until needed. Qt Quick and worker process boundaries do not automatically eliminate copyleft obligations. Check LGPL relinking and source availability; no nonredistributable FFmpeg build. Prefer distribution-provided FFmpeg initially if compatible, optional bundled audited version later.

## Packaging and release

- `.deb` first for Ubuntu; declare system dependencies, desktop entries, MIME handlers, optional user autostart and uninstall behavior. Test fresh install, upgrade, removal, retain user data by default.
- AppImage later; audit bundled Qt/plugin/GL compatibility, portal access. Flatpak later; minimal filesystem grants, portals, restricted subprocess access, feature matrix differs. Never request broad home access by default merely for convenience.
- Cross-platform release later: macOS notarization/signing and Windows signed installers; OS-native adapters, no promise of current support.
- CI: reproducible as practical, CMake presets, locked dependency versions, compiler warnings, ASan/UBSan, tests, SBOM, signed release manifest, checksums, security scanning. No telemetry as default.

## Performance targets (provisional)

Idle app process RSS <50 MiB with only the palette built, excluding OS shared services; idle CPU <1% measured on baseline; palette warm P95 <150 ms; cold dashboard target <1s on baseline; base package target <50 MB only if feasible with system dependencies; no model/encoder bundles until requested. Report the app process and helpers separately, also PSS/total footprint. Measure baseline hardware, display server, Qt version, sample interval and workload. No measured results yet.

## Smart Files additions

Use existing Qt Core QFileSystemWatcher or native inotify adapter (watch limits, non-recursive registrations, overflow and rename re-registration; periodic rescan), QMimeDatabase, SQLite FTS5 ([docs](https://sqlite.org/fts5.html)), Poppler for PDF text/page coordinates, Tesseract for scanned pages, Exiv2/libvips for metadata, ffprobe/whisper.cpp for media transcripts and ONNX Runtime for optional classifiers/embeddings. Qt watcher behavior: [official docs](https://doc.qt.io/qt-6/qfilesystemwatcher.html). Optional llama.cpp for read-only grounded answers; start with exact search + small scoped vector scan before choosing vector DB extension. All new dependencies reuse existing candidates and need version/license audit; model weights distributed only if license permits, no mandatory GPU or cloud. Linux `renameat2(RENAME_NOREPLACE)` candidate with filesystem-specific support and safe fallback; no unsafe check-then-overwrite. Qt QFile rename may copy/remove on failure, so do not treat it as an atomic move.
