# SPDX-License-Identifier: GPL-3.0-or-later
function(daylayer_add_test name)
    qt_add_executable(${name} unit/${name}.cpp)
    target_include_directories(${name} PRIVATE ${PROJECT_SOURCE_DIR}/app)
    target_link_libraries(${name} PRIVATE daylayer_core daylayer_warnings Qt6::Test)
    add_test(NAME ${name} COMMAND ${name})
    # Not on the user's screen, nor with the leaks of its desktop's theme.
    set_tests_properties(${name} PROPERTIES ENVIRONMENT QT_QPA_PLATFORM=offscreen)
endfunction()

daylayer_add_test(test_ai)
daylayer_add_test(test_ai_chats)
daylayer_add_test(test_ai_tools)
daylayer_add_test(test_ai_sign_in)
daylayer_add_test(test_answers)
daylayer_add_test(test_backup)
daylayer_add_test(test_browser)
target_compile_definitions(test_browser PRIVATE
    DAYLAYER_BROWSER_EXTENSION="${PROJECT_SOURCE_DIR}/extensions/browser")
daylayer_add_test(test_calendar)
daylayer_add_test(test_file_search)
daylayer_add_test(test_palette_core)
daylayer_add_test(test_text)
daylayer_add_test(test_request)
daylayer_add_test(test_bench_stats)
daylayer_add_test(test_crop)
daylayer_add_test(test_frame)
daylayer_add_test(test_recording)
daylayer_add_test(test_scroll_stitcher)
daylayer_add_test(test_tiling)
daylayer_add_test(test_zones)
daylayer_add_test(test_leftovers)
daylayer_add_test(test_media)
daylayer_add_test(test_monitor)
daylayer_add_test(test_layout)
daylayer_add_test(test_focus)
daylayer_add_test(test_desktop)
daylayer_add_test(test_dev)
daylayer_add_test(test_look)
daylayer_add_test(test_theme)
target_link_libraries(test_theme PRIVATE Qt6::Qml) # Reads the built-in themes from their QML file.
target_compile_definitions(test_theme PRIVATE
    DAYLAYER_THEMES="${PROJECT_SOURCE_DIR}/app/qml/ThemeCatalog.qml"
    DAYLAYER_TOKENS="${PROJECT_SOURCE_DIR}/ui/tokens/Tokens.qml")
daylayer_add_test(test_shortcuts)
target_compile_definitions(test_shortcuts PRIVATE
    DAYLAYER_CATALOG="${PROJECT_SOURCE_DIR}/app/qml/settings/ExtensionCatalog.qml")
daylayer_add_test(test_settings_ui)
target_compile_definitions(test_settings_ui PRIVATE DAYLAYER_QML="${PROJECT_SOURCE_DIR}/app/qml")
daylayer_add_test(test_notes)
daylayer_add_test(test_note_editing)
daylayer_add_test(test_note_files)
daylayer_add_test(test_sealed)
daylayer_add_test(test_site_rules)
daylayer_add_test(test_local_tools)
daylayer_add_test(test_quiet)
daylayer_add_test(test_extensions)
target_link_libraries(test_extensions PRIVATE OpenSSL::Crypto) # Makes a key, to sign with.

