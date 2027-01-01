# QML layout

All files here belong to the `Daylayer` QML module (see [app/CMakeLists.txt](../CMakeLists.txt)). Every type is reachable by its file name with `import Daylayer`, whatever folder it lives in. Design tokens come from the `Tokens` singleton in [ui/tokens](../../ui/tokens/Tokens.qml).

| Folder | What goes there | Used by |
|---|---|---|
| `controls/` | Small building blocks with no feature logic: buttons, switches, cards, rows, icons, toolbars' surface, `Sheet` (a dialog over its window), `PickList`, `ChoiceButton`, `AppBar` (the second row of an editor: Home at the left, **Use in...** at the right), `ToolTab` (a tool with its name under its icon), `UseInButton` (hands a file or a text to another tool), `ThingCard` (a note, project or picture as a card, as `RecentThings` tells), `LineList` (folders, files or patterns, one per line, with plus and minus), `KeyPopover` (records a hotkey), the motion and depth all windows share (`Fade`, `Glide`, `Arrive`, `Shadow`, `Halo`, `ScrollThumb`; see [the design system](../../doc/05-design-system.md#motion-and-responsiveness)), `iconPaths.js` (what `Icon` draws) and `pointer.js` (whether the mouse itself moved) | Every window |
| `markup/` | The markup editor: `MarkupCanvas` (marks, selection, text editing), `MarkupToolbar` (tools, undo, clear), `StyleBar`, `ToolOptions` (the settings of the chosen tool, in one row) and `MarkupTools` (the list of tools and their keys, also used by Settings) | Screenshot overlay, recording toolbar, image editor |
| `capture/` | Screenshot overlay and recording toolbar windows, and the recording options (`RecordingSources`, `VideoOptions`, `WebcamOptions`, `SoundOptions`) that Settings also shows, and `DictationPill` | `CaptureController`, settings |
| `studio/` | The image editor (pictures and code screenshots) with `FixBar` (crop, turn, remove) and `MarkList` (what was drawn), and the frame parts shared with the screenshot overlay: `FrameStyle` (presets and the current style) and `FrameSettings` (its controls) | `Studio` (C++), screenshot overlay |
| `media/` | The media windows, all `MediaWindow`: `DownloadPage` with `DownloadItems` for a playlist or post, `MediaTools` (its tools are listed in `ToolCatalog`) with `ToolFile` for an open file, and `VideoEditor` with `VideoShelf` (what to add, as `FileTile`s), `VideoTimeline`, `ClipSettings` and `ExportPanel`. `JobList` with `JobRow` shows what runs and what was made; `VideoCard` is a small picture of a file | `Media` (C++) |
| `settings/` | The window of Daylayer itself: `HomePage` with `HomeTile` and `HomeSearch`, then the settings, one file per page, and the cards only settings use | `SettingsWindow` (C++) |
| `palette/` | The command palette, with the AI's answer (`PaletteAnswer`) and `AnswerCard` for sums and translations. The notes, translation and settings windows share its `PaletteActions` | `Palette` (C++) |
| `ai/` | The AI chat window, and what it shares: `ChatView` and `ChatMessage` (the messages, also in the palette), `ModelPicker` (also in Settings), attachments (`AttachMenu`, `AttachmentCards`) `ToolCards` (what a tool wants to do, to allow or refuse) and `ToolMentions` (the names after "@") | `Ai` (C++), palette, settings |
| `monitor/` | The resource monitor: its window, graph, pages and list of programs | `Monitor` (C++) |
| `notes/` | The notes window: `NotesWindow` (keys, menus and what holds the parts), `NotesSidebar`, `NotesTabs`, `NoteEditor` (the text and what is drawn around it), `NotesFind`, `NoteCards` (the files a page links to), `NotesStatus`, `NotesQuestion` | `Notes` (C++) |
| `forms/` | The form for a snippet or a quick link | `EntryForm` (C++) |
| `translate/` | The translation window | `TranslateWindow` (C++) |
| `look/` | The customisation window with its pages, `LookPreview` (a drawing of a desktop), the rows for a setting of the desktop (`LookRow`, `LookSwitches`, `LookPicks`, `LookSlider`), and `DarkTimes` (also in Settings) | `Customiser` (C++), settings |
| `windows/` | The layout editor, and `ZonePicture`, the small picture of a layout or workspace (also in Settings) | `Tiling` (C++), settings |
| top level | Module-wide singletons: `Preferences` and `ThemeCatalog` (colour themes; `Tokens` takes its colours from the chosen one) | Every window |

## Rules

- **One copy of each piece.** When a control or a block of UI is needed in a second place, move it into `controls/` (or into a shared feature folder such as `markup/`) and use it from both. Do not copy it, and do not keep a private `component` with the same job inside a window file.
- **Inline components only for one file.** A `component Foo: ...` inside a window file is fine while only that file uses it.
- **Parts talk through properties and signals.** A shared part gets what it needs as properties and reports back with signals. It does not reach into its parent with ids or `parent.` chains. Data that C++ owns comes in as a `required property`.
- **A header comment per file.** Each file starts with the SPDX line and says what the part is for, and any rule a caller must follow.
- **Register every file.** A new file is added to `shared_qml` or `capture_qml` in [app/CMakeLists.txt](../CMakeLists.txt); a singleton also gets `QT_QML_SINGLETON_TYPE`.
- **Settings for a feature** go on that feature's page, nowhere else: a file such as `settings/ClipboardSettings.qml`, a `Component` for it in `settings/SettingsWindow.qml`, and its id in the `settingsPage` map there. The feature itself is an entry in `settings/ExtensionCatalog.qml`, which also gives the sidebar and the guide. A page with an `optionsFor(commands)` puts settings under single commands of the table below it.

The coding rules in [doc/14-engineering-standards.md](../../doc/14-engineering-standards.md) apply as well: tokens instead of hard-coded styles, accessible names and keyboard access on every control, logic in C++.
