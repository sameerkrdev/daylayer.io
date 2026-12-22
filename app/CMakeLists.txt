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
set_source_files_properties(qml/Preferences.qml
    qml/settings/ExtensionCatalog.qml
    qml/markup/MarkupTools.qml qml/studio/FrameStyle.qml
    PROPERTIES QT_QML_SINGLETON_TYPE TRUE)

# QML folders (see app/qml/README.md): controls/ holds the shared building blocks, markup/ the
# markup editor shared by screenshots and recording, and one folder per window.
set(shared_qml
    qml/Preferences.qml
    qml/controls/Card.qml
    qml/controls/Divider.qml
    qml/controls/FooterAction.qml
    qml/controls/Icon.qml
    qml/controls/IconTile.qml
    qml/controls/IconButton.qml
    qml/controls/KeyCombo.qml
    qml/controls/KeyField.qml
    qml/controls/Logo.qml
    qml/controls/Panel.qml
    qml/controls/Pill.qml
    qml/controls/ResizeHandles.qml
    qml/controls/SectionHeader.qml
    qml/controls/Segmented.qml
    qml/controls/SettingRow.qml
    qml/controls/Slider.qml
    qml/controls/Stepper.qml
    qml/controls/Strip.qml
    qml/controls/TextArea.qml
    qml/controls/TextButton.qml
    qml/controls/ToolOption.qml
    qml/controls/Toggle.qml
    qml/palette/Palette.qml
    qml/palette/PaletteActions.qml
    qml/palette/PaletteIcon.qml
    qml/palette/PalettePreview.qml
)

if(LINUX)
    # Daylayer's own capture UI (ADR 0007) and the settings window; their portal backends are
    # Linux-only for now.
    set(capture_qml
        qml/capture/CaptureOverlay.qml
        qml/capture/LayerList.qml
        qml/capture/LayerPicture.qml
        qml/capture/RecordingBar.qml
        qml/capture/RecordingSetup.qml
        qml/capture/RecordingSources.qml
        qml/capture/ScrollingBar.qml
        qml/capture/SizeEditor.qml
        qml/capture/SoundOptions.qml
        qml/capture/VideoOptions.qml
        qml/capture/WebcamBubble.qml
        qml/capture/WebcamOptions.qml
        qml/markup/MarkupCanvas.qml
        qml/markup/MarkupToolbar.qml
        qml/markup/MarkupTools.qml
        qml/markup/StyleBar.qml
        qml/picker/PickerWindow.qml
        qml/settings/AiSettings.qml
        qml/settings/CalculatorSettings.qml
        qml/settings/ClipboardSettings.qml
        qml/settings/CommandTable.qml
        qml/settings/ExtensionCatalog.qml
        qml/settings/FeaturePage.qml
        qml/settings/FeatureUses.qml
        qml/settings/FilesSettings.qml
        qml/settings/FocusSettings.qml
        qml/settings/FolderRow.qml
        qml/settings/GeneralPage.qml
        qml/settings/GuidePage.qml
        qml/settings/HomePage.qml
        qml/settings/NavItem.qml
        qml/settings/RecordingPage.qml
        qml/settings/ScreenshotPage.qml
        qml/settings/SettingsWindow.qml
        qml/settings/ShortcutCard.qml
        qml/settings/ShortcutsPage.qml
        qml/settings/SitesCard.qml
        qml/settings/WebSettings.qml
        qml/settings/WelcomeTour.qml
        qml/settings/WindowsSettings.qml
        qml/studio/FrameSettings.qml
        qml/studio/FrameStyle.qml
        qml/studio/StudioWindow.qml
    )
    set(capture_sources capture_controller.cpp capture_controller.h code_image.cpp code_image.h
        launcher/apps.cpp launcher/clipboard_history.cpp launcher/clipboard_history.h launcher/companion.cpp launcher/companion.h launcher/computer.cpp
        launcher/currency.cpp launcher/currency.h launcher/devices.cpp
        launcher/emoji_uses.cpp launcher/emoji_uses.h
        launcher/file_index.cpp launcher/file_index.h launcher/files.cpp
        launcher/icon_provider.h
        launcher/launch.cpp launcher/launch.h launcher/launcher.cpp launcher/launcher.h
        launcher/launcher_pages.cpp launcher/launcher_tools.cpp launcher/snippets.cpp
        launcher/lookup.cpp launcher/lookup.h
        launcher/lists.cpp launcher/palette_item.h
        launcher/preview.cpp launcher/preview.h
        launcher/program_search.cpp launcher/program_search.h launcher/reminders.cpp launcher/reminders.h
        launcher/sources.h launcher/system_commands.cpp
        launcher/text_page.cpp launcher/text_page.h launcher/web.cpp launcher/web.h
        markup_painter.cpp
        markup_painter.h output_files.h preferences.h helper_path.h recording_devices.cpp
        recording_devices.h recording_toolbar.cpp recording_toolbar.h scroll_capture.cpp scroll_capture.h
        picker.cpp picker.h settings_window.cpp settings_window.h studio.cpp studio.h)
