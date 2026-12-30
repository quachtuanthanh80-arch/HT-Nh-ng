#!/usr/bin/env bash
# Tests the number crunching of scripts/plot_measurements.py.
set -u
out=$(python3 -B "$(dirname "$0")/plot_test.py" 2>&1) && echo "PASS plot_measurements ($(grep -o 'Ran [0-9]* tests' <<<"$out"))" && exit 0
echo "FAIL plot_measurements"
echo "$out"
exit 1
