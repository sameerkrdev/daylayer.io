#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-or-later
# Self-test for lint-commit-msg.sh. Run: scripts/test-lint-commit-msg.sh
set -uo pipefail

lint="$(dirname "$0")/lint-commit-msg.sh"
tmp=$(mktemp)
trap 'rm -f "$tmp"' EXIT
sob='Signed-off-by: Ada Lovelace <ada@example.org>'
failures=0

check() { # expected-status message
    printf '%b\n' "$2" >"$tmp"
    "$lint" "$tmp" 2>/dev/null
    local got=$?
    if [[ $got != "$1" ]]; then
        echo "FAIL (want $1, got $got): $2"
        failures=$((failures + 1))
    fi
}

check 0 "feat(cmd): add calculator parser\n\n$sob"
check 0 "fix: handle empty clipboard\n\nBody text.\n\n$sob"
check 0 "refactor(core)!: rename job states\n\n$sob"
check 0 "Revert \"feat(cmd): add calculator parser\"\n\n$sob"
check 0 "# comment\ndocs: fix typo\n\n$sob"
check 1 "feat(cmd): add calculator parser"
check 1 "Added calculator\n\n$sob"
check 1 "feature(cmd): add calculator\n\n$sob"
check 1 "feat(CMD): add calculator\n\n$sob"
check 1 "feat: add calculator.\n\n$sob"
check 1 "feat: add calculator\nno blank line\n\n$sob"
check 1 "feat: $(printf 'x%.0s' {1..70})\n\n$sob"
check 1 "fixup! feat: add calculator\n\n$sob"

((failures == 0)) && echo "lint-commit-msg: all tests passed"
exit $((failures > 0))