endif()

qt_add_qml_module(daylayer
    URI Daylayer
    QML_FILES ${shared_qml} ${tokens_qml} ${capture_qml}
    SOURCES palette_model.cpp palette_model.h ${capture_sources}
)

target_include_directories(daylayer PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
# Emoji names and search words from Unicode; see data/emoji/LICENSE.Unicode.
qt_add_resources(daylayer emoji PREFIX /daylayer BASE ${PROJECT_SOURCE_DIR}/data/emoji
    FILES ${PROJECT_SOURCE_DIR}/data/emoji/emoji.tsv)
# Sites to search with "!": what is typed, the name and the address.
qt_add_resources(daylayer sites PREFIX /daylayer BASE ${PROJECT_SOURCE_DIR}/data/sites
    FILES ${PROJECT_SOURCE_DIR}/data/sites/sites.tsv)

# Pictures on the extensions' detail pages: the user guide's own screenshots.
qt_add_resources(daylayer extension_pictures PREFIX /daylayer/extensions
    BASE ${PROJECT_SOURCE_DIR}/site/.gitbook/assets
    FILES ${PROJECT_SOURCE_DIR}/site/.gitbook/assets/palette-answer.png
          ${PROJECT_SOURCE_DIR}/site/.gitbook/assets/palette-emoji.png
          ${PROJECT_SOURCE_DIR}/site/.gitbook/assets/palette-sites.png
          ${PROJECT_SOURCE_DIR}/site/.gitbook/assets/palette-text.png)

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
    target_link_libraries(daylayer PRIVATE Qt6::DBus KF6::SyntaxHighlighting)

    # GNOME's portals only accept an app ID with an installed .desktop file.
    configure_file(${PROJECT_SOURCE_DIR}/data/io.daylayer.Daylayer.desktop.in
                   ${DAYLAYER_APP_ID}.desktop @ONLY)
    install(FILES ${CMAKE_CURRENT_BINARY_DIR}/${DAYLAYER_APP_ID}.desktop
            DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)
    install(FILES ${PROJECT_SOURCE_DIR}/data/icons/${DAYLAYER_APP_ID}.svg
            DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/scalable/apps)
    # The optional companion (ADR 0004). Off until the user turns it on.
    install(DIRECTORY ${PROJECT_SOURCE_DIR}/extensions/gnome-shell/
            DESTINATION ${CMAKE_INSTALL_DATADIR}/gnome-shell/extensions)
endif()
# The import scan links static QML plugins; distro Qt is shared, so there is nothing to link.
set_target_properties(daylayer PROPERTIES QT_QML_MODULE_NO_IMPORT_SCAN TRUE)

install(TARGETS daylayer RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
