#!/usr/bin/env bash
set -euo pipefail

IMG="${1:-build/chickenos.img}"
qemu-system-i386 -drive file="$IMG",format=raw,if=floppy -vga std
