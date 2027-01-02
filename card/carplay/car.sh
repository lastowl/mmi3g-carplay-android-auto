# car.sh logs|check|install|remove|status CARD : CarPlay on the car's own disk. Read and run by the card's run.sh.
# Only /mnt/persistence/smartphone is written here; Audi keeps this disk area writable itself. The row in the
# source list is a separate step (entry/menu-entry.sh). Every step may be cut by a power loss:
#   carplay.new is filled and compared, gets "complete" last, and only then takes the name carplay.
#   the start step uses carplay, or carplay.old when carplay is not complete or twice did not get ready.
BASE=${CARROOT}/mnt/persistence; H=$BASE/smartphone
sum() { [ -f "$1" ] || { echo none; return; }; cksum < "$1" | while read a b c; do echo "$a $b"; done; }
same() { [ -s "$1" ] && [ "$(sum "$1")" = "$(sum "$2")" ]; }
say() { echo "car=$1 t=$SECONDS"; }
# how far the copying is, on the screen: car-mode.sh gives the text file and its lines
far() { [ -z "$CARTEXT" ] || { { echo "$CARDOING"; [ -n "$CARFROM" ] && echo "$CARFROM"; echo "${CARPART}file $1 of $2."; echo "Please wait and leave the SD card in."; echo "This can take a few minutes. Do not restart the MMI."; } > "$CARTEXT.new" && mv -f "$CARTEXT.new" "$CARTEXT"; }; }
# files below $1, without the folder itself; the MMI has no find
list() { ( cd "$1" && for f in * */*; do [ -f "$f" ] && echo "$f"; done; : ); }
tree() { # FROM TO: copy every file and compare it
    [ -d "$2" ] || mkdir "$2" || return 1
    list "$1" > "$T.list" || return 1
    tn=0; tm=$(grep -c . "$T.list")
    while read f; do
        tn=$((tn+1)); far $tn $tm
        case "$f" in */*) [ -d "$2/${f%/*}" ] || mkdir "$2/${f%/*}" || return 1 ;; esac
        cp "$1/$f" "$2/$f" && [ "$(sum "$1/$f")" = "$(sum "$2/$f")" ] || { say "copy_differs file=$f"; return 1; }
    done < "$T.list"
}
SD=$2; T=${CARTMP:-/dev/shmem}/car-sh; CARPART="Copying "
case $1 in
status)
    for d in carplay carplay.old; do [ -f "$H/$d/complete" ] && { read v < "$H/$d/complete"; ok=no; [ -f "$H/$d/ok" ] && ok=yes; say "$d version=$v reached_ready=$ok"; }; done
    [ -d "$H" ] || say none; exit 0 ;;
logs)
    # always the first thing a card does, and never a reason to stop
    [ -d "$H/logs" ] || { say no_logs; exit 0; }
    # the newest 20 copies stay on the card; each holds the last 12 starts
    n=0; for d in "$SD"/car-logs/*; do d=${d##*/}; case "$d" in ''|*[!0-9]*) ;; *) [ "$d" -ge $n ] && n=$((d+1)) ;; esac; done
    [ -d "$SD/car-logs" ] || mkdir "$SD/car-logs" || exit 1
    mkdir "$SD/car-logs/$n" || exit 1
    ksh "$0" status > "$SD/car-logs/$n/version.txt" 2>&1; bad=0
    ln=0; lm=0; for d in "$H"/logs/*; do [ -d "$d" ] && lm=$((lm+1)); done
    for d in "$H"/logs/*; do
        [ -d "$d" ] && { ln=$((ln+1)); CARPART="Log $ln of $lm: "; }
        if [ -d "$d" ]; then tree "$d" "$SD/car-logs/$n/${d##*/}" || bad=1; elif [ -f "$d" ]; then cp "$d" "$SD/car-logs/$n/" || bad=1; fi
    done
    # old ones go only after a whole new copy
    [ $bad = 0 ] && for d in "$SD"/car-logs/*; do on=${d##*/}; case "$on" in ''|*[!0-9]*) ;; *) [ "$on" -le $((n-20)) ] && rm -R -f "$d" ;; esac; done
    say "logs_copied folder=car-logs/$n logs=$lm bad=$bad"; exit $bad ;;
check)
    # is the version in the car complete and the same as this card's, file by file?
    [ -f "$H/carplay/complete" ] || { say check_not_complete; exit 1; }
    list "$SD/carplay" > "$T.list"; tn=0; tm=$(grep -c . "$T.list"); bad=0; CARPART="Checking "
    while read f; do tn=$((tn+1)); far $tn $tm; [ "$(sum "$SD/carplay/$f")" = "$(sum "$H/carplay/$f")" ] || { say "check_differs file=$f"; bad=1; break; }; done < "$T.list"
    same "$SD/run.sh" "$H/run.sh" || { say check_differs_start; bad=1; }
    for f in identity.pk8 certificate.p7b; do same "$SD/mfi/$f" "$H/mfi/$f" || { say check_differs_identity; bad=1; }; done
    for f in cert.pem key.pem; do [ ! -s "$SD/android/$f" ] || same "$SD/android/$f" "$H/android/$f" || { say check_differs_android; bad=1; }; done
    say "check_done bad=$bad"; exit $bad ;;
