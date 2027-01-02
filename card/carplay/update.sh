# update.sh look|install : an update from the settings page, without the self-starting card. Run from RAM by carplay.sh of the installed version.
# look: is there an update file (mmi3g-update*.bin) on an SD card, is it ours and newer? Writes what the page shows to NOTE.
# install: on its own, after the installed version has made room. Everything of it is unpacked and checked on the car's disk
# before anything in use is touched; then the same steps as from a card: car.sh keeps the version before, menu-entry.sh the start step.
H=${CARROOT}/mnt/persistence/smartphone; LEAVE=/dev/shmem/smartphone-leave; O=${CARROOT}/fs/tmpfs/carplay-one; CARDS=${CARDS:-/mnt/sdcard}
OLD=; read OLD < $H/carplay/complete
case $1 in
look)   # PROGRAM NOTE
    BEST=; BESTV=$OLD; SEEN=0; WHY=
    for c in $CARDS* $H/download; do for f in "$c"/mmi3g-update*.bin "$c"/MMI3G-UPDATE*.BIN; do
        [ -s "$f" ] || continue; SEEN=1
        set -- "$1" "$2" "$3" $("$2" --update-info "$f" "$BESTV" 2> /dev/null); echo "look=$f $4 $5 $6"
        case "$4 $6" in "update=ok newer=1") BEST=$f; BESTV=${5#version=} ;; update=ok*) [ -n "$WHY" ] || WHY=same ;; update=signature*) WHY=foreign ;; *) WHY=broken ;; esac
    done; done
    if [ -n "$BEST" ]; then { echo "$BESTV"; echo "From version $OLD to version $BESTV. Only while parked."; case "$BEST" in $H/*) echo "Certificates and settings stay." ;; *) echo "Leave the SD card in. Certificates and settings stay." ;; esac; } > "$3"; echo "$BEST" > "$3.file"
    else rm -f "$3.file"; { echo "-"; case "$SEEN$WHY" in
        0) echo "Nothing found. Version $OLD is in the car."; echo "For an SD card: copy mmi3g-update.bin from our release page to it." ;;
        1same) echo "Version $OLD is in the car. Nothing newer was found." ;;
        1foreign) echo "This update file is not from this project."; echo "It was not used." ;;
        *) echo "The update file is damaged or not complete."; echo "Copy it to the SD card again." ;; esac; } > "$3"; fi
    exit 0 ;;
install) ;;   # FILE
*) exit 1 ;;
esac
F=$2; W=${CARROOT}/fs/tmpfs/car-update; U=$H/update; cd /; rm -R -f $W; mkdir $W || exit 73; umask 077
at() { echo "update_step=$* t=$SECONDS"; }
text() { cat > $W/text.new && mv -f $W/text.new $W/text.txt; }
# the installed version ends first. One that does not end keeps its place, and nothing is changed
i=0; until mkdir $O 2> /dev/null; do i=$((i+1)); [ $i -le 90 ] || { at not_done_carplay_still_running; rm -f $LEAVE; rm -R -f $W; exit 1; }; sleep 1; done
echo $$ > $O/pid; rm -f $LEAVE; at room_made
CARD="Please wait and leave the SD card in."; SAY="The update file is damaged, or the SD card was taken out."
case "$F" in $H/*) CARD="Please wait."; SAY="The update file is damaged. It was removed." ;; esac
for f in mmi-carplay-live libmmi-tlscrypto.so; do cp $H/carplay/$f $W/ && chmod 700 $W/$f; done
LD_LIBRARY_PATH=$W:$LD_LIBRARY_PATH; export LD_LIBRARY_PATH; MMI_VERSION=$OLD; export MMI_VERSION
pidin -faNA > $W/ps.txt 2> /dev/null; grep '/usr/bin/layermanagerV2 ' $W/ps.txt > $W/lm.txt; M=0; read M rest < $W/lm.txt
{ echo "Updating CarPlay / Android Auto"; echo "Checking the update. $CARD"; } | text
$W/mmi-carplay-live --notice $M $W/text.txt 600 > $W/notice.txt 2>&1 & NP=$!
NEW=; RESTART=0; a=1; b=0
rm -R -f $U; mkdir $U && $W/mmi-carplay-live --update-unpack "$F" $U > $W/unpack.txt 2>&1 && read NEW < $U/carplay/version.txt; cat $W/unpack.txt; at unpacked
grep update=not_written $W/unpack.txt > /dev/null && SAY="There is not enough room on the MMI's disk."
if [ -n "$NEW" ]; then
    FROMTO="from version $OLD to version $NEW."
    CARDOING="Updating CarPlay / Android Auto"; CARFROM=$FROMTO; CARTEXT=$W/text.txt; CARKEEP=1; export CARDOING CARFROM CARTEXT CARKEEP
    { echo "$CARDOING"; echo "$FROMTO"; echo "Please wait. Do not restart the MMI."; } | text
    # from here on the new version's own steps; what is made from this MMI's files is made again
    # (what the car has is offered first: prepare.sh takes it when it is exactly what the new version needs)
    D=${CARROOT}/mnt/efs-system/lsd; ROW=0
    [ -s $D/smartphone.jar ] && { ROW=1; cp $D/smartphone.jar $U/carplay/entry/smartphone.jar; }
    for f in libbssservice.so libbssservice.cfg; do [ -s $H/carplay/wireless/$f ] && cp $H/carplay/wireless/$f $U/carplay/wireless/$f; done
    ksh $U/carplay/prepare.sh $U; at prepared; rm -R -f $U/mfi $U/android
fi
# an update must not take our row out of the menus, or wireless away
if [ -n "$NEW" ] && { { [ $ROW = 1 ] && [ ! -s $U/carplay/entry/smartphone.jar ]; } || { [ -s $H/carplay/wireless/libbssservice.so ] && [ ! -s $U/carplay/wireless/libbssservice.so ]; }; }; then
    at refused_parts_missing; SAY="The menu entry or the wireless part could not be made."
elif [ -n "$NEW" ]; then
    mkdir $W/entry && cp $U/carplay/entry/* $W/entry/; cp $U/carplay/car.sh $W/car.sh
    # the menus and the start step are only changed when they differ, and only then the MMI must be restarted
    ksh $W/entry/menu-entry.sh check $W/entry $W/entry || { RESTART=1; ( umask 022; ksh $W/entry/menu-entry.sh install $W/entry $W/entry ); b=$?; at "start_step rc=$b"; }
    [ $b = 0 ] && { ksh $W/car.sh install $U; a=$?; at "program rc=$a"; }
    SAY="The new version could not be installed."
    # the car's hard disk keeps new files in memory for up to ten seconds, and there is no sync here
    [ $a = 0 ] && { { echo "$CARDOING"; echo "$FROMTO"; echo "Saving. Please wait. Do not restart the MMI."; } | text; sleep 15; }
fi
rm -R -f $U
# a fetched file is used once: installed or damaged, it goes; after another trouble it may be tried again
{ [ $a = 0 ] || { [ -z "$NEW" ] && ! grep update=not_written $W/unpack.txt > /dev/null; }; } && rm -R -f $H/download
if [ $a = 0 ] && [ $RESTART = 0 ]; then { echo "Updated CarPlay / Android Auto"; echo "$FROMTO"; echo "Ready to use. No restart needed."; } | text
elif [ $a = 0 ]; then { echo "Updated CarPlay / Android Auto"; echo "$FROMTO"; echo "Now restart the MMI: MENU, knob and top right button."; } | text
elif [ $b = 0 ]; then { echo "$SAY"; echo "Nothing was changed. Version $OLD is still in the car."; } | text
else { echo "The update could not be finished."; echo "Please use the SD card with MODE install."; } | text; fi
at "done rc=$a start_rc=$b restart=$RESTART"; [ $RESTART = 1 ] && sleep 20; sleep 10; rm -f $W/text.txt; wait $NP; rm -R -f $W $O
# with a new start step the new version waits for the restart; otherwise it (or, after a failure, the old one) starts now
[ $a = 0 ] && [ $RESTART = 1 ] && exit 0
[ $b = 0 ] && [ -s $H/run.sh ] && exec ksh $H/run.sh $H
exit 1
