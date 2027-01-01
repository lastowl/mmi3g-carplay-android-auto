# Building

**You do not need this to use the project.** This page is for changing the programs yourself.

`bash build.sh` builds `build/mmi-carplay-live` and the helper programs in `build/tools`, in Docker, with an SH4 GCC and the QNX 6.3.2 interface of the unit. You have to add these parts yourself; they are not in this repository:

| Path | What |
|---|---|
| `third_party/sdk-build` | SH4 QNX compiler wrapper (`sdk/shle-nto-gcc`) and a system root made from your own unit's libraries |
| `third_party/debs` | the Debian packages of the SH4 cross compiler, unpacked by the script |
| `third_party/ffmpeg` | `ffmpeg-7.1.tar.xz`; FFmpeg built for the unit (`libavcodec.a`, `libavutil.a`, headers), see below |
| `third_party/opus` | `opus-1.5.2.tar.gz` |
| `third_party/openssl` | `openssl-3.5.10.tar.gz` |
| `include` | headers for USB, screen and sound that the SDK lacks |
| `qnx-include` | QNX headers for networking, used for a few files only |

FFmpeg's picture decoder is the unchanged 7.1 release, configured with `--enable-cross-compile --arch=sh4 --target-os=qnx --disable-everything --disable-autodetect --disable-asm --disable-doc --disable-network --disable-pthreads --disable-programs --disable-debug --disable-avformat --disable-avdevice --disable-avfilter --disable-swscale --disable-swresample --enable-decoder=h264 --optflags=-O3` and the headers in `docker/compat`. `docker/build-sound.sh` builds the sound decoders by itself.

`docker/build-openssl.sh` builds OpenSSL as `build/libmmi-tlscrypto.so`.

Make the Docker image first: `docker build -t mmi-ff-build docker`. Another name can be given with `IMAGE`. With the same parts, this source gives exactly the main program of version 0.9 that ran in our car (cksum 3240003112, 3057012 bytes).

## Menu entry
The entry changes nine classes of Audi's menus. They are in the MMI as one J9 image, `rom.classes` inside `lsd.jxe`. On the MMI, `tools/unit/menupatch.c` turns those nine back into ordinary class files and applies `build/menu.patch`, which holds our own classes and, for Audi's, only what we add. It checks the image, every class and the result, and stops if anything differs.

`build/menu.patch` is in the release. Only if you change the menu entry do you have to make it again, and then you need the `lsd.jxe` of your own unit:

1. Build `menupatch.c` for your computer and write out the nine classes: `menupatch lsd.jxe --class NAME OUT`.
2. Run `menu/tool/Patch.java` on them (Java 8). `menu/tool/Same.java` compares two jars instruction by instruction.
3. `python3 menu/tool/make_patch.py lsd.jxe CONVERTED PATCHED.jar OUR.jar build/menu.patch`. It prints how many bytes are ours.
4. Put the new checksum of `smartphone.jar` into `card/carplay/prepare.sh`.

Keep `lsd.jxe`, the classes and the finished jar to yourself: they are Audi's.

## Wireless
On the MMI, `tools/unit/unitpatch.c` makes the changed `libbssservice.so` and `pss.cfg` from the unit's own. `tools/bluetooth/patch.py` does the same on a computer. Both refuse any firmware but K0942_4.

## Random numbers
The MMI has no `/dev/random`. `tools/unit/random.c` provides it, from the small differences in how long the same work takes. It gives nothing out before it has counted enough noise.

## SD card
`python3 tools/make-card.py OUT [CERTS]` puts the card together from `card` and `build`. CERTS is an optional folder with your certificates. `tools/make-parts.py` draws the icon and makes the sounds. Once your certificates are on a card, do not share it.

## Tests
`bash tests/run.sh` runs the desk tests. They need a C compiler, Python and `ksh`.
