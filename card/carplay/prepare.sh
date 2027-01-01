# prepare.sh CARD : makes, from this MMI's own files, what the card may not bring: the menu entry and the two Bluetooth files for wireless.
# They are written to the card, so this happens once. Audi's files are only read. A part that does not fit this MMI is left out, with a line that says so.
S=$1; C=$S/carplay; PW=/fs/tmpfs/prepare; rm -R -f $PW; mkdir $PW || exit 0
psum() { [ -f "$1" ] || { echo none; return; }; cksum < "$1" | while read a b c; do echo "$a $b"; done; }
pput() { cp "$1" "$2.new" && [ "$(psum "$1")" = "$(psum "$2.new")" ] && mv -f "$2.new" "$2" || { rm -f "$2.new"; echo "prepare=card_not_written file=${2##*/}"; return 1; }; }
# JAR, LIB and CFG: what the results must be. Names made here need more than 8 letters before the dot: the MMI writes a short
# name to the card in capitals (PSS.CFG), and on the car's own disk that is another file
JAR="158676364 239874"; LIB="2455809370 1447656"; CFG="4061018012 35337"
J=/lsd/lsd.jxe; [ -f $J ] || J=/mnt/ifs-root/lsd/lsd.jxe
if [ "$(psum "$C/entry/smartphone.jar")" != "$JAR" ]; then
    cp "$C/menupatch" "$C/menu.patch" $PW/ && chmod 700 $PW/menupatch && $PW/menupatch $J $PW/menu.patch $PW/smartphone.jar
    if [ "$(psum $PW/smartphone.jar)" = "$JAR" ]; then pput $PW/smartphone.jar "$C/entry/smartphone.jar" && echo "prepare=menu_made"; else rm -f "$C/entry/smartphone.jar"; echo "prepare=no_menu_entry_for_this_version"; fi
    rm -f $PW/smartphone.jar
fi
if [ "$(psum "$C/wireless/libbssservice.so")" != "$LIB" ] || [ "$(psum "$C/wireless/libbssservice.cfg")" != "$CFG" ]; then
    cp "$C/unitpatch" $PW/ && chmod 700 $PW/unitpatch && $PW/unitpatch $PW
    if [ "$(psum $PW/libbssservice.so)" = "$LIB" ] && [ "$(psum $PW/pss.cfg)" = "$CFG" ]; then pput $PW/libbssservice.so "$C/wireless/libbssservice.so" && pput $PW/pss.cfg "$C/wireless/libbssservice.cfg" && echo "prepare=wireless_made"; else rm -f "$C/wireless/libbssservice.so" "$C/wireless/libbssservice.cfg"; echo "prepare=no_wireless_for_this_version"; fi
fi
# The owner's certificates: mfi for CarPlay, android for Android Auto. With only one pair the other phone does not work, the rest does
[ -s "$S/mfi/identity.pk8" ] && [ -s "$S/mfi/certificate.p7b" ] && M=1 || M=0
[ -s "$S/android/cert.pem" ] && [ -s "$S/android/key.pem" ] && A=1 || A=0
if [ $M = 0 ] && [ $A = 1 ]; then
    [ -d "$S/mfi" ] || mkdir "$S/mfi"
    for f in identity.pk8 certificate.p7b; do [ -s "$S/mfi/$f" ] || echo "placeholder, not a certificate: no CarPlay with this card" > "$S/mfi/$f"; done
fi
echo "prepare=done carplay_certificate=$M android_certificate=$A t=$SECONDS"; rm -R -f $PW
[ $M$A != 00 ]
