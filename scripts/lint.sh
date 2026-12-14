#!/usr/bin/env bash
# Static gates: shellcheck, checkpatch, cppcheck. Missing tools are an error.
set -euo pipefail
cd "$(dirname "$0")/.."
KSRC=${KSRC:-$HOME/emsy/linux}
rc=0
mapfile -t sh_files < <(git ls-files --cached --others --exclude-standard '*.sh' .githooks)
if [ "${#sh_files[@]}" -gt 0 ]; then shellcheck -x "${sh_files[@]}" || rc=1; fi
mapfile -t drv < <(ls driver/emsy_lcd/*.[ch] driver/emsy_lcd/Kconfig driver/emsy_lcd/Makefile 2>/dev/null || true)
if [ "${#drv[@]}" -gt 0 ]; then
	perl "$KSRC/scripts/checkpatch.pl" --strict --no-tree --terse --show-types \
		--ignore FILE_PATH_CHANGES -f "${drv[@]}" || rc=1
fi
mapfile -t cfiles < <(ls driver/emsy_lcd/emsy_*.c user/*.c test/unit/*.c test/prop/*.c 2>/dev/null || true)
if [ "${#cfiles[@]}" -gt 0 ]; then
	cppcheck --quiet --enable=warning,style,performance,portability --error-exitcode=1 \
		--inline-suppr --suppress=missingIncludeSystem -I driver/emsy_lcd -I user "${cfiles[@]}" || rc=1
fi
exit $rc
