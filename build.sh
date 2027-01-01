#!/bin/bash
# Builds build/mmi-carplay-live and the small helper programs for the MMI 3G+ (QNX 6.3.2, SH4). See docs/BUILDING.md for the parts you have to add.
cd "$(dirname "$0")" && mkdir -p build/tools || exit 1
run() { docker run --rm --network none -e SWFLAGS="$SWFLAGS" -e FFLIB=${FFLIB:-/w/third_party/ffmpeg/qnx/lib} -v ${TOOLS:-mmi-tool}:/tool -v "$PWD":/w ${EXTRA} "$@"; }
# FFmpeg and Opus stay in their own volume, so this is slow only once
[ -f build/sound_codec.o ] || run -v ${SOUND:-mmi-sound}:/o ${IMAGE:-mmi-ff-build} bash /w/docker/build-sound.sh || exit 1
run --tmpfs /o:size=200m ${IMAGE:-mmi-ff-build} bash /w/docker/build-inside.sh
run --tmpfs /o:size=50m ${IMAGE:-mmi-ff-build} bash /w/docker/build-tools.sh
[ -f build/libmmi-tlscrypto.so ] || run -v ${SSLVOL:-mmi-openssl}:/o ${IMAGE:-mmi-ff-build} bash /w/docker/build-openssl.sh || exit 1
cksum build/mmi-carplay-live
