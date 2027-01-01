#!/usr/bin/env python3
"""make-card.py OUT [CERTS]: puts a complete SD card folder together from this repository and your build (build.sh).

OUT must not exist yet; copy its contents to an empty FAT32 card. It holds nothing of Audi's: what is made from the MMI's own
files is made by the card itself, in the car (card/carplay/prepare.sh). Your certificates go into its folders mfi and android,
or are copied there from the folder CERTS (identity.pk8, certificate.p7b, cert.pem, key.pem). With them in it, do not share the card.
copie_scr.sh, which makes the MMI start the card, is taken from build/ or CERTS."""
import os, shutil, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__))); parts = __import__("make-parts")
R = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
TOOLS = ["usbwatch", "usbgate", "snooze", "toneplay", "displayfree", "random", "menupatch", "unitpatch"]; AIR = ["btcar", "wlink", "airprobe"]
OWN = {"identity.pk8": "mfi", "certificate.p7b": "mfi", "cert.pem": "android", "key.pem": "android"}
NOTE = {"mfi": "Put your own Apple accessory certificate here, for CarPlay:\r\n  identity.pk8\r\n  certificate.p7b\r\nWithout them only Android Auto works.\r\n",
        "android": "Put an Android Auto head unit certificate here:\r\n  cert.pem\r\n  key.pem\r\nWithout them only CarPlay works.\r\n"}
def main(out, certs=None):
    b = lambda f: os.path.join(R, "build", f)
    want = ["mmi-carplay-live", "libmmi-tlscrypto.so", "menu.patch"] + ["tools/" + t for t in TOOLS + AIR]
    lost = [f"build/{f}" for f in want if not os.path.isfile(b(f))]
    if lost: sys.exit("missing:\n  " + "\n  ".join(lost))
    if os.path.exists(out): sys.exit(out + " exists already")
    if certs: os.umask(0o077)
    shutil.copytree(R + "/card", out); c = out + "/carplay"
    for f in want[:3]: shutil.copyfile(b(f), f"{c}/{f}")
    for t in TOOLS: shutil.copyfile(b("tools/" + t), f"{c}/{t}")
    for t in AIR: shutil.copyfile(b("tools/" + t), f"{c}/wireless/{t}")
    parts.main(c); os.rename(c + "/28981.png", c + "/entry/28981.png")
    for d in ("logs", "trust", "mfi", "android"): os.mkdir(f"{out}/{d}")
    for d, t in NOTE.items(): open(f"{out}/{d}/PUT-FILES-HERE.txt", "w", newline="").write(t)
    for p in [b("copie_scr.sh")] + ([os.path.join(certs, "copie_scr.sh")] if certs else []):
        if os.path.isfile(p): shutil.copyfile(p, out + "/copie_scr.sh"); break
    else: print("without copie_scr.sh: the MMI does not start this card yet (docs/BUILDING.md)")
    for f, d in OWN.items() if certs else ():
        if os.path.isfile(os.path.join(certs, f)): shutil.copyfile(os.path.join(certs, f), f"{out}/{d}/{f}")
        else: print("without", f, "(no CarPlay)" if d == "mfi" else "(no Android Auto)")
    print("card folder:", out)
if __name__ == "__main__":
    if len(sys.argv) not in (2, 3): sys.exit(__doc__)
    main(*sys.argv[1:])
