# Wireless sound for the MMI: FFmpeg's whole-number AAC decoder and Opus, sealed into build/sound_codec.o. Only mmi_snd_* and mmi_voice_* show.
# Run by build.sh. Needs third_party/ffmpeg/ffmpeg-7.1.tar.xz and third_party/opus/opus-1.5.2.tar.gz (the original releases).
set -u
. /w/docker/tools.sh
D=/o/sound; mkdir -p $D; cd $D; printf '#!/bin/sh\nexec sh %s/sdk/shle-nto-gcc "$@"\n' $B > $D/qcc; chmod +x $D/qcc
[ -d ffmpeg-7.1 ] || tar xf /w/third_party/ffmpeg/ffmpeg-7.1.tar.xz; cd ffmpeg-7.1; O="-O2 -m4 -matomic-model=none"; X="-isystem /w/docker/compat -include /w/docker/compat/mmi_compat.h"
if [ ! -f config.h ]; then
  # leave out the transforms above 8192 points (17 MB of tables); sound needs 2048 at most
  f=libavutil/tx_template.c; big='(16384|32768|65536|131072|262144|524288|1048576|2097152)'
  sed -i -E "/^ *SR_TABLE\($big\)/d; /^DECL_SR_CODELET\($big,/d; /ff_tx_fft${big}_ns_def/d" $f
  ./configure --enable-cross-compile --arch=sh4 --target-os=qnx --cc=$D/qcc --ld=$D/qcc --host-cc=/usr/bin/gcc --ar=sh4-linux-gnu-ar --ranlib=sh4-linux-gnu-ranlib --nm=sh4-linux-gnu-nm --strip=sh4-linux-gnu-strip \
    --disable-everything --disable-autodetect --disable-asm --disable-doc --disable-network --disable-pthreads --disable-programs --disable-debug \
    --disable-avformat --disable-avdevice --disable-avfilter --disable-swscale --enable-decoder=aac_fixed --optflags="$O" --extra-cflags="$O $X" --prefix=$D/inst > $D/conf.log 2>&1 || { echo CONFIGURE_FAILED; tail -20 ffbuild/config.log; exit 1; }
fi
make -k -j5 > $D/make.log 2>&1 && make install > $D/inst.log 2>&1 || { echo FFMPEG_FAILED; grep -E "error|undefined" $D/make.log | sort -u | head; exit 1; }
cd $D; [ -d opus-1.5.2 ] || tar xf /w/third_party/opus/opus-1.5.2.tar.gz; cd opus-1.5.2; mkdir -p $D/ob
S=$(sed -n '/^OPUS_SOURCES *=/,/[^\\]$/p' opus_sources.mk; sed -n '/^CELT_SOURCES *=/,/[^\\]$/p' celt_sources.mk; sed -n '/^SILK_SOURCES *=/,/[^\\]$/p;/^SILK_SOURCES_FIXED *=/,/[^\\]$/p' silk_sources.mk)
one() { sh /w/third_party/sdk-build/sdk/shle-nto-gcc -c -O2 -std=gnu99 -w -DOPUS_BUILD -DFIXED_POINT -DDISABLE_FLOAT_API -DUSE_ALLOCA -DHAVE_ALLOCA_H=0 -DPACKAGE_VERSION=\"1.5.2\" -isystem /w/docker/compat -include /w/docker/compat/mmi_compat.h -Iinclude -Icelt -Isilk -Isilk/fixed -I. $1 -o /o/sound/ob/$(echo $1 | tr / _).o 2> /dev/null || echo "FAIL $1"; }; export -f one
echo "$S" | tr ' \\' '\n\n' | grep '\.c$' | sort -u | xargs -P 6 -I{} bash -c 'one {}'
$D/qcc -c $O -std=gnu99 -Wall -Wno-misleading-indentation $X -I$D/inst/include -Iinclude /w/src/sound/sound_codec.c -o $D/sc.o || exit 1
sh4-linux-gnu-ar rc $D/libo.a $D/ob/*.o
sh4-linux-gnu-ld -EL -r -o $D/all.o $D/sc.o --start-group $D/libo.a $D/inst/lib/libavcodec.a $D/inst/lib/libavutil.a --end-group &&
sh4-linux-gnu-objcopy -w -G 'mmi_snd_*' -G 'mmi_voice_*' -G '_mmi_snd_*' -G '_mmi_voice_*' $D/all.o /w/build/sound_codec.o && echo SOUND_OK
