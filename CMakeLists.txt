# SPDX-License-Identifier: GPL-3.0-or-later
cmake_minimum_required(VERSION 3.28)
project(daylayer VERSION 0.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
# No C++20 modules; scanning adds GCC flags that clang-tidy rejects.
set(CMAKE_CXX_SCAN_FOR_MODULES OFF)

option(DAYLAYER_SANITIZE "Build with AddressSanitizer and UndefinedBehaviorSanitizer" OFF)

find_package(Qt6 6.10 REQUIRED COMPONENTS Core DBus Gui Network Quick Sql Test)
if(LINUX)
    # Code screenshots (CAP-027); MIT, see doc/07-tech-libraries.md.
    find_package(KF6SyntaxHighlighting REQUIRED)
endif()
# Encrypts the clipboard history (ADR 0031) and checks the store list (ADR 0010); Apache-2.0, see
# doc/07-tech-libraries.md.
find_package(OpenSSL 3.0 REQUIRED COMPONENTS Crypto)
include(GNUInstallDirs)

# Reverse-DNS of daylayer.io; the domain must be owned before the first public release.
set(DAYLAYER_APP_ID io.daylayer.Daylayer)
qt_standard_project_setup(REQUIRES 6.10)
qt_policy(SET QTP0004 NEW)

# Warnings from doc/14-engineering-standards.md, applied to our targets only.
add_library(daylayer_warnings INTERFACE)
target_compile_options(daylayer_warnings INTERFACE
    -Wall -Wextra -Wpedantic -Wshadow -Wconversion -Wsign-conversion -Werror)

if(DAYLAYER_SANITIZE)
    add_compile_options(-fsanitize=address,undefined -fno-omit-frame-pointer)
    add_link_options(-fsanitize=address,undefined)
endif()

enable_testing()

# The app finds its helper programs next to itself in the build tree.
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${PROJECT_BINARY_DIR}/bin)

add_subdirectory(core)
add_subdirectory(app)
if(LINUX)
    add_subdirectory(workers/recorder)
endif()
add_subdirectory(tests)
