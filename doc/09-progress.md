# Project status and decision log

Snapshot 2026-12-11. Documentation and open-source project files created; repository published at github.com/sameerkrdev/daylayer.io. An M0 palette prototype exists (see [results](#m0-palette-prototype--2026-12-10)); no feature, platform validation or domain verification is claimed.

| Workstream | Status |
|---|---|
| Product identity Daylayer / daylayer.io | User selected; ownership unchecked |
| Standalone native app, no extension | User decided |
| Linux first; later macOS/Windows | User decided |
| Fully open source and free | User decided |
| Feature inventory and design proposal | Documented |
| Competitor desk research | Documented with source limits; not hands-on |
| Initial Ubuntu GNOME Wayland | Proposed test target; actual version unknown |
| Qt/C++/QML stack | User decided ([ADR 0001](adr/0001-stack.md)); M0 prototype measured; renderer set by [ADR 0006](adr/0006-software-rendering.md): latency target met, idle memory close (about 55 MiB RSS vs <50) |
| Process model: one resident app + helpers | User decided ([ADR 0003](adr/0003-process-model.md)) |
| Optional GNOME companion extension | User decided ([ADR 0004](adr/0004-gnome-companion-extension.md)); built with clipboard and windows ([ADR 0009](adr/0009-companion-windows-and-clipboard.md)), tested in a headless GNOME 50 |
| Community extension store | User wants it, like Raycast's; accepted in [ADR 0010](adr/0010-community-extension-store.md), research in [18-launcher-research](18-launcher-research.md); the app's side is built and tested here, the public list is not set up yet |
| Public documentation site | Written in `site/` for GitBook; not published yet |
| Screenshot manager: every Clevershot feature | User decided 2026-12-11; planned in [20-clevershot-research](20-clevershot-research.md), new IDs CAP-045 to CAP-051, MED-034, MED-035 and FIL-062 to FIL-065; none of the new IDs started |
| Extension model: own protocol, Raycast adapter possible later | User decided ([ADR 0005](adr/0005-extension-model.md)); after core is stable |
| Every feature is an extension; only system extensions on at first, the rest turned on by the user (like Raycast) | User decided 2026-12-13 ([ADR 0012](adr/0012-features-as-extensions.md)); switches built, [results](#extensions--2026-12-13); the split is a proposal |
| Architecture research | Documented ([15-architecture-research](15-architecture-research.md)) |
| App license | User decided GPL-3.0-or-later ([ADR 0002](adr/0002-license.md)); dependency compatibility audit pending |
| Contribution flow, standards, CI checks | Documented; light enforcement (CI must pass, no force-push on `main`); code CI builds with sanitizers, runs unit tests and C++/QML linters in an Ubuntu 26.04 container |
| IPC, module registry, workers, DB | Not started |
| Clipboard, capture, shortcut feasibility | Tested on GNOME 50, results below |
| All modules | CAP and REC ([prototype](#capture-and-recording-prototype--2026-12-10)) and CMD ([palette](#command-palette--2026-12-11)) in progress; others not started |
| Packaging, CI, public release | Not started |

## Next actionable tasks

- [x] M0: record OS/session versions, GPU drivers, portal implementations (see [15-architecture-research](15-architecture-research.md#test-machine-2026-12-10)); Wayland protocol list and portal versions recorded there too.
- [x] Implement minimal Qt UI prototype with accessible keyboard list and warm startup benchmark. Orca not tested.
- [x] Test GNOME global shortcut, screenshot, screen recording, clipboard and window placement; results below.
- [x] Choose the app ID: `io.daylayer.Daylayer` (user decided 2026-12-10).
- [ ] Release blocker: own the daylayer.io domain before the first public release or Flathub submission; otherwise choose a new app ID first.
- [ ] Confirm ADR 0001 with the M0 prototype (warm palette P95, idle memory); revisit only if targets fail. Memory missed with OpenGL; [ADR 0006](adr/0006-software-rendering.md) switched to software rendering; still about 5 MiB over.
- [x] Create build system (CMake presets) and code CI.
- [ ] Tighten `main` protection (required reviews, sign-off, commit checks) once there are regular contributors.
- [ ] Implement command registry and artifact/job storage; use module specs for backlog.
- [ ] Verify domain and trademarks independently; no purchase assumed.

## M0 palette prototype — 2026-12-10

Machine: Ubuntu 26.04.1, GNOME Shell 50.1 Wayland, Qt 6.10.2, NVIDIA RTX 4050 Max-Q (driver 620.73.04), AC power, balanced profile, release build. Command: `daylayer --bench N`. "Show to frame" is in-process, from `show()` to the first `frameSwapped`; compositor presentation is not included. Idle is measured with the palette hidden after the show rounds, over 5 s. Memory rows repeated three times; spread under 0.5 MiB.

| Measure | Target | OpenGL, GTK theme (Qt default) | Software, GTK theme | Software, Qt GNOME theme ([ADR 0006](adr/0006-software-rendering.md), now default) |
|---|---|---|---|---|
| Warm show to frame P95 | <150 ms | 4.8–4.9 ms, later 18.8–19.4 ms | 4.5 ms, later 18.7 ms | 19.2–21.7 ms |
| First show to frame | — | 88–178 ms | 9 ms | 15–19 ms |
| Idle RSS | <50 MiB | **158–176 MiB, missed** | **73 MiB, missed** | **55 MiB, missed by 5 MiB** |
| Idle PSS | — | 135–147 MiB | 52 MiB | 40 MiB |
| Idle CPU | <1% | 0.01–0.02% | 0.01–0.02% | 0.00% |

Latency was measured in two sessions. In the later one every configuration, including the GPU one, measured about four times slower than in the first; back-to-back runs showed no difference between renderers, so the change is the machine's state, not the code. Startup to palette built: about 26–41 ms with the software renderer, 414 ms with OpenGL.

- The hotkey fallback client `daylayer toggle` takes P50 20.1 ms, P95 27.0 ms (40 runs), so the fallback path is about 32 ms before the compositor.
- In the OpenGL run, `libLLVM` (43 MiB, loaded by Mesa even with the NVIDIA driver) and NVIDIA libraries (38 MiB) are the largest RSS items. Vulkan used more (266 MiB), as did forcing Mesa EGL (204 MiB). Switching Qt's platform theme changed nothing.
- Qt's GTK platform theme loads GTK, pango and fontconfig (about 20 MiB RSS). Qt's built-in GNOME theme avoids them and still reported dark mode from the portal within 1 s. The Qt libraries (about 25 MiB) are now the largest item. Most library RSS is shared with other processes, which is why PSS is lower.
- Not tested: whether GNOME focuses the palette when a keyboard shortcut runs `daylayer toggle`, Orca, X11, other GPUs.
- Decision: software renderer and Qt's GNOME theme by default ([ADR 0006](adr/0006-software-rendering.md)). GPU-heavy surfaces need a helper process or a new ADR, because Qt chooses the renderer per process.

### GlobalShortcuts portal on GNOME 50 — 2026-12-10

Tested with a throwaway Python script against the session portal (xdg-desktop-portal 1.21.1, xdg-desktop-portal-gnome 50.0), not yet in Daylayer itself.

| Step | Result |
|---|---|
| `CreateSession` without an app ID | Refused: "An app id is required" |
| `org.freedesktop.host.portal.Registry.Register` with an ID that has no `.desktop` file | Refused: "App info not found" |
| `Register` with a hidden `.desktop` file in `~/.local/share/applications` | Accepted |
| `BindShortcuts` with preferred trigger `CTRL+ALT+space` | Accepted, returned "Press <Control><Alt>space" |
| Pressing the shortcut in other apps | 14 of 14 presses delivered as `Activated` |

Consequences: Daylayer needs a stable app ID and an installed `.desktop` file before the real hotkey works; `Register` must be the first portal call on the D-Bus connection.

Then in Daylayer itself (`platform/linux/global_shortcuts.cpp`, app ID `io.daylayer.Daylayer`, installed to `~/.local`):

| Check | Result |
|---|---|
| First start with the new app ID | GNOME showed an approval dialog; user approved |
| Later starts | Bound without a dialog, "Press <Control><Alt>space" |
| `Activated` signal | Carries an `activation_token` every time (`gnome-shell//…`) |
| Palette focus after a shortcut press | Active 300 ms after show in 17 of 17 presses; typing went to the search field |
| Pressing the shortcut while open | Hides the palette, 5 of 5 |
| First run after approval | User saw some presses not toggle; not reproduced in two instrumented runs (17 presses). Possibly presses before approval; open |

Qt 6.10 also registers the app ID on its own D-Bus connection; with the GNOME platform theme that only works if `setDesktopFileName` runs before `QGuiApplication` is created. Not yet known: how a trigger changed in GNOME Settings is reported, and behavior after logout.

### Screenshot portal on GNOME 50 — 2026-12-10

Tested with a throwaway Python script registered as `io.daylayer.Daylayer`, not yet in Daylayer itself.

| Call | Result |
|---|---|
| `Screenshot` with `interactive=false` | Refused after 6 ms (response 2), no prompt. The permission store has no `screenshot` entry, and approving an interactive capture does not create one |
| `Screenshot` with `interactive=true` | GNOME's capture UI opened; after the user captured, a PNG URI arrived (3.9 s including the user's choice) |
| `PickColor` | GNOME's picker opened; RGB returned after the user clicked (6.3 s including the choice) |
| GNOME Settings → Apps → Daylayer | Shows Notifications, Autostart and Global Shortcuts only; no screenshot permission switch |

Consequences at the time: CAP on GNOME would use GNOME's own capture UI for every screenshot. Superseded: asking from a focused Daylayer window stores a lasting grant, see [capture prototype](#capture-and-recording-prototype--2026-12-10). Each capture is also saved by GNOME in `~/Pictures/Screenshots`, so Daylayer must not assume the file is temporary and must not delete it without the user. Not tested: KDE, X11, whether a stored permission (as Flatpak apps get) would work for a host app.

### ScreenCast portal and PipeWire on GNOME 50 — 2026-12-10

Tested with a throwaway Python script registered as `io.daylayer.Daylayer` (ScreenCast v5, source types monitor/window/virtual, all cursor modes; PipeWire 1.6.2, WirePlumber 0.5.13, GStreamer 1.28.2). Frames went to `fakesink`; nothing was recorded or saved.

| Check | Result |
|---|---|
| `SelectSources` with `persist_mode=2`, then `Start` | GNOME's picker opened; after the user chose, one 1920×1080 stream and a restore token arrived |
| New session with the restore token | `Start` returned in 7–20 ms with no dialog, three times in a row |
| Source type reported | Monitor (1) or window (2), matching the user's pick after the first run; the first run reported monitor for a window pick, not explained |
| Frames from a monitor source, default (DMA-BUF) | 3 frames in 75 ms |
| Frames from a monitor source, forced system memory | 3 frames in 125 ms |
| Frames from an idle window source | None within 15 s, in both modes. Probably no redraws in that window; not proven |
| Consumer without `media.type` | WirePlumber script error, "target not found". Setting `media.type=Video`, `media.category=Capture`, `media.role=Screen` on the stream fixed it |
| While capturing | GNOME showed its screen-sharing indicator in the top bar |

Consequences for REC: keep the restore token per source so later recordings skip the picker; set the stream properties above; handle a window source that sends no frames until it redraws (show "waiting for the window to change", do not time out as an error). Not tested: audio, recording to a file, cursor modes, KDE, X11, restore token after logout.

### Clipboard on GNOME 50 Wayland — 2026-12-10

Tested with a throwaway Qt 6.10 program (two processes, one writer and one reader). It compared clipboard text with a marker and printed only sizes and MIME type counts, never content.

| Check | Result |
|---|---|
| Read with no focused window | Empty |
| Read with a focused window | Current clipboard visible |
| Write on window focus, without user input | Other apps did not see it |
| Write right after a key press in the window | Other apps saw it while focused |
| Read in another app without focus | Empty |
| Read after the writing process exited | Text still available |

Consequences for CLP: every copy must run from a user key press or click, not from a timer or background job; reading happens only when the palette or a Daylayer window has focus; background history stays with the optional companion ([ADR 0004](adr/0004-gnome-companion-extension.md)). The test overwrote the tester's clipboard; future tests should warn first. Not tested: images and other MIME types, primary selection, KDE, X11.

### Window placement on GNOME 50 Wayland — 2026-12-10

A frameless Qt window that requested position (40, 40) appeared in the centre of the screen; Qt reported (0, 0) because Wayland does not tell clients their position. The palette also appeared centred. Both followed `org.gnome.mutter center-new-windows`, which is `true` on the test machine; upstream GNOME's default is `false`, and no Ubuntu schema override sets it. Consequence: the palette cannot choose or rely on its position on GNOME Wayland; with the default setting it goes where Mutter's automatic placement puts it. Not tested: the default setting, multiple monitors, KDE, X11.

Decisions proposed by assistant: tagline, module IDs, priority assignments, palette/visual tokens and storage/IPC details. These can change without altering user-established scope. Research blockers: exact ClearShot domain refers to calendar AI; similar capture products are separately documented; Jellykit domain ambiguity; VideoSucks unavailable publicly; no hands-on tests. See sources.

## Capture and recording prototype — 2026-12-10

Built per [ADR 0007](adr/0007-capture-and-recording-engine.md) and [17-capture-research](17-capture-research.md). Shortcuts: Ctrl+Alt+S (screenshot), Ctrl+Alt+R (record), both bound through the GlobalShortcuts portal and approved in GNOME's dialog.

| Check | Result |
|---|---|
| Screenshot permission | The first capture asks from a focused palette window; GNOME then stores `yes` for `io.daylayer.Daylayer` in the permission store (table `screenshot`). Later captures run without a prompt; GNOME flashes the screen each time |
| Portal file | The non-interactive capture writes a file in `~/Pictures`; Daylayer loads it as the frozen frame and deletes that file |
| Overlay | Opens on Ctrl+Alt+S with the frozen screen; area selection and pen drawing hand-tested by the user. Rectangle, freeform and full-screen areas, the other markup tools, object editing and the saved PNG are not tested |
| Closing the overlay | Quit the whole app at first (Qt quits when the last window closes); fixed with `setQuitOnLastWindowClosed(false)`, not re-tested |
| Recorder, release build, 1920×1080 at 60 fps, 20 s | NVENC: 23% of one core, 259 MiB PSS, 1208 frames, stop in 0.26 s. x264 fallback: 205% of one core, 157 MiB PSS |
| Recorder crop | 640×361 requested, 640×360 written (even sizes) |
| Recorder killed with SIGKILL | Fragmented MP4 stayed playable up to the last fragment (6.7 of 8 s) |
| NVENC in the sanitizer debug build | Fails with `CUDA_ERROR_OUT_OF_MEMORY`; release build works |

Not tested: recording started from the overlay, multiple monitors, mixed DPI, KDE, X11, audio.

## Disappearing drawings and vertical toolbar — 2026-12-11

While recording, the drawing toolbar has a disappearing pen: what it draws fades out after a number of seconds. Nine other tools (pen, highlighter, line, arrow, rectangle, ellipse, text, step, emoji) can do the same, each with its own Disappear switch. The switch and the seconds (1 to 60, 3 by default) are on the toolbar and in Settings, Screen recording. Disappearing marks are kept apart from the undo history, so undo cannot bring one back; undo removes the newest one still on screen. They cannot be selected or erased. The toolbar can be vertical, from a button on it or in Settings, and can start at the left or right edge. Screenshots and the image editor do not offer disappearing drawings.

| Check (offscreen test build, 1920×1048) | Result |
|---|---|
| Disappearing pen at 2 s next to a normal pen stroke | Full at 0.2 s, partly faded at 1.7 s, gone by 2.2 s; the normal stroke stays; undo and redo do not bring it back |
| Rectangle and steps set to disappear | Fade and go; steps keep counting; undo removes the newest |
| Vertical toolbar with each kind of tool, at left and right | A strip 96 px wide with the tool's options in one narrow column beside it: 197 px wide and 390 px tall in all for the tools checked (taller with the colours open) |
| Stop, with the toolbar vertical and a recorder that needs 1.2 s to finish its file (offscreen, stand-in recorder) | The toolbar stays vertical and in place, is still there after 0.2 s and gone by about 0.5 s. A failed recording shows its message for 4 s |
| Horizontal toolbars (screenshot, recording) with each kind of tool | Tools in one row, the tool's options in one row under a divider |
| Toolbar switched between vertical and horizontal and back, with different tools | Same size each time (a first version using Flow stayed stacked after switching back) |
| Toolbar dragged by either grip, then switched between vertical and horizontal | Stays where it was put, or moves just enough to stay inside the window |
| Step label, with real mouse and key events, in the screenshot overlay and while recording | Click, type, click the next step or press Enter: the text is beside the number, and in the saved PNG. Esc leaves the step plain; Ctrl+Z with nothing typed takes it back. A disappearing step starts its time after the label |

Not tested: a real recording with disappearing drawings, drawing by hand, the processor cost of fading on a large screen (each frame of the 0.6 s fade repaints the drawing layer), a screen too short for the vertical toolbar.

## Image editor — 2026-12-11

An image editor window (CAP-003, CAP-013 to CAP-018): markup with the shared tools, a background (none, colour, 12 gradients or a picture), padding, rounded corners, a shadow slider and aspect ratios (Auto, 1:1, 4:5, 4:3, 16:9, 9:16), then Copy or Save as PNG, JPEG or WebP. Open it with the palette command "Open an image in the editor" or the Edit button in the screenshot overlay, which brings the area and its markup along. The choices are kept in the settings file. The frame layout is in `core/capture/frame.h` with unit tests; the preview and the export are drawn by the same C++ code (`app/studio.cpp`), and marks by `app/markup_painter.cpp`, which the screenshot overlay also uses.

| Check (offscreen test build, 1200×780 window) | Result |
|---|---|
| Frame layout: padding, each ratio, empty picture | Unit tests pass |
| Gradient, dark colour at 1:1, no background at 16:9 | Preview as set; the checkerboard shows the see-through frame |
| Arrow and labelled step on the picture, then Save as PNG at 16:9 | 1540×866 file; marks, corners and shadow as in the preview |

Code screenshots (CAP-027, palette command "Code screenshot") use the same window: the sidebar takes the code, a title, one of 16 languages and one of six themes (GitHub Light, Solarized Light, Catppuccin Latte, GitHub Dark, Dracula, Nord), and C++ draws them with [KSyntaxHighlighting](07-tech-libraries.md) as a card with line numbers at twice screen size. The code is not stored. The screenshot overlay has a Frame button: while it is on, a panel with the same frame controls (`app/qml/studio/FrameSettings.qml`) shows at the right edge and Capture copies and saves the framed image. Edit opens the area in the editor instead.

| Check (offscreen test build) | Result |
|---|---|
| Code screenshot, Python in GitHub Dark and C++ with tabs in Solarized Light, then Save | Colours, line numbers and title as expected; tabs four spaces wide |
| Overlay with Frame on, then Capture | Panel at the right edge; the saved PNG is the area on the gradient with padding, corners and shadow |

Not tested: the window on a real desktop, the file choosers, Copy, JPEG and WebP files, the Edit button in the overlay, a picture as background, large pictures (the preview is re-rendered on each change), long code. The overlay does not preview the frame; the editor does. OCR (CAP-020) is left for later.

## Flash at the capture — 2026-12-11

GNOME flashes the whole screen whenever an app takes a screenshot through the portal, and answers only after the flash. Daylayer freezes the screen first, so this flash came as soon as a capture was started. The portal has no option for it. A frame from the ScreenCast portal would not flash, but GNOME then shows its sharing icon for at least five seconds (read in its source), also in full-screen pictures.

- Daylayer now flashes the selected area itself after Capture, Enter or Start, for 0.3 seconds, unless the desktop's animations are off. Edit does not flash. Checked offscreen: the area only, not in the saved picture, and a second Enter takes no second picture.
- The GNOME companion leaves out GNOME's own flash for Daylayer's next screenshot. Checked in a private headless GNOME 50: 0.3 instead of 0.5 seconds for a screenshot, and the one after flashes again. **Without the extension, GNOME's flash at the start stays.**
- **Not tested:** by hand on a real desktop. Daylayer plays no shutter sound.

## Pointer and toolbars in captures — 2026-12-11

Four switches in Settings. Defaults keep what captures had before.

| Switch | Default | How it works |
|---|---|---|
| Pointer in videos | On | The ScreenCast portal's cursor mode, embedded or hidden |
| Toolbar in videos | On | GNOME cannot leave a window out of a recording. When off, the toolbar hides while it would cover the recorded area; the recording shortcut then pauses, which shows it, and a second press stops |
| Pointer in screenshots | Off | The Screenshot portal has no option, so Daylayer draws an arrow where the pointer first is over the overlay. It does not know the pointer's real shape |
| Toolbars in screenshots | Off | The capture toolbars are painted where they are over the area |

Checked offscreen: the pointer and toolbars in the picture that goes to the editor; a full-screen recording (with a stand-in for the recorder) that starts hidden, pauses and shows on the shortcut, hides before it resumes, and stops on the second press; a toolbar dropped on the area goes back. **Not tested:** real recordings with the pointer left out, how close the drawn pointer is on a real desktop, several monitors.

## Markup layers and pointer shapes — 2026-12-11

Marks are drawn in one order, the last on top, by the canvas and by `markup_painter.cpp`; before, both drew blur and images, then shapes, then text, so a shape could not cover a text. A selected mark's Layer button and Ctrl+] / Ctrl+[ (with Shift: to the front or back) move it. A blur or redaction now hides the drawings under it.

| Check | Result |
|---|---|
| A filled box and a redaction in both orders, painted into an image (`test_markup_painter`) | The later one covers the earlier one |
| Front, forward, backward, back and undo in the overlay and while recording (offscreen, key events) | Order as expected; the mark stays selected |
| Every kind of mark, some turned, dashed or half transparent | Drawn as before; nothing cut off |
| Pointer over the area's edges and corners, a mark's handles (also turned by 45°), an arrow's end, a mark, with the text tool and the eraser | Resize, move, hand, text and crosshair shapes as expected |

The area's resize pointers existed but never showed: the canvas above it, though switched off, set a crosshair.

## Toolbar on top, tool keys and the app window — 2026-12-11

The recording toolbar stays above other windows on GNOME Wayland ([ADR 0008](adr/0008-recording-toolbar-x11.md)). Drawing tools have one-key shortcuts, set in Settings, General (Drawing tool keys): V select, P pen, D disappearing pen, H highlighter, L line, A arrow, R rectangle, O ellipse, T text, C callout, S step, B blur, E eraser; emoji has none. They need no global shortcut: keys reach the drawing canvas only while Daylayer's window has the keyboard and no text is being typed. Opening Daylayer, the first time or again, shows the settings window with the dashboard.

| Check | Result |
|---|---|
| GNOME 50 Wayland: a newer, focused Wayland window under an X11 window, with and without "always on top" (test windows) | Fully covered with it, not covered without |
| GNOME 50 Wayland: the toolbar process on X11 | State "above" set and kept after a maximized Wayland window opens; window at the work area, 1920×1048 at (0, 32); takes clicks only in the toolbar; does not take the keyboard when it appears; ends when its pipe closes |
| X11 not available (`DISPLAY` wrong) | The toolbar is started again on Wayland |
| Tool keys in the screenshot overlay and while recording (offscreen, key events) | Choose the tool; ignored with Ctrl, before an area is selected, with drawing off, and for tools that are not there. Letters typed in a step label or text mark stay text |
| A key given to another tool, a key cleared | The first tool loses it; the cleared key does nothing |
| Pause, resume and Stop from the toolbar process (offscreen, stand-in recorder) | Reach the recorder; the toolbar ends about 0.5 s after Stop |
| Start with `--background`, run `daylayer` again (offscreen) | No window, then the dashboard |

Not tested by hand: a whole recording with the toolbar on top, clicking and drawing with it, full-screen apps, several monitors, fractional scaling. It may not follow to other workspaces.

## Recording toolbar and shared QML parts — 2026-12-11

The recording toolbar now has pause and resume, drawing on the screen and a start position set in Settings (Screen recording, Recording toolbar). The markup editor moved out of the screenshot overlay into `app/qml/markup/` so that screenshots and recording share it. Small controls moved to `app/qml/controls/`, the settings pages to their own files. [app/qml/README.md](../app/qml/README.md) states the layout and the rule that a UI piece exists once.

| Check (GNOME 50 Wayland, 1920×1080, scripted from a test build) | Result |
|---|---|
| Recorder pause: SIGUSR1, 2 s later SIGUSR2, 2 s later stop; NVENC and x264 | Both files about 4 s long (6 s of wall time), frames continuous |
| Full flow: start a 640×360 recording, draw an arrow and a box, pause 3 s, resume, stop | 4.7 s video from about 7.5 s of wall time; the drawings are in the video over the desktop |
| Transparent window over the screen, full screen | **Fails**: GNOME paints black behind full-screen windows, so the desktop is hidden (99 % black frames) |
| Same window maximized | Desktop shows through; the window covers the work area, 1920×1048 at (0, 32) below the top bar |
| Screenshot overlay and settings pages after the refactor | Rendered offscreen; layout as before |
| Steps as number, letter and dot, with labels, in the editor and in the saved PNG | Same layout in both (offscreen run of the real screenshot flow) |
| Toolbar dragged, then paused (reported by the user) | It jumped back to its start position: a drag does not end a QML position binding. The panel now ends it when the drag starts; not tested by hand yet |

Not tested by hand: dragging the toolbar, clicks passing through to apps outside the toolbar (input region set with `QWindow::setMask`), each position setting, a dock on the bottom or right (the recorded area's place in the window is estimated from the top-left panels), X11, several monitors. (Since then the toolbar stays on top; see the section above.)

## Settings window — 2026-12-11

A PowerToys-style settings window opens from the palette command "Daylayer settings". It has a left navigation with Dashboard (module cards with on/off switches and shortcut keys), General (theme System/Light/Dark, six accent colours, run at login, about) and one page per module: Command palette (results before scrolling, clear search on open), Screenshot (enable, copy, save, folder, starting tool) and Screen recording (enable, folder, encoder, quality). Preferences are saved with QSettings in `~/.config/daylayer/daylayer.conf`.

| Check | Result |
|---|---|
| All five pages rendered offscreen (debug build, software renderer) | Layout as intended, light theme |
| Shortcut keys | Read from the GlobalShortcuts portal; GNOME owns them, so the window offers a button that opens GNOME Settings at Apps instead of rebinding |
| Turning a module off | Its palette command is hidden and its shortcut does nothing; a recording in progress can still be stopped |

Not tested by hand: the window on screen, dark theme, the folder chooser, run at login (writes `~/.config/autostart/io.daylayer.Daylayer.desktop`), the GNOME Settings button (`gnome-control-center applications io.daylayer.Daylayer`), and each preference changing capture or recording. Moving the settings file from `~/.config/Unknown Organization/` means the screen-recording source is asked for once more.

## File Florist scope update — 2026-12-10

| Workstream | State | Milestone |
|---|---|---|
| File Florist official-site research | Documented, no hands-on verification | Planning |
| Smart Files expansion: 34 FIL + 6 AI requirements | Specified; implementation not started | M3/M5/M6 |
| Deterministic organizer, journal and cleanup review | Not started | M3 |
| Local extraction, semantic search and Q&A | Not started | M5 |
| Scoped folder watcher and approved automatic rules | Not started | M6 |

- [ ] Prototype no-clobber filesystem transactions, crash recovery and protected root exclusions.
- [ ] Build synthetic document/media fixtures and define multilingual evaluation dataset.
- [ ] Select and audit local models; benchmark CPU-only and optional accelerator paths.
- [ ] Implement watcher reconciliation and explicit rule consent after journal verification.

Decision: keep the existing 13 modules, extend FIL under Smart Files and reuse AI/AUT; new priorities and phase allocation are proposals. No code or tests completed.

## Command palette — 2026-12-11

Compared with Raycast, Alfred, LaunchBar, PowerToys, DevToys, Flow Launcher, Vicinae and Spotlight, taken together. "Yes" means built and checked offscreen unless a limit is named. Nothing here is hand-tested yet.

| What competitors offer | Daylayer |
|---|---|
| Start apps, and their extra actions | Yes |
| Fuzzy ranking, most used first, favourites, recent, aliases | Yes |
| Files and folders, with open, show, copy path, trash | Yes, by name, hidden ones too, in the home folder and on mounted drives, or on the whole computer, with system and build files left out at first; and inside files where the desktop keeps an index (GNOME) |
| Browse a path (`~/`, `/`) | Yes |
| Calculator and its history | Yes |
| Units, number bases, dates, time zones, colours | Yes |
| Web search, addresses, quick links with `{query}` | Yes, in the default or a chosen browser, with that browser's own search engine or a chosen one; 95 sites by letters such as `!yt`, and the user's own. Links that really open a browser are not tested |
| Browser bookmarks | Yes, Chromium-based browsers, off by default; not tested |
| Commands (`>`) with a preview, script folder | Yes; no shell syntax |
| SSH hosts | Yes; connecting not tested |
| System commands (lock, sleep, power, sound, dark mode, media, Wi-Fi, Bluetooth, power mode, trash) | Yes; listed, not run in tests |
| Pages of the system settings | Yes |
| Emoji and symbols | Yes |
| Snippets with `{date+3}`, `{time}`, `{uuid}`, `{clipboard}`, `{argument}` | Yes, copied; no expansion while typing (Wayland) |
| Running programs: find and quit | Yes; quitting not tested |
| Pick a colour from the screen | Yes; not tested |
| Action panel, nested pages, everything by keyboard | Yes |
| A shortcut per command | Yes, set in the palette or in Settings; outside the palette GNOME asks first, which is not tested |
| Clipboard history | Yes with the GNOME companion (text tested headless; pictures not tested), with pin, pause, limits and opt-in saving (unit tested); without it, only what is on the clipboard while a Daylayer window is focused |
| Switch, move and tile windows | Yes with the GNOME companion; tested headless |
| Currency | Yes, European Central Bank rates, downloaded only on request |
| Weather, word meanings | Yes, only on request; flights and stocks: no |
| AI answers | Yes: streamed in the palette with follow-ups, a chat window with history, the user's own AI commands and presets, from Ollama, OpenAI-compatible servers and services or Claude Code ([ADR 0017](adr/0017-ai-providers.md)). Unit tested with stand-in servers, rendered offscreen; not tested by hand, nor with a real Ollama or a real key |
| Extension store | No: after the core is stable ([ADR 0005](adr/0005-extension-model.md)) |
| File preview | Yes: images, text, folders, and the file manager's thumbnails |
| Act on selected text (Alfred Universal Actions, PowerToys Advanced Paste) | Yes, by opening the palette and pressing Ctrl+T: search, translate on the web, 34 text changes; the result is copied, not pasted (Wayland). Selected text on Wayland is not tested |
| Developer text tools (DevToys): JSON, JWT, Base64, hashes, case | Yes |
| Open with another app | Yes; starting it not tested |
| Timers and reminders | Yes; checked on a private message bus |
| Keep the computer awake (Amphetamine, PowerToys Awake) | Yes; checked on a private message bus |
| Start several things together (PowerToys Workspaces) | Yes; no window positions (Wayland) |
| Network ports in use, and quit what uses them | Yes; quitting not tested |
| Computer facts (memory, disk, battery, IP address) | Yes |
| Git projects, recent files | Yes |
| QR code, large type, passwords, UUIDs, dice | Yes; QR codes were read back with OpenCV |
| Calendar | Yes; not tested by hand or with an online account |
| Script commands with arguments, as Raycast's | Yes |
| File tools: rename, move, convert, compress, extract, join PDFs, checksum; act on several | Yes; video and PDF tools not tested |
| Wi-Fi networks, Bluetooth and sound devices | Yes; listing checked, switching not tested |
| Docker containers, background services, installing packages | Yes; listing checked, the rest not tested |
| Focus time, to-do list, quick notes | Yes; focus time not tested |
| App arguments, uninstalling apps | Yes; uninstalling not tested |

That is 40 of 42 rows; a calendar and an extension store are missing. The rows were chosen by this project, so the share is a guide, not a measurement.

Measured on the machine above, release build, offscreen platform:

| Check | Result |
|---|---|
| Warm palette, show to frame, 50 rounds | P50 7.1 ms, P95 8.3 ms |
| First file search (about 300,000 names) | 1.5 s; later searches 0.25 s; typing is not blocked |
| Memory | 67 MiB RSS (35 MiB PSS) idle; 103 MiB RSS after a file search, until five minutes without one |

## Logo and theme — 2026-12-11

The user chose the Daybreak direction out of three drawn ones. Built: the logo (app icon, settings window, palette), the colours, the font Figtree, rounder windows and controls, and orange as the default accent in all windows. The accent is stored under a new name, so an earlier choice of accent is not kept.

| Check | Result |
|---|---|
| Palette, emoji page, settings, capture overlay, recording toolbar and image editor, rendered offscreen | As intended in dark; settings, palette and overlay also in light |
| Contrast of text and muted text on every surface | At least 4.5:1, calculated |
| Release build, 50 rounds offscreen, before and after | Warm show P50 11.3 ms both; idle RSS 68 MiB before, 69 MiB after |

Not tested: the windows and the app icon on the real desktop, text at other scales, and whether the logo is like an existing trademark.

## Recording sources, webcam and sound — 2026-12-11

Built per [ADR 0011](adr/0011-webcam-and-sound.md). The capture screen and Settings, Screen recording offer what to record (area, screen, window, all screens, no screen), the webcam, the microphone and the computer's sound, and the video's frame rate, quality, largest size, format and countdown.

GNOME shares whole monitors and single windows only; OBS Studio uses the same dialog. So an app is recorded by picking all its windows, which go side by side in one video, and a workspace by recording the screen. Changed on 2026-12-12, as the user asked: the recording does not pause while another workspace shows. The video keeps the last picture of the recorded one, and sound and webcam go on.

Tested mostly in a debug build, in a private PipeWire session with made-up screens, webcam, microphone and speaker. The real webcam and microphone were not opened.

| Check | Result |
|---|---|
| From the capture screen, with a stand-in for GNOME's sharing portal: area + webcam + microphone + sound; screen; window + webcam; two screens + microphone; webcam + microphone; microphone + sound | Six playable files with the expected size and sound |
| A screen and windows of a private headless GNOME 50, without the portal | Recorded; a window without its shadow, two windows side by side. Closing one of them does not end the recording; its last picture stays |
| Workspace, in the same GNOME, with the real toolbar | The toolbar hides the screen 0.05 to 0.07 s after the change, and shows it again about 0.5 s after the return. Length and sound are complete |
| A red window on the other workspace, in the same GNOME (2026-12-12) | Changes as a shortcut makes them: no red picture among 560. A simulated touchpad swipe: red during the 0.5 s of the swipe only |
| Webcam on the screen, in the same GNOME | The recorder's webcam covers it: it is in the video once |
| Mute and separate tracks | Three tracks; a muted source is silent on its own track and gone from the mix |
| Moving the webcam while recording (command to the recorder) | It moves in the video |
| GIF (5.6 s at 852×480) | Saved beside the video, 8.8 MB for a test picture that changes everywhere |
| 15 frames a second, H.265, AV1, 480p | As asked; the video formats with the software encoders |
| Release build, 1920×1080 at 60 fps with round webcam, microphone and sound, 5 s each | H.264 and H.265 with the graphics card's encoder, and AV1: 302 frames each |
| Countdown, and stopping during it | Counts down; stopping leaves no file and no message |
| Sharing refused; sharing ended by the desktop | No recording; the recording so far is kept |
| Webcam or microphone missing | Nothing is recorded; a message names the device |
| Quitting Daylayer while recording | The file is finished and playable |
| Dragging the webcam on the capture screen; webcam only; sound only (offscreen) | As intended |
| Webcam size and pictures (2026-12-12, offscreen): a half-transparent PNG added, dragged and put under the webcam; the webcam resized by a corner on the capture screen and while recording | Both in the video where they were; the recorder follows the new size |
| Recorder with two pictures and live `webcam` sizes; a missing picture | Layer order as asked; exit code 13 with a message |
| Release build, 1920×1080 at 60 fps, x264, 4.5 s, with a 15% wide logo; with half-transparent pictures over most of the video | 4 frames dropped (3 without); about 50 dropped |

Sound starts about 0.06 s late and ends up to 0.09 s early.

Not tested: a real webcam, microphone and computer sound; resizing the webcam and pictures by hand with a mouse, and pictures on screens with scaling; GNOME's own dialog for windows and several screens, and what it does when one of several shared windows closes; dragging the webcam by hand while recording; workspaces with several monitors, a real touchpad swipe and the memory used at 4K; whether AV1 uses the graphics card's encoder; resizing a window while it is recorded; unplugging a device during a recording; whether sound and picture stay together in long recordings.

## Extensions — 2026-12-13

Every palette command, group and answer now belongs to one of 15 extensions ([ADR 0012](adr/0012-features-as-extensions.md)). Each has a switch, `<id>Enabled` in `~/.config/daylayer/daylayer.conf`, shown on the new Settings page Extensions. The palette command "Turn on extensions" opens that page. Only apps, files, system settings, system commands and the calculator are on at first; screenshot and screen recording are now off at first too. "Daylayer settings", "Quit Daylayer", "Turn on extensions", "What can I type?" and the user's own groups are always there.

| Check (debug build, offscreen, empty settings and data folders) | Result |
|---|---|
| New settings file: `docker`, `screenshot`, `github.com` | Only "Turn on extensions" for the first two, nothing for the address; `2+3` answers 5, `wifi` and `lock` find the system commands |
| Docker, screenshot, web, everyday and terminal on, apps off | Their commands, SSH hosts and web searches appear; apps such as Clocks are gone |
| Extensions page | Renders with the five system switches on and the rest off; Screenshot and Screen recording are dimmed in the navigation |
| Only one of Screenshot and Screen recording on, or neither | "Screenshots and recordings" is listed while either is on; each one's commands only while it is on |

The capture screen offers the Screenshot and Record buttons only when both extensions are on, so one that is off cannot be reached from the other's shortcut. Not run: the capture screen needs the desktop's screenshot portal, so this is checked by qmllint only.

Limits: a prefix of an extension that is off (`>` for the terminal, `!` and `??` for the web, `/` and `~/` for files) still takes the query and shows nothing. Searching for a feature that is off finds only "Turn on extensions" when its keywords match; there is no hint per feature. "What can I type?" still lists examples of extensions that are off. Not tested by hand: the switches on screen and changing them while Daylayer runs.

## Scrolling screenshots — 2026-12-17

CAP-025. In the screenshot overlay, **Scroll** scrolls the page by itself and the mouse button next to it lets the user scroll. Dragging the area to the bottom of the screen and holding it there for 0.7 seconds also starts it, once the button is let go. A bar shows the height so far, Pause and Stop. The result is saved to the screenshot folder, if saving is on, and opens in the image editor. Decision on scrolling other apps: [ADR 0013](adr/0013-scrolling-through-the-portal.md).

Checked in a private headless GNOME 50 (1600x900, scale 1) with a WebKitGTK page that has a fixed header and a floating button:

| Case | Result |
|---|---|
| Scrolls by itself over a page of about 5400 rows | All of it; stops by itself at the end, saves and opens the editor |
| Fixed header, floating button, the bar over the area | Header and button once, no bar |
| Area dragged to the bottom and held | Starts; pauses with the pointer on the bar; Stop ends it there |
| The user scrolls with the wheel, also back up | Joined, nothing twice; starting a screenshot again ends it |
| "Allow Remote Interaction" left off | Nothing captured; a message names the switch |
| A second time in the same run of Daylayer | No dialog |
| Area dragged to the bottom and let go at once | Only selected, nothing scrolls |
| Recording an area, as it shares code with this | Still works: 1000x500, H.264 |

Joining a frame of a 1900x1000 area takes 6 ms on average and 24 ms at worst (optimised build, one machine). Unit tests: `test_scroll_stitcher`.

Limits:

- Apps that stop between two pixels while they scroll, as WebKitGTK does, give slightly soft text in places, and seams that are off by one row.
- An empty stretch taller than the area, or a page that changes everywhere at once, cannot be followed: the bar says that the place is lost.
- At most 30000 rows. Down only. Markup comes afterwards, in the editor.
- Not copied by itself: GNOME takes nothing for the clipboard from a program without the keyboard. Press Copy in the editor.

**Not tested:** by hand on a real desktop, Firefox, Chrome and X11 apps, fractional scaling, several monitors, other desktops.

## Shortcuts set in Daylayer — 2026-12-20

INP-001, INP-002, INP-005. With the GNOME companion on, Daylayer sends every global shortcut to it: the palette, screenshot and recording keys (now in `shortcuts/<id>` in the settings file, Ctrl+Alt+Space, Ctrl+Alt+S and Ctrl+Alt+R at first) and the keys given to commands. The companion takes them with `grab_accelerator()` and names those that GNOME or another app already has; Settings shows them in red. Without the companion, or with an older one, the portal binds them as before. Decision: [ADR 0014](adr/0014-shortcuts-through-the-companion.md). Unit test: `writesGnomeAccelerators`.

**Not tested:** any of it on a real GNOME session: grabbing, a key press with its activation token, taken keys, turning the extension on and off while Daylayer runs.

Also on 2026-12-20: pictures on a recording last for that recording only, and a chosen picture has a trash button and takes Delete. Not tested by hand.

## Extensions page as a store — 2026-12-20

The Extensions page lists the 15 built-in extensions as cards with a search, On/Off filters and two orders (best match, name). A card opens a detail page: what it is, pictures from the user guide where one fits (four of 15), what to type, what it needs, whether and when it goes online, what is not tested, and its settings with their first values. Screenshot and Screen recording show their own settings page there. The texts are in `app/qml/settings/ExtensionCatalog.qml` and follow `site/`. Short videos work as GIF or WebP (Qt's AnimatedImage, no new dependency); none exist yet.

Not there yet, as they need the store of [ADR 0010](adr/0010-community-extension-store.md): community extensions, updates, downloads and ratings. How ratings could work without a server is open.

Checked by rendering the list and three detail pages offscreen with `qmltestrunner`. **Not tested:** by hand in the settings window.

## Clipboard, emoji and file search — 2026-12-20

- Clipboard history (CLP-002 to CLP-007, CLP-013 to CLP-015): text and pictures, pin, remove, clear (pinned clips stay), pause until Daylayer ends, at most N clips and N days (100 and 30 at first). Pictures are PNG files named by their SHA-256. While the history is not kept they are in `/run/user/<id>/daylayer-clipboard`, removed when Daylayer starts. "Keep it after a restart" (off at first, as [security](10-security-governance.md) asks) saves texts and pictures in `~/.local/share/daylayer/clipboard`, folder 0700, files 0600. Turning it off removes that folder, and turning the history off removes everything. The companion sends `image/png` when nothing on the clipboard is plain text (20 MB at most) through the new `ClipboardImage` signal. Ctrl+Alt+V opens the history. `tests/unit/test_clipboard_history.cpp` covers it. **Not tested:** pictures through the companion, any of it by hand.
- Emoji: Ctrl+Alt+E opens the emoji page over any app; Enter copies. Typing it into the app is not possible without synthetic input (rule 2 of AGENTS.md). **Not tested** by hand.
- File search: hidden files and folders, mounted drives under `/media`, `/mnt` and `/run/media`, or the whole computer (`/proc`, `/sys`, `/dev` and `/run` left out). A built-in list, on at first and in `app/launcher/file_index.cpp`, leaves out files and folders people rarely look for: packages, build output and caches of programming tools, version control, programs' data (Chromium caches, Flatpak, Steam, Wine), the trash, Windows and macOS system folders, and files such as `*.pyc` and `Thumbs.db`. The user leaves out more by name, path or name ending (`*.log`). Left-out entries are neither listed nor entered. Hidden names come after the others. `tests/unit/test_file_index.cpp` covers it. **Not tested** by hand, nor how long the whole computer takes.
- Emoji and clipboard pickers at the text cursor ([ADR 0015](adr/0015-typing-through-the-input-method.md), user decided 2026-12-20): when Ctrl+Alt+E or Ctrl+Alt+V is pressed, the companion notes the window with the keyboard and its text cursor (from `Main.inputMethod` `cursor-location-changed`), places Daylayer's next window there (else at the pointer), and **Type it in**, first on emoji and text clips, commits the text with `Main.inputMethod.commit()` once that window has the keyboard back (1.5 s at most). Otherwise Enter copies, as before. **Not tested:** any of it on a real desktop; which apps take input method text (X11 and Chromium/Electron without Wayland input methods are expected not to).
- Shortcut dialog at every login (fixed 2026-12-20): Daylayer starts about a second before GNOME starts its extensions, and GNOME stops and starts them again around the lock screen. Both times Daylayer bound its keys through the portal meanwhile, so GNOME asked again, and the extension, started again, refused Daylayer's first call ("Only Daylayer may call this") until its name watcher caught up. Now Daylayer waits while the extension is turned on in GNOME (`gsettings get org.gnome.shell enabled-extensions`), and leaves the keys to the portal only if it has never come 15 s after start. The extension asks the bus who owns `io.daylayer.Daylayer` when its watcher has not said yet. **Not tested** on a real login or unlock.
- Picker window (2026-12-20, replaced on 2026-12-28 by pages of the palette, see the last section): emoji and clipboard left the palette for a window of their own (`app/picker.cpp`, `app/qml/picker/PickerWindow.qml`), as Windows' Win+. and Win+V, because the palette's list was awkward for both. Tabs, a search field that keeps the keyboard, emoji by Unicode group (found by each group's first emoji in `data/emoji/emoji.tsv`, plus the symbols), clips as cards with pin and remove. The ids `page.emoji` and `page.clipboard` stay and open the window. Rendered offscreen with sample data. **Not tested:** by hand.
- Session save and restore (planned 2026-12-21): [ADR 0016](adr/0016-session-save-and-restore.md), proposed, and WRK-028 to WRK-037. Apps and windows first, then helpers for browsers, terminals and editors, then named sessions, which the workspace and tiling managers reuse. Nothing built.
- Palette gaps against Raycast (2026-12-22, from [launcher research](18-launcher-research.md)): snippets as a picker tab typed through the input method; emoji skin tones (a `tone` column in `data/emoji/emoji.tsv`, marked where Unicode's emoji-test 17.0 lists all five tones by the standard rule); clipboard filter by kind (`colourOf`, `isLink`, unit tested); quick links with named blanks (`core/palette/quick_link.h`, unit tested); calculator phrases for combined times, CSS sizes, relative dates, days between dates and month lengths (unit tested), which also fixed date minus date. Rendered offscreen with sample data. **Not tested:** by hand.
- Snippets and quick links against Raycast (2026-12-22, [parity](21-raycast-parity.md)): dynamic placeholders in `core/palette/snippet.cpp` (CLP-028), shared by quick links (CMD-030); snippet keyword, pin, tags, edit, duplicate, copy, delete confirmation and Ctrl+1 to Ctrl+8 (CLP-049 to CLP-052); JSON export and import in Raycast's format and import from Espanso and Alfred in `core/palette/snippet_files.cpp` (CLP-026, CLP-053, CMD-032); the Quick links page, per-link app and selected-text autofill in `app/launcher/snippets.cpp` (CMD-031, CMD-033, CMD-034). Editing asks one field at a time in the palette until a form replaces it. `{cursor}` is only taken out: GNOME's input method cannot move the caret. Auto-expansion (CLP-032) not built; it needs an input-method engine and an ADR. Placeholders and parsers are covered in `tests/unit/test_text.cpp`. **Not tested:** by hand.
- Calculator and translate gaps against Raycast (2026-12-22, [Raycast parity](21-raycast-parity.md) sections 17 and 20, CMD-035 to CMD-045): colours in nine formats both ways, colour maths and WCAG contrast (`core/answers/colors.cpp`); money phrases (`core/answers/money.cpp`); list functions, more trigonometry, fractions and bases 2 to 36; week numbers, workdays, `now`, time differences, timespans, transfer time, hours between times; rem setting and ppi; answer actions (copy as shown, question and answer, search bar, swap); pinned calculator history (pins in `daylayer.conf`); inline translation through MyMemory and crypto through Coinbase, both only on Enter. Phrases unit tested in `tests/unit/test_answers.cpp`. **Not tested:** by hand, and the MyMemory and Coinbase replies were not fetched by Daylayer. **Not built:** pasting an answer into the active app, syntax highlighting, a locale decimal comma, language detection.
- UX revamp (user decided 2026-12-22): macOS-like look, one settings page per feature, and onboarding with a welcome tour, palette hints, a feature guide and help on each feature page. Done: tokens and controls (`ui/tokens/Tokens.qml`, Toggle, Segmented, TextButton, IconButton, NavItem), contrast checked; settings laid out like macOS System Settings with one page per feature (`HomePage`, `FeaturePage`, `GuidePage`, `FilesSettings`, `ClipboardSettings`, `WebSettings`, `AiSettings`; `PalettePage`, `DashboardPage`, `EnableCard` and `SettingsModules` removed); the welcome tour (`WelcomeTour.qml`); Try it buttons that open the palette with an example typed in (`SettingsBackend::tryInPalette`); palette tips; a soft edge and tinted foot on the palette. Rendered offscreen in light and dark. **Not tested:** by hand, including Try it and the palette's soft edge on GNOME. **Left:** the emoji and clipboard picker's soft edge needs a companion extension change, so it waits for the next batch of extension changes.
- Raycast parity (user decided 2026-12-22, backlog in [21-raycast-parity.md](21-raycast-parity.md)): the palette shell (footer pills, preview facts, actions filter, confirm card, compact mode, new keys) and the commands table in settings are built and tested offscreen, not by hand.
- `scripts/check-code.sh` ran one clang-tidy per core and used up the memory, so systemd-oomd killed the terminal (2026-12-22). It now uses half the cores, 1.5 GB of free memory per job, and one run at a time across worktrees.
- Calendar and cards (2026-12-22, [Raycast parity](21-raycast-parity.md) sections 19 and 28, CMD-029, CMD-060 to CMD-067, CMD-070 to CMD-076): `app/launcher/calendar.cpp` reads GNOME's calendars through Evolution's data server and the user's `.ics` files; `core/calendar/planning.cpp` reads "Lunch with Sam tomorrow 13:00", writes the event and finds free times; `app/launcher/widgets.cpp` makes the cards. Unit tested: repeats, attendees, calendar sources, new events, free times. Checked on a separate bus with its own Evolution data server, a stand-in media player and a stand-in notification service: reading, adding one event after the confirmation, the reminder, the keys of the card row; rendered offscreen in light and dark. **Not tested:** by hand, with an online account, with GNOME Calendar (`--date`, `.ics` import), the Join button of a real notification, a real media player. The weather card was asked once for a real town and showed its weather.
- File search and screenshots against Raycast (2026-12-22, from [Raycast parity](21-raycast-parity.md)): "Search files" has a type filter that Ctrl+P and Ctrl+Shift+P go through (FIL-066), and `.pdf` or `ext:pdf` keeps one ending; only endings Daylayer knows count, so `.config` stays a name. The preview carries `metadata`, rows of name, where, kind, size or item count, dimensions, created and modified (FIL-067, `core::fileMetadata`). Ignore files in `.gitignore` syntax (FIL-068): `~/.config/daylayer/ignore`, where `~/` is the home folder, and `.daylayerignore` or `.ignore` in any folder, read while the names are read; `.gitignore` is not read. "Leave out of the search" appends the path to the global file and reads the names again (FIL-069). Settings: "Also search" folders (FIL-070), "Hidden files" (FIL-071), "Sort folders by" name or date changed (FIL-073). "Read the file names again" (FIL-072), "Save as a quick link" on files (FIL-075), and `PaletteModel::pathStep` for Tab and Shift+Tab while a path is typed (FIL-074), which the palette window still has to call. "Screenshots and recordings" became a grid with thumbnails (the file manager's, or the picture itself up to 4 MB), `date:` and `name:` filters and "Copy the picture" first (CAP-052); "Copy the newest screenshot" is a palette command (part of CAP-046). Logic in `core/files/file_search.cpp`; `tests/unit/test_file_search.cpp` and `tests/unit/test_file_index.cpp` cover types, endings, ignore files, the leave-out line, folder up, capture filters and metadata rows. **Not tested:** any of it by hand; PDF page counts and OCR search are not built (OCR needs a new dependency).

## Windows, system commands, apps and focus — 2026-12-22

Raycast gaps from [21-raycast-parity.md](21-raycast-parity.md) closed in the palette:

- Windows: WRK-009 and WRK-038 to WRK-045. Daylayer works out each place in `core/window/tiling.cpp` (`tests/unit/test_tiling.cpp`); the companion gained `Frame` and `MoveResize` and only moves the window. Until GNOME loads the new companion, the older places still work through `Do` and the new ones ask to log out and in.
- System: SYS-030 to SYS-039. Volume through `wpctl`, camera and hidden files through `gsettings`, airplane mode through `org.gnome.SettingsDaemon.Rfkill`, drives through `gio mount --eject`; show the desktop, dismiss notifications and quit all apps through the companion.
- Apps: CMD-046 to CMD-049. Quit, force quit, hide and restart through the companion's `App` method; leftover folders matched by exact name (`core/palette/leftovers.cpp`, `tests/unit/test_leftovers.cpp`) and moved to the trash after confirming.
- Focus: SYS-036. Blocked apps from the Focus settings; the companion's `BlockApps` quits them while the session lasts.
- Not built: sleep displays (only Mutter's private display API offers it, rule 2), website blocking (needs a browser extension), a grid overlay. Per-app volume, restart of the app in front and key presets came later the same day (below).

**Not tested** by hand or live: the companion changes take effect only after logging out and in. Settings for these features are in `app/qml/settings/WindowsSettings.qml` and `FocusSettings.qml`, not yet shown in the settings window.

## Window layouts, focus sessions and desktop extras — 2026-12-22

- Windows: WRK-050 to WRK-059. Texts of places, layouts, their file and the matching of windows are in `core/window/layout.cpp` (`tests/unit/test_layout.cpp`), the palette's part in `app/launcher/window_tools.cpp`. Saved in `~/.local/share/daylayer/windows.json`, readable only by the user.
- Focus: SYS-050 to SYS-057 and NOT-030. The session's clock, typed lengths and categories are in `core/focus/focus.cpp` (`tests/unit/test_focus.cpp`), the rest in `app/launcher/focus_time.cpp`; the bar is `app/qml/capture/FocusBar.qml` in the recording toolbar's process.
- System: SYS-058 to SYS-064. Logic in `core/desktop/` (`tests/unit/test_desktop.cpp`); `app/launcher/front_watch.cpp` quits unused apps and rests the keys, `app/launcher/desktop_extras.cpp` has the volume, games, year, Hyper key and dark schedule.
- The companion gained `Screens`, `WatchFront`, the signals `Front` and `AppBlocked`, and more facts in `ListWindows` ([ADR 0009](adr/0009-companion-windows-and-clipboard.md)). Until GNOME loads the new companion, what needs it says so.
- Not built: website blocking (see `doc/modules/sys.md`), turning the screen off, a grid to pick a place with the mouse, moving halves on to the next screen, a quick press of Hyper, session restore (ADR 0016).

**Not tested by hand.** Unit tested: the logic named above. Rendered offscreen: the focus bar and the new settings, light and dark. Run with test apps in a private headless GNOME 50 session with two screens (2026-12-22): a layout that starts two apps and places them, an own command, a blocked app being quit, notifications off in focus time and on in a pause, the bar's process starting and ending, an unused app being quit, the keys resting in a fullscreen window, Caps Lock as Hyper on and off (the GNOME option, not the key itself), dark mode at its time. Not run at all: saving the windows on screen, minimising or closing the other windows, snoozing, starting apps again, key presets, volume of apps, the Games page, and Hyper in a real shortcut.

## Settings, backup, themes and scripts — 2026-12-22

Raycast gaps from [21-raycast-parity.md](21-raycast-parity.md), sections 2 to 7, 25, 30 and 31:

- Backup (CMD-080 to CMD-083): the format, its checks and the list of changes are in `core/backup/backup.cpp`; `app/backup.cpp` collects and restores. Scripts go in by name only, so a backup can never bring a program with it. A restore writes the present state to `~/.local/share/daylayer/backups` first and stops if that fails. The passphrase uses the `gpg` program (`app/encryption.cpp`), as Qt has no authenticated encryption and no new dependency was wanted; it goes in through standard input.
- Themes (CMD-084 to CMD-086): `core/theme/theme.cpp`, `app/theme_files.cpp` and `app/qml/ThemeCatalog.qml`. Seven built-in themes of our own; a unit test checks their contrast and that the default colours stay as they were.
- Settings (CMD-087 to CMD-094) and palette (CMD-095 to CMD-099, CMD-103, CMD-104). No key was taken from an existing use: the user's own keys come before the new ones, and Vim style moves the actions to Ctrl+Shift+K only when chosen.
- Scripts (CMD-100 to CMD-102): `core/palette/script_file.cpp`.
- Not built: tray icon (GNOME has no host for it), proxy and certificate settings, password arguments of scripts (they would show in the list of processes), compact and inline script modes, a theme gallery, live sync, input source switching, physical keys, and resetting to the start after some seconds.

**Checked** on 2026-12-22: unit tests (backup format, themes, encryption with the real `gpg`, suggested keys, scripts); the pages and the palette rendered offscreen in light and dark with a stand-in backend, with their keys pressed by a test; and, in a throw-away home folder, one run of the real classes that saved, locked, changed, restored and undid a backup, ran the schedule three times, reordered favourites and ran a script with a working folder. Small clang-tidy clean-ups in nine C++ files came after that run and wait for the build of the merged code.

**Not tested** by hand or on a live desktop: the file choosers, opening the issue page, the keys in the installed app, and a backup folder that another program syncs.

## Notes — 2026-12-22

NOT-050 to NOT-067, the Notes extension, off at first. The window is `app/qml/notes/NotesWindow.qml` with `app/notes.cpp` behind it; files and conflicts are in `core/notes/note_store.cpp`, the Markdown rules in `core/notes/note_text.cpp` (both in `tests/unit/test_notes.cpp`). Why the notes are in Documents, and the limits, are in [the module](modules/not.md#notes-window). The companion gained `notes-above`.

- Pasting and dropping pictures, dragging list items, an emoji menu on `:` and a list of deleted notes came later on the same day (NOT-070 to NOT-073). Not built: a setting for Escape, sync.

**Not tested:** by hand, on a real desktop or with a screen reader. The companion change was not run in GNOME; it takes effect after logging out and in.

### The new window — 2026-12-22

NOT-090 to NOT-111, with NOT-003 to NOT-005, NOT-007, NOT-009, NOT-019, NOT-020, NOT-022, NOT-024, NOT-028, NOT-034 and NOT-035.

- The rules are in `core/notes/` (text files, tabs, pages and links, types, find, tables, JSON, code, blocks), with `tests/unit/test_note_files.cpp`, `test_note_editing.cpp` and `test_notes.cpp`. `app/notes.cpp` has the window and saving, `notes_tabs.cpp` tabs and drafts, `notes_pages.cpp` pages and types, `notes_content.cpp` copies and pictures, and `app/note_view.cpp` the text. The window is in `app/qml/notes/`.
- Left out: printing, an entry in "Open with", columns side by side, database views, comments, recurring tasks and sync.
- **Tested:** Built and joined later on 2026-12-22: the unit tests pass and `qmllint` has no errors. The window was run offscreen: line ends, encodings, a page changed by another program, a folder that cannot be written, and unsaved text after a restart. **Not tested:** by hand.

## Raycast gaps outside AI — 2026-12-22

The open rows of [21-raycast-parity.md](21-raycast-parity.md), sections 1, 8 to 11, 14 to 18, 20, 21, 26, 27 and 33, are built or say why not:

- Snippets as you type (CLP-032): the companion looks for keywords in the text that apps report to GNOME's input method ([ADR 0023](adr/0023-snippet-expansion.md), proposed; an IBus engine was rejected). Tested in a headless GNOME Shell 50.1 with GTK 4 boxes: put in at once and after a space, password and PIN boxes left alone, fast typing kept as typed. **Not tested:** other toolkits, keywords with accents, a real desktop.
- Forms, clipboard formats and gathering clips (CLP-060 to CLP-067), quick links, translation window, decimal comma, pasting answers ([ADR 0024](adr/0024-typing-answers-and-translations.md), proposed), browser history, app folders, restart of the app in front, command list, weather by the hour, emoji size and languages (CMD-110 to CMD-127), file search and captures (FIL-080 to FIL-085).
- The logic is unit tested in `tests/unit/test_answers.cpp`, `test_text.cpp` and `test_clipboard_history.cpp`; the new windows are rendered offscreen in light and dark. **Not tested** by hand. What needs the companion works only after a logout; until then the app copies, or says so.
- Left open, with reasons in the table: encryption of the saved clipboard history (no library for it is linked), open browser tabs (needs a browser extension), offline translation, the extension store and SDK.

## Text from pictures and dictation — 2026-12-22

Two new extensions, both off at first ([ADR 0022](adr/0022-local-reading-and-dictation.md), [AI module](modules/ai.md)):

- Tools for the AI (AI-110 to AI-137, 2026-12-22): built-in tools, MCP servers, `daylayer mcp`, skills, projects, automations and web search, under ADR 0026 and 0027. Unit tested against stand-ins, and the chat window was run with a stand-in model that tries to act without leave: tools off, one tool off, refused, stopped, turned off meanwhile, with a file attached, with memory, and files outside the chosen folders. Not tested by hand. No real model, MCP server or search service was tried.
- Text from pictures (AI-001 to AI-005, AI-016): Tesseract and zbarimg, if installed. From the screen, screenshots, the clipboard history, picture files and the image editor; an index on request for `text:`.
- Dictation (AI-007, AI-026; AI-017 for speech models): `pw-record` and Whisper, if installed; a pill with level and time, tidy-up rules, own words, history on request. Typed through the companion as it is, else shown in the palette.

Unit tested with small scripts in place of the four programs (`tests/unit/test_local_tools.cpp`, `test_picture_reader.cpp`, `test_dictation.cpp`); the model download with a local file. The pill and both settings pages were rendered offscreen, light and dark.

**Not tested:** Tesseract, zbarimg, `whisper-cli` and `whisper` themselves (none was installed), how well they read or hear, a real microphone, a real model download, typing into an app, the overlay, and anything by hand. Package names for Fedora and Arch are not checked.

## Layouts, workspaces and tiling — 2026-12-22

- [ADR 0028](adr/0028-tiling-in-the-companion.md), WRK-070 to WRK-087 and the older ones named in [the module](modules/wrk.md). Places, templates, lines, monitor names, rules, automatic tiles and windows that come back are in `core/window/zones.cpp`; the file is that of the workspaces (`core/window/layout.cpp`). `app/launcher/tiling.cpp` tells the companion what to do and follows the windows. The companion's part is `extensions/gnome-shell/companion@daylayer.io/tiling.js`.
- Windows: `app/qml/settings/WindowsSettings.qml`, `LayoutSheet.qml` and the layout editor, `app/qml/windows/LayoutEditor.qml`.
- The last session (ADR 0016, step 1, only apps and places): saved while windows change, offered at the next login. It does not ask the session manager to be told before logout.
- **Run** in a private headless GNOME Shell 50.1 with two screens, test apps, and a virtual mouse and keyboard: dragging to an edge, with Ctrl, onto the bar and to the top; Escape; the earlier size on dragging away; the picker; "What goes here?"; three neighbours resizing; the border; the keyboard mode; the start panel; "Try it"; moving to a desktop; restore; and GNOME's edge tiling put back when turned off, when Daylayer leaves and after a crash.
- **Rendered** offscreen with stand-in data, light and dark: the Windows page and the editor, with a line dragged.
- **Not tested by hand.** Not run at all: real monitors plugged in and out, a login with a saved session, automatic tiling and app rules together with the app.

## Raycast's smaller gaps — 2026-12-22

CMD-130 to CMD-148, NOT-070 to NOT-073, SYS-070 to SYS-072 and AI-150 to AI-156. What is still missing, and why, is in [23-not-possible.md](23-not-possible.md).

- Palette: learned words, recent files, arguments beside the search text, back to the start, order of the fallbacks, headings in the actions, app keys that hide the app, script modes, values for `daylayer run`.
- Settings: temperature unit, own currency, proxy, an icon in the panel over D-Bus (`app/tray_icon.cpp`, StatusNotifierItem; no new library).
- Notes, calendar, cards, themes, games and the year's picture, as their modules list them.
- Dictation: rewriting through the AI answers feature, off at first. The model gets the dictated text, the user's words, instructions and the style of the app, but not the app's name. When it fails or takes longer than 45 seconds, the text is used as it was said.

Unit tests cover the logic in `core/`. **Not tested:** anything by hand; the panel icon on a real desktop; a real proxy; guests with a real calendar server (the event names no organizer, which some servers may refuse); Lutris, Heroic and Bottles; dictation with a real model; the companion's part of app keys and styles.

## AI chat, attachments and memory — 2026-12-22

AI-080 to AI-097 ([AI module](modules/ai.md#attachments-the-screen-long-chats-and-memory-ai-080-to-ai-097), [ADR 0025](adr/0025-attachments-screen-and-memory.md)): attachments, questions about the screen, Quick Fix with the changed words, find, branch, archive, deleted chats, a waiting follow-up, summaries of long chats, effort and creativity, a list of models, Ollama's server on demand, a model per place, memory from chats, icons and tags. The companion gained `chat-above` and `chat-below`.

**Not tested:** anything by hand, and any real model. It was built on 2026-12-22, its unit tests pass, and the chat window was run with a stand-in server.

## Browser extension — 2026-12-22

CMD-180 to CMD-186 and AI-220 to AI-223 ([ADR 0035](adr/0035-browser-extension.md)): `extensions/browser`, the link in `app/launcher/browser_link.cpp`, its messages and folders in `core/browser`, the palette's rows in `app/launcher/browser_rows.cpp`, and the settings page "Browser".

The extension's logic passes its tests with Node (`node --test tests/browser/*.test.js`). `tests/unit/test_browser.cpp` is written for the messages, the framing and the browsers' folders.

Run on 2026-12-22 in a headless Microsoft Edge 159 with a profile of its own: connecting, open tabs, the block page during focus time (tabs that were open stay), closing a tab, a page without permission, and turning the feature off.

**Not tested:** by hand; Firefox; reading a page after allowing it; the look of its two pages; Flatpak and Snap browsers; whether Firefox shows the block page for a blocked address or its own; raising the browser's window after going to a tab.

### The rest of the chat (AI-160 to AI-180, 2026-12-22)

Written under [ADR 0029](adr/0029-documents-and-project-notes.md): which chat opens, archiving, stopping an answer to say more, PDF and office files, dictation into the box, projects in the palette and by dragging, notes about a project, the `/` menu, preset and command fields, ready-made presets, and the palette's keys and settings. It builds and its unit tests pass; **not tested by hand**; unit tests are written (`test_ai_chats`).

## MCP sign-in, more AI tools and dictation — 2026-12-22

AI-190 to AI-203 ([AI module](modules/ai.md), [ADR 0030](adr/0030-mcp-sign-in-and-more-tools.md), proposed): signing in to MCP servers in the browser, instructions per server, tools per chat, a question tool, tools for apps, focus time, dictations, the selection and the screen, cron times, examples and existing chats for automations, "Ask" rows for servers, a version check for Claude Code; for dictation a list of microphones, sounds and turning other sound down.

Unit tests were written with it (`test_ai_sign_in.cpp`, `test_quiet.cpp` and additions to four others). They pass. **Not tested:** by hand; no real MCP server, issuer, model, microphone or player was tried.

## Palette, clipboard and window gaps — 2026-12-22

CMD-150 to CMD-158, CLP-070 to CLP-074, NOT-080 to NOT-082, CAP-060 to CAP-062, WRK-090, WRK-091 and SYS-080, with [ADR 0031](adr/0031-encrypted-clipboard-history.md) and [ADR 0032](adr/0032-fetching-from-websites.md).

It builds and the unit tests pass (new: `test_sealed.cpp`, `test_site_rules.cpp`). The clipboard vault was run with GNOME Keyring in a private session, and the free grid and `window.set` in a private headless GNOME 50. Also checked: the syntax of the companion's files with Node, the cells of the free grid with a small script, the known answer for AES-256-GCM against Python's `cryptography`, and the contrast of the new themes with a script.

**Not tested:** anything by hand; KWallet; a real website or proxy; Argos Translate; files from TextExpander and aText (their layout comes from the documentation and from memory); the meeting in the top bar. The patent claim named in ADR 0028 has not been verified.

## Resource monitor and widgets — 2026-12-22

SYS-090 to SYS-099 and SYS-103 to SYS-105 ([the monitor](modules/sys.md#the-monitor)), and NOT-120 to NOT-141 ([widgets on the desktop](modules/not.md#widgets-on-the-desktop)), under the proposed [ADR 0039](adr/0039-widgets-on-the-desktop.md). Both are off at first.

- Written: the monitor's window, its numbers in the top bar and its limits; twenty kinds of widgets, edit mode, and a settings page for each of the two.
- Run: `node --test tests/companion/*.test.js` for places, dates and the Markdown of sticky notes, and a syntax check of the companion's files with Node.
- **Tested:** Built and joined later on 2026-12-22: the unit tests pass and `qmllint` has no errors. In a private headless GNOME 50 the monitor opened, seven kinds of widgets were shown, the gallery opened, and a note was typed and kept when Daylayer stopped while typing. On 2026-12-23, in a private GNOME 50 with Ubuntu's desktop icons and dock and a made-up mouse: all twenty kinds were shown; a note was added in edit mode and written in; the calculator, the timer, dragging a clock and "Choose" on the pictures widget worked. **Not tested:** the lock screen, and anything by hand. No screen reader, no second screen and no laptop with an Intel or AMD card was tried.

## Extension kit and store — 2026-12-22

AUT-030 to AUT-041 with CMD-026, CMD-027, AUT-018, AUT-019 and AUT-022 to AUT-024 ([the module](modules/aut.md#extensions-of-others)), under the ADRs [0033](adr/0033-extension-protocol.md) and [0034](adr/0034-extension-sandbox.md). Off at first.

- Written: the protocol and manifest, the host, the sandbox, the store page, `daylayer extension`, `sdk/` and `store/`.
- The store is not open. Its address and public key are placeholders in `app/extensions/extension_store.cpp`, and nothing is downloaded while the key is empty. The maintainer has to create the repository, the key and the address.
- Run on 2026-12-22: `reading-list` in the real palette offscreen, and a program that tries to leave the sandbox (18 ways, with and without network).
- **Not tested:** anything by hand. Unit tests pass; they are in `tests/unit/test_extensions.cpp`, `test_extension_process.cpp`, `sdk/test_sdk.py` and `store/scripts/test_store.py`.

## Customising the desktop — 2026-12-22

SYS-110 to SYS-127 ([the module](modules/sys.md#customising-the-desktop)), with [ADR 0040](adr/0040-customising-the-desktop.md). Off at first.

- Written: the table of settings, look files, the sun and the search for themes in `core/look/`; `app/customiser.*`; the window in `app/qml/look/`; `look.js` and `lookMath.js` in the companion.
- Run: `node --test tests/companion/*.test.js` passes (8 tests, only the sums in `lookMath.js`).
- **Tested:** Built and joined later on 2026-12-22: the unit tests pass and `qmllint` has no errors. In a private headless GNOME 50 the window opened, and `look.js` changed the top bar, the blur and the overview and put them back. The names it uses were read in the sources of GNOME Shell 50.1 and Ubuntu Dock.
- **Not tested:** anything by hand; Dash to Dock from extensions.gnome.org; more than one screen; fractional scaling; how much power blur takes.

## Windows, desktops, gestures and keys — 2026-12-22

WRK-100 to WRK-118, INP-100 to INP-108 and INP-120 to INP-125, under [ADR 0037](adr/0037-desktops-in-the-companion.md) and [ADR 0038](adr/0038-touchpad-gestures.md), and an addition to [ADR 0014](adr/0014-shortcuts-through-the-companion.md). All of it is off at first.

- Companion: `tiling.js` (sides, live pictures, border), and new `desktops.js`, `overviewparts.js`, `gestures.js`, `actions.js`, `layoutsbutton.js`, `windowmenu.js` and `pairs.js`. What needs no shell is in `geometry.js`, `gesturelogic.js` and `pairlogic.js`.
- App: `app/launcher/desktop_parts.cpp` sends the settings; `app/launcher/tiling.cpp` has layouts per desktop, import and export. Pages: `DesktopsSettings.qml`, `GesturesSettings.qml` and more on the Windows page.
- Shortcuts of two steps: `core/palette/trigger.cpp` reads and compares them, `app/shortcut_owner.h` finds clashes, `KeyField.qml` records them.
- Run: the Node tests of the modules without the shell (`node --test tests/companion/*.test.js`), and the syntax of the companion's files.
- **Tested:** Built and joined later on 2026-12-22: the unit tests pass and `qmllint` has no errors. In a private headless GNOME 50: choices at all four sides, the edge, Ctrl, the free place, the title bar's menu, the top bar's icon, small desktops at the left, and shortcuts of two steps. **Not tested:** gestures on a touchpad, hot corners, the layout editor, more than one screen, and anything by hand.
- Not built: the dash at a side, back and forward, tabs. Why is in [23-not-possible.md](23-not-possible.md).

## Fixes to the bar, gestures, lists and graphs — 2026-12-22

- `look.js`: the bar that hides by itself slides without fading, waits 0.75 s after its last use, and turns round where it is.
- The hidden bar no longer comes with the overview, and a bar with a look of its own keeps it there (`bar()` and `autohide()` in `look.js`).
- `gestures.js` and `gesturelogic.js`: a swipe there and back no longer fails, an error ends only its own gesture, and one swipe goes one step (INP-100, INP-103).
- The swipe through windows shows GNOME's own Alt+Tab switcher (`Chooser` in `gestures.js`, INP-103).
- After the first use with a real touchpad: GNOME's own swipe down failed on the desktop and left its overview half begun; `gestures.js` now takes that swipe away from GNOME. A quick short swipe counts, and a pinch without an action is read as a swipe.
- `autohide()` waits 150 ms at the edge, lets the bar have its top row of pixels, and is built anew only when the screens change.
- `PickList.qml` lies over the window. `Launcher::belongsTo()` gives the Desktops and Gestures pages their commands, with ready-made keys in `ExtensionCatalog.qml` (INP-125).
- `History::points()` joins readings up to 20 s apart (SYS-090). Twelve more dark themes in `ThemeCatalog.qml`.
- **Tested:** unit tests, Node tests and, in a private headless GNOME 50, the bar, made-up swipe events, the list, the ready-made keys of the Gestures page and the monitor's graphs. **Not tested:** a real touchpad, more than one screen, the ready-made keys of the Desktops page, how the new themes look, and anything by hand.

## Finding a setting, and smooth scrolling — 2026-12-22

- `SettingsHeader.qml` has the back button, the breadcrumb and the search button; `SettingsWindow.qml` keeps the pages visited. `SettingsSearch.qml` finds a setting, and `SettingRow` marks the words (`MarkedText.qml`).
- The list of settings is read from the pages' own QML files (`core/ui/settings_index.cpp`), so a new setting is found without adding it anywhere. A title made up in code, with no text of its own in the file, is not found.
- `app/smooth_scroll.cpp` sends every window the events of a page that glides on, which Qt on Linux leaves out. The speed is worked out in `core/ui/momentum.cpp`.
- **Tested:** `test_settings_ui` and, in a private headless GNOME 50, searching, marking, going back and a made-up two-finger swipe. **Not tested:** a real touchpad, a touch screen, and the mouse's back button.

## Screen ruler and mouse tools — 2026-12-22

- Ruler (CAP-030, SYS-012): `RulerOverlay.qml` over the frozen screen of a screenshot; the space around the pointer is found in `core/capture/measure.h`.
- Mouse tools (INP-009 to INP-011 and the jump of INP-022), under [ADR 0042](adr/0042-mouse-tools-in-the-companion.md): `mouse.js` and `mouselogic.js` in the companion, `MouseSettings.qml`, and commands in `Launcher::mouseCommands()`.
- Keep awake (SYS-001) and the colour picker (SYS-002) got pages of their own, and `palette.awake` turns the first on and off.
- **Tested:** `test_crop`, `tests/companion/mouse.test.js` and, in a private headless GNOME 50 with two screens and a made-up mouse, every mouse tool and the ruler. Keep awake was tested with a stand-in for GNOME's service. **Not tested:** a real mouse, a scaled screen, picking a colour.

## Media app — 2026-12-23

- Under [ADR 0043](adr/0043-one-media-app.md): `core/media/` (recipes, timeline, filter graph), `app/media/` (jobs, preview, editor, window), `app/qml/media/`. The image editor has the same tabs and sends its picture on. The palette offers a file to the tools and the editor.
- **Tested:** `test_media` runs every video, sound and PDF recipe and the timeline on the real programs. In a private GNOME with a made-up mouse: play, cut, move, trim, reorder, delete, undo, export, a still picture to the image editor, and an export into a tool. The download arguments worked with a file on a local server.
- **Not tested:** a real website, the sound of the preview by ear, dropping files, the file chooser, picture tools in the window, long or 4K videos.
- **Not built:** recording a voice, shapes, moving pictures over a video, automatic subtitles, key frames.

## Video timeline with tracks, and fixes — 2026-12-23

- Timeline (REC, MED): `core/media/timeline.*` has tracks and videos over the video, and reads older projects. `app/media/clip_previews.*` makes the small pictures and the sound's peaks with FFmpeg, one file at a time with two threads. `VideoTimeline.qml` was written anew.
- The preview's still pictures are made from what is in sight only (`onePictureAt()`). With the whole project FFmpeg sometimes hung, and each took about three times the work. A still inside a transition shows how the transition begins, not its middle.
- Gestures (INP-103): `gesturelogic.js` waits with a slanted start and ends a cancelled swipe like any other; a swipe shorter than 300 ms goes to the last window (`gestures.js`).
- Top bar: `look.js` keeps the bar while the pointer rests where it pushed. That the bar hid under a resting pointer was reported by the maintainer and could not be repeated in the private session.
- Settings: `FeatureUses.qml`, `CommandTable.qml`, `KeyField.qml` and `PickList.qml`.
- **Tested:** `test_media` with an export that has a video over the video, the companion's Node tests, and in a private headless GNOME 50 with a made-up mouse and made-up swipes: dragging, snapping, tracks, files from the list, zoom, 12 quick swipes, and the top bar.
- **Not tested:** a real touchpad, the pinch in the timeline, files dropped from another app, the sound of a video over the video by ear.

## Drawing over a maximised window — 2026-12-23

- With the top bar hidden, a maximised window covers the whole screen, and GNOME may put it on the display without what lies over it. GNOME's own popups and the dock turn that off with `disable_unredirect()`; the hiding bar (`look.js`) and the three-finger switcher (`gestures.js`) now do too. A real full screen keeps it while the bar is hidden.
- The switcher needed only 70 px for the next window, less than an ordinary swipe. `windowAt()` in `gesturelogic.js` now decides.
- **Tested:** Node tests and, in a private headless GNOME 50, swipes of 80 to 480 ms with Alt+Tab set to windows, and the bar. **Not tested:** that this was why the bar went away on the maintainer's screen; a private session has no real display.

## Downloads, editors and developer tools — 2026-12-23

- Downloader (DWN-002 to DWN-005): `core/media/downloads.*`, `DownloadPage.qml`. Pictures: `app/media/pictures.*`. Video editor: `core/media/timeline.*`. Image editor: `app/picture_edit.*`, `app/qml/studio/`.
- Developer tools (AUT-042 to AUT-046, [ADR 0044](adr/0044-developer-tools.md)): `core/dev/` reads and writes what the servers speak and runs nothing; `app/dev/` asks them; `app/qml/dev/` shows it.
- **Tested:** `test_media`, `test_pictures`, `test_picture_edit`, `test_dev` and `test_data_client`. The last one was also run against real servers in containers: PostgreSQL 16, MariaDB 11, ClickHouse 25.8, Redis 7, MongoDB 8 and Kafka 4.1. In a private headless GNOME 50 with a made-up mouse: a lookup and a download, the new effects, the changes to a picture with undo, all five pages of the developer tools, a refused write, a curl command sent to a local server, and a live container log.
- **Not tested:** a server with TLS, MySQL itself (only MariaDB), saving a password in a real keyring from this window, starting, stopping or deleting containers and pods from it, a LUT file from another program, and downloads of only the sound.
- Known limits: no transactions over several queries, 1000 rows, no Kafka with a sign-in, no editing of cells, no removal of a background by AI, no playing backwards.

## Daylayer's palette in screenshots — 2026-12-27

- The palette was hidden before every capture, so it could never be in a picture. Now it stays when a shortcut starts the capture, and closes once the screen is frozen. Started from the palette, a capture still leaves it out. Pictures for the AI still leave out all of Daylayer's windows.
- **Tested:** in a private headless GNOME 50 with a made-up keyboard, before and after the change: Ctrl+Alt+S with the palette open, and **Take a screenshot** from the palette.
- The small Notes window is kept over others by the companion, and so covered the frozen screen: no area could be drawn over it. The companion now puts the capture screen and the ruler over all windows (`capture-above`), and below again while a file dialog is open (`capture-below`).
- **Tested** the same way: screenshot, record and ruler over the small Notes window, with one and two monitors, a saved picture of it, and the dialog that adds a picture. Full-size Notes, Settings and Monitor were already in the frozen screen.
- **Not tested:** by hand on a real desktop, a finished recording, the AI chat kept above, the key to copy text, the emoji and clipboard picker, a picture for the AI, and the first capture that asks for permission.
- Known limit: while GNOME's overview is open, the capture screen waits behind it.
- Notes no longer stays over other windows unless **Keep the window over the others** is on, has one layout at any size, no fixed bar of formats, and a File menu (user decided 2026-12-27). **Tested** in the private GNOME: F11 to maximise and restore, the minimise button and coming back from it, the bar over chosen words, tabs, the File menu, a text file opened, changed and saved, auto save of an opened file (also when closing its tab, and when another program writes it at the same moment), and the Open dialog. **Not tested:** Save as, the setting that keeps the window over others with this layout, and by hand.
- New logo, 2026-12-27 (user decided, out of 21 drawn ones): the app icon, `Logo.qml` and the browser extension's icons. **Tested** in the private GNOME, light and dark: the settings window and the palette. **Not tested:** the icon in the real dock, the browser, and trademarks.
- Resizing a sticky note, 2026-12-27: with Ubuntu's desktop icons on, dragging its corner did nothing, as the pointer left the small corner and their window ended the drag; and at the right of the screen a note could not grow. Now every edge and corner resizes, and the pointer is held until the button is up. **Tested** in the private GNOME with and without the desktop icons: each edge and corner, slow and in one jump, larger and smaller, a plain click on an edge, and a note removed while its edge is held. **Not tested:** by hand, by touch, in **Edit widgets**, and across screens.
- Sticky notes on the desktop, 2026-12-27: they could not be clicked when the desktop icons extension started after them (its window becomes a "desktop" one late and lay over them), the text was centred while writing, and **New sticky note** in the top bar left a busy cursor for 15 seconds or more. **Tested** in the private GNOME with Ubuntu's desktop icons and indicator extensions: writing after the icons started late, after moving, and beside a used window; the cursor after the top bar's menu. **Not tested:** by hand, and pasting a copy from the top bar, which ends its busy cursor the same way.

## Settings that agree with each other, and simpler screens — 2026-12-27

- Three reviews for bugs and three for ease of use came first. What they found was fixed, but for the limits below.
- "Everyday tools" became three features: `emoji`, `everyday` (timers, reminders, to-dos) and `focus`. `splitEveryday()` in `app/preferences.h` keeps all three on for who had it. The clipboard history has one switch instead of two (`joinClipboardSwitches()`).
- With Notes on, `todo` and `note` write to its pages **To-do** and **Quick notes** (`Launcher::moveIntoNotes()`).
- New parts: `ScreenshotCard.qml` after a screenshot, `AppField.qml` to choose apps, the busiest apps in the monitor's overview, size, colour and effort of the mouse tools, and **Stop** for a database query.
- A click on the empty desktop ends writing in a sticky note (`widgetViews.js`).
- **Tested:** all unit tests, the companion's Node tests, Stop against a real PostgreSQL 16, and in a private headless GNOME 50 with a made-up mouse and keyboard: Home, General, the pages of focus time, mouse tools, dictation and AI, the monitor, the palette with a search and a new to-do, the screenshot bar and its **More**, the card after a screenshot, a click beside a sticky note, and the upgrade from the settings of before.
- **Not tested:** by hand, larger previews in the widget gallery, what the new mouse settings change in GNOME, Stop on MySQL and ClickHouse, and the three steps of dictation to the end.
- Known limits: Stop leaves a SQLite query running in the background until it ends. The title bar follows the desktop's light or dark style, not the theme chosen in Daylayer.

## Raycast's pages, settings and keys, in Daylayer's theme — 2026-12-28

- The user asked to go through Raycast's manual feature by feature and to give Daylayer the same settings, places and flow. Icons, pictures and texts are Daylayer's own.
- Clipboard history, emoji and snippets are pages of the palette (`clipboard_page.cpp`, `emoji_page.cpp`, `snippets_page.cpp`); the picker window is gone. `snippets`, `links` and `translate` are features of their own: `splitSnippets()` and `splitTranslate()` in `app/preferences.h` keep them on for who had them.
- Settings: each feature has a page with its settings and then its commands (`FeaturePage.qml`, `CommandTable.qml`). Windows has dialogs for own commands and sets of apps, and `ArrangeSettings.qml` for the mouse. The AI's settings are split into pages.
- The maintainer accepted two exceptions to rule 2 on 2026-12-28: [ADR 0045](adr/0045-keys-while-dictating.md) (Enter and Escape while a dictation listens) and [ADR 0046](adr/0046-pasting-one-after-another.md) (pasting one after another). The second is not tested by hand yet.
- 2026-12-29: dictation shows the words in the pill while the user speaks (AI-224); the text is still typed at the end. Unit tested, and run in a private GNOME with the real `whisper-cli` and base model, a synthetic voice and GNOME Text Editor; Enter and Escape (ADR 0045) worked there too. Not tested: a real microphone, other languages, larger models.
- First values changed only for new installs: `aiEnter`, `dictationPauseMedia` and `clipboardToTop`. Settings that are saved already stay.
- **Tested:** all unit tests, the companion's Node tests, and in a private headless GNOME 50 with a made-up keyboard and mouse: pasting an older clip and an emoji into Text Editor, the lists at the right (Ctrl+P), the actions (Ctrl+K), a new snippet and finding it, the forms for links and focus sessions, a calculation, the palette cards by keys, Translate, about 20 settings pages, the dialogs of Windows and Translator, saving an own window command and an own translate command, light and dark, and an upgrade from a made-up older settings file. AI chat and Quick AI ran against a made-up local server.
- **Not tested:** by hand, a real AI, dictation with a voice, Enter and Escape while it listens, pasting one after another, dragging palette cards, running an own window command, saving a set of apps, a hotkey that is taken, installed extensions in the sidebar, an old backup, and old command names used as hotkeys or aliases.
- Known limits: the clipboard page cannot paste and stay open, read QR codes or attach a clip to an AI chat. There is no library of ready quick links. Forms for snippets and links are windows of their own.
- File search leaves out hidden files at first, as Raycast does (the maintainer decided on 2026-12-28). **Hidden files** in Settings, Files brings them back. Unit tested.
- Later on 2026-12-28 the user asked for the groups of features back in the settings sidebar, and for the switch and the help on each feature's page (`FeaturePage.qml`, `FeatureInfo.qml`) instead of the top bar.
- The user then asked to rearrange what is on the features' pages. Each one now goes: settings in named groups, commands (the first eight, then **Show all**), how to use it, good to know. Sixteen of the pages were looked at in full in a private GNOME; the settings themselves did not change. Not looked at: the Windows page with own commands in it.

### Separate apps, dictation in the text box, GNOME's settings — 2027-01-01

- The maintainer approved the previews of the downloader and the file tools. Both are built as shown (`DownloadPage.qml`, `MediaTools.qml`, `ToolFile.qml`). The previews of Home, the image editor, the video editor and Notes were approved later that day, see below.
- Seven tools have an entry in the app list (`data/apps/`) and an app ID of their own (`app_identity.h`). `daylayer --run <id>` starts Daylayer if needed.
- `UseIn` (`use_in.h`) is where a tool says which files it takes; `UseInButton.qml` offers them. Three places at first: video editor, image editor, file tools.
- Unfinished dictated words show in the text box ([ADR 0047](adr/0047-unfinished-dictation-in-the-text-box.md)).
- `GnomeSettings` (`gnome_settings.h`) hears dconf's change signal. A key changed on Daylayer's page in GNOME Settings is taken over; a key changed in Daylayer is not written back to that page.
- **Tested:** all 54 unit test programs, the companion's Node tests, and in a private headless GNOME 50 with a made-up mouse and keyboard: the seven icons and windows; a download with a stand-in for yt-dlp; opening a video, a sound, a picture and a PDF; Make smaller; dragging the trim handles; Use in, to the video and the image editor; the screenshot shortcut over quick settings, the Run dialog and the overview; dictation in Text Editor; a sticky note with another window in front, its menu and Open in Notes; a key changed on Daylayer's page, and light, dark and accent colour in Customise.
- **Not tested:** by hand, a real download, a terminal or password box with dictation, stopping a recording over a menu, the portal's change signal, desktop names and the Hyper key changed in GNOME, screens at 125 %.

### Playlists, posts and pictures; Use in everywhere — 2027-01-01

- The maintainer asked that the downloader takes everything: playlists, stories, posts, pictures. Lists are in `core/media/downloads.*` and `DownloadItems.qml`; gallery-dl and the sign-in of a browser are in [ADR 0048](adr/0048-downloading-everything-on-a-page.md).
- The maintainer asked that every tool works with every other. `UseIn` takes texts and folders as well as files. `Launcher::offerPlaces()` adds the AI chat, Notes, text in pictures, the wallpaper, the translator, sticky notes and reminders. `sources::addUseIn()` puts them in the actions of palette rows.
- The maintainer asked for a choice between speech models. All models of all programs are in one list (`speechModels()`), with Whisper `medium` and `large`, TinyASR, and a file of the user's own; see the end of [ADR 0022](adr/0022-local-reading-and-dictation.md).
- **Tested:** all 54 unit test programs, the companion's Node tests, and in a private headless GNOME 50 with a made-up mouse and keyboard: a playlist with a stand-in for yt-dlp, with one video that fails and a list inside the list; 56 pictures of a public page listed with the real gallery-dl, and one of them saved; a saved folder in the file tools; a page of Notes sent to the translator, a sticky note and a reminder; a picture sent from the palette to Notes and to the wallpaper; the list of speech models; dictation into Text Editor with a stand-in for `tinyasr`. Outside the app, the real yt-dlp saved two videos of a public playlist with the app's arguments.
- **Not tested:** the real `tinyasr` program and how good its models are, Whisper `medium` and `large`, choosing a model file of one's own by hand, signing in with a browser, stories and private posts, other websites, the AI chat as a place, and the text in a picture as a place.

### Home, the image editor, the video editor and Notes — 2027-01-01

- The maintainer approved the four previews. They are built as shown, with these differences: the cards of linked files in Notes are at the foot of the window, not right under the text, the settings of a clip keep their tabs, and the sidebar of Home is a little wider so that the names of the features fit.
- **Home** (`HomePage.qml`) is the first page of the settings window. Its search is `Launcher::findEverywhere()`: notes, projects, downloads, screenshots by the words in them, copied text, events and files. It asks nothing on the network. `RecentThings` (`recent_things.h`) knows what was made or used last in each tool.
- Launcher, Keyboard, Advanced and About open from **General**. Themes, colours and sizes moved to **Look and feel** (`AppearancePage.qml`). The features are in groups that open.
- Video projects have names and are files in `video-projects/` of the app's data folder. The one project of before is taken over when the editor opens.
- Subtitles from speech (REC-022) use the Whisper model chosen for dictation, on this computer.
- Fixed on the way: the search of the settings did not find anything on the **General** page.
- **Tested:** unit tests, the companion's Node tests, and in a private headless GNOME 50 with a made-up mouse and keyboard: Home light and dark, its search with a note, a copied text and a file, the Screenshot and Notes tiles, all features, General, Look and feel; the image editor with its tools; the video editor with a project of before, a new project, a sound dragged to the timeline and the export panel; Notes with its search, cards and **Use in...**.
- **Not tested:** by hand, subtitles from speech with a real voice, a download or an event in Home's search, and screens at 125 %.

### Notices, the top bar's order and a calmer motion — 2027-01-01

- The maintainer asked for a notice whenever awake mode goes on or off, and the same for other tools. `launch::tellState()` replaces the notice before and does not stay in the list. Awake mode uses it on every way in and out, also when its time is over. The system states say what the desktop itself tells afterwards, not what was asked for.
- While the computer is kept awake, `BarIcons` has an icon that says until when.
- The monitor's numbers in the top bar have icons. An extension from before the next login still shows words (`SetReadings`, then `SetNumbers`).
- SYS-128, the order of everything in the top bar: `topbar.js`, `barlogic.js`, `core/look/bar_order.*` and `LookBarItems.qml`, under [ADR 0049](adr/0049-moving-the-top-bars-items.md).
- The maintainer asked that all of Daylayer feels like a Mac. The shared controls got motion, shadows and scroll bars; see [the design system](05-design-system.md#motion-and-responsiveness).
- **Tested:** all 55 unit test programs, the companion's Node tests, and in a private headless GNOME 50 with a made-up mouse and keyboard: awake mode on and off with its notices, icon and menu (with a stand-in for the screen saver service), the night light notice, the monitor's icons, moving top bar items by drag, arrow keys, the clock setting, **Undo** and **Put back** (also an item of the AppIndicators extension), a page turn and a sliding choice in pictures taken 70 ms apart, the same choice with animations off, Home, Notes and the video editor in dark mode, and a video that goes from the video editor to the file tools with the keys alone.
- **Not tested:** by hand, on a real screen with its frame rate, the notices for sound, microphone, Hyper key and automatic tiling, the order after a new login or with more extensions, and the end of a timed awake mode.

## Sticky notes and tables — 2027-01-02

- The user asked that a sticky note never shows the signs of Markdown, for tables, pictures and the rest of Markdown, and for Notion's keys in sticky notes and in Notes (NOT-142 to NOT-144).
- The sticky note has a new editor in the companion: `richText.js` turns Markdown into lines of letters with styles and back, `noteView.js` shows and edits them, `noteKeys.js` has the keys and `noteSync.js` what is saved. Daylayer makes small copies of the pictures, since the companion reads no files of the user.
- While a sticky note is written, its keys go to GNOME's input method first, as in any text box of the shell. No other app's keys are seen.
- The Notes window lays out tables with lines and a head, and shows a sign only when the cursor touches it. A table wider than the page, or with more than 500 rows, shows as it is written.
- `<u>` is underline and `==` is highlight, also in the preview, in HTML and in slides.
- Keys that changed in Notes: Ctrl+D duplicates the block, and today's page is Ctrl+Shift+D. Ctrl+/ opens the menu of the block, but still makes a comment in a code file.
- **Tested:** the unit tests, the companion's Node tests, and in a private headless GNOME 50 with a made-up mouse and keyboard: writing in every kind of block of a sticky note, its keys and menus, a pasted picture, a click on a picture, a change by another program while writing, and in the Notes window tables, lists, links, underline, highlight, pages and tabs by key, in light; the same page in dark.
- **Not tested:** by hand, choosing a picture file for a sticky note, input methods for other scripts, other keyboards than US, a screen reader, and very long notes.
