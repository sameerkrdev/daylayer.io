# Architecture research: how comparable products are built

Desk research, 2026-12-10, from official docs, source trees and maintainer posts. Facts describe upstream projects, not tests of Daylayer. Items marked *unverified* could not be confirmed from a primary source. Decisions based on this are in [adr/](adr/README.md).

## Launchers and command palettes

| Product | Stack | Process model | Extensions | Linux / Wayland notes |
|---|---|---|---|---|
| [Raycast](https://www.raycast.com/blog/how-raycast-api-extensions-work) (v1, macOS) | Swift/AppKit | Resident app | TS/React in a Node process, one worker thread each, JSON-RPC over stdio; custom React reconciler → JSON tree → native UI; no sandbox, review + open source required | — |
| [Raycast 2.0](https://www.raycast.com/blog/a-technical-deep-dive-into-the-new-raycast.md) (macOS + Windows) | Native shell + React UI in a webview + Node backend + Rust core | Window kept rendered at alpha 0 for instant show | Same extension API | Memory rose from about 200–300 MB to 350–450 MB; IME/accessibility needed extra work |
| [Vicinae](https://github.com/vicinaehq/vicinae) (GPL-3.0) | C++ / Qt 6 / QML | Resident `vicinae server` (systemd user service), CLI and deeplinks; separate clipboard and file-indexer components | Raycast-compatible TS/React in a pool of Node workers, protobuf over stdio, rendered natively | Per-compositor backends; optional [GNOME companion extension](https://github.com/vicinaehq/gnome-extension) for clipboard, windows and paste; layer-shell where available |
| [Ulauncher](https://github.com/Ulauncher/Ulauncher) (GPL-3.0) | Python / GTK | Resident app | Python, one subprocess per extension over a socketpair; result lists only | Hotkey written into GNOME/KDE settings; layer-shell where supported |
| [Albert](https://albertlauncher.github.io/faq/) | C++ / Qt | Resident app, IPC socket | In-process C++ plugins, embedded Python | Runs under XWayland by default; license is not open source |
| [KRunner](https://develop.kde.org/docs/plasma/krunner/) (LGPL) | C++ / Qt / QML | D-Bus-activated daemon | In-process C++ runners, or any language over the `org.kde.krunner1` D-Bus interface | KDE only |
| [PowerToys Command Palette](https://learn.microsoft.com/en-us/windows/powertoys/command-palette/extensibility-overview) (MIT) | C# / WinUI 3 | Kept running hidden ("warm launch") | Each extension is its own process (out-of-process COM); host renders list/detail/form/markdown pages; command lists cached so extensions are not started at login ([SDK spec](https://github.com/microsoft/PowerToys/blob/main/src/modules/cmdpal/doc/initial-sdk-spec/initial-sdk-spec.md)) | Windows only |
| [Walker](https://github.com/abenz1267/walker) + [Elephant](https://github.com/abenz1267/elephant) (GPL-3.0) | Rust GTK4 frontend + Go daemon | Resident service, protobuf over Unix socket | Go plugin `.so` providers | gtk4-layer-shell does not work on GNOME; Elephant development on hold (2026-09) |
| [anyrun](https://github.com/anyrun-org/anyrun) (GPL-3.0) | Rust / GTK4 | Plugins moved into a separate `anyrun-provider` process in 25.12 | Rust `.so` plugins | wlroots-focused |

## Utility suites and capture tools

| Product | Stack | Process model | Lessons |
|---|---|---|---|
| [PowerToys](https://github.com/microsoft/PowerToys/blob/main/doc/devdocs/core/architecture.md) (MIT) | C++ runner, C#/WinUI modules | Runner loads module DLLs from a compiled-in catalogue; heavy modules launch their own exe; settings app talks JSON over a named pipe | 29 utilities in one install through one fixed module interface |
| [CopyQ](https://copyq.readthedocs.io/en/latest/source-code-overview.html) (GPL-3.0) | C++ / Qt 6 Widgets | GUI is the server; clipboard monitor is a separate process that may crash and is restarted on missed keep-alives; CLI clients over QLocalSocket | GNOME needs its Shell extension, which [cannot register from Flatpak/AppImage](https://github.com/hluk/CopyQ/blob/master/docs/known-issues.rst); no paste on Wayland; XWayland is a partial workaround |
| [Flameshot](https://github.com/flameshot-org/flameshot) (GPL-3.0) | C++ / Qt 6 Widgets | Tray instance driven by D-Bus | Screenshot portal with timeout; GNOME portal ≥46 rejects an empty parent window; crop the full-desktop result per monitor with care for mixed DPI |
| [KDE Spectacle](https://github.com/KDE/spectacle) | C++ / Qt Quick | Single app | Uses KWin-private capture protocols; OCR (Tesseract) in a thread |
| [Gradia](https://github.com/AlexanderVanhee/Gradia) (GPL-3.0) | Python / GTK4 | Single app, CLI flag bound to a system shortcut | libportal interactive screenshot; Tesseract in-process |
| [OBS Studio](https://github.com/obsproject/obs-studio) (GPL-2.0+) | C/C++ core, Qt 6 Widgets | Plugins for sources/encoders; browser source in a helper process | [ScreenCast portal + PipeWire](https://github.com/obsproject/obs-studio/blob/master/plugins/linux-pipewire/screencast-portal.c) with `persist_mode=2` restore tokens, DMA-BUF with shared-memory fallback; global hotkeys on Wayland not working (portal PR *unverified*) |
| [ShareX](https://github.com/ShareX/ShareX) (GPL-3.0) | C# | Per-capture task pipeline | After-capture → upload → after-upload stages, per-hotkey settings overriding defaults |

## Linux platform facts (GNOME 50/51, KDE 6.5+)

- **GlobalShortcuts portal:** GNOME backend since 48 ([NEWS](https://raw.githubusercontent.com/GNOME/xdg-desktop-portal-gnome/main/NEWS)); KDE yes; wlroots only on Hyprland. Interface v2 (xdg-desktop-portal 1.21.0) adds `ConfigureShortcuts`. Qt and GTK have no API; call it over D-Bus. libportal 0.11 added support; Ubuntu 26.04 ships 0.9.1.
- **Clipboard:** mutter has no ext-data-control ([issue 524](https://gitlab.gnome.org/GNOME/mutter/-/issues/524)); only the focused app sees clipboard changes. KWin supports ext-data-control for unsandboxed apps; Sway 1.11+, Hyprland, niri, labwc, COSMIC support it. The [Clipboard portal](https://flatpak.github.io/xdg-desktop-portal/docs/doc-org.freedesktop.portal.Clipboard.html) only works inside RemoteDesktop/InputCapture sessions.
- **Screenshot portal:** v3 adds `target`; GNOME supports interactive capture and PickColor; non-interactive capture is silent after stored permission (inferred from source). Whether GNOME honours `target` is *unverified*.
- **ScreenCast portal:** v6; restore tokens since v4, single-use. `QScreenCapture` uses the portal but cannot persist permission (*unverified* for 6.12).
- **Windows:** GNOME exposes no window list or control protocol and no layer-shell; apps cannot position themselves or set always-on-top under xdg-shell. KWin offers layer-shell and Plasma window management to unsandboxed apps. Mutter implements xdg-session-management (restore only).
- **Other portals on GNOME:** Background, Inhibit (via the GTK backend), Notification, Settings (accent, reduced motion), FileChooser, InputCapture, RemoteDesktop.
- **Ubuntu:** 26.04 LTS ships GNOME 50, Wayland-only GNOME session; 26.10 ships GNOME 51. Ubuntu 26.04 packages Qt 6.10.2; Qt 6.12 LTS is upstream current.
- **Sandboxing:** KWin denies data-control and window management to sandboxed clients, so Flatpak builds lose those features on KDE.

## Patterns

1. A resident process with a pre-built window is required for a fast palette.
2. Fragile code (clipboard monitors, browsers, extensions) runs out of process; media/OCR are usually only threaded, which Daylayer improves on with workers.
3. Extensions describe UI; the host renders it. No project truly sandboxes extensions.
4. Built-in modules use a fixed interface and a compiled-in catalogue (PowerToys).
5. On Wayland every project writes per-desktop backends; GNOME is the most restrictive, and full clipboard history there needs a Shell extension.
6. Global hotkeys: GlobalShortcuts portal where available, otherwise a desktop shortcut that runs the app's CLI.

## Test machine (2026-12-10)

Ubuntu 26.04.1 LTS, kernel 7.0.0, GNOME Shell 50.1 on Wayland, xdg-desktop-portal 1.21.1, xdg-desktop-portal-gnome 50.0, PipeWire 1.6.2, NVIDIA RTX 4050 (driver 620.73), g++ 15.2. Portal interfaces present: GlobalShortcuts v1, Screenshot v2, ScreenCast v5, Inhibit v3, Clipboard, RemoteDesktop, InputCapture and others. Presence only; none have been exercised yet.

Portal versions (read 2026-12-10): GlobalShortcuts 1, Screenshot 2, ScreenCast 5, RemoteDesktop 2, Clipboard 1, Inhibit 3, Background 2, Settings 2, Notification 1, FileChooser 4, OpenURI 5, InputCapture 1, Camera 1, Usb 1. Backend order: `gnome;gtk`.

Wayland globals offered by Mutter (42, read 2026-12-10 with a registry listing): `gtk_shell1` 7, `wl_compositor` 6, `wl_data_device_manager` 3, `wl_drm` 2, `wl_eglstream_display` 1, `wl_fixes` 1, `wl_output` 4, `wl_seat` 10, `wl_shm` 2, `wl_subcompositor` 1, `wp_color_manager_v1` 2, `wp_color_representation_manager_v1` 1, `wp_commit_timing_manager_v1` 1, `wp_cursor_shape_manager_v1` 2, `wp_drm_lease_device_v1` 1, `wp_fifo_manager_v1` 1, `wp_fractional_scale_manager_v1` 1, `wp_linux_drm_syncobj_manager_v1` 1, `wp_pointer_warp_v1` 1, `wp_presentation` 2, `wp_single_pixel_buffer_manager_v1` 1, `wp_viewporter` 1, `xdg_activation_v1` 1, `xdg_system_bell_v1` 1, `xdg_toplevel_drag_manager_v1` 1, `xdg_toplevel_tag_manager_v1` 1, `xdg_wm_base` 7, `xdg_wm_dialog_v1` 1, `zwp_idle_inhibit_manager_v1` 1, `zwp_keyboard_shortcuts_inhibit_manager_v1` 1, `zwp_linux_dmabuf_v1` 5, `zwp_pointer_constraints_v1` 1, `zwp_pointer_gestures_v1` 3, `zwp_primary_selection_device_manager_v1` 1, `zwp_relative_pointer_manager_v1` 1, `zwp_tablet_manager_v2` 2, `zwp_text_input_manager_v3` 1, `zxdg_exporter_v1` 1, `zxdg_exporter_v2` 1, `zxdg_importer_v1` 1, `zxdg_importer_v2` 1, `zxdg_output_manager_v1` 3.

Absent, as the capability table assumes: `ext_data_control_v1` and `zwlr_data_control_manager_v1` (no background clipboard), `zwlr_layer_shell_v1` (no overlays or positioning), `ext_foreign_toplevel_list_v1` (no window list), `ext_image_copy_capture_manager_v1` and `zwlr_screencopy_manager_v1` (capture only through portals). Present and useful: `xdg_activation_v1` (focus with a token), `zxdg_exporter_v2` (parent handle for portal dialogs), `zwp_idle_inhibit_manager_v1`.