install)
    [ -d "$BASE" ] || { say refused_no_disk; exit 1; }
    OWN="mfi/identity.pk8 mfi/certificate.p7b"
    # an update file (update.sh) has no certificates: what the car has stays as it is
    [ "$CARKEEP" = 1 ] && { OWN=; [ -s "$H/mfi/identity.pk8" ] && [ -s "$H/mfi/certificate.p7b" ] || { say refused_no_certificates_in_car; exit 1; }; }
    for f in carplay/carplay.sh carplay/settings.txt carplay/mmi-carplay-live carplay/version.txt $OWN run.sh; do [ -s "$SD/$f" ] || { say "refused_missing_$f"; exit 1; }; done
    ( umask 077; [ -d "$H" ] || mkdir "$H" ) && [ -w "$H" ] || { say refused_not_writable; exit 1; }
    umask 077; rm -R -f "$H/carplay.new"
    if ! tree "$SD/carplay" "$H/carplay.new"; then rm -R -f "$H/carplay.new"; say failed_nothing_changed; exit 1; fi
    say copied; rm -f "$H/carplay.new/complete" "$H/carplay.new/ok"
    # what belongs to the owner stays through updates; the phones' trust only when the car has none
    for d in mfi trust logs; do [ -d "$H/$d" ] || mkdir "$H/$d"; done
    for f in identity.pk8 certificate.p7b; do
        [ "$CARKEEP" = 1 ] && continue
        same "$SD/mfi/$f" "$H/mfi/$f" && continue
        cp "$SD/mfi/$f" "$H/mfi/$f.new" && same "$SD/mfi/$f" "$H/mfi/$f.new" && mv -f "$H/mfi/$f.new" "$H/mfi/$f" || { rm -R -f "$H/carplay.new"; say failed_identity; exit 1; }
    done
    for f in "$SD"/trust/pair-*.plist; do
        [ -s "$f" ] || continue; g=$H/trust/${f##*/}; [ -s "$g" ] && continue
        cp "$f" "$g.new" && same "$f" "$g.new" && mv -f "$g.new" "$g"
    done
    # Android Auto's certificate, only when the card has one; CarPlay installs with or without it
    if [ -s "$SD/android/cert.pem" ] && [ -s "$SD/android/key.pem" ]; then
        [ -d "$H/android" ] || mkdir "$H/android"
        for f in cert.pem key.pem; do
            same "$SD/android/$f" "$H/android/$f" && continue
            cp "$SD/android/$f" "$H/android/$f.new" && same "$SD/android/$f" "$H/android/$f.new" && mv -f "$H/android/$f.new" "$H/android/$f" || { rm -f "$H/android/$f.new"; say failed_android_certificate; }
        done
    fi
    cp "$SD/run.sh" "$H/run.new" && same "$SD/run.sh" "$H/run.new" && mv -f "$H/run.new" "$H/run.sh" || { rm -R -f "$H/carplay.new"; say failed_run; exit 1; }
    cp "$H/carplay.new/version.txt" "$H/carplay.new/complete"
    [ "$(sum "$H/carplay.new/complete")" = "$(sum "$SD/carplay/version.txt")" ] || { rm -R -f "$H/carplay.new"; say failed_mark; exit 1; }
    # the version that is kept: the present one if it ever got ready, else the older one stays
    if [ -f "$H/carplay/complete" ] && { [ -f "$H/carplay/ok" ] || [ ! -f "$H/carplay.old/complete" ]; }; then
        rm -R -f "$H/carplay.old"; mv "$H/carplay" "$H/carplay.old" || { say failed_old; exit 1; }
    else rm -R -f "$H/carplay"; fi
    rm -f "$H/trying"
    mv "$H/carplay.new" "$H/carplay" && [ -f "$H/carplay/complete" ] || { say failed_name; exit 1; }
    say installed; exit 0 ;;
remove)
    [ -d "$H" ] || { say none; exit 0; }
    # first the marks: from here on the start step finds nothing to start
    rm -f "$H/carplay/complete" "$H/carplay.old/complete" "$H/carplay.new/complete"; rm -R -f "$H"
    [ -d "$H" ] && { say remove_incomplete; exit 1; }
    say removed; exit 0 ;;
esac
say usage; exit 1
