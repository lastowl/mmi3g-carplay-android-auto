set -u
. /w/docker/tools.sh
# the phone's internet for the MMI: a second, renamed copy of lwIP and our own parts
cd /w/src; L=/w/src/lwip/src; I=/w/src/internet; C="$G -c -O2 -std=gnu99 -Wall"; Q="-idirafter /w/qnx-include"
for f in $(cat $I/inet/sources.txt); do $C -Wno-unused-but-set-variable -I$I/inet -I$L/include $L/$f -o /o/inet_lw_$(basename $f .c).o || echo "FAIL $f"; done
$C -I$I/inet -I$I -I$L/include $I/inet_link.c -o /o/inet_link.o || echo "FAIL inet_link"
for f in internet/earth_answers internet/internet internet/tether_usb internet/inet_proxy internet/online_mark internet/unit/zlib_unit earth/earth_root; do $C -I$I -I$I/unit -Iearth $Q $f.c -o /o/inet_$(basename $f).o || echo "FAIL $f"; done
for f in adb_link adb_key adb_crypto android_net; do $C -I$I -I$I/android -DADB_CRYPTO_AT_RUN_TIME -Iport/aa $Q $I/android/$f.c -o /o/inet_$f.o || echo "FAIL $f"; done
[ -f /w/build/sound_codec.o ] || { echo "build/sound_codec.o is missing: build.sh makes it first"; exit 1; }
cp /w/build/sound_codec.o /o/sound_codec.o
cd /w/src; av=port/libavc
export INC="-I/w/include -Iport -I$av/common -I$av/common/riscv -I$av/decoder -Ilwip/src/include -Iport/native/include -Iport/native/vendor/monocypher -I/w/src/internet -I/w/src/earth -I/w/src/internet/android -DMMI_LIVE_NCM -DMMI_WIRELESS_SOUND -I/w/src/sound -I/w/third_party/ffmpeg/qnx/include -idirafter /w/third_party/ffmpeg/compat"
one() { f=$1; extra=; case $f in port/aa/aa_net.c|port/air.c|port/update_fetch.c) extra="-idirafter /w/qnx-include";; esac; case $f in port/video_lwip.c) sed -E 's/(^|[^.>_a-zA-Z])eof\b/\1video_eof/g' $f > /o/video_lwip.c; f=/o/video_lwip.c;; esac; o=/o/$(echo $f | tr / _); s=-std=gnu99; case $f in port/pcm_output.c|port/stack_test.c|port/video_lwip.c) s="$s";; esac; sh /w/third_party/sdk-build/sdk/shle-nto-gcc -c -O2 $s -Wall $INC $extra $f -o $o.o 2> $o.err && echo "OK $f" || echo "FAIL $f"; }
export -f one
sed 's/\r$//' qnx-sources.txt | xargs -P 6 -I{} bash -c 'one {}' > /o/res
grep -c ^OK /o/res; grep ^FAIL /o/res | sort
for f in /o/*.err; do grep -hE 'error:|No such file' $f; done | sed 's/^[^ ]* //' | sort | uniq -c | sort -rn | head -40

sh /w/third_party/sdk-build/sdk/shle-nto-gcc -c ${SWFLAGS:--O3} -std=gnu99 -DH264_SH4A -DH264_ASM -w -fno-strict-aliasing -isystem /w/third_party/ffmpeg/compat -include /w/third_party/ffmpeg/compat/mmi_compat.h /w/src/port/native/src/h264sw.c -o /o/h264sw_fast.o && sh /w/third_party/sdk-build/sdk/shle-nto-gcc -c /w/src/port/native/src/h264sw_sh4.S -o /o/h264sw_mc.o || exit 1
sh /w/third_party/sdk-build/sdk/shle-nto-gcc -c /w/src/port/sh4_rgb.S -o /o/sh4_rgb.o && sh /w/third_party/sdk-build/sdk/shle-nto-gcc -c /w/src/port/sh4_rgb16.S -o /o/sh4_rgb16.o || exit 1
sh /w/third_party/sdk-build/sdk/shle-nto-gcc -c -O2 -std=gnu99 -Wall -I/w/include /w/tools/cp_popen.c -o /o/cp_popen.o || exit 1
if ! grep -q ^FAIL /o/res; then
  sh /w/third_party/sdk-build/sdk/shle-nto-gcc -O2 -o /o/mmi-carplay-live /o/*.o ${FFLIB:-/w/third_party/ffmpeg/qnx/lib}/libavcodec.a ${FFLIB:-/w/third_party/ffmpeg/qnx/lib}/libavutil.a -lm -lsocket > /o/link.txt 2>&1 && echo LINKED || echo LINK_FAILED
  grep -oE "undefined reference to .*|cannot find .*|multiple definition of [^;]*" /o/link.txt | sort | uniq -c | sort -rn | head -40
  [ -f /o/mmi-carplay-live ] && { sh4-linux-gnu-strip -o /w/build/mmi-carplay-live /o/mmi-carplay-live; sh4-linux-gnu-readelf -hld /w/build/mmi-carplay-live | grep -E 'NEEDED|Type: |interpreter'; }
fi
echo "--- warnings worth reading"; cat /o/*.err | grep -E 'warning:' | grep -vE 'libavc' | grep -E 'implicit|incompatible|int-conversion|overflow|uninitialized|strict-aliasing|packed' | cut -c1-190 | sort -u | head -20
