# the small helper programs of the card, into build/tools
set -u
. /w/docker/tools.sh
cd /w/tools; one() { n=$1; shift; $G -O2 -std=gnu99 -Wall -idirafter /w/qnx-include -o /o/$n "$@" 2> /o/$n.err && sh4-linux-gnu-strip -o /w/build/tools/$n /o/$n && echo "OK $n" || { echo "FAIL $n"; head -5 /o/$n.err; }; }
one usbwatch -I/w/include/sys usbwatch.c
for n in usbgate snooze toneplay displayfree; do one $n $n.c; done
one btcar bluetooth/btcar.c; P=/w/src/port; one airprobe -I$P bluetooth/airprobe.c $P/air.c -lsocket
one wlink -I$P -I$P/native/include bluetooth/wlink.c $P/native/src/auth.c $P/native/src/der.c $P/native/src/identity_openssl.c $P/protocol/iap2_link.c $P/protocol/iap2_csm.c
# made for the unit itself: our menu entry and the Bluetooth files out of the unit's own, and random numbers
one menupatch -Wno-misleading-indentation -Wno-empty-body unit/menupatch.c; one unitpatch unit/unitpatch.c
M=$P/native/vendor/monocypher; one random -I$M unit/random.c $M/monocypher.c
