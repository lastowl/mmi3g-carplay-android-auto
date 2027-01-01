#!/usr/bin/env python3
"""clean-logs.py CARD [OUT.zip]: packs the logs of your SD card for a bug report, without private details.

CARD is the card itself, or a copy of its folders `car-logs` and `logs`. Nothing on the card is changed.
Only text logs this project writes are taken. Sound recordings, certificates, keys and the folder `trust` are never taken.
Addresses, names, phone ids, network names, positions and street names are replaced by words such as (address).
Please look through the result before you post it: a program cannot recognise everything."""
import os, re, sys, zipfile
KEEP = re.compile(r"^(status|console|check|gate|session(-\d+)?|usb(-\d+)?|processes(-\w+)*|times-[\w-]+|keys-\d+|syslog(-\d+)?|link|display|screen-\w+|menu-notes|"
                  r"result|entry|air|air-keep|version|car-mode|MMI3G_AUDIO_BOOT|send-\w+|dec-\w+|notice-\w+)\.txt$|^version\.txt$")
WORDS = r"ssid|psk|pass|password|passphrase|wpa_passphrase|devname|device_?name|phone_?name|friendly_?name|serial|serial_?number|udid|phone_record|street|road|destination|title|artist|album|vin|imei|host_?name"
RULES = [
    (re.compile(r"\b(" + WORDS + r")(\s*[=:]\s*)(?=\S).*?(?=\s+[A-Za-z_]+=|$)", re.I), r"\1\2(hidden)"),
    (re.compile(r"\b(?:[0-9A-Fa-f]{1,2}[:-]){5}[0-9A-Fa-f]{1,2}\b"), "(address)"),
    (re.compile(r"(?<![\w:])(?:[0-9a-f]{1,4}:){2,7}:?[0-9a-f]{0,4}(?::[0-9a-f]{1,4})*(?:%\w+)?(?![\w:])|\bfe80::[0-9a-f:]+(?:%\w+)?", re.I), None),
    (re.compile(r"\b[0-9A-Fa-f]{8}-(?:[0-9A-Fa-f]{16}|(?:[0-9A-Fa-f]{4}-){3}[0-9A-Fa-f]{12})\b"), "(id)"),
    (re.compile(r"\b(?:WAU|WUA|TRU|WVW|WVG|WV1|WV2|WP0|WP1|SCB|SCA|ZHW|TMB|VSS)[A-HJ-NPR-Z0-9]{14}\b"), "(vin)"),
    (re.compile(r"\$G[A-Z]{4},[^\r\n]*"), "(position)"),
    (re.compile(r"\b(lat|lon|lng|latitude|longitude)(\s*[=:]\s*)[-+]?\d[\d.]*", re.I), r"\1\2(position)"),
    (re.compile(r"(?<![\d.])[-+]?\d{1,3}\.\d{4,}\s*[,; ]\s*[-+]?\d{1,3}\.\d{4,}"), "(position)"),
    (re.compile(r"[\w.+-]+@[\w-]+\.[\w.]+"), "(mail)"),
    (re.compile(r"(?<![\w+])(?:\+\d|00\d|0)\d{9,12}(?!\w)"), "(number)"),
    (re.compile(r"[^\s=\"]+(?:'|\u2019|\u00e2\u0080\u0099)s (?:iPhone|iPad|Phone|Galaxy|Pixel)\b[^\r\n=]*", re.I), "(name)"),
]
TIME = re.compile(r"^\d{1,2}:\d{2}:\d{2}(:\d+)?$")
HEX = re.compile(r"\b[0-9A-Fa-f]{24,}\b")
HEX_OK = ("config_descriptor ", "ncm_notice_bytes=", "video_settings=", "oem_")   # USB and picture facts we need, without names
AS_IS = ("apple_usb_mode_bytes=",)
def clean(line):
    if line.lstrip().startswith(AS_IS) or "/usr/bin/devb-" in line: return line   # driver options look like addresses
    for rule, word in RULES: line = rule.sub(word or (lambda m: m[0] if TIME.match(m[0]) else "(address)"), line)
    return line if line.lstrip().startswith(HEX_OK) else HEX.sub("(hex)", line)
def main(card, out):
    if not os.path.isdir(card): sys.exit("no such folder: " + card)
    if os.path.exists(out): sys.exit(out + " exists already")
    got, left = [], 0
    for top in ("car-logs", "logs"):
        for folder, dirs, files in os.walk(os.path.join(card, top)):
            dirs[:] = [d for d in dirs if d not in ("mfi", "android", "trust", "link")]
            for f in sorted(files):
                path = os.path.join(folder, f)
                if os.path.islink(path) or not KEEP.match(f) or os.path.getsize(path) > 5_000_000: left += 1; continue
                text = open(path, encoding="utf-8", errors="replace").read()
                got.append((os.path.relpath(path, card), "\n".join(clean(l) for l in text.splitlines()) + "\n"))
    if not got: sys.exit("no logs found in car-logs or logs")
    with zipfile.ZipFile(out, "x", zipfile.ZIP_DEFLATED) as z:
        for name, text in got: z.writestr(name.replace(os.sep, "/"), text)
    print(f"{out}: {len(got)} logs, {left} other files left out. Please look through it before you post it.")
if __name__ == "__main__":
    if len(sys.argv) not in (2, 3): sys.exit(__doc__)
    main(sys.argv[1], sys.argv[2] if len(sys.argv) == 3 else "mmi-logs.zip")
