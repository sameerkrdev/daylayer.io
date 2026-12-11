// SPDX-License-Identifier: GPL-3.0-or-later
// User preferences, saved by QSettings in ~/.config/daylayer/daylayer.conf under [preferences].
// C++ reads them through app/preferences.h, whose fallbacks must match the defaults here.
pragma Singleton

import QtCore

Settings {
    category: "preferences"

    // Appearance.
    property string theme: "system" // system, light or dark
    property string accentColor: "orange" // A name in Tokens.accents.

    // Command palette.
    property int paletteRows: 8
    property bool paletteClearQuery: true
    property bool paletteFiles: true // File names in the results.
    property bool paletteBookmarks: false // So are the bookmarks of Chromium-based browsers.
    property bool paletteClipboard: false // Remember what is copied, until Daylayer ends.
    property string paletteSearchWith: "browser" // browser, duckduckgo, google, bing or brave
    property string paletteAssistant: "auto" // auto, off, claude or ollama
    property string paletteBrowser: "" // A .desktop file; empty for the desktop's default.

    // Screenshot.
    property bool screenshotEnabled: true
    property bool screenshotCopy: true
    property bool screenshotSave: true
    property string screenshotFolder: "" // Empty: Pictures/Screenshots.
    property string screenshotTool: "pen"
    property bool screenshotCursor: false // The mouse pointer is in screenshots.
    property bool screenshotToolbar: false // So are the overlay's toolbars, where they are over the area.
    // Drawing tool keys that differ from the ones in MarkupTools, as "tool=key" separated by
    // spaces; no key after the "=" means the tool has none.
    property string toolKeys: ""

    // Screen recording.
    property bool recordingEnabled: true
    property string recordingFolder: "" // Empty: Videos/Screencasts.
    property string recordingEncoder: "auto" // auto or software
    property int recordingQuality: 23
    property bool recordingCursor: true // The mouse pointer is in videos.
    // False: the toolbar hides while it would be in the video.
    property bool recordingToolbar: true
    // Where the recording toolbar starts: topLeft, top, topRight, left, right, bottomLeft, bottom
    // or bottomRight.
    property string recordingBarPosition: "top"
    property bool recordingBarVertical: false
    // Disappearing drawings: how long they stay, and the tools that make them besides the
    // disappearing pen (names from MarkupTools, separated by spaces).
    property int drawingFadeSeconds: 3
    property string drawingFadingTools: ""

    // Image editor frame (StudioWindow): background none, solid, gradient or image; the colour,
    // gradient preset and picture for each; padding in % of the picture's longer side; corner
    // radius in picture pixels; shadow 0 to 100; aspect ratio "auto" or "w:h"; export format.
    property string studioBackground: "gradient"
    property string studioColor: "#E9EDF5"
    property int studioGradient: 0
    property string studioImage: ""
    property int studioPadding: 8
    property int studioRadius: 12
    property int studioShadow: 40
    property string studioRatio: "auto"
    property string studioFormat: "png"
    // The screenshot overlay puts captures on the frame above (its Frame button).
    property bool screenshotFrame: false
    // Code screenshots: language and theme names as KSyntaxHighlighting knows them. The code
    // itself is not stored.
    property string codeLanguage: "Python"
    property string codeTheme: "GitHub Dark"

    // Reads what Daylayer's other process wrote: the recording toolbar and the settings window
    // are in different ones and both change these.
    function reload() {
        sync();
        recordingBarVertical = String(value("recordingBarVertical", false)) === "true";
        drawingFadeSeconds = Number(value("drawingFadeSeconds", 3));
        drawingFadingTools = String(value("drawingFadingTools", ""));
        toolKeys = String(value("toolKeys", ""));
    }
}
