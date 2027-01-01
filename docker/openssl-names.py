#!/usr/bin/env python3
"""nm --defined-only libssl.a libcrypto.a | openssl-names.py : every function of OpenSSL that our sources name, one a line.
Our programs look these functions up by name while running, so one that is missing would be noticed only then."""
import os, re, sys
R = os.path.dirname(os.path.dirname(os.path.abspath(__file__))); asked = set()
for top in ("src", "tools"):
    for d, _, fs in os.walk(f"{R}/{top}"):
        for f in fs:
            if f.endswith((".c", ".h")): asked |= set(re.findall(r'"([A-Za-z_]\w+)"', open(f"{d}/{f}", errors="replace").read()))
there = {l.split()[2] for l in sys.stdin if len(l.split()) == 3 and l.split()[1] in "TDBR"}
print("\n".join(sorted(asked & there)))
