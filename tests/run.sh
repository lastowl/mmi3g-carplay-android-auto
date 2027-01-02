#!/bin/bash
# The desk tests that need nothing but a C compiler and Python. Run on a Mac or Linux.
cd "$(dirname "$0")/.." || exit 1
T=$(mktemp -d "${TMPDIR:-/tmp}/mmi-tests.XXXXXX"); F=(-g -O1 -w -fsanitize=address,undefined -Isrc/port/aa -Isrc/port -Itools/bluetooth -Isrc/port/native/include -Isrc/port/native/vendor/monocypher); bad=0
try() { n=$1; shift; if "$@" > "$T/$n.txt" 2>&1; then echo "PASS $n"; else echo "FAIL $n"; tail -5 "$T/$n.txt"; bad=1; fi; }
build() { n=$1; shift; ${CC:-cc} "${F[@]}" -o "$T/$n" "$@" 2> "$T/$n.err" || { echo "does not build: $n"; grep -m3 error "$T/$n.err"; bad=1; return 1; }; }
build android_net tests/android_air_net_test.c src/port/aa/aa_net.c src/port/aa/aa_wifi.c && try android_net "$T/android_net"
build android_start tests/android_air_start_test.c src/port/aa/aa_net.c src/port/aa/aa_wifi.c && try android_start "$T/android_start" "$T"
build bluetooth_keep tests/bluetooth_keep_test.c && ( cd "$T" && mkdir keep && ./bluetooth_keep "$T/keep" > keep.txt 2>&1; r=$?; [ $r = 0 ] && ! grep -q FAIL keep.txt && echo "PASS bluetooth_keep" || { echo "FAIL bluetooth_keep"; tail -5 keep.txt; exit 1; } ) || bad=1
build settings tests/settings_test.c src/port/settings_page.c src/port/status_page.c && try settings "$T/settings" "$T"
M=src/port/native/vendor/monocypher
build sign tools/update/sign.c $M/monocypher.c $M/monocypher-ed25519.c && build update_check tests/update_test.c src/port/update_check.c $M/monocypher.c $M/monocypher-ed25519.c && try update python3 tests/update_test.py "$T/update_check" "$T/sign" "$T"
# the fetching needs OpenSSL's headers on this computer
O=; for o in /opt/homebrew/opt/openssl@3 /usr/local/opt/openssl@3 /usr; do [ -f $o/include/openssl/ssl.h ] && { O=$o; break; }; done
if [ -n "$O" ]; then build update_fetch tests/update_fetch_test.c src/port/update_fetch.c src/port/update_check.c $M/monocypher.c $M/monocypher-ed25519.c -I$O/include -L$O/lib -lssl -lcrypto && mkdir "$T/f" && try fetch python3 tests/update_fetch_test.py "$T/update_fetch" "$T/sign" "$T/f"
else echo "left out: fetch (no OpenSSL headers)"; fi
try install_text python3 tests/install_text_test.py
try prepare python3 tests/prepare_test.py
try clean_logs python3 tests/clean_logs_test.py
exit $bad
