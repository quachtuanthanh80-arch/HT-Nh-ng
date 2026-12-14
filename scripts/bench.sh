#!/usr/bin/env bash
# Measures the feedback loops against the budgets in the plan and appends rows to docs/perf.md.
#   bench.sh          fast gates + driver-only VM loop
#   bench.sh --cold   also a from-scratch VM kernel build (fresh build dir, warm ccache)
set -uo pipefail
PROJ="$(cd "$(dirname "$0")/.." && pwd)"
cd "$PROJ" || exit 1
PERF=docs/perf.md
over=0

measure() { # measure <label> <budget-seconds> <command...>
	local label=$1 budget=$2 start secs ok
	shift 2
	start=$(date +%s)
	if "$@" >/dev/null 2>&1; then ok=yes; else ok="FAILED"; fi
	secs=$(($(date +%s) - start))
	if [ "$ok" = yes ] && [ "$secs" -gt "$budget" ]; then ok="over budget"; fi
	[ "$ok" = yes ] || over=1
	printf '| %s | %s | %d | %d | %s |\n' "$(date +%F)" "$label" "$secs" "$budget" "$ok" | tee -a "$PERF"
}

measure 'make fast (lint, unit, property, proofs, coverage)' 60 make -s fast
touch driver/emsy_lcd/core.c
measure 'driver-only change -> module rebuild + VM boot + all VM tests' 60 make -s vm-test
if [ "${1:-}" = "--cold" ]; then
	export EMSY_BUILD_ROOT
	EMSY_BUILD_ROOT=$(mktemp -d "$HOME/emsy/bench-build.XXXXXX")
	measure 'VM kernel from scratch (fresh build dir, ccache warm)' 180 bash scripts/build-kernel.sh vm
	echo "bench build dir left at $EMSY_BUILD_ROOT (delete it by hand)"
fi
exit $over
