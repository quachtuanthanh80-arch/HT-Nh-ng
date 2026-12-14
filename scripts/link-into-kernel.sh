#!/usr/bin/env bash
# Copies driver/emsy_lcd into <kdir>/drivers/misc/emsy_lcd and hooks it into
# drivers/misc/{Kconfig,Makefile}. Safe to run repeatedly.
set -euo pipefail
KDIR=${1:?usage: link-into-kernel.sh <kernel-source-dir>}
SRC="$(cd "$(dirname "$0")/.." && pwd)/driver/emsy_lcd/"
DST="$KDIR/drivers/misc/emsy_lcd/"

rsync -a --checksum --delete "$SRC" "$DST"

kconfig="$KDIR/drivers/misc/Kconfig"
if ! grep -q 'drivers/misc/emsy_lcd/Kconfig' "$kconfig"; then
	# insert before the last "endmenu"
	line=$(grep -n '^endmenu' "$kconfig" | tail -n1 | cut -d: -f1)
	sed -i "${line}i source \"drivers/misc/emsy_lcd/Kconfig\"" "$kconfig"
fi

mk="$KDIR/drivers/misc/Makefile"
if ! grep -q 'CONFIG_EMSY_LCD' "$mk"; then
	# shellcheck disable=SC2016  # literal Makefile text
	echo 'obj-$(CONFIG_EMSY_LCD)		+= emsy_lcd/' >>"$mk"
fi
