# Building

`bash build.sh` builds `build/mmi-carplay-live` in Docker with an SH4 GCC and the QNX 6.3.2 interface of the unit. You have to add these parts yourself; they are not in this repository:

| Path | What |
|---|---|
| `third_party/sdk-build` | SH4 QNX compiler wrapper (`sdk/shle-nto-gcc`) and a system root made from your own unit's libraries |
| `third_party/debs` | the Debian packages of the SH4 cross compiler, unpacked by the script |
| `third_party/ffmpeg` | FFmpeg built for the unit: `libavcodec.a`, `libavutil.a`, headers and the small compatibility header |
| `include` | QNX headers for USB, screen and sound that the SDK lacks |

The Docker image name is set with `IMAGE`. With the same parts, this source gives exactly the program of version 0.6 (cksum 4262486137, 2124340 bytes).

## Menu entry
`menu/build.sh` patches classes from **your own unit's** `lsd.jar` (put it at `menu/out/lsd.jar`) and compiles our own classes against it. Use Java 8. The result contains Audi's code: keep it for your own car. The icon picture is also made from the unit's own file and is not included.

## SD card
`card/` holds the scripts. A complete card also needs the program, the tools in `tools/`, the TLS library, the menu file, short sound files, a copy of the unit's own USB launcher and the unit's usual autorun file `copie_scr.sh`. The first word of `MODE.txt` chooses `run`, `install` or `remove`.
