#!/usr/bin/env bash
# initramfs: static aarch64 busybox, the module, the VM tests and any built tools.
set -euo pipefail
# shellcheck source=scripts/vm/common.sh
. "$(dirname "$0")/common.sh"
[ -x "$BUSYBOX" ] || { echo "missing aarch64 busybox at $BUSYBOX (run scripts/setup-wsl.sh)" >&2; exit 1; }
file "$BUSYBOX" | grep -q 'ARM aarch64' || { echo "$BUSYBOX is not an aarch64 binary" >&2; exit 1; }

R="$OUT/rootfs"
rm -rf -- "$R"
mkdir -p "$R"/bin "$R"/sbin "$R"/proc "$R"/sys "$R"/dev "$R"/tmp "$R"/tests
cp "$BUSYBOX" "$R/bin/busybox"
ln -s busybox "$R/bin/sh"
cp "$OUT/emsy_lcd.ko" "$R/emsy_lcd.ko"
cp "$PROJ/test/vm/vm_tests.sh" "$R/tests/vm_tests.sh"

# Known gpiolib splats of this kernel tree (see docs/invariants.md): every
# lockdep_assert_held() inside gpiolib.c, plus its desc_set_label RCU check.
GPIOLIB="${KSRC:-$HOME/emsy/linux}/drivers/gpio/gpiolib.c"
{
	grep -n 'lockdep_assert_held' "$GPIOLIB" | cut -d: -f1 | sed 's|^|at drivers/gpio/gpiolib.c:|; s|$| |'
	grep -n 'rcu_replace_pointer(desc->label' "$GPIOLIB" | cut -d: -f1 | sed 's|^|drivers/gpio/gpiolib.c:|; s|$| suspicious rcu_dereference_protected|'
} >"$R/tests/known_splats.txt"
if [ -d "$PROJ/user/build/aarch64" ]; then
	cp "$PROJ"/user/build/aarch64/* "$R/bin/" 2>/dev/null || true
fi

cat >"$R/init" <<'EOF'
#!/bin/sh
/bin/busybox --install -s /bin
mount -t proc proc /proc
mount -t sysfs sysfs /sys
mount -t devtmpfs devtmpfs /dev 2>/dev/null
mount -t debugfs debugfs /sys/kernel/debug
echo 4 >/proc/sys/kernel/printk 2>/dev/null
insmod /emsy_lcd.ko
sh /tests/vm_tests.sh
poweroff -f
EOF
chmod +x "$R/init"
(cd "$R" && find . | cpio -o -H newc --quiet | gzip -1) >"$OUT/initramfs.cpio.gz"
