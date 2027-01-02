#!/usr/bin/env python3
"""make-update.py CARD_FOLDER KEY OUT: packs a card folder from make-card.py (without certificates) as one signed update file.

KEY is the signing key made with `sign new` (tools/update/sign.c, built as build/sign). It never leaves the maintainer's computer.
Your own fork needs a key of its own: put its public half in src/port/update_key.c."""
import hashlib, os, struct, subprocess, sys, tempfile
R = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
# made in the car from the MMI's own files, or the owner's: never in an update
NEVER = ("smartphone.jar", "libbssservice.so", "libbssservice.cfg", "pss.cfg", ".DS_Store")
SECRET = (".pk8", ".p7b", ".pem", ".plist")
def pack(card, key, out):
    names = ["run.sh"]
    for d, _, fs in os.walk(card + "/carplay"):
        names += [os.path.relpath(os.path.join(d, f), card) for f in fs]
    bad = [n for n in names if os.path.basename(n) in NEVER or n.endswith(SECRET)]
    if bad: sys.exit("must not be in an update: " + " ".join(bad))
    names.sort(); data = [open(os.path.join(card, n), "rb").read() for n in names]
    version = open(card + "/carplay/version.txt").read().strip()
    text = "mmi3g-carplay-android-auto update\nversion %s\n" % version
    text += "".join("%s %d %s\n" % (hashlib.sha512(b).hexdigest(), len(b), n) for n, b in zip(names, data))
    with tempfile.TemporaryDirectory() as t:
        open(t + "/list", "w").write(text)
        subprocess.run([R + "/build/sign", "sign", key, t + "/list", t + "/sig"], check=True)
        sig = open(t + "/sig", "rb").read()
    with open(out, "wb") as f: f.write(b"MMIUPD1\n" + struct.pack(">I", len(text)) + sig + text.encode() + b"".join(data))
    print("update", version, "files", len(names), "bytes", os.path.getsize(out))
if __name__ == "__main__":
    if len(sys.argv) != 4: sys.exit(__doc__)
    pack(*sys.argv[1:])
