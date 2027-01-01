# SPDX-License-Identifier: GPL-3.0-or-later
qt_add_executable(daylayer
    main.cpp
    benchmark.cpp
    benchmark.h
    bench_stats.h
    instance_server.cpp
    instance_server.h
    palette.cpp
    palette.h
)

# Design tokens live in ui/tokens and are exposed as the Tokens singleton of this module.
set(tokens_qml ${PROJECT_SOURCE_DIR}/ui/tokens/Tokens.qml)
set_source_files_properties(${tokens_qml} PROPERTIES QT_QML_SINGLETON_TYPE TRUE QT_RESOURCE_ALIAS Tokens.qml)
set_source_files_properties(qml/Preferences.qml qml/ThemeCatalog.qml
    qml/settings/ExtensionCatalog.qml
    qml/markup/MarkupTools.qml qml/studio/FrameStyle.qml
    PROPERTIES QT_QML_SINGLETON_TYPE TRUE)

# QML folders (see app/qml/README.md): controls/ holds the shared building blocks, markup/ the
# markup editor shared by screenshots and recording, and one folder per window.
set(shared_qml
    qml/Preferences.qml
    qml/ThemeCatalog.qml
    qml/controls/AppBar.qml
    qml/controls/AppField.qml
    qml/controls/Arrive.qml
    qml/controls/Card.qml
    qml/controls/CheckBox.qml
    qml/controls/ChoiceButton.qml
    qml/controls/Sheet.qml
    qml/controls/Divider.qml
    qml/controls/EmojiMenu.qml
    qml/controls/Fade.qml
    qml/controls/FieldList.qml
    qml/controls/FooterAction.qml
    qml/controls/Glide.qml
    qml/controls/Halo.qml
    qml/controls/Icon.qml
    qml/controls/iconPaths.js
    qml/controls/pointer.js
    qml/controls/IconTile.qml
    qml/controls/IconButton.qml
    qml/controls/KeyCombo.qml
    qml/controls/KeyField.qml
    qml/controls/KeyPopover.qml
    qml/controls/LineList.qml
    qml/controls/Logo.qml
    qml/controls/MarkedText.qml
    qml/controls/Panel.qml
    qml/controls/PassphraseField.qml
    qml/controls/PickList.qml
    qml/controls/Pill.qml
    qml/controls/ResizeHandles.qml
    qml/controls/ScrollThumb.qml
    qml/controls/SectionHeader.qml
    qml/controls/Segmented.qml
    qml/controls/SettingRow.qml
    qml/controls/Shadow.qml
    qml/controls/Slider.qml
    qml/controls/Stepper.qml
    qml/controls/TagField.qml
    qml/controls/Strip.qml
    qml/controls/TextArea.qml
    qml/controls/TextButton.qml
    qml/controls/ThingCard.qml
    qml/controls/ToolTab.qml
    qml/controls/TimeField.qml
    qml/controls/ToolOption.qml
    qml/controls/Toggle.qml
    qml/controls/UseInButton.qml
    qml/ai/AttachMenu.qml
    qml/ai/AttachmentCards.qml
    qml/ai/ChatMessage.qml
    qml/ai/ChatView.qml
    qml/palette/Palette.qml
    qml/palette/PaletteAnswer.qml
    qml/palette/ArgumentField.qml
    qml/palette/AnswerCard.qml
    qml/palette/ArgumentFields.qml
    qml/palette/ExtensionPage.qml
    qml/palette/PaletteActions.qml
    qml/palette/PaletteIcon.qml
    qml/palette/PalettePreview.qml
    qml/palette/TileGrid.qml
    qml/palette/WidgetRow.qml
)

