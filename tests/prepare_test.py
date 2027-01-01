# card/carplay/prepare.sh with stand-ins: what fits is made once, what does not fit is left out, missing certificates are told
import os, subprocess, tempfile
R = os.path.dirname(os.path.dirname(os.path.abspath(__file__))); T = open(R + "/card/carplay/prepare.sh").read(); bad = 0
def ck(b): return " ".join(subprocess.run(["cksum"], input=b, capture_output=True).stdout.decode().split()[:2])
J, L, C = b"jar" * 50, b"lib" * 60, b"cfg" * 70
def run(name, fits=True, air=True, mfi=True, android=True, twice=False, stale=False):
    global bad; d = tempfile.mkdtemp(); s = d + "/sd"; os.makedirs(s + "/carplay/entry"); os.makedirs(s + "/carplay/wireless")
    for f, b in (("j", J), ("l", L), ("c", C)): open(f"{d}/{f}", "wb").write(b)
    n = f"{d}/calls"; open(n, "w")
    open(s + "/carplay/menupatch", "w").write(f"#!/bin/sh\necho menu >> {n}\n" + (f"cp {d}/j $3\n" if fits else "echo menupatch=other_firmware; exit 3\n"))
    open(s + "/carplay/unitpatch", "w").write(f"#!/bin/sh\necho air >> {n}\n" + (f"cp {d}/l $1/libbssservice.so; cp {d}/c $1/pss.cfg\n" if air else f"echo half > $1/pss.cfg; exit 3\n"))
    open(s + "/carplay/menu.patch", "w").write("x")
    if stale: open(s + "/carplay/entry/smartphone.jar", "w").write("half a file")
    for on, sub, fs in ((mfi, "mfi", ("identity.pk8", "certificate.p7b")), (android, "android", ("cert.pem", "key.pem"))):
        if on: os.makedirs(f"{s}/{sub}"); [open(f"{s}/{sub}/{f}", "w").write("own " + f) for f in fs]
    t = T
    for a, b in (("158676364 239874", ck(J)), ("2455809370 1447656", ck(L)), ("4061018012 35337", ck(C)), ("/fs/tmpfs/prepare", d + "/p")): assert a in t, a; t = t.replace(a, b)
    open(d + "/p.sh", "w").write(t)
    for _ in range(2 if twice else 1): r = subprocess.run(["ksh", d + "/p.sh", s], capture_output=True, text=True)
    rd = lambda f: open(f"{s}/{f}", "rb").read() if os.path.exists(f"{s}/{f}") else None
    own = all((rd("mfi/" + f) == b"own " + f.encode()) for f in ("identity.pk8", "certificate.p7b")) if mfi else True
    ok = (rd("carplay/entry/smartphone.jar") == (J if fits else None) and rd("carplay/wireless/libbssservice.so") == (L if air else None) and rd("carplay/wireless/libbssservice.cfg") == (C if air else None)
          and own and (r.returncode == 0) == (mfi or android) and (mfi or not android or b"placeholder" in rd("mfi/identity.pk8")) and (mfi or android or rd("mfi/identity.pk8") is None)
          and not [f for _, _, fs in os.walk(s + "/carplay") for f in fs if "." in f and f not in ("menu.patch",) and len(f.split(".")[0]) <= 8 and len(f.split(".")[-1]) <= 3]   # the MMI would write it in capitals
          and open(n).read().count("menu") == 1 and not os.path.exists(d + "/p") and not [f for _, _, fs in os.walk(s) for f in fs if f.endswith(".new")] and not r.stderr)
    print("ok  " if ok else "FAIL", name); bad |= not ok
    if not ok: print(r.returncode, r.stdout, r.stderr)
run("all there"); run("twice: made once", twice=True); run("half a file from before", stale=True); run("other firmware", fits=False, air=False); run("menu fits, Bluetooth does not", air=False)
run("CarPlay only", android=False); run("Android Auto only", mfi=False); run("no certificates", mfi=False, android=False)
raise SystemExit(bad)
