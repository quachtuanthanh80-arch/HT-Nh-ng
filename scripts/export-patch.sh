#!/usr/bin/env bash
# Writes the in-tree integration (driver + drivers/misc Kconfig/Makefile hooks) as a
# patch against the Raspberry Pi kernel, for the report and for anyone rebuilding by hand.
set -euo pipefail
PROJ="$(cd "$(dirname "$0")/.." && pwd)"
KSRC=${KSRC:-$HOME/emsy/linux}
bash "$PROJ/scripts/link-into-kernel.sh" "$KSRC"
mkdir -p "$PROJ/patches"
git -C "$KSRC" add -N drivers/misc/emsy_lcd
git -C "$KSRC" diff --stat -- drivers/misc
git -C "$KSRC" diff -- drivers/misc >"$PROJ/patches/0001-misc-add-emsy_lcd-driver.patch"
