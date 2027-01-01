# Bringing this CarPlay program to other MMI units

For owners of other cars, and AI agents helping them. Written 29 December 2026.

We build and test for one unit: MMI 3G+ (MU9411), firmware `HN+R_EU_AU_K0942_4`, 800x480. **We do not plan to do
the ports below.** This guide records what we know, so that someone with the hardware does not start from zero.

Each statement about another unit is marked:

- **[tested]** we ran it, and the text says where (car, or emulator with a real iPhone)
- **[documented]** read in firmware or in another public project, not tried by us
- **[guess]** our reasoning; check it first

**The short rule: with AMI, wired CarPlay is possible. Without AMI, CarPlay is unlikely,** because most of these units
have Bluetooth but no Wi-Fi, and wireless CarPlay needs Wi-Fi.

## Start here

1. **Find your unit.** Read the software version on the MMI. The first letters give the family.
2. **Check for AMI.** You need the socket, and it must offer USB. If the car has neither AMI nor Wi-Fi, stop here unless you
   are willing to fit AMI: see "Connection".
3. **Read the row for your unit**, then its section.
4. **Work in the order of "Port in this order".** Each step has a pass condition. Do not skip ahead.

| Unit | Version starts with | Outlook | Main obstacle |
|---|---|---|---|
| MMI 3G+ | `HN+`, `HN+R` | Best | Menu, sound and knob changes for each firmware version |
| MMI 3G High | `HNav` | Good | No Wi-Fi; different graphics and sound setup |
| MMI 3G Basic | `BNav` | Uncertain | No graphics chip, 8 MB video memory |
| Porsche PCM 3.1, VW RNS 850 | own names | Uncertain | Related platform, different menus |
| RMC | `RMC` | Separate project | ARM processor instead of SH4 |
| 3G without navigation | varies | Unknown | We found no reliable hardware details |

## Connection: wired needs AMI, wireless needs Wi-Fi

**Wired.** The iPhone must be reachable as a USB device through the AMI socket.

- Use an AMI cable that carries USB data. In our car an AMI to USB-A cable worked, while an older cable charged the
  phone but gave no usable connection. **[tested, car]**
- On 3G High and 3G Basic the firmware has USB host drivers (EHCI and OHCI), but its own iPod support is serial.
  iPod playback therefore does not prove that USB reaches the socket. **[documented]**
- On 3G High, another project runs Android Auto over the AMI socket, so USB works there. **[documented]**
- A car without AMI needs the socket and wiring fitted, and the unit may need coding for it. We have not looked into it.

**Wireless.** Bluetooth only starts a wireless CarPlay session. Picture and sound travel over Wi-Fi.

- A unit with Bluetooth and no Wi-Fi cannot do wireless CarPlay by itself.
- 3G+ units with the Wi-Fi module have the hardware. Wireless works in our car (`WIRELESS.md`); its Bluetooth patch fits firmware K0942_4 only.
- 3G High has no Wi-Fi driver. High and Basic do have a Wi-Fi reset line on the board, but that does not mean a module
  is fitted. **[documented]**
- A wireless CarPlay adapter in the AMI socket might work, because our program acts as the car side of wired CarPlay.
  The same idea is used for Android Auto on 3G High. **[guess, never tried]**

## What can be reused

| Part | Reuse | Notes |
|---|---|---|
| CarPlay connection and session | High | Portable C. Assumes QNX system calls |
| Video decoder | High on SH4 | C code plus hand-written SH4 parts. Other processors need the plain C path or their own |
| Colour conversion | SH4 only | Hand-written SH4 |
| Drawing to the screen | 3G+ only | Uses the display library, layer manager and graphics chip of the 3G+ |
| Sound output | Per unit | Output names and sound management differ |
| Microphone | Per unit | Device names, sample format and priorities differ |
| Knob and buttons | Per firmware version | Depends on the exact menu program |
| Source entry, automatic source switching | Per firmware version | Changes Audi's Java menu classes |
| Start from SD card | Mostly | Check the unit's own launcher and timing |

## The units

### MMI 3G+ (`HN+`, `HN+R`)

Closest to ours, so mostly adapting and checking. **[guess: only our version was tested]**

