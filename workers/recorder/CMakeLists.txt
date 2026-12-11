# SPDX-License-Identifier: GPL-3.0-or-later
# daylayer-recorder (ADR 0007, ADR 0011): screens, webcam and sound in, fragmented MP4 out.
find_package(PkgConfig REQUIRED)
pkg_check_modules(recorder_deps REQUIRED IMPORTED_TARGET
    libpipewire-0.3 libavcodec libavformat libavutil libswscale)

add_executable(daylayer-recorder main.cpp encoder.cpp encoder.h options.cpp options.h streams.cpp
    streams.h)
target_include_directories(daylayer-recorder PRIVATE ${PROJECT_SOURCE_DIR})
target_link_libraries(daylayer-recorder PRIVATE daylayer_warnings PkgConfig::recorder_deps)

install(TARGETS daylayer-recorder RUNTIME DESTINATION ${CMAKE_INSTALL_LIBEXECDIR}/daylayer)
