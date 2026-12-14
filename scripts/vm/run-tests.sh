#!/usr/bin/env bash
# Boots the VM, runs test/vm/vm_tests.sh, passes iff every test passed and no kernel splat happened.
set -euo pipefail
# shellcheck source=scripts/vm/common.sh
. "$(dirname "$0")/common.sh"
bash "$PROJ/scripts/vm/make-dtb.sh"
bash "$PROJ/scripts/vm/build-initramfs.sh"
LOG="$OUT/qemu.log"
timeout 180 qemu-system-aarch64 "${QEMU_MACHINE[@]}" -nographic -no-reboot \
	-kernel "$OUT/Image" -initrd "$OUT/initramfs.cpio.gz" -dtb "$OUT/virt-emsy.dtb" \
	-append "console=ttyAMA0 rdinit=/init quiet" </dev/null >"$LOG" 2>&1 || true
tr -d '\r' <"$LOG" | grep -E '^(PASS|FAIL) |^    |VM TESTS|NO KERNEL SPLATS' || true
if ! grep -q 'ALL VM TESTS PASSED' "$LOG" || ! grep -q 'NO KERNEL SPLATS' "$LOG"; then
	echo "VM tests failed; full log: $LOG" >&2
	exit 1
fi
