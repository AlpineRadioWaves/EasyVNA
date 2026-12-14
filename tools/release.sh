#!/bin/sh
# Build EasyVNA for NanoVNA-H (STM32F072) and NanoVNA-H4 (STM32F303)
# and name the binaries with the version, e.g. release/EasyVNA_H_v0.3.0.bin
set -e
cd "$(dirname "$0")/.."
VER=$(sed -n 's/^#define EASYVNA_VERSION *"\(.*\)".*/\1/p' vna_modules/stick_ui.c)
mkdir -p release
for t in F072:H F303:H4; do
  target=${t%%:*}; name=${t##*:}
  make clean >/dev/null
  TARGET=$target make -j2 >/dev/null 2>&1 || { echo "build $name failed"; exit 1; }
  cp build/$name.bin release/EasyVNA_${name}_v$VER.bin
  echo "release/EasyVNA_${name}_v$VER.bin  $(stat -c %s build/$name.bin) bytes"
done
make clean >/dev/null
