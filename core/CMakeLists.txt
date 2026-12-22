# SPDX-License-Identifier: GPL-3.0-or-later
# Core links Qt Core only, never Qt GUI or QML (ADR 0003).
add_library(daylayer_core STATIC
    answers/answers.cpp
    answers/answers.h
    answers/calculator.cpp
    answers/calculator.h
    answers/colors.cpp
    answers/dates.cpp
    answers/generators.cpp
    answers/money.cpp
    answers/translate.cpp
    answers/units.cpp
    calendar/ical.cpp
    calendar/ical.h
    files/file_search.cpp
    files/file_search.h
    ipc/request.cpp
    ipc/request.h
    palette/desktop_entry.cpp
    palette/desktop_entry.h
    palette/fuzzy.cpp
    palette/fuzzy.h
    palette/leftovers.cpp
    palette/leftovers.h
    palette/palette_store.cpp
    palette/palette_store.h
    palette/reminder.cpp
    palette/reminder.h
    palette/snippet.cpp
    palette/snippet.h
    palette/snippet_files.cpp
    palette/snippet_files.h
    palette/trigger.cpp
    palette/trigger.h
    text/qr_code.cpp
    text/qr_code.h
    text/text_tools.cpp
    text/text_tools.h
    window/tiling.cpp
    window/tiling.h
)
target_include_directories(daylayer_core PUBLIC ${PROJECT_SOURCE_DIR})
target_link_libraries(daylayer_core PUBLIC Qt6::Core PRIVATE daylayer_warnings)
