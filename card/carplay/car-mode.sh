# car-mode.sh CARD install|remove: called by run.sh when no CarPlay runs. First the logs, then the work; says on the screen how it goes.
S=$1; W=/fs/tmpfs/car-mode; rm -R -f $W; mkdir $W || { ksh /fs/tmpfs/car.sh logs "$S"; exit 73; }; umask 077
for f in mmi-carplay-live libmmi-tlscrypto.so; do cp "$S/carplay/$f" $W/ && chmod 700 $W/$f; done
LD_LIBRARY_PATH=$W:$LD_LIBRARY_PATH; export LD_LIBRARY_PATH
pidin -faNA > $W/ps.txt 2>/dev/null; grep '/usr/bin/layermanagerV2 ' $W/ps.txt > $W/lm.txt; M=0; read M rest < $W/lm.txt
# what is in the car now (OLD) and what this card brings (MMI_VERSION, also shown at the top right)
OLD=; [ -f /mnt/persistence/smartphone/carplay/complete ] && read OLD < /mnt/persistence/smartphone/carplay/complete
MMI_VERSION=; [ $2 = install ] && read MMI_VERSION < "$S/carplay/version.txt"; export MMI_VERSION
echo "in_car=${OLD:-none} card=${MMI_VERSION:-none}"
# one message stays on the screen until quit; text gives it other lines. The log on the card says how far this came
at() { echo "step=$* t=$SECONDS"; }
text() { cat > $W/text.new && mv -f $W/text.new $W/text.txt; }
show() { $W/mmi-carplay-live --notice $M $W/text.txt 600 > $W/notice.txt 2>&1 & NP=$!; at message_on; }
quit() { rm -f $W/text.txt; wait $NP; echo "notice rc=$? t=$SECONDS"; }
# the last message: 20 seconds
tell() { [ -n "$NP" ] || show; sleep 20; quit; }
# before "take the card out": the log and the position check must be on the card
settle() {
    ksh $W/entry/menu-entry.sh status $W/entry $W/entry; ksh /fs/tmpfs/car.sh status "$S"
    i=0; while [ -d /fs/tmpfs/gps-check ] && [ $i -lt 30 ]; do sleep 1; i=$((i+1)); done
}

NP=
$W/mmi-carplay-live --check-platform > $W/check.txt 2>&1; c=$?; echo "check_rc=$c train=$(cat /dev/shmem/sw_trainname.txt)"
[ $c = 0 ] || { echo "mode=refused_wrong_unit"; { echo "This card is for the MMI 3G+ only."; echo "Nothing was changed."; } | text; tell; exit 72; }
CARTEXT=$W/text.txt; export CARTEXT CARDOING CARFROM
# the logs first, before anything is changed, and whatever happens to the message
CARDOING="Copying the logs to the SD card."; CARFROM=; { echo "$CARDOING"; echo "Please wait and leave the SD card in."; } | text; show
ksh /fs/tmpfs/car.sh logs "$S" > $W/logs.txt 2>&1; l=$?; cat $W/logs.txt; at "logs_done rc=$l"
if grep no_logs $W/logs.txt > /dev/null; then LOGS="There were no logs in the car yet."; elif [ $l = 0 ]; then LOGS="The logs are on the SD card."; else LOGS="Not all logs could be copied."; fi
# no certificate at all: nothing would work, so nothing is installed
if [ $2 = install ] && [ "$NOCERT" = 1 ]; then
    echo "mode=refused_no_certificates"; { echo "The certificates are missing on this SD card."; echo "CarPlay: two files in the folder mfi."; echo "Android Auto: two files in the folder android."; echo "Nothing was changed."; } | text; tell; rm -R -f $W; exit 74
