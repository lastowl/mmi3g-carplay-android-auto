# CarPlay / Android Auto for the Audi MMI 3G+

CarPlay and Android Auto on a stock MMI 3G+ (HN+), by cable through the car's own AMI socket or wireless through the car's own Bluetooth and Wi-Fi. No hardware changes.

**Version 0.9.** Made and tested in one car: a 2014 Audi A6 (C7) with MMI touchpad, firmware `HN+R_EU_AU_K0942_4`, 800x480, Bose. Test only while parked, and at your own risk.

## What works

| | In the car | Only on the desk so far |
|---|---|---|
| CarPlay by cable: picture, music, Siri | yes | |
| Android Auto by cable: picture, sound, voice assistant | yes | |
| **Wireless CarPlay** (new) | yes, one car and one short session: picture, music, knob | Siri; connecting again after a session |
| **Wireless Android Auto** (new) | not tried yet | picture, music, knob and connecting again with a real phone, with a Mac as the car |
| Own entry in the MMI and dash source lists; opens when the phone connects | yes | |
| Knob and BACK control the phone; the other buttons switch the MMI as usual | yes | |
| Runs from the SD card, or installs so that no card is needed. The card also updates and removes it | yes | |
| Settings page: picture size, day or night, wireless and more | yes | |

Also new since 0.6, each with its own setting and off by default: the car's GPS for the phone, the phone's directions in the dash, and the phone's internet for the MMI.

## Wireless
Off by default. It needs version 0.9 **installed** (not only run from the card), firmware `HN+R_EU_AU_K0942_4`, and the MMI's own Wi-Fi switched on with a password. Then: **More settings**, **Connect phones without the cable**. See `docs/WIRELESS.md`.

While wireless is on, the MMI runs a changed copy of its own Bluetooth program from memory. Audi's files are not touched, and a restart with the setting off brings the original back.

## Known problems
- Wireless CarPlay draws fewer pictures a second than the cable (about 16 against 24 in our car).
- The first try by cable sometimes fails; it tries again by itself.
- Not tested: calls and Bluetooth music while wireless is on, long drives, and any car or firmware other than the one above.
- Google Maps and Google Earth in the MMI stay blocked; the phone's internet does not bring them back.

## Testing and feedback
Reports from other cars are very welcome, also when it does not work. Please use the [test report form](https://github.com/lastowl/mmi3g-carplay-android-auto/issues/new/choose).

1. Start with `run` in `MODE.txt`: nothing is installed then.
2. Put the card in your computer afterwards. Logs are in `logs`, and logs from an installed version in `car-logs`.
3. Run `python3 tools/clean-logs.py CARD mmi-logs.zip` and attach the zip. It takes only our text logs, and hides names, addresses, phone ids and network names. Please look through it yourself before you post.

**Never post** the folders `mfi`, `android`, `trust` or `link`, a whole card, or files from your MMI.

## What is not included
- **No Apple accessory certificate (MFi).** The iPhone asks for one, so CarPlay does not start without it. You have to add your own as `identity.pk8` and `certificate.p7b`. We do not ship or link to anyone else's: it is another company's private key. Without it you can still test Android Auto: `tools/make-card.py` then writes placeholder files, because the card's scripts want both files to exist.
- **No Android Auto head unit certificate.** Android Auto needs its own, `cert.pem` and `key.pem`.
- **No files from Audi, and none of QNX's own programs or libraries.** The menu entry and the Bluetooth part are made by patching the files of your own unit.
- **No ready-made SD card.** The release has our compiled programs, but a card also needs the files above. `docs/BUILDING.md` lists them, and `tools/make-card.py` puts the card together.

## Where things are
| Folder | What |
|---|---|
| `src` | the program (C, SH4 assembler) |
| `card` | the SD card's scripts: run, install, update, remove, copy the logs |
| `menu` | the entry in Audi's menus (Java source and patch tool) |
| `tools` | small helper programs, the Bluetooth patch and the card maker |
| `tests` | desk tests |
| `docs` | building, wireless, licences, and notes for other MMI units |

## Thanks
Based on [johnsonliu51/audi-mmi3g-research](https://github.com/johnsonliu51/audi-mmi3g-research) (GPL-3.0). See `docs/LICENCES.md` for the other projects.

GPL-3.0, see `LICENSE`. Parts keep their own licences.

CarPlay is a trademark of Apple Inc. Android Auto is a trademark of Google LLC. This project is not affiliated with or endorsed by either. Audi and MMI are trademarks of AUDI AG, which has no part in this project.
