#!/usr/bin/env bash
# Runs every CBMC proof listed in proofs.list; fails on the first failed proof.
set -euo pipefail
cd "$(dirname "$0")"
ROOT=../..
LOGDIR=build
mkdir -p "$LOGDIR"
FLAGS=(-I "$ROOT/driver/emsy_lcd" -I "$ROOT/user"
	--bounds-check --pointer-check --signed-overflow-check --unsigned-overflow-check
	--conversion-check --unwind 40 --unwinding-assertions)

while read -r harness func srcs; do
	case "$harness" in ''|'#'*) continue ;; esac
	src_paths=()
	for s in $srcs; do src_paths+=("$ROOT/$s"); done
	if cbmc "$harness" "${src_paths[@]}" "${FLAGS[@]}" --function "$func" >"$LOGDIR/$func.log" 2>&1; then
		echo "PROVED $func"
	else
		echo "FAILED $func"
		grep -E 'FAILURE|VERIFICATION|error' "$LOGDIR/$func.log" | head -20
		exit 1
	fi
done < proofs.list
