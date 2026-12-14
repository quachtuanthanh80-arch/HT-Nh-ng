#!/usr/bin/env bash
# Tests for scripts/ci/check-fix-has-test.sh (bug -> test rule).
set -u
SCRIPT="$(cd "$(dirname "$0")/../.." && pwd)/scripts/ci/check-fix-has-test.sh"
fail=0
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
cd "$tmp" || exit 1
git init -q -b main .
git config user.email t@t
git config user.name t
git config core.autocrlf false
mkdir -p test docs
echo a > base.c && git add . && git commit -qm "init"
base=$(git rev-parse HEAD)

expect() { # expect <exit> <desc> <range>
	bash "$SCRIPT" "$3" >/dev/null 2>&1
	local got=$?
	if [ "$got" -eq "$1" ]; then echo "PASS $2"; else echo "FAIL $2 (exit $got, want $1)"; fail=1; fi
}

echo b > src.c && git add . && git commit -qm "fix: x"
expect 1 fix_without_test "$base..HEAD"
b2=$(git rev-parse HEAD)
echo t > test/a.c && echo r > docs/invariants.md && git add . && git commit -qm "fix: y"
expect 0 fix_with_test_and_registry "$b2..HEAD"
b3=$(git rev-parse HEAD)
echo t2 > test/b.c && git add . && git commit -qm "fix: z"
expect 1 fix_with_test_without_registry "$b3..HEAD"
b4=$(git rev-parse HEAD)
echo c > src2.c && git add . && git commit -qm "feat: z"
expect 0 feature_without_test "$b4..HEAD"
exit $fail
