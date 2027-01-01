# Wireless CarPlay and Android Auto

Both use what the MMI 3G+ already has: Bluetooth to agree, then the MMI's own Wi-Fi for picture and sound. A phone by cable always comes first.

## Use
1. Install version 0.9 or later. Running it from the card alone is not enough: the part that reads the Wi-Fi details sits in the menu entry.
2. Switch on Wi-Fi in the MMI's own menu, with a password (WPA2).
3. In our settings page: **More settings**, **Connect phones without the cable**. Wait for "Wireless: ready. Waiting for a paired phone."
4. iPhone: pair it with the car as usual and allow CarPlay. Android: if it was paired before, remove the car on the phone and pair again, because it may remember the car's old services.

After two starts without a picture it waits five minutes. If a call is going on when wireless is switched on, it waits for the end of the call.

## How it works
- `card/carplay/wireless/air.sh` stops the MMI's Bluetooth program and starts it again from memory, with a changed library and settings (the card makes both in the car from the unit's own files, `tools/unit/unitpatch.c`).
- The changed library calls the iPhone's CarPlay service, and offers Android Auto's service so that an Android phone can call the car. `tools/bluetooth/btcar.c` handles both.
- **iPhone:** certificate and identification over Bluetooth, then our Wi-Fi details and address; the phone calls us over IPv6. Frames go through `/dev/bpf` on `uap0` (`src/port/air.c`), so the unit's firewall is not changed.
- **Android:** start messages over Bluetooth (`src/port/aa/aa_wifi.c`), then the phone calls TCP port 5288. That needs one firewall rule, which is put in a free place and removed afterwards.
- Sound from the iPhone is compressed over Wi-Fi: AAC for music, Opus for Siri and calls (`src/sound`).

## Worth knowing if you build something similar
- The iPhone counts microphone packets at the rate of the format it chose, not at Opus' usual 48 kHz: 20 ms are 320, 480 or 960 ticks at 16, 24 or 48 kHz. With the wrong step Siri hears chopped words.
- The iPhone sends music in lumps up to 0.7 s apart, so keep about 1 s in reserve.
- The MMI's file for Bluetooth messages, `/dev/scp_pss`, blocks on reading even when asked not to.
- The MMI's Bluetooth program switches its serial service off at start-up. Without the changes to its stop and close routines, an Android phone that calls gets no answer.

## Your privacy
The MMI's Wi-Fi name and password are read from its menus, kept in memory only, and sent only to your paired phone. They are never written to the logs.
