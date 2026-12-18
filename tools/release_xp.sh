#!/bin/sh
# Build EasyVNA XP for the NanoVNA-H (STM32F072) and NanoVNA-H4 (STM32F303).
# Output: release/EasyVNA_XP_<H|H4>_v<version>.bin
set -e
cd "$(dirname "$0")/.."
VER=$(sed -n 's/^#define XP_VERSION *"\(.*\)".*/\1/p' vna_modules/xp_ui.c)
mkdir -p release
for t in F072:H F303:H4; do
  target=${t%%:*}; name=${t##*:}
  make clean >/dev/null
  EDITION=XP TARGET=$target make -j2 >/dev/null 2>&1 || { echo "build XP_$name failed"; exit 1; }
  cp build/XP_$name.bin release/EasyVNA_XP_${name}_v$VER.bin
  B=$(arm-none-eabi-nm build/XP_$name.elf | awk '/__heap_base__/{print $1}')
  E=$(arm-none-eabi-nm build/XP_$name.elf | awk '/__heap_end__/{print $1}')
  echo "release/EasyVNA_XP_${name}_v$VER.bin  $(stat -c %s build/XP_$name.bin) bytes, free RAM $((0x$E - 0x$B)) bytes"
done
make clean >/dev/null
