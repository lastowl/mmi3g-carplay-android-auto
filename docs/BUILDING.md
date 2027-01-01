# Building

**You can skip the building:** the [0.9 release](https://github.com/lastowl/mmi3g-carplay-android-auto/releases/tag/v0.9) has our own programs ready made. Unpack `mmi3g-programs-0.9.zip` and copy its `build` folder into this one, so that `build/mmi-carplay-live` exists, and go on at *Menu entry*.

`bash build.sh` builds `build/mmi-carplay-live` and the helper programs in `build/tools`, in Docker, with an SH4 GCC and the QNX 6.3.2 interface of the unit. You have to add these parts yourself; they are not in this repository:

| Path | What |
|---|---|
| `third_party/sdk-build` | SH4 QNX compiler wrapper (`sdk/shle-nto-gcc`) and a system root made from your own unit's libraries |
| `third_party/debs` | the Debian packages of the SH4 cross compiler, unpacked by the script |
| `third_party/ffmpeg` | `ffmpeg-7.1.tar.xz`; FFmpeg built for the unit (`libavcodec.a`, `libavutil.a`, headers), see below |
| `third_party/opus` | `opus-1.5.2.tar.gz` |
| `include` | headers for USB, screen and sound that the SDK lacks |
| `qnx-include` | QNX headers for networking, used for a few files only |

FFmpeg's picture decoder is the unchanged 7.1 release, configured with `--enable-cross-compile --arch=sh4 --target-os=qnx --disable-everything --disable-autodetect --disable-asm --disable-doc --disable-network --disable-pthreads --disable-programs --disable-debug --disable-avformat --disable-avdevice --disable-avfilter --disable-swscale --disable-swresample --enable-decoder=h264 --optflags=-O3` and the headers in `docker/compat`. `docker/build-sound.sh` builds the sound decoders by itself.

The Docker image name is set with `IMAGE`. With the same parts, this source gives exactly the program of version 0.9 that ran in our car (cksum 3240003112, 3057012 bytes).

## Menu entry
`menu/build.sh` patches classes from **your own unit's** `lsd.jar` (put it at `menu/out/lsd.jar`) and compiles our own classes against it. Use Java 8. The result contains Audi's code: keep it for your own car. The icon picture is also made from the unit's own file and is not included.

## Wireless
`python3 tools/bluetooth/patch.py libbssservice.so pss.cfg OUT` changes your own unit's `/usr/lib/libbssservice.so` and `/usr/data/pss.cfg`. It refuses any other firmware than K0942_4. `make-card.py` below does this by itself.

## SD card
`python3 tools/make-card.py PARTS OUT` puts the card together. It wants these files in the folder PARTS:

| File | Where it comes from |
|---|---|
| `smartphone.jar` | the menu entry you built above |
| `28981.png` | a 45x45 icon for the source row, made from one of the unit's own |
| `copie_scr.sh` | the unit's usual autorun file |
| `vdev-medialaunch` | copy of `/mnt/ifs-root/usr/bin/vdev-medialaunch` of your unit |
| `random` | QNX's random number service for SH4 |
| `libmmi-tlscrypto.so` | OpenSSL 1.1.1 for the unit, as one library |
| `tone880.wav`, `plug.wav`, `done.wav` | short sounds of your own, 44.1 kHz stereo |
| `libbssservice.so`, `pss.cfg` | your unit's own files, for wireless (optional) |
| `identity.pk8`, `certificate.p7b` | your own Apple accessory certificate (CarPlay). Without them the card is for Android Auto only |
| `cert.pem`, `key.pem` | an Android Auto head unit certificate (Android Auto) |

The first word of `MODE.txt` chooses `run`, `install` or `remove`. The finished card holds Audi's files and your certificates: do not share it.
