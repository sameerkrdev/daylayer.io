# SPDX-License-Identifier: GPL-3.0-or-later
function(daylayer_add_test name)
    qt_add_executable(${name} unit/${name}.cpp)
    target_include_directories(${name} PRIVATE ${PROJECT_SOURCE_DIR}/app)
    target_link_libraries(${name} PRIVATE daylayer_core daylayer_warnings Qt6::Test)
    add_test(NAME ${name} COMMAND ${name})
endfunction()

daylayer_add_test(test_answers)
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
daylayer_add_test(test_leftovers)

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

    daylayer_add_test(test_emoji_uses)
    target_sources(test_emoji_uses PRIVATE ${PROJECT_SOURCE_DIR}/app/launcher/emoji_uses.cpp
        ${PROJECT_SOURCE_DIR}/app/launcher/emoji_uses.h)

    daylayer_add_test(test_markup_painter)
    target_sources(test_markup_painter PRIVATE ${PROJECT_SOURCE_DIR}/app/markup_painter.cpp)
    target_link_libraries(test_markup_painter PRIVATE Qt6::Gui)
endif()
