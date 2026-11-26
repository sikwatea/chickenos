#!/usr/bin/env bash
set -euo pipefail

BOOT="build/boot.bin"
KERN="build/kernel.bin"
OUT="build/chickenos.img"

TOTAL_SECTORS=2880
dd if=/dev/zero of="$OUT" bs=512 count="$TOTAL_SECTORS" status=none
dd if="$BOOT" of="$OUT" conv=notrunc seek=0 status=none
dd if="$KERN" of="$OUT" conv=notrunc seek=1 status=none

echo "Built $OUT ($(wc -c < "$OUT") bytes)"
