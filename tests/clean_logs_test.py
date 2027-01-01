"""Private details planted in logs must be gone; the facts we need must stay. All values are made up."""
import os, subprocess, sys, tempfile, zipfile
R = os.path.dirname(os.path.dirname(os.path.abspath(__file__))); bad = 0
def ok(what, c):
    global bad
    if not c: bad = 1; print("FAIL", what)
SECRET = ["Zaphod", "MyHomeNet", "hunter2secret", "02:00:5E:00:00:01", "0200:5eff", "00008110-000A1B2C3D4E5F60", "WAUZZZ4G0EN000000", "51.12345", "Fakestreet", "+441234567890", "someone@example.com", "deadbeefdeadbeefdeadbeefdeadbeef", "Trillian"]
LINES = """devName=Zaphod (1)
name of phone: Zaphod's iPhone
ssid=MyHomeNet pass=hunter2secret channel=6
link 02:00:5E:00:00:01
addr fe80::0200:5eff:fe00:1%uap0 up
udid 00008110-000A1B2C3D4E5F60
car WAUZZZ4G0EN000000
fix 51.12345, -0.12345
street=Fakestreet 12 turn_m=200
call +441234567890
mail someone@example.com
key deadbeefdeadbeefdeadbeefdeadbeef
artist=Trillian
"""
GOOD = ["session_end n=2 rc=30 picture=0 lasted=0 t=63", "version=0.9.0 installed=1", "Jan 01 00:01:05 2 20001 7 something", "train=HN+R_EU_AU_K0942_4", "rtsp_step=SETUP status=200", "turn_m=200", "channel=6",
        "config_descriptor index=0 value=1 bytes=39 ncm_parse=0 hex=09022700010104c0fa09040000030601011b07", "clock_replies ok=9 late=0 slowest_ms=12"]
with tempfile.TemporaryDirectory() as d:
    for p, t in {"car-logs/0/carplay-1/status.txt": LINES + "\n".join(GOOD), "car-logs/0/carplay-1/mic-all.raw": "voice", "car-logs/0/carplay-1/android-key.txt": "k", "car-logs/0/link/status.txt": "k", "mfi/identity.pk8": "k", "trust/pair-1.plist": "k"}.items():
        os.makedirs(os.path.dirname(f"{d}/{p}"), exist_ok=True); open(f"{d}/{p}", "w").write(t)
    o = d + "/o.zip"; subprocess.run([sys.executable, R + "/tools/clean-logs.py", d, o], check=True, stdout=subprocess.DEVNULL)
    z = zipfile.ZipFile(o); ok("only the log is taken", z.namelist() == ["car-logs/0/carplay-1/status.txt"]); t = z.read(z.namelist()[0]).decode()
    for s in SECRET: ok("still there: " + s, s.lower() not in t.lower())
    for s in GOOD: ok("lost: " + s, s in t)
sys.exit(bad)
