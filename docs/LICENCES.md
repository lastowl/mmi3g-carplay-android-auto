# Licences

The project as a whole is GPL-3.0. Files name their own licence where it differs.

| Part | From | Licence |
|---|---|---|
| Base of the CarPlay program | [johnsonliu51/audi-mmi3g-research](https://github.com/johnsonliu51/audi-mmi3g-research) | GPL-3.0 |
| `src/port/protocol` (parts) | see `src/port/protocol/PROVENANCE.md` and its `licenses` folder | named there |
| Android Auto messages (`src/port/aa`) | written with [aasdk](https://github.com/f1xpl/aasdk) as reference | GPL-3.0-or-later |
| `src/port/native/src/h264sw.c` | [window-ce-mips-carplay-starter](https://github.com/cluth17/window-ce-mips-carplay-starter) | MIT, `LICENSE-h264sw` |
| `src/port/libavc` | Android Open Source Project | Apache-2.0, `LICENSE` and `NOTICE` |
| `src/lwip` | lwIP | BSD, `COPYING` |
| `src/port/native/vendor/h264bsd` | Android Open Source Project | Apache-2.0, see the file headers |
| Wireless Android Auto start messages (`src/port/aa/aa_wifi.c`) and facts about wireless CarPlay | read in LIVI, DiPlay and playport | GPL-3.0 |
| `card/copie_scr.sh`, which makes the MMI start the card (readable: `tools/copie_scr_plain.sh`) | [MMI3G-Toolkit](https://git.hausofdub.com/dspl1236/MMI3G-Toolkit), based on work by drger | MIT, `tools/LICENSE-MMI3G-Toolkit` |
| Monocypher | [monocypher.org](https://monocypher.org) | BSD-2-Clause or CC0 |

The programs in the release contain FFmpeg 7.1 (LGPL-2.1 or later) and Opus 1.5.2 (BSD); their sources are attached to the release. The card also has OpenSSL 3.5.10 (Apache-2.0), built from the unchanged original release. OpenSSL 1.1.1 is out of support and its licence is a problem next to the GPL, so it has to be replaced before anyone shares ready-made cards.
