#!/usr/bin/env bash
# Bug -> test rule: every commit whose subject starts with "fix" must touch
# test/ and docs/invariants.md.
# Usage: check-fix-has-test.sh <rev-range>   (e.g. origin/main..HEAD)
#        check-fix-has-test.sh --msg <commit-msg-file>   (commit-msg hook: checks staged files)
set -euo pipefail

violates() { # violates <subject> <files...>
	local subject=$1; shift
	case "$subject" in fix*) ;; *) return 1 ;; esac
	local has_test=0 has_reg=0 f
	for f in "$@"; do
		case "$f" in test/*) has_test=1 ;; docs/invariants.md) has_reg=1 ;; esac
	done
	[ "$has_test" -eq 1 ] && [ "$has_reg" -eq 1 ] && return 1
	return 0
}

if [ "${1:-}" = "--msg" ]; then
	subject=$(head -n1 "$2")
	mapfile -t files < <(git diff --cached --name-only)
	if violates "$subject" "${files[@]}"; then
		echo "commit-msg: a 'fix' commit must change test/ and docs/invariants.md" >&2
		exit 1
	fi
	exit 0
fi

range=${1:?usage: check-fix-has-test.sh <rev-range>}
bad=0
for sha in $(git rev-list "$range"); do
	subject=$(git log -1 --format=%s "$sha")
	mapfile -t files < <(git diff-tree --no-commit-id --name-only -r "$sha")
	if violates "$subject" "${files[@]}"; then
		echo "fix commit without test + invariants.md change: $sha $subject" >&2
		bad=1
	fi
done
exit $bad
