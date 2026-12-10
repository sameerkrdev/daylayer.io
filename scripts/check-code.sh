#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-or-later
# Builds with sanitizers, runs unit tests and the C++/QML linters. Used locally and in CI.
set -euo pipefail

cd "$(dirname "$0")/.."

mapfile -t cpp_files < <(git ls-files --cached --others --exclude-standard -- '*.cpp' '*.h')
mapfile -t qml_files < <(git ls-files --cached --others --exclude-standard -- '*.qml')
qt_bin="$(qtpaths6 --query QT_HOST_BINS 2>/dev/null || echo /usr/lib/qt6/bin)"

echo "clang-format"
clang-format --dry-run --Werror "${cpp_files[@]}"

echo "qmlformat"
for file in "${qml_files[@]}"; do
    if ! "$qt_bin/qmlformat" "$file" | diff -u "$file" -; then
        echo "qmlformat: $file is not formatted" >&2
        exit 1
    fi
done

echo "build and test (debug, sanitizers)"
cmake --preset debug
cmake --build --preset debug
ctest --preset debug

echo "qmllint"
cmake --build --preset debug --target all_qmllint

echo "clang-tidy"
mapfile -t tidy_files < <(printf '%s\n' "${cpp_files[@]}" | grep '\.cpp$')
# One file per process, in parallel. The per-file count of suppressed system-header warnings is noise.
printf '%s\0' "${tidy_files[@]}" |
    xargs -0 -n 1 -P "$(nproc)" clang-tidy -p build/debug --quiet 2> >(grep -v 'warnings generated' >&2)
