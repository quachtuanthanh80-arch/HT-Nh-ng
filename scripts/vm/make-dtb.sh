#!/usr/bin/env bash
# QEMU virt DTB + a gpio-sim bank wired to an "hcmute,emsy-lcd" node.
# bank0 lines: 0 RS, 1 E, 2..5 D4..D7, 8..11 buttons UP/DOWN/OK/BACK.
set -euo pipefail
# shellcheck source=scripts/vm/common.sh
. "$(dirname "$0")/common.sh"
mkdir -p "$OUT"
qemu-system-aarch64 "${QEMU_MACHINE[@]}" -machine dumpdtb="$OUT/virt.dtb" -nographic >/dev/null
dtc -q -I dtb -O dts -o "$OUT/virt.dts" "$OUT/virt.dtb"
# flags: 0 = active high, 17 = GPIO_ACTIVE_LOW (1) | GPIO_PULL_UP (16)
cat >>"$OUT/virt.dts" <<'EOF'

/ {
	gpio-sim {
		compatible = "gpio-simulator";

		bank0: bank0 {
			gpio-controller;
			#gpio-cells = <2>;
			ngpios = <16>;
		};
	};

	emsy-lcd {
		compatible = "hcmute,emsy-lcd";
		rs-gpios = <&bank0 0 0>;
		enable-gpios = <&bank0 1 0>;
		data-gpios = <&bank0 2 0>, <&bank0 3 0>, <&bank0 4 0>, <&bank0 5 0>;
		button-gpios = <&bank0 8 17>, <&bank0 9 17>, <&bank0 10 17>, <&bank0 11 17>;
	};
};
EOF
dtc -q -I dts -O dtb -o "$OUT/virt-emsy.dtb" "$OUT/virt.dts"