if(LINUX)
    daylayer_add_test(test_portal)
    target_sources(test_portal PRIVATE ${PROJECT_SOURCE_DIR}/platform/linux/portal.cpp)
    target_link_libraries(test_portal PRIVATE Qt6::DBus)

    daylayer_add_test(test_file_index)
    target_sources(test_file_index PRIVATE ${PROJECT_SOURCE_DIR}/app/launcher/file_index.cpp
        ${PROJECT_SOURCE_DIR}/app/launcher/file_index.h)

    daylayer_add_test(test_clipboard_history)
    target_sources(test_clipboard_history PRIVATE
        ${PROJECT_SOURCE_DIR}/app/launcher/clipboard_history.cpp
        ${PROJECT_SOURCE_DIR}/app/launcher/clipboard_history.h)
    target_link_libraries(test_clipboard_history PRIVATE Qt6::Gui)

    daylayer_add_test(test_recent_things)
    target_sources(test_recent_things PRIVATE ${PROJECT_SOURCE_DIR}/app/recent_things.cpp
        ${PROJECT_SOURCE_DIR}/app/recent_things.h ${PROJECT_SOURCE_DIR}/app/media/clip_previews.cpp
        ${PROJECT_SOURCE_DIR}/app/media/clip_previews.h
        ${PROJECT_SOURCE_DIR}/app/launcher/clipboard_history.cpp
        ${PROJECT_SOURCE_DIR}/app/launcher/clipboard_history.h
        ${PROJECT_SOURCE_DIR}/app/program_job.cpp ${PROJECT_SOURCE_DIR}/app/program_job.h)
    target_link_libraries(test_recent_things PRIVATE Qt6::Quick)

    daylayer_add_test(test_tray_icon)
    target_sources(test_tray_icon PRIVATE ${PROJECT_SOURCE_DIR}/app/tray_icon.cpp
        ${PROJECT_SOURCE_DIR}/app/tray_icon.h)
    target_link_libraries(test_tray_icon PRIVATE Qt6::DBus)
    target_compile_definitions(test_tray_icon PRIVATE DAYLAYER_APP_ID="io.daylayer.Daylayer")

    daylayer_add_test(test_encryption)
    target_sources(test_encryption PRIVATE ${PROJECT_SOURCE_DIR}/app/encryption.cpp)

    daylayer_add_test(test_calculator_history)
    target_sources(test_calculator_history
        PRIVATE ${PROJECT_SOURCE_DIR}/app/launcher/calculator_history.cpp
                ${PROJECT_SOURCE_DIR}/app/launcher/calculator_history.h)

    daylayer_add_test(test_emoji_uses)
    target_sources(test_emoji_uses PRIVATE ${PROJECT_SOURCE_DIR}/app/launcher/emoji_uses.cpp
        ${PROJECT_SOURCE_DIR}/app/launcher/emoji_uses.h)

    daylayer_add_test(test_ai_network)
    target_sources(test_ai_network PRIVATE ${PROJECT_SOURCE_DIR}/app/ai/answer.cpp
        ${PROJECT_SOURCE_DIR}/app/ai/answer.h ${PROJECT_SOURCE_DIR}/app/ai/answer_html.cpp
        ${PROJECT_SOURCE_DIR}/app/ai/secrets.cpp)
    target_link_libraries(test_ai_network PRIVATE Qt6::DBus Qt6::Gui Qt6::Network)

    daylayer_add_test(test_ai_tool_talks)
    target_sources(test_ai_tool_talks PRIVATE ${PROJECT_SOURCE_DIR}/app/ai/answer.cpp
        ${PROJECT_SOURCE_DIR}/app/ai/answer.h ${PROJECT_SOURCE_DIR}/app/ai/secrets.cpp
        ${PROJECT_SOURCE_DIR}/app/ai/tools/mcp_connection.cpp
        ${PROJECT_SOURCE_DIR}/app/ai/tools/mcp_connection.h)
    target_link_libraries(test_ai_tool_talks PRIVATE Qt6::DBus Qt6::Gui Qt6::Network)

    # With shell scripts as extensions, without the sandbox.
    daylayer_add_test(test_extension_process)
    target_sources(test_extension_process PRIVATE
        ${PROJECT_SOURCE_DIR}/app/extensions/extension_process.cpp
        ${PROJECT_SOURCE_DIR}/app/extensions/extension_process.h
        ${PROJECT_SOURCE_DIR}/app/extensions/sandbox.cpp)

    daylayer_add_test(test_markup_painter)
    target_sources(test_markup_painter PRIVATE ${PROJECT_SOURCE_DIR}/app/markup_painter.cpp)
    target_link_libraries(test_markup_painter PRIVATE Qt6::Gui)

    daylayer_add_test(test_picture_edit)
    target_sources(test_picture_edit PRIVATE ${PROJECT_SOURCE_DIR}/app/picture_edit.cpp)
    target_link_libraries(test_picture_edit PRIVATE Qt6::Gui)

    daylayer_add_test(test_data_client)
target_sources(test_data_client PRIVATE ${PROJECT_SOURCE_DIR}/app/dev/data_client.cpp
    ${PROJECT_SOURCE_DIR}/app/dev/data_client.h ${PROJECT_SOURCE_DIR}/app/dev/table_rows.cpp
    ${PROJECT_SOURCE_DIR}/app/dev/table_rows.h ${PROJECT_SOURCE_DIR}/app/program_job.cpp)
target_link_libraries(test_data_client PRIVATE Qt6::Network Qt6::Qml Qt6::Sql)
daylayer_add_test(test_pictures)
    target_sources(test_pictures PRIVATE ${PROJECT_SOURCE_DIR}/app/media/pictures.cpp)
    target_link_libraries(test_pictures PRIVATE Qt6::Gui)

    # With stubs in place of Tesseract, zbarimg, pw-record and Whisper.
    daylayer_add_test(test_picture_reader)
    target_sources(test_picture_reader PRIVATE ${PROJECT_SOURCE_DIR}/app/program_job.cpp
        ${PROJECT_SOURCE_DIR}/app/vision/picture_reader.cpp
        ${PROJECT_SOURCE_DIR}/app/vision/text_index.cpp
        ${PROJECT_SOURCE_DIR}/app/vision/text_index.h)
    target_link_libraries(test_picture_reader PRIVATE Qt6::Gui)

    daylayer_add_test(test_dictation)
    target_sources(test_dictation PRIVATE ${PROJECT_SOURCE_DIR}/app/program_job.cpp
        ${PROJECT_SOURCE_DIR}/app/dictation/dictation.cpp
        ${PROJECT_SOURCE_DIR}/app/dictation/dictation.h
        ${PROJECT_SOURCE_DIR}/app/dictation/dictation_history.cpp
        ${PROJECT_SOURCE_DIR}/app/speech_models.cpp
        ${PROJECT_SOURCE_DIR}/app/speech_models.h
        ${PROJECT_SOURCE_DIR}/platform/linux/portal.cpp)
    target_link_libraries(test_dictation PRIVATE Qt6::DBus Qt6::Network Qt6::Qml)
endif()
