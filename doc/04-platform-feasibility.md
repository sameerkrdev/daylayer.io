# Native Linux feasibility

Daylayer never requires a desktop extension. On GNOME an optional companion extension ([ADR 0004](adr/0004-gnome-companion-extension.md)) can add background clipboard history; without it the fallbacks below apply. Current upstream facts and sources: [15-architecture-research](15-architecture-research.md).

Wayland compositor owns global input, window positioning, screen content and clipboard access. C++/Rust/Qt cannot bypass this. XDG portals are permissioned interfaces; backend implementation differs. Use protocol discovery and portal introspection at runtime. References: [XDG portals](https://flatpak.github.io/xdg-desktop-portal/docs/), [data control](https://wayland.app/protocols/ext-data-control-v1), [foreign toplevel list](https://wayland.app/protocols/ext-foreign-toplevel-list-v1), [CopyQ limitations](https://copyq.readthedocs.io/en/latest/known-issues.html).

Legend: Y = reasonable supported implementation path (not yet tested); C = conditional backend/permission; N = no general supported standalone route expected. X11 capabilities are session-wide and not applicable to native Wayland apps via XWayland alone.

| Capability | GNOME Wayland | KDE Wayland | X11 | Fallback / condition |
|---|---|---|---|---|
| Palette in own window, apps/files/calculator | Y | Y | Y | Desktop launcher or manual OS shortcut. Position is the compositor's choice on Wayland: GNOME 50 ignored a requested position (verified 2026-12-10); it centred windows only because `org.gnome.mutter center-new-windows` was on |
| Global hotkeys | C | C | Y | GlobalShortcuts portal (GNOME ≥48, KDE, Hyprland) with user approval; otherwise a desktop shortcut running `daylayer toggle`; no hidden key capture. GNOME 50 verified 2026-12-10 in the prototype: an unsandboxed app must register an app ID that has an installed `.desktop` file first; each press carries an activation token and the palette gets focus. With the optional GNOME companion, it takes the keys set in Daylayer and reports taken ones (ADR 0014, not tested by hand) |
| Read/write focused clipboard | Y | Y | Y | Explicit copy/import, focused window; MIME whitelist. GNOME 50 verified 2026-12-10: reads need a focused window; a write only reaches other apps when it follows a user key press; text survives the writing app's exit |
| Persistent background clipboard | C | Y | Y | ext-data-control on KDE (unsandboxed) and most wlroots compositors; GNOME only with the optional companion extension; otherwise focused copies, Save Clipboard hotkey and own outputs |
| Inject paste to other apps | N/C | C | C | Copy and user presses paste; no covert synthetic input |
| Screenshot full/region/window | C | C | Y | Screenshot portal or user-selected capture; import file; crop after capture. GNOME 50 verified 2026-12-10: interactive capture works; a non-interactive call from a windowless script was refused because gnome-shell shows the one-time permission dialog only for the focused app (journal: "Only the focused app is allowed to show a system access dialog"). Asking from a focused Daylayer window stores a lasting grant; later non-interactive captures run without a prompt (verified 2026-12-10, see [progress](09-progress.md#capture-and-recording-prototype--2026-12-10)). GNOME Settings shows no switch for an unsandboxed app. GNOME saves each capture in `~/Pictures/Screenshots` |
| Screen recording | C | C | Y | ScreenCast portal + PipeWire on Wayland, user selects sources, stop session explicitly. GNOME 50 verified 2026-12-10: picker once, then a restore token reopens the same source without a dialog; GNOME shows its sharing indicator while capturing. GNOME shares whole monitors and single windows only: an app is recorded by picking all its windows; a workspace by recording the screen and keeping its last picture while another workspace shows, which Daylayer reads from X11 (checked in a headless GNOME 50 on 2026-12-11) |
| System audio / mic / webcam | C | C | C | Off until the user turns each one on ([ADR 0011](adr/0011-webcam-and-sound.md)). A missing device stops the recording with a message. The desktop does not ask for permission, as Daylayer is not sandboxed |
| Continuous scrolling capture | C | C | C | ScreenCast stream, joined by Daylayer; the user scrolls, or Daylayer does through the RemoteDesktop portal ([ADR 0013](adr/0013-scrolling-through-the-portal.md)). GNOME 50 checked in a private headless session on 2026-12-17; KDE and X11 not tested |
| Color picking | C | C | Y | Portal PickColor if supported; pick from imported screenshot. GNOME 50 PickColor verified 2026-12-10 |
| Global ruler/zoom/drawing overlay | N/C | C | C | Ruler/zoom/annotations inside capture editor; no system overlay guarantee |
| Always-on-top/pin across apps | N/C | C | C | Own floating window if permitted; ordinary window otherwise. The recording toolbar does it on GNOME Wayland as an X11 client ([ADR 0008](adr/0008-recording-toolbar-x11.md)) |
| Enumerate other windows | C | C | Y | GNOME: with the optional companion ([ADR 0009](adr/0009-companion-windows-and-clipboard.md)); otherwise protocol enumeration only if exposed, or the app launch list |
| Move/resize other apps | C | C | C | GNOME: with the optional companion, also while a window is dragged ([ADR 0028](adr/0028-tiling-in-the-companion.md)); otherwise OS tiling instructions; launch groups without positioning |
| Look of the desktop (theme, top bar, dock, blur) | C | N/C | C | GNOME: GSettings keys where they exist; the bar, blur and shell theme with the optional companion ([ADR 0040](adr/0040-customising-the-desktop.md)); not tested by hand |
| Workspace save/restore | N/C | C | C | App group launch, manual arrangement; partial restore report. Session restore after login ([ADR 0016](adr/0016-session-save-and-restore.md)): on GNOME Wayland windows are listed and placed only through the optional companion; without it the apps start again and GNOME places them. Running programs cannot be frozen; unsaved state comes back only where the app saves it. Not tested |
| Dock/taskbar/panel modification | N | C | C | Standalone favorites shelf; link OS settings; no shell injection |
| True desktop-layer widgets, all workspaces, hidden switcher | N/C | C | C | Normal sticky windows and dashboard grid; geometry request best effort |
| Global gestures, input remapping | N/C | C | C | In-app gestures, desktop shortcuts, opt-in supported facilities; no root keyboard hook. GNOME: touchpad gestures with three and four fingers through the optional companion ([ADR 0038](adr/0038-touchpad-gestures.md)), not tested on a touchpad |
| Text expansion anywhere | N/C | C | C | Palette snippets, copy-to-clipboard; no unapproved input |
| File management, rename, media, notes, AI | Y | Y | Y | User-selected path permissions; file chooser for sandbox |
| Resource sensors and processes | C | C | C | procfs/sysfs, per-user visibility, optional vendor GPU API; unavailable state |
| Awake | C | C | C | Inhibit portal or supported session API; timed lease; not lock-screen bypass |
| System settings/theme | C | C | C | OS-supported APIs, open settings if unavailable |
| Native file manager context integration / Space preview | N/C | C | C | Own file browser, open-with or supported desktop actions; no file manager extension required |
| Tray icon | C | C | C | Desktop launcher and palette; GNOME may not expose tray host |

## Probe order

1. Detect session type, compositor/desktop, installed portal interfaces and versions, advertised Wayland protocols. Record capabilities as available/permission-required/unavailable/error, not distro name alone.
2. Test user-selected capture and screen stream, fractional/mixed-DPI crop alignment, cancellation and locked screen behavior.
3. Test manual clipboard and background monitoring separately, hotkey registration/revocation, actual placement restrictions, and tray fallback.
4. Test input/gesture and window APIs only when explicitly supported; do not use private shell Eval, read /dev/input globally, or run a persistent root daemon. Test the optional GNOME companion separately and confirm every feature still works or degrades honestly without it.
5. Publish actual results for Ubuntu releases and KDE/X11 later. No universal compatibility statement until tests exist.

macOS future: ScreenCaptureKit, NSPasteboard, Accessibility with consent, AppKit integration. Windows future: Windows Graphics Capture, clipboard notifications, Win32 window controls and input APIs, permission-aware. Re-evaluate current OS API requirements at implementation time.

## Smart Files

User-selected folder scans, file content parsing, local models, rules and reversible file operations are normal application capabilities on GNOME Wayland, KDE Wayland and X11, subject to OS permissions, sandbox grants, filesystem behavior and model resources. No shell extension required. File-manager context menus and global Spacebar preview are not universal; use the internal browser, drag/drop, desktop Open With or palette. Watched directories must be accessible to the user daemon; Flatpak portal grants may constrain background traversal and mount monitoring. Do not auto-hydrate cloud placeholders or follow symlinks. See [Smart Files](16-smart-files.md).