if(LINUX)
    # Daylayer's own capture UI (ADR 0007) and the settings window; their portal backends are
    # Linux-only for now.
    set(capture_qml
        qml/ai/ChatSettings.qml
        qml/ai/ChatTools.qml
        qml/ai/ChatWindow.qml
        qml/ai/ModelPicker.qml
        qml/ai/SlashMenu.qml
        qml/ai/SummaryCard.qml
        qml/ai/ToolCards.qml
        qml/ai/ToolMentions.qml
        qml/settings/AiHabits.qml
        qml/settings/AiMemory.qml
        qml/settings/AiModels.qml
        qml/capture/CaptureOverlay.qml
        qml/capture/DictationPill.qml
        qml/capture/FocusBar.qml
        qml/capture/ScreenshotCard.qml
        qml/capture/LayerList.qml
        qml/capture/LayerPicture.qml
        qml/capture/RecordingBar.qml
        qml/capture/RulerOverlay.qml
        qml/capture/RecordingSetup.qml
        qml/capture/RecordingSources.qml
        qml/capture/ScrollingBar.qml
        qml/capture/SizeEditor.qml
        qml/capture/SoundOptions.qml
        qml/capture/VideoOptions.qml
        qml/capture/WebcamBubble.qml
        qml/capture/WebcamOptions.qml
        qml/forms/EntryForm.qml
        qml/markup/MarkupCanvas.qml
        qml/markup/MarkupToolbar.qml
        qml/markup/MarkupTools.qml
        qml/markup/StyleBar.qml
        qml/markup/ToolOptions.qml
        qml/dev/ConnectionForm.qml
        qml/dev/ContainersPage.qml
        qml/dev/DataPage.qml
        qml/dev/DevTable.qml
        qml/dev/DevWindow.qml
        qml/dev/RequestPage.qml
        qml/dev/TextPage.qml
        qml/monitor/MonitorGraph.qml
        qml/monitor/MonitorPages.qml
        qml/monitor/MonitorProcesses.qml
        qml/monitor/MonitorWindow.qml
        qml/monitor/ProcessRow.qml
        qml/notes/NoteCards.qml
        qml/notes/NoteEditor.qml
        qml/notes/NotesFind.qml
        qml/notes/NotesQuestion.qml
        qml/notes/NotesSidebar.qml
        qml/notes/NotesStatus.qml
        qml/notes/NotesTabs.qml
        qml/notes/NotesWindow.qml
        qml/settings/AboutPage.qml
        qml/settings/AiAutomations.qml
        qml/settings/AiDefaults.qml
        qml/settings/AiEntries.qml
        qml/settings/AiNotice.qml
        qml/settings/AiProjects.qml
        qml/settings/AiProviders.qml
        qml/settings/AiServers.qml
        qml/settings/AiSettings.qml
        qml/settings/AiSkills.qml
        qml/settings/AiToolList.qml
        qml/settings/AiToolSettings.qml
        qml/settings/AiToolsOff.qml
        qml/settings/AppsSettings.qml
        qml/settings/BackupPage.qml
        qml/settings/BrowserSettings.qml
        qml/settings/CalculatorSettings.qml
        qml/settings/CalendarSettings.qml
        qml/settings/ClipboardSettings.qml
        qml/settings/ColumnsPicture.qml
        qml/settings/CommandTable.qml
        qml/settings/DesktopsSettings.qml
        qml/settings/DictationSettings.qml
        qml/settings/ExtensionCatalog.qml
        qml/settings/DesktopWidgetsSettings.qml
        qml/settings/FeaturePage.qml
        qml/settings/MonitorSettings.qml
        qml/settings/OtherExtension.qml
        qml/settings/FeatureUses.qml
        qml/settings/FilesSettings.qml
        qml/settings/FocusSettings.qml
        qml/settings/FormButtons.qml
        qml/settings/FolderRow.qml
        qml/settings/GeneralPage.qml
        qml/settings/GesturePicture.qml
        qml/settings/GesturesSettings.qml
        qml/settings/GuidePage.qml
        qml/settings/AdvancedPage.qml
        qml/settings/AppearancePage.qml
        qml/settings/HomePage.qml
        qml/settings/HomeSearch.qml
        qml/settings/HomeTile.qml
        qml/settings/FallbackCard.qml
        qml/settings/FeatureInfo.qml
        qml/settings/KeyboardPage.qml
        qml/settings/LauncherPage.qml
        qml/settings/ModePicture.qml
        qml/settings/ShortcutsFilter.qml
        qml/settings/MissingProgram.qml
        qml/settings/MouseSettings.qml
        qml/settings/NavItem.qml
        qml/settings/NotesSettings.qml
        qml/settings/Notice.qml
        qml/settings/ReaderSettings.qml
        qml/settings/RecordingPage.qml
        qml/settings/ScreenshotPage.qml
        qml/settings/ServerSignIn.qml
        qml/settings/SettingsHeader.qml
        qml/settings/SettingsSearch.qml
        qml/settings/SettingsWindow.qml
        qml/settings/ShortcutRow.qml
        qml/settings/StoreEntry.qml
        qml/settings/StorePage.qml
        qml/settings/InstalledExtension.qml
        qml/settings/ShortcutsPage.qml
        qml/settings/SuggestedKeys.qml
        qml/settings/TerminalSettings.qml
        qml/settings/ThemeEditor.qml
        qml/settings/DiagnosticsPage.qml
        qml/controls/ColorSwatch.qml
        qml/settings/ThemePreview.qml
        qml/settings/ThemesPage.qml
        qml/settings/SitesCard.qml
        qml/settings/SnippetSettings.qml
        qml/settings/EmojiSettings.qml
        qml/settings/LinkSettings.qml
        qml/settings/LinkPreviewsRow.qml
        qml/settings/PrimaryActionRow.qml
        qml/settings/SystemSettings.qml
        qml/settings/TranslateSettings.qml
        qml/settings/WebSettings.qml
        qml/settings/WelcomeTour.qml
        qml/settings/WidgetField.qml
        qml/settings/WidgetsSettings.qml
        qml/settings/WindowsSettings.qml
        qml/settings/ArrangeSettings.qml
        qml/settings/CommandSheet.qml
        qml/settings/LayoutSheet.qml
        qml/settings/LookSettings.qml
        qml/look/DarkTimes.qml
        qml/look/LookBar.qml
        qml/look/LookBarItems.qml
        qml/look/LookBlur.qml
        qml/look/LookColors.qml
        qml/look/LookDesktop.qml
        qml/look/LookDock.qml
        qml/look/LookFonts.qml
        qml/look/LookList.qml
        qml/look/LookPicks.qml
        qml/look/LookPreview.qml
        qml/look/LookRow.qml
        qml/look/LookSlider.qml
        qml/look/LookSwitches.qml
        qml/look/LookThemes.qml
        qml/look/LookWallpaper.qml
        qml/look/LookWindow.qml
        qml/windows/AnchorGrid.qml
        qml/windows/LayoutEditor.qml
        qml/windows/LengthField.qml
        qml/windows/ScreenPicture.qml
        qml/windows/ZonePicture.qml
        qml/media/ClipSettings.qml
        qml/media/DownloadPage.qml
        qml/media/JobList.qml
        qml/media/DownloadItems.qml
        qml/media/ExportPanel.qml
        qml/media/FileTile.qml
        qml/media/JobRow.qml
        qml/media/MediaTools.qml
        qml/media/MediaWindow.qml
        qml/media/ToolCatalog.qml
        qml/media/ToolFile.qml
        qml/media/VideoCard.qml
        qml/media/VideoShelf.qml
        qml/media/VideoEditor.qml
        qml/media/VideoTimeline.qml
        qml/studio/AdjustSettings.qml
        qml/studio/EditSettings.qml
        qml/studio/FrameSettings.qml
        qml/studio/FixBar.qml
        qml/studio/FrameStyle.qml
        qml/studio/MarkList.qml
        qml/studio/RetouchLayer.qml
        qml/studio/StudioWindow.qml
        qml/translate/TranslateWindow.qml
    )
    set(capture_sources ai/ai.cpp ai/ai.h ai/ai_attachments.cpp ai/ai_chats.cpp
        ai/ai_memory.cpp ai/ai_models.cpp ai/preset_library.cpp
        ai/document_text.cpp ai/document_text.h
        ai/ai_parts.h ai/answer.cpp ai/answer.h ai/answer_html.cpp ai/answer_html.h
        ai/secrets.cpp ai/secrets.h
        ai/tools/ai_tools.cpp ai/tools/ai_tools.h ai/tools/automations.cpp ai/tools/automations.h
        ai/tools/built_in_tools.cpp ai/tools/built_in_tools.h
        ai/tools/mcp_connection.cpp ai/tools/mcp_connection.h
        ai/tools/mcp_sign_in.cpp ai/tools/mcp_sign_in.h ai/tools/more_tools.cpp
        ai/tools/tool_run.cpp ai/tools/tool_run.h ai/tools/tool_server.cpp ai/tools/tool_server.h
        launcher/ai_rows.cpp capture_controller.cpp capture_controller.h code_image.cpp code_image.h
        launcher/calculator_history.cpp launcher/calculator_history.h
        launcher/calendar.cpp launcher/calendar.h launcher/everywhere.cpp launcher/schedule.cpp launcher/widgets.cpp
        entry_form.cpp entry_form.h
        dev/containers.cpp dev/containers.h dev/data_client.cpp dev/data_client.h
        dev/databases.cpp dev/databases.h dev/dev_tools.cpp dev/dev_tools.h
        dev/table_rows.cpp dev/table_rows.h dev/web_requests.cpp dev/web_requests.h
        desktop/desktop_widgets.cpp desktop/desktop_widgets.h desktop/widget_contents.cpp
        desktop/widget_kinds.cpp desktop/widget_kinds.h
        media/clip_previews.cpp media/clip_previews.h
        media/file_preview.cpp media/file_preview.h
        media/media.cpp media/media.h media/media_jobs.cpp media/media_jobs.h
        media/pictures.cpp media/pictures.h
        media/video_editor.cpp media/video_editor.h media/video_player.cpp media/video_player.h
        monitor/monitor.cpp monitor/monitor.h monitor/process_table.cpp monitor/process_table.h
        monitor/readings.cpp monitor/readings.h
        extensions/extension_cli.cpp extensions/extension_cli.h
        extensions/extension_process.cpp extensions/extension_process.h
        extensions/extension_store.cpp extensions/extension_store.h
        extensions/extension_texts.cpp extensions/extension_texts.h
        extensions/extensions.cpp extensions/extensions.h extensions/sandbox.cpp extensions/sandbox.h
        dictation/dictation.cpp dictation/dictation.h
        dictation/dictation_history.cpp dictation/dictation_history.h
        dictation/media_pause.cpp dictation/media_pause.h
        dictation/media_quiet.cpp dictation/media_quiet.h
        gnome_settings.cpp gnome_settings.h
        speech_models.cpp speech_models.h
        local_tools.cpp local_tools.h program_job.cpp program_job.h
        vision/picture_reader.cpp vision/picture_reader.h vision/text_index.cpp vision/text_index.h
        launcher/apps.cpp launcher/browser_history.cpp launcher/browser_history.h
        launcher/browser_link.cpp launcher/browser_link.h launcher/browser_rows.cpp
        launcher/clipboard_history.cpp launcher/clipboard_history.h launcher/clip_data.h launcher/clipboard_page.cpp launcher/clipboard_vault.cpp launcher/clipboard_vault.h launcher/companion.cpp launcher/companion.h launcher/computer.cpp
        launcher/currency.cpp launcher/currency.h launcher/devices.cpp
        launcher/desktop_extras.cpp launcher/desktop_extras.h
        launcher/emoji_page.cpp launcher/emoji_uses.cpp launcher/emoji_uses.h
        launcher/file_index.cpp launcher/file_index.h launcher/files.cpp
        launcher/focus_time.cpp launcher/focus_time.h launcher/front_watch.cpp launcher/front_watch.h
        launcher/icon_provider.h
        launcher/launch.cpp launcher/launch.h launcher/launcher.cpp launcher/launcher.h
        launcher/launcher_local.cpp launcher/launcher_pages.cpp launcher/launcher_tools.cpp launcher/snippets.cpp launcher/snippets_page.cpp
        launcher/lookup.cpp launcher/lookup.h
        launcher/lists.cpp launcher/palette_item.h launcher/script_lines.cpp launcher/script_lines.h
        launcher/notes_page.cpp launcher/meeting_bar.cpp launcher/meeting_bar.h
        launcher/desktop_parts.cpp launcher/desktop_parts.h
        launcher/preview.cpp launcher/preview.h
        launcher/program_search.cpp launcher/program_search.h launcher/reminders.cpp launcher/reminders.h
        launcher/sources.h launcher/system_commands.cpp
        launcher/text_page.cpp launcher/text_page.h launcher/tiling.cpp launcher/tiling.h launcher/tool_host.h
        launcher/web.cpp launcher/web.h launcher/window_tools.cpp launcher/window_tools.h
        launcher/year_picture.cpp launcher/year_picture.h
        markup_painter.cpp
        app_identity.h recent_things.cpp recent_things.h use_in.cpp use_in.h
        web_pictures.cpp web_pictures.h diagnostics.cpp diagnostics.h saved_pictures.cpp saved_pictures.h
        backup.cpp backup.h encryption.cpp encryption.h theme_files.cpp theme_files.h
        markup_painter.h note_highlighter.cpp note_highlighter.h notes.cpp notes.h
        note_view.cpp note_view.h notes_content.cpp notes_pages.cpp notes_tabs.cpp network_proxy.cpp network_proxy.h output_files.h preferences.h shortcut_owner.h helper_path.h recording_devices.cpp
        recording_devices.h recording_toolbar.cpp recording_toolbar.h scroll_capture.cpp scroll_capture.h
        customiser.cpp customiser.h
        picture_edit.cpp picture_edit.h
        picker.cpp picker.h placeholder_highlighter.cpp placeholder_highlighter.h settings_window.cpp settings_window.h smooth_scroll.cpp smooth_scroll.h studio.cpp studio.h
        translate_window.cpp translate_window.h tray_icon.cpp tray_icon.h
        bar_icons.cpp bar_icons.h)
