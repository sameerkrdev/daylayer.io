#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-or-later
# Checks one commit message file: Conventional Commits header and DCO sign-off.
# Used by .githooks/commit-msg and CI. Usage: lint-commit-msg.sh <message-file>
set -euo pipefail

msg_file=${1:?usage: lint-commit-msg.sh <message-file>}
# Drop git comment lines and trailing blank lines, as git itself does.
msg=$(grep -v '^#' "$msg_file" || true)
header=$(printf '%s\n' "$msg" | head -n 1)
second=$(printf '%s\n' "$msg" | sed -n 2p)
errors=()

types='feat|fix|docs|style|refactor|perf|test|build|ci|chore|revert'
if [[ $header =~ ^Revert\ \" ]]; then
    : # git revert's generated header is allowed
elif ! [[ $header =~ ^($types)(\([a-z0-9-]+\))?!?:\ [^[:space:]] ]]; then
    errors+=("header must be '<type>(<scope>): <subject>', type one of: ${types//|/, }")
fi
((${#header} <= 72)) || errors+=("header is ${#header} characters; the limit is 72")
[[ $header != *. ]] || errors+=("header must not end with a period")
[[ -z $second ]] || errors+=("second line must be blank")
grep -Eq '^Signed-off-by: .+ <.+@.+>$' <<<"$msg" ||
    errors+=("missing 'Signed-off-by: Name <email>' line; commit with 'git commit -s'")

if ((${#errors[@]})); then
    printf 'commit message rejected:\n' >&2
    printf '  - %s\n' "${errors[@]}" >&2
    printf 'header was: %s\nsee CONTRIBUTING.md#commit-messages\n' "$header" >&2
    exit 1
fi
