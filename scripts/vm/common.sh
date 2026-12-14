#!/usr/bin/env bash
# Shared QEMU machine settings: the dumped DTB is only valid for exactly these.
# shellcheck disable=SC2034  # variables are used by the scripts that source this file
PROJ="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
OUT="$PROJ/out/vm"
QEMU_MACHINE=(-M virt -cpu cortex-a57 -m 1024 -smp 2)
BUSYBOX=${BUSYBOX:-$HOME/emsy/busybox/busybox}
