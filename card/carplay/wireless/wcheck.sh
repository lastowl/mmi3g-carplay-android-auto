# wcheck.sh CARD: the two checks for wireless CarPlay, run by car-mode.sh when this version is already in the car, after
# the logs. In a shell of its own. Wi-Fi: looks and pings only. Bluetooth: only with a phone connected to the MMI; Audi's
# phone program rests about two minutes and is started again (wireless.sh). No Wi-Fi details go to the phone. Pull the card to stop.
SD=$1; SRC=$SD/carplay; RAM=/fs/tmpfs/wcheck; umask 077; cd /
rm -R -f $RAM; mkdir $RAM $RAM/id || exit 73
n=0; while [ -d "$SD/logs/wireless-$n" ]; do n=$((n+1)); [ $n -le 200 ] || exit 73; done
[ -d "$SD/logs" ] || mkdir "$SD/logs"; DIR=$SD/logs/wireless-$n; mkdir "$DIR" || exit 73
st() { echo "$* t=$SECONDS" >> "$DIR/status.txt"; }
card_here() { [ -f "$SRC/settings.txt" ]; }
ps_save() { psf=$1; shift; pidin -faNA 2> /dev/null | grep "$@" | grep -v grep > "$psf"; }
find_pid() { L=""; ps_save $RAM/ps1.txt -e "$1"; read L < $RAM/ps1.txt; set -- $L; echo "$1"; }
sum() { cksum < "$1" | while read a b c; do echo "$a $b"; done; }
lim() {
    lt=$1; shift; rm -f $RAM/lim.done; ( "$@"; echo $? > $RAM/lim.done ) & lp=$!; li=0
    while [ ! -s $RAM/lim.done ] && [ $li -lt $lt ]; do sleep 1; li=$((li+1)); done
    [ -s $RAM/lim.done ] && { read lr < $RAM/lim.done; return $lr; }
    kill -9 $lp 2> /dev/null; st "time_limit=$1"; return 99
}
say() { [ -z "$CARTEXT" ] || { cat > $CARTEXT.w && mv -f $CARTEXT.w $CARTEXT; }; }
RNG=; ID=$RAM/id; MMI_USB_HELD=1; export MMI_USB_HELD   # the memory disk ignores chmod: no check of file rights
cp "$SRC/wireless/wireless.sh" "$SRC/wireless/airprobe" "$SRC/libmmi-tlscrypto.so" "$SRC/random" $RAM/ && chmod 700 $RAM/airprobe $RAM/random $RAM/libmmi-tlscrypto.so || { rm -R -f $RAM; exit 74; }
for f in identity.pk8 certificate.p7b; do cp "$SD/mfi/$f" $ID/$f && chmod 600 $ID/$f || { rm -R -f $RAM; exit 74; }; done
. $RAM/wireless.sh
trap 'w_back; [ -n "$RNG" ] && kill $RNG; rm -R -f $RAM; exit 75' TERM INT HUP
st "begin version=$(cat $SRC/version.txt)"
{ echo "Checks for wireless CarPlay, 1 of 2: Wi-Fi."; echo "Please wait and leave the SD card in."; } | say
lim 70 w_wifi > "$DIR/wireless-wifi.txt" 2>&1
lim 20 $RAM/airprobe uap0 5 > "$DIR/air.txt" 2>&1; st "air rc=$?"
{ echo "Checks for wireless CarPlay, 2 of 2: Bluetooth."; echo "About 4 minutes. Bluetooth in the MMI rests meanwhile."; echo "Keep the iPhone unlocked. If it asks about CarPlay, say yes."; echo "Leave the SD card in."; } | say
[ -e /dev/random ] || { $RAM/random -p -t > /dev/null 2>&1 & RNG=$!; sleep 2; }
w_run; w_back
for f in open connect link back; do [ -f "$W/$f.txt" ] && card_here && cp "$W/$f.txt" "$DIR/wireless-$f.txt"; done
[ -n "$RNG" ] && kill $RNG 2> /dev/null
card_here && { st "wireless=$WRES"; echo "$WRES" > "$DIR/result.txt"; }
echo "$WRES" > ${WOUT:-/dev/null}
[ -n "$W" ] && rm -R -f "$W"; rm -R -f $RAM; exit 0
