#!/bin/bash
# make-release.sh OUT: the download: a card without certificates, the sources of the libraries inside our programs, and checksums.
cd "$(dirname "$0")/.." || exit 1; O=$1; [ -n "$O" ] && [ ! -e "$O" ] || { echo "make-release.sh OUT (a new folder)"; exit 1; }
V=$(cat card/carplay/version.txt)
mkdir -p "$O/mmi3g-card-$V" && rmdir "$O/mmi3g-card-$V" && python3 tools/make-card.py "$O/mmi3g-card-$V" || exit 1
cp LICENSE "$O/mmi3g-card-$V/LICENSE.txt"; cp tools/LICENSE-MMI3G-Toolkit "$O/mmi3g-card-$V/LICENSE-MMI3G-Toolkit.txt"; cp docs/LICENCES.md "$O/mmi3g-card-$V/LICENCES.txt"
# nobody's certificate, nothing made from Audi's files
bad=$(cd "$O" && find . -type f \( -name '*.pk8' -o -name '*.p7b' -o -name '*.pem' -o -name '*.plist' -o -name '*.jar' -o -name 'pss.cfg' -o -name 'libbss*' -o -name 'vdev-*' -o -name 'adbkey*' -o -name '.DS_Store' \))
[ -z "$bad" ] || { echo "must not be in a download: $bad"; exit 1; }
# the same as one signed file, for "Look for an update now" on the settings page. UPDATE_KEY: the signing key, on the maintainer's computer only
if [ -n "$UPDATE_KEY" ]; then
  M=src/port/native/vendor/monocypher; [ -x build/sign ] || cc -O2 -I$M -o build/sign tools/update/sign.c $M/monocypher.c $M/monocypher-ed25519.c || exit 1
  python3 tools/make-update.py "$O/mmi3g-card-$V" "$UPDATE_KEY" "$O/mmi3g-update.bin" || exit 1
else echo "no UPDATE_KEY: without mmi3g-update.bin"; fi
(cd "$O" && zip -q -r -X "mmi3g-card-$V.zip" "mmi3g-card-$V") && rm -r "${O:?}/mmi3g-card-$V"
cp third_party/ffmpeg/ffmpeg-7.1.tar.xz third_party/opus/opus-1.5.2.tar.gz third_party/openssl/openssl-3.5.10.tar.gz "$O/" || exit 1
(cd "$O" && shasum -a 256 * > SHA256SUMS.txt && cat SHA256SUMS.txt)
