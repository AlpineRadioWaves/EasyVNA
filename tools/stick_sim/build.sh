#!/bin/sh
# Render all EasyVNA screens on the PC (no hardware needed).
# Usage: tools/stick_sim/build.sh   -> PNG/PPM files in tools/stick_sim/out_H and out_H4
set -e
cd "$(dirname "$0")"
mkdir -p fonts out_H out_H4
cp ../../fonts/Font6x10.c ../../fonts/Font7x11b.c fonts/
for t in H H4; do
  def=""; [ "$t" = H4 ] && def="-DSIM_H4"
  gcc -std=gnu11 -O1 -w $def -I. -o sim_$t sim.c fonts/Font6x10.c fonts/Font7x11b.c -lm
  (cd out_$t && ../sim_$t)
done
echo "Screens written to tools/stick_sim/out_H and tools/stick_sim/out_H4"
