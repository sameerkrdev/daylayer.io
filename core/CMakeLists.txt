# SPDX-License-Identifier: GPL-3.0-or-later
# Core links Qt Core only, never Qt GUI or QML (ADR 0003).
add_library(daylayer_core STATIC
    commands/command_registry.cpp
    commands/command_registry.h
    ipc/request.cpp
    ipc/request.h
)
target_include_directories(daylayer_core PUBLIC ${PROJECT_SOURCE_DIR})
target_link_libraries(daylayer_core PUBLIC Qt6::Core PRIVATE daylayer_warnings)
