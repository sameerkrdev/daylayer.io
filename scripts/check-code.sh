#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-or-later
# Builds with sanitizers, runs unit tests and the C++/QML linters. Used locally and in CI.
set -euo pipefail

cd "$(dirname "$0")/.."

# One check at a time, also across git worktrees: together they use up the memory, and the system
# then kills the whole terminal.
exec 9>"$(git rev-parse --git-common-dir)/check-code.lock"
flock -n 9 || { echo "waiting for another check to finish"; flock 9; }
renice -n 15 -p $$ >/dev/null

# Half the cores, so the desktop stays usable (all of them in CI), and 1.5 GB of free memory per
# job: one clang-tidy takes up to 0.9 GB.
jobs=$(nproc)
[[ -n "${CI:-}" ]] || jobs=$(((jobs + 1) / 2))
by_memory=$(awk '/^MemAvailable/ { print int($2 / 1572864) }' /proc/meminfo)
((jobs <= by_memory)) || jobs=$((by_memory > 0 ? by_memory : 1))
echo "using $jobs jobs"

# Without the files whose deletion is not committed yet.
files() {
    git ls-files --cached --others --exclude-standard -- "$@" | while read -r file; do
        [[ ! -e "$file" ]] || echo "$file"
    done
}
mapfile -t cpp_files < <(files '*.cpp' '*.h')
mapfile -t qml_files < <(files '*.qml')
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
cmake --build --preset debug --parallel "$jobs"
ctest --preset debug

echo "qmllint"
cmake --build --preset debug --parallel "$jobs" --target all_qmllint

echo "clang-tidy"
mapfile -t tidy_files < <(printf '%s\n' "${cpp_files[@]}" | grep '\.cpp$')
# One file per process, in parallel. The per-file count of suppressed system-header warnings is noise.
printf '%s\0' "${tidy_files[@]}" |
    xargs -0 -n 1 -P "$jobs" clang-tidy -p build/debug --quiet 2> >(grep -v 'warnings generated' >&2)
