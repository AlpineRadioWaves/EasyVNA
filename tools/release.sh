#!/bin/sh
# Build EasyVNA for NanoVNA-H (STM32F072) and NanoVNA-H4 (STM32F303).
# Output: release/EasyVNA_<H|H4>_v<version>.bin, also copied to firmware/
# together with firmware/firmware.json (read by the web flasher).
set -e
cd "$(dirname "$0")/.."
VER=$(sed -n 's/^#define EASYVNA_VERSION *"\(.*\)".*/\1/p' vna_modules/stick_ui.c)
mkdir -p release firmware
for t in F072:H F303:H4; do
  target=${t%%:*}; name=${t##*:}
  make clean >/dev/null
  TARGET=$target make -j2 >/dev/null 2>&1 || { echo "build $name failed"; exit 1; }
  cp build/$name.bin release/EasyVNA_${name}_v$VER.bin
  echo "release/EasyVNA_${name}_v$VER.bin  $(stat -c %s build/$name.bin) bytes"
done
make clean >/dev/null
# firmware folder for GitHub (and the web flasher): only the current version
rm -f firmware/EasyVNA_*.bin
cp release/EasyVNA_H_v$VER.bin release/EasyVNA_H4_v$VER.bin firmware/
cat > firmware/firmware.json <<JSON
{
  "version": "$VER",
  "files": {
    "H":  {"file": "EasyVNA_H_v$VER.bin",  "cpu": "STM32F072", "flash_kb": 128, "name": "NanoVNA-H"},
    "H4": {"file": "EasyVNA_H4_v$VER.bin", "cpu": "STM32F303", "flash_kb": 256, "name": "NanoVNA-H4"}
  }
}
JSON
sed -i "s/EasyVNA_H_v[0-9.]*\.bin/EasyVNA_H_v$VER.bin/; s/EasyVNA_H4_v[0-9.]*\.bin/EasyVNA_H4_v$VER.bin/" firmware/README.md
echo "firmware/ updated to $VER"
