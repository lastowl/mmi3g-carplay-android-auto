#!/bin/bash
# Builds build/mmi-carplay-live for the MMI 3G+ (QNX 6.3.2, SH4). See docs/BUILDING.md for the parts you have to add.
cd "$(dirname "$0")" && mkdir -p build && docker run --rm -e SWFLAGS="$SWFLAGS" -e FFLIB=${FFLIB:-/w/third_party/ffmpeg/qnx/lib} -v ${TOOLS:-mmi-tool}:/tool -v "$PWD":/w ${EXTRA} --tmpfs /o:size=200m ${IMAGE:-mmi-ff-build} bash /w/docker/build-inside.sh && cksum build/mmi-carplay-live