- Compare your firmware's menu classes with ours before patching. Class and row numbers can move between versions.
- There is no version lock within the MMI 3G+ family. The card first runs from the SD card with nothing installed (`MODE.txt`: run);
  install only after that worked. Parts that change Audi's programs recognise their place by content and stay off where it
  differs: the CarPlay row (use AUX for sound) and the knob lock (the knob may also move Audi's menu).
- Find out whether the car has Bose, a touchpad or another panel. Key codes and sound paths may differ.

### MMI 3G High (`HNav`)

Hardware **[documented]**: SH7785 at 792 MHz, 512 MB RAM, NVIDIA NV18, 128 MB video memory, TI DM642 media processor,
40 GB hard disk, 800x480 screen, QNX.

- Same processor type and operating system as ours, so the program itself may start with few changes. **[guess]**
- Music goes to `DSPOUT_TDM1_51_SAD`. Ours uses `DSPOUT_TDM1_20_SAD`, so sound needs work.
- Firmware versions may differ mostly in small fixes, which would let one port serve many cars. **[guess]** Prove it by
  comparing the menu classes and key tables of two versions.
- Read `mmi3g-endgame` first. It has Android Auto, picture, sound and knob working on this unit.

### MMI 3G Basic (`BNav`)

Hardware **[documented]**: SH7785, 400x240 screen, **no NVIDIA chip and no media processor**, 8 MB video memory behind an
FPGA, no hard disk. RAM size and processor clock are not known.

What we know about the small picture:

- **A real iPhone accepts 400x240.** CarPlay started, showed Maps and ended normally. The screenshot's pixels
  confirm the size. **[tested, emulated 3G+ with a real iPhone]**
- Main road names, the clock and icons were easy to read. Small street names were soft.
- A recorded clip needed about 2 ms to decode per picture, against 11 ms at 640x384. These are emulator times: use the
  comparison, not the values. **[tested, emulator]**
- Not shown: knob control and other apps at this size.

What stands in the way:

- Drawing must be rewritten for the FPGA display driver. At 400x240 no scaling is needed, which helps.
- Sound uses another device (`/dev/snd/pcmC0D0p`) without the media processor.
- Memory may be too small. Measure free RAM with the stock menus running before writing any code.
- No hard disk, so an installed version must fit in flash. Prefer running from the SD card.

To repeat the size test, allow 400x240 in the two size checks (`good_size` in `gf_stream.c`, `size_ok` in `h264_ff.c`)
and ask for it in `live_service.c`. The width and height must be multiples of 16. The view and safe area sent to the
phone must match the size. Check the received picture, not only the size in the request: settings on the card can
override it.

### Porsche PCM 3.1 and VW RNS 850

Related units from the same maker. **[documented]** Expect different menus, key codes and sound routing. The
`eidolon-hb-emu` project has an emulator for PCM 3.1, which is a good place to start.

### RMC

We looked at one firmware package (`RMC_EU_K13464`, A6/A7). **[documented]**

- Processor: TI Jacinto, ARM. Operating system: QNX.
- The menu is again a Java program (`lsd.jxe`).
- It has a USB driver for this chip (`devu-jacinto.so`) and power handling for iPods on USB.
- There are several board variants: CAN, Entry, Connect and Navigation. A message in the firmware says iPod support is
  disabled for the "Base, Sound or CAN type".

Treat it as a new project. You need a QNX compiler for ARM, a decoder for ARM, and new work for display, sound, knob and
menus. The CarPlay session code should carry over. **[guess]**

## Port in this order

Do the early steps read-only. Move on only when the pass condition is met.

| Step | Do | Pass when |
|---|---|---|
| 1. Identify | Log firmware version, processes, drivers, free RAM and free storage | You can name the unit and its exact version |
| 2. USB | List USB devices with the iPhone plugged in | The iPhone appears at high speed, twice in a row |
| 3. Emulator | Boot your exact firmware in an emulator | It reaches the menus and reacts to keys |
| 4. Screen | Draw a test picture and remove it | Audi's screen returns every time, also after a crash |
| 5. Sound | Play a test tone through the car's sound management | You hear it, and the volume knob works |
| 6. CarPlay | Start a session with a real iPhone | Home screen appears; unplugging returns to the MMI |
| 7. Knob | Send input to CarPlay only | The menu behind it does not move; control always comes back |
| 8. Microphone | Record, then use Siri | Siri understands a question of about 10 seconds |
| 9. Menu entry | Add the source row | Choosing another source leaves CarPlay |
| 10. Install | Only after several clean card runs | The removal card works, also after a power cut |

## What we learned the hard way

- **The emulator is more forgiving than the car.** The car refused writes into Audi's running program that the emulator
  allowed. Slow drawing and slow sound do not show up in the emulator either.
- **Sound can be silent without an error.** On our unit, sound is only heard while the car's sound management keeps an
  entertainment channel open for it.
- **Priorities matter.** Our program ran above the sound driver and chopped up the microphone. It has to stay below it.
- **Confirm received network data at once.** With the stock timer and a small receive window, the phone waited and the
  picture became very slow. Desk tests show a clear gain; the exact cause in the car is inferred.
- **Do not log one character at a time to the SD card.** That alone made connecting much slower.
- **The menu's Java is very old.** It has no `Throwable.getStackTrace()`. Compile against the class library of the unit's
  own firmware, so that a missing function stops the build.
- **Errors in a menu patch can block Audi's own actions.** Catch everything at the border.
- **Audi's flash starts read-only.** Any installer must survive a power cut after each step.
- **Check which settings were really used** before believing a test result.

## Rules for a safe port

- Test only while parked. The reversing camera, parking sensors and calls must keep working.
- Run from the SD card first. Removing the card and restarting must give back the original MMI.
- Back up every file before changing it, and test the removal before the first install.
- Never run a build made for another family (3G High, Basic, RMC). Within the 3G+ family, try it from the SD card first.
- A failed flash write can leave a unit that does not start. Have a recovery method ready.

## What is not included

- **Accessory identity for CarPlay.** The iPhone expects the accessory to prove its identity with Apple's MFi
  credentials. We do not supply any, and nobody should share theirs. Each builder needs to arrange lawful access.
- **Audi, Porsche, QNX or other firmware files.** Use the firmware for your own unit. Share methods and your own code,
  not patched originals.
- **Pairing records, logs and identifiers.** Keep them private. Logs can hold phone names, addresses and locations,
  and screenshots of Maps show where you live.

## Instructions for an AI agent

1. Read this file, then the notes of the projects listed below for your unit.
2. Ask the owner for the exact firmware version, the unit's part number, and which cable they use.
3. Keep three lists: proven in the car, proven in the emulator, assumed. Never move an item up without a log or picture.
4. Collect several questions into one car run. Owners get few chances to test, so keep runs short.
5. Before each car run, test the exact files that go on the card, and compare checksums afterwards.
6. Ask before writing a card, before installing anything, and before publishing anything.
7. Never open, print, copy into logs or upload credentials or pairing records.
8. When a test passes, check that it tested what you meant: size, version and settings in the log.

## Other projects

| Project | Useful for |
|---|---|
| [johnsonliu51/audi-mmi3g-research](https://github.com/johnsonliu51/audi-mmi3g-research) | Origin of our CarPlay program (GPL-3.0). See the branch `research/rx35-rx36-usb` as well as main |
| [rtammekivi/mmi3g-endgame](https://github.com/rtammekivi/mmi3g-endgame) | 3G High and 3G Basic: hardware notes, Android Auto on the High, emulator |
| [rivit98/audi-MMI-tools](https://github.com/rivit98/audi-MMI-tools) | 3G+: media interface and Android Auto |
| [dspl1236/eidolon-hb-emu](https://git.hausofdub.com/dspl1236/eidolon-hb-emu) | Emulator for 3G+ and PCM 3.1 |
| [dspl1236/MMI3G-Toolkit](https://git.hausofdub.com/dspl1236/MMI3G-Toolkit) | SD card tools, Wi-Fi client for 3G+ |

Check each project's licence before reusing code. Ours is based on GPL-3.0 code, so a version you pass on must keep that
licence and offer its source.

CarPlay is a trademark of Apple Inc. Android Auto is a trademark of Google LLC. This project is not affiliated with or
endorsed by either.
