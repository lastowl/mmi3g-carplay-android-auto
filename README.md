# CarPlay / Android Auto for the Audi MMI 3G+

Wired CarPlay and wired Android Auto on a stock MMI 3G+ (HN+), through the car's own AMI USB cable. No hardware changes.

**Version 0.6, early.** Made and tested in one car: a 2014 Audi A6 (C7) with MMI touchpad, firmware `HN+R_EU_AU_K0942_4`, 800x480, Bose. Test only while parked, and at your own risk.

## Working in the car
- Wired CarPlay with live picture, music and Siri
- Wired Android Auto with live picture, sound and voice assistant
- Own entry in the MMI and dash source lists; CarPlay / Android Auto opens when the phone connects
- The knob and BACK control the phone; the other buttons switch the MMI as usual
- Runs from the SD card without installing, or installs so that no card is needed. The card also updates and removes it
- A settings page with picture size, day or night, and more

## Known problems
- While CarPlay plays, the dash still shows the previous source (for example AUX) as connected. The sound is right.
- Not tested yet: long drives, and any car or firmware other than the one above.

## What is not included
- **No Apple accessory certificate (MFi).** The iPhone asks for one, so CarPlay does not start without it. Do not share yours.
- **No Android Auto head unit certificate.**
- **No files from Audi or QNX.** The menu entry is built by patching the menu file of your own unit.
- **No ready-made SD card.** This is the source. The card scripts also expect small files that are not here; see `docs/BUILDING.md`.

## Where things are
| Folder | What |
|---|---|
| `src` | the program (C, SH4 assembler) |
| `card` | the SD card's scripts: run, install, update, remove, copy the logs |
| `menu` | the entry in Audi's menus (Java source and patch tool) |
| `tools` | small helper programs |
| `tests` | desk tests |
| `docs` | building, licences, and notes for other MMI units |

## Thanks
Based on [johnsonliu51/audi-mmi3g-research](https://github.com/johnsonliu51/audi-mmi3g-research) (GPL-3.0). See `docs/LICENCES.md` for the other projects.

GPL-3.0, see `LICENSE`. Parts keep their own licences.

CarPlay is a trademark of Apple Inc. Android Auto is a trademark of Google LLC. This project is not affiliated with or endorsed by either. Audi and MMI are trademarks of AUDI AG, which has no part in this project.