fi
mkdir $W/entry && cp "$S"/carplay/entry/* $W/entry/ || exit 70
STEPS() { echo "1. Take the SD card out."; echo "2. Restart the MMI: MENU, knob and top right button."; }
HAVE=0
if [ $2 = install ] && [ "$OLD" = "$MMI_VERSION" ]; then
    CARDOING="CarPlay / Android Auto version $OLD is in the car."
    # the start step counts too: without it the version in the car never starts
    ksh $W/entry/menu-entry.sh check $W/entry $W/entry; b=$?; ksh /fs/tmpfs/car.sh check "$S"; a=$?; [ $a$b = 00 ] && HAVE=1; at "already_there=$HAVE"
fi
if [ $HAVE = 1 ]; then
    # second time in with the same version: the checks for wireless CarPlay, when the card asks for them
    WSAY=
    if [ -f "$S/carplay/wireless/wcheck.sh" ] && grep '^WIRELESS 1' "$S/carplay/settings.txt" > /dev/null; then
        cp "$S/carplay/wireless/wcheck.sh" $W/wcheck.sh; WOUT=$W/wcheck.out; export WOUT
        at wcheck; ksh $W/wcheck.sh "$S" < /dev/null > $W/wcheck.log 2>&1; at "wcheck_done rc=$?"; cat $W/wcheck.log
        [ -s $W/wcheck.out ] && { read WSAY < $W/wcheck.out; WSAY="Wireless check: $WSAY"; }
    fi
    settle; { echo "CarPlay / Android Auto version $OLD is already installed."; echo "Nothing was changed."; echo "$LOGS"; [ -n "$WSAY" ] && echo "$WSAY"; STEPS; } | text
elif [ $2 = install ]; then
    FROMTO=; if [ -z "$OLD" ]; then DOING="Installing CarPlay / Android Auto version $MMI_VERSION."; DONE="CarPlay / Android Auto version $MMI_VERSION is installed."
    elif [ "$OLD" = "$MMI_VERSION" ]; then DOING="Installing CarPlay / Android Auto version $MMI_VERSION again."; DONE="CarPlay / Android Auto version $MMI_VERSION is installed again."
    else FROMTO="from version $OLD to version $MMI_VERSION."; DOING="Upgrading CarPlay / Android Auto"; DONE="Upgraded CarPlay / Android Auto"; fi
    { echo "$DOING"; [ -n "$FROMTO" ] && echo "$FROMTO"; echo "Please wait and leave the SD card in."; } | text
    CARDOING=$DOING; CARFROM=$FROMTO
    # the start step first (two seconds): it starts nothing until the program is complete. After it, a restart at any
    # moment leaves either the version before, or this one. In the car (30 Dec) a cut between the two left the program without its start
    at start_step; ( umask 022; ksh $W/entry/menu-entry.sh install $W/entry $W/entry ) > $W/entry.txt 2>&1; b=$?; cat $W/entry.txt; at "start_step_done rc=$b"
    a=1; [ $b = 0 ] && { ksh /fs/tmpfs/car.sh install "$S"; a=$?; at "program_done rc=$a"; }
    # the car's hard disk keeps new files in memory for up to ten seconds, and there is no sync here
    [ $a = 0 ] && { { echo "$DOING"; [ -n "$FROMTO" ] && echo "$FROMTO"; echo "Saving. Please wait and leave the SD card in."; } | text; sleep 15; at saved; }
    settle
    if [ $a = 0 ] && [ $b = 0 ] && grep 'row=no' $W/entry.txt > /dev/null; then { echo "$DONE"; [ -n "$FROMTO" ] && echo "$FROMTO"; echo "For sound, choose AUX as the source."; echo "$LOGS"; STEPS; } | text
    elif [ $a = 0 ] && [ $b = 0 ]; then { echo "$DONE"; [ -n "$FROMTO" ] && echo "$FROMTO"; echo "$LOGS"; STEPS; } | text
    elif [ $b != 0 ]; then { echo "CarPlay / Android Auto could not be set to start by itself."; echo "Use the SD card with MODE run, and keep its log."; } | text
    else { echo "CarPlay / Android Auto version $MMI_VERSION was not installed."; if [ -n "$OLD" ]; then echo "Version $OLD is still in the car."; else echo "Put the card in again to try once more."; fi; } | text; fi
else
    # the start step first, then the program
    ( umask 022; ksh $W/entry/menu-entry.sh remove $W/entry $W/entry ); b=$?
    ksh /fs/tmpfs/car.sh remove "$S"; a=$?; settle
    if [ $a = 0 ] && [ $b = 0 ]; then { echo "CarPlay / Android Auto is removed from the car."; echo "$LOGS"; STEPS; } | text
    else { echo "Not everything could be removed."; echo "Keep the SD card for the log."; } | text; fi
fi
echo "mode_done=$2 program_rc=$a row_rc=$b waited=$i"; tell; rm -R -f $W
[ "$a$b" = 00 ]
