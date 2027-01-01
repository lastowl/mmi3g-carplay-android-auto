#!/usr/bin/env python3
"""make-card.py PARTS OUT: puts a complete SD card folder together from this repository, your build and files from YOUR OWN car.

PARTS is a folder with the files this project may not or cannot give you (docs/BUILDING.md says where each comes from).
OUT must not exist yet. Copy its contents to an empty FAT32 card. The result contains Audi's files and your
certificates: it is for your own car only. Do not share it."""
import os, shutil, sys
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "bluetooth")); import patch
R = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
NEED = {  # in PARTS: where it goes on the card
    "copie_scr.sh": "copie_scr.sh", "vdev-medialaunch": "carplay/vdev-medialaunch", "random": "carplay/random",
    "libmmi-tlscrypto.so": "carplay/libmmi-tlscrypto.so", "28981.png": "carplay/28981.png", "smartphone.jar": "carplay/entry/smartphone.jar",
    "tone880.wav": "carplay/tone880.wav", "plug.wav": "carplay/plug.wav", "done.wav": "carplay/done.wav",
}
OWN = {"identity.pk8": "mfi/identity.pk8", "certificate.p7b": "mfi/certificate.p7b", "cert.pem": "android/cert.pem", "key.pem": "android/key.pem"}
TOOLS = ["usbwatch", "usbgate", "snooze", "toneplay", "displayfree"]
def main(parts, out):
    p = lambda f: os.path.join(parts, f)
    lost = [f for f in NEED if not os.path.isfile(p(f))] + ["build/tools/" + t for t in TOOLS if not os.path.isfile(f"{R}/build/tools/{t}")]
    if not os.path.isfile(R + "/build/mmi-carplay-live"): lost.append("build/mmi-carplay-live")
    if lost: sys.exit("missing:\n  " + "\n  ".join(lost))
    if os.path.exists(out): sys.exit(out + " exists already")
    os.umask(0o077); shutil.copytree(R + "/card", out); c = out + "/carplay"
    for f, to in NEED.items(): shutil.copyfile(p(f), f"{out}/{to}")
    shutil.copyfile(p("28981.png"), c + "/entry/28981.png"); shutil.copyfile(p("smartphone.jar"), c + "/smartphone.jar")
    shutil.copyfile(R + "/build/mmi-carplay-live", c + "/mmi-carplay-live")
    for t in TOOLS: shutil.copyfile(f"{R}/build/tools/{t}", f"{c}/{t}")
    for d in ("logs", "trust"): os.mkdir(f"{out}/{d}")
    for f, to in OWN.items():
        if os.path.isfile(p(f)): os.makedirs(os.path.dirname(f"{out}/{to}"), exist_ok=True); shutil.copyfile(p(f), f"{out}/{to}")
        else: print("without", f, "(no CarPlay)" if to.startswith("mfi") else "(no Android Auto)")
    # the card's scripts want both CarPlay files to exist; for Android Auto alone a placeholder is enough
    if not (os.path.isfile(p("identity.pk8")) and os.path.isfile(p("certificate.p7b"))):
        os.makedirs(out + "/mfi", exist_ok=True)
        for f in ("identity.pk8", "certificate.p7b"): open(f"{out}/mfi/{f}", "w").write("placeholder, not a certificate: CarPlay does not work with this card\n")
        print("placeholders written to mfi: this card is for Android Auto only")
    # wireless: only for firmware K0942_4
    if os.path.isfile(p("libbssservice.so")) and os.path.isfile(p("pss.cfg")):
        patch.main(p("libbssservice.so"), p("pss.cfg"), c + "/wireless")
        for t in ("btcar", "wlink", "airprobe"): shutil.copyfile(f"{R}/build/tools/{t}", f"{c}/wireless/{t}")
        b = open(c + "/wireless/libbssservice.so", "rb").read(); s = f"{patch.cksum(b)} {len(b)}"
    else: print("without libbssservice.so and pss.cfg: no wireless"); s = "none"
    t = open(c + "/carplay.sh").read()
    if t.count("@AIRLIB@") != 1: sys.exit("carplay.sh is not as expected")
    open(c + "/carplay.sh", "w").write(t.replace("@AIRLIB@", s)); print("card folder:", out)
if __name__ == "__main__":
    if len(sys.argv) != 3: sys.exit(__doc__)
    main(*sys.argv[1:])
