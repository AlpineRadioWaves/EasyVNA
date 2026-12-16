#!/bin/sh
# EasyVNA TNG: docs/HANDBUCH.md and docs/MANUAL.md -> PDF (pandoc + wkhtmltopdf)
set -e
cd "$(dirname "$0")/../docs"
V=$(sed -n 's/#define TNG_VERSION "\(.*\)"/\1/p' ../core.h)
for m in HANDBUCH MANUAL; do
  pandoc "$m.md" -s --metadata title="EasyVNA TNG $m" -c ../tools/manual.css -o "/tmp/tng_$m.html"
  sed -i 's#<header id="title-block-header">.*</header>##; /<header id="title-block-header">/,/<\/header>/d' "/tmp/tng_$m.html"
  sed -i "s#src=\"images/#src=\"$(pwd)/images/#g; s#href=\"../tools/manual.css\"#href=\"$(pwd)/../tools/manual.css\"#" "/tmp/tng_$m.html"
  wkhtmltopdf -q --enable-local-file-access -s A4 -T 14mm -B 14mm -L 12mm -R 12mm \
    "/tmp/tng_$m.html" "EasyVNA_TNG_${m}_v$V.pdf"
done
ls -la *.pdf
