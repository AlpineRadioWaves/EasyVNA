#!/bin/sh
# Build EasyVNA XP for the NanoVNA-H (STM32F072).
# Output: release/EasyVNA_XP_H_v<version>.bin  (not copied to firmware/: XP is in test)
set -e
cd "$(dirname "$0")/.."
VER=$(sed -n 's/^#define XP_VERSION *"\(.*\)".*/\1/p' vna_modules/xp_ui.c)
mkdir -p release
make clean >/dev/null
EDITION=XP TARGET=F072 make -j2 >/dev/null 2>&1 || { echo "build XP_H failed"; exit 1; }
cp build/XP_H.bin release/EasyVNA_XP_H_v$VER.bin
echo "release/EasyVNA_XP_H_v$VER.bin  $(stat -c %s build/XP_H.bin) bytes"
B=$(arm-none-eabi-nm build/XP_H.elf | awk '/__heap_base__/{print $1}')
E=$(arm-none-eabi-nm build/XP_H.elf | awk '/__heap_end__/{print $1}')
echo "free RAM: $((0x$E - 0x$B)) bytes"   # NanoVNA-H: keep above 0
make clean >/dev/null