endif()

qt_add_qml_module(daylayer
    URI Daylayer
    QML_FILES ${shared_qml} ${tokens_qml} ${capture_qml}
    SOURCES palette_model.cpp palette_model.h ${capture_sources}
)

# The generated type registration includes launcher/desktop_extras.h by its bare name.
target_include_directories(daylayer PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}
    ${CMAKE_CURRENT_SOURCE_DIR}/launcher ${CMAKE_CURRENT_SOURCE_DIR}/extensions
    ${CMAKE_CURRENT_SOURCE_DIR}/desktop ${CMAKE_CURRENT_SOURCE_DIR}/dev ${CMAKE_CURRENT_SOURCE_DIR}/media
    ${CMAKE_CURRENT_SOURCE_DIR}/monitor)
# Emoji names and search words from Unicode; see data/emoji/LICENSE.Unicode.
qt_add_resources(daylayer emoji PREFIX /daylayer BASE ${PROJECT_SOURCE_DIR}/data/emoji
    FILES ${PROJECT_SOURCE_DIR}/data/emoji/emoji.tsv)
# What other languages call the emoji, for searching; from Unicode CLDR, the same licence.
file(GLOB emoji_words CONFIGURE_DEPENDS ${PROJECT_SOURCE_DIR}/data/emoji/words/*.tsv)
qt_add_resources(daylayer emoji_words PREFIX /daylayer BASE ${PROJECT_SOURCE_DIR}/data/emoji
    FILES ${emoji_words})
# Sites to search with "!": what is typed, the name and the address.
qt_add_resources(daylayer sites PREFIX /daylayer BASE ${PROJECT_SOURCE_DIR}/data/sites
    FILES ${PROJECT_SOURCE_DIR}/data/sites/sites.tsv)

# What the About page shows: what is new, and the licences of what is built in.
foreach(document CHANGELOG.md LICENSE data/fonts/LICENSE.Figtree data/emoji/LICENSE.Unicode)
    get_filename_component(document_name ${document} NAME)
    set_source_files_properties(${PROJECT_SOURCE_DIR}/${document}
        PROPERTIES QT_RESOURCE_ALIAS ${document_name})
    list(APPEND about_documents ${PROJECT_SOURCE_DIR}/${document})
endforeach()
qt_add_resources(daylayer about PREFIX /daylayer/about FILES ${about_documents})

# Pictures on the extensions' detail pages: the user guide's own screenshots.
qt_add_resources(daylayer extension_pictures PREFIX /daylayer/extensions
    BASE ${PROJECT_SOURCE_DIR}/site/.gitbook/assets
    FILES ${PROJECT_SOURCE_DIR}/site/.gitbook/assets/palette-answer.png
          ${PROJECT_SOURCE_DIR}/site/.gitbook/assets/palette-emoji.png
          ${PROJECT_SOURCE_DIR}/site/.gitbook/assets/palette-sites.png
          ${PROJECT_SOURCE_DIR}/site/.gitbook/assets/palette-text.png)

# The user guide, for the AI's tool that searches it (AI-127).
file(GLOB_RECURSE manual_pages CONFIGURE_DEPENDS ${PROJECT_SOURCE_DIR}/site/*.md)
list(FILTER manual_pages EXCLUDE REGEX "/SUMMARY\\.md$")
qt_add_resources(daylayer manual PREFIX /daylayer/manual BASE ${PROJECT_SOURCE_DIR}/site
    FILES ${manual_pages})

# What `daylayer extension new` starts from (AUT-040).
file(GLOB sdk_files CONFIGURE_DEPENDS ${PROJECT_SOURCE_DIR}/sdk/python/daylayer.py
    ${PROJECT_SOURCE_DIR}/sdk/node/daylayer.js ${PROJECT_SOURCE_DIR}/sdk/templates/*/*)
