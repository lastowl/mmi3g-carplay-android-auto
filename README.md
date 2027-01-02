# CarPlay / Android Auto for the Audi MMI 3G+

CarPlay and Android Auto on a stock MMI 3G+ (HN+), by cable through the car's own AMI socket or wireless through the car's own Bluetooth and Wi-Fi. No hardware changes.

**Version 0.9.7.** Made and tested in one car: a 2014 Audi A6 (C7) with MMI touchpad, firmware `HN+R_EU_AU_K0942_4`, 800x480, Bose. Test only while parked, and at your own risk.

## What works

| | In the car | Only on the desk so far |
|---|---|---|
| CarPlay by cable: picture, music, Siri | yes | |
| Android Auto by cable: picture, sound, voice assistant | yes | |
| **Wireless CarPlay** (new) | yes, one car and a few short sessions: picture, music, knob | Siri; connecting again after a session |
| **Wireless Android Auto** (new) | not tried yet | picture, music, knob and connecting again with a real phone, with a Mac as the car |
| Own entry in the MMI and dash source lists; opens when the phone connects | yes | |
| Knob and BACK control the phone; the other buttons switch the MMI as usual | yes | |
| Runs from the SD card, or installs so that no card is needed. The card also updates and removes it | yes | |
| Settings page: picture size, day or night, wireless and more | yes | |

Also new since 0.6, each with its own setting and off by default: the car's GPS for the phone, the phone's directions in the dash, and the phone's internet for the MMI.

## Wireless
Off by default. It needs version 0.9 or newer **installed** (not only run from the card), firmware `HN+R_EU_AU_K0942_4`, and the MMI's own Wi-Fi switched on with a password. Then: **More settings**, **Connect phones without the cable**. See `docs/WIRELESS.md`.

While wireless is on, the MMI runs a changed copy of its own Bluetooth program from memory. Audi's files are not touched, and a restart with the setting off brings the original back.

## Known problems
- Wireless CarPlay draws fewer pictures a second than the cable (at best about 16 against 25 in our car).
- With the phone already plugged in when the MMI starts, the first try by cable often fails; it tries again by itself. A fix is being tested.
- **Look for new versions online** does not work in this version. Updating from an SD card is not affected, but has only been tested in emulation so far.
- The two update choices are only on the settings page while no phone is connected.
- Not tested: calls and Bluetooth music while wireless is on, long drives, and any car or firmware other than the one above.
- Google Maps and Google Earth in the MMI stay blocked; the phone's internet does not bring them back.

## Testing and feedback
Reports from other cars are very welcome, also when it does not work. Please use the [test report form](https://github.com/lastowl/mmi3g-carplay-android-auto/issues/new/choose).

1. Start with `run` in `MODE.txt`: nothing is installed then.
2. Put the card in your computer afterwards. Logs are in `logs`, and logs from an installed version in `car-logs`.
3. Run `python3 tools/clean-logs.py CARD mmi-logs.zip` and attach the zip. It takes only our text logs, and hides names, addresses, phone ids and network names. Please look through it yourself before you post.

**Never post** the folders `mfi`, `android`, `trust` or `link`, a whole card, or files from your MMI.

## What you have to add
Only certificates. Nothing has to be copied from your MMI: what has to be made from Audi's own files (the menu entry, and two Bluetooth files for wireless) is made by the card itself in the car, from the files of that MMI. Those files are only read.

| For | Files | Folder on the card |
|---|---|---|
| CarPlay | your own Apple accessory certificate (MFi): `identity.pk8` and `certificate.p7b` | `mfi` |
| Android Auto | an Android Auto head unit certificate: `cert.pem` and `key.pem` | `android` |

One pair is enough; then only that kind of phone works. We do not ship or link to anyone else's certificates: they hold another company's private key.

## Installing
1. Copy the card folder to an empty FAT32 SD card and add your certificates.
2. Choose in `MODE.txt`: `run` tries it without installing anything, `install` installs or updates, `remove` takes it out again.
3. Switch the MMI on, wait until its menus are up, and put the card in. Follow the messages on the screen.

On firmware `HN+R_EU_AU_K0942_4` you get everything. On another MMI 3G+ version the card leaves out the menu entry and wireless, because they only fit that version. That has not been tried in a car yet.

### Updating later, without the self-starting card
Copy `mmi3g-update.bin` from the release page to any SD card, put it in, and choose **More settings > Look for an update now** on the settings page (no phone connected, parked). It shows the version it found and installs it when you press again. Your certificates, saved phones and settings stay, and the version before is kept in case the new one does not start. A restart is only needed when the menus or the start step changed; the screen says so.

**Look for new versions online** (off by default; does not work in 0.9.7, to be fixed in the next version) lets the MMI fetch that same file over the phone's internet while a phone is on the cable. It needs "Internet from the iPhone" or "Internet from an Android phone" to be on. It only downloads; installing is the same press as above.

Every update file is signed. The MMI refuses a file that is changed, cut short or signed by somebody else. If you make your own version, make your own key (`tools/make-update.py`).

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