qt_add_resources(daylayer sdk PREFIX /daylayer/sdk BASE ${PROJECT_SOURCE_DIR}/sdk
    FILES ${sdk_files})

# Figtree, the font of the interface; see data/fonts/LICENSE.Figtree.
qt_add_resources(daylayer fonts PREFIX /daylayer BASE ${PROJECT_SOURCE_DIR}/data/fonts
    FILES ${PROJECT_SOURCE_DIR}/data/fonts/Figtree.ttf)

target_link_libraries(daylayer PRIVATE
    daylayer_core
    daylayer_warnings
    Qt6::Gui
    Qt6::Network
    Qt6::Quick
)

target_compile_definitions(daylayer PRIVATE
    DAYLAYER_VERSION="${PROJECT_VERSION}"
    DAYLAYER_APP_ID="${DAYLAYER_APP_ID}"
    DAYLAYER_HELPER_DIR="${CMAKE_INSTALL_FULL_LIBEXECDIR}/daylayer"
    DAYLAYER_BROWSER_DIR="${CMAKE_INSTALL_FULL_DATADIR}/daylayer/browser"
)

if(LINUX)
    target_sources(daylayer PRIVATE
        ${PROJECT_SOURCE_DIR}/platform/linux/global_shortcuts.cpp
        ${PROJECT_SOURCE_DIR}/platform/linux/global_shortcuts.h
        ${PROJECT_SOURCE_DIR}/platform/linux/portal.cpp
        ${PROJECT_SOURCE_DIR}/platform/linux/portal.h
        ${PROJECT_SOURCE_DIR}/platform/linux/screencast_session.cpp
        ${PROJECT_SOURCE_DIR}/platform/linux/screencast_session.h
        ${PROJECT_SOURCE_DIR}/platform/linux/screenshot_portal.cpp
        ${PROJECT_SOURCE_DIR}/platform/linux/screenshot_portal.h
    )
    target_link_libraries(daylayer PRIVATE Qt6::DBus Qt6::Sql KF6::SyntaxHighlighting)

    # GNOME's portals only accept an app ID with an installed .desktop file.
    configure_file(${PROJECT_SOURCE_DIR}/data/io.daylayer.Daylayer.desktop.in
                   ${DAYLAYER_APP_ID}.desktop @ONLY)
    install(FILES ${CMAKE_CURRENT_BINARY_DIR}/${DAYLAYER_APP_ID}.desktop
            DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)
    install(FILES ${PROJECT_SOURCE_DIR}/data/icons/${DAYLAYER_APP_ID}.svg
            DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/scalable/apps)
    # Tools with a window of their own are also apps of their own: name, words under it, and the
    # command that opens it. The names are those that AppIdentity gives their windows.
    foreach(entry IN ITEMS
        "Notes|Notes|Write, plan and keep lists|notes.open|Office;"
        "VideoEditor|Video Editor|Cut, join and export videos|media.editor|AudioVideo;Video;"
        "ImageEditor|Image Editor|Mark up, fix and frame pictures|capture.open-image|Graphics;"
        "Downloader|Video Downloader|Save videos, songs and pictures from the web|media.download|AudioVideo;Network;"
        "FileTools|File Tools|Shrink, convert and join videos, sounds, pictures and PDFs|media.tools|Utility;"
        "AiChat|AI Chat|Ask an AI, also one on this computer|ai.chat|Utility;"
        "Monitor|System Monitor|Processor, memory, disks and apps|page.monitor|System;Monitor;"
    )
        string(REPLACE ";" "\\;" entry "${entry}")
        string(REPLACE "|" ";" entry "${entry}")
        list(GET entry 0 app)
        list(GET entry 1 name)
        list(GET entry 2 comment)
        list(GET entry 3 command)
        list(GET entry 4 categories)
        configure_file(${PROJECT_SOURCE_DIR}/data/apps/app.desktop.in
                       ${DAYLAYER_APP_ID}.${app}.desktop @ONLY)
        install(FILES ${CMAKE_CURRENT_BINARY_DIR}/${DAYLAYER_APP_ID}.${app}.desktop
                DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)
        install(FILES ${PROJECT_SOURCE_DIR}/data/apps/${DAYLAYER_APP_ID}.${app}.svg
                DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/scalable/apps)
    endforeach()
    # The optional companion (ADR 0004). Off until the user turns it on.
    install(DIRECTORY ${PROJECT_SOURCE_DIR}/extensions/gnome-shell/
            DESTINATION ${CMAKE_INSTALL_DATADIR}/gnome-shell/extensions)
    # The optional browser extension (ADR 0035). The user loads it in the browser.
    install(DIRECTORY ${PROJECT_SOURCE_DIR}/extensions/browser/
            DESTINATION ${CMAKE_INSTALL_DATADIR}/daylayer/browser)
endif()
# The import scan links static QML plugins; distro Qt is shared, so there is nothing to link.
set_target_properties(daylayer PROPERTIES QT_QML_MODULE_NO_IMPORT_SCAN TRUE)

install(TARGETS daylayer RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
