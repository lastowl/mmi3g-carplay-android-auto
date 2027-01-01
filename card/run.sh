#!/bin/ksh
# Card entry: wired CarPlay. Runs from RAM.
echo "run_entered sd=$1" >> "$1/MMI3G_AUDIO_BOOT.txt" 2>/dev/null
HOME_SD=/mnt/persistence/smartphone; CARMODE=run
if [ "$1" != $HOME_SD ]; then
    # 1. what this card is for
    [ -f "$1/MODE.txt" ] && read CARMODE rest < "$1/MODE.txt"
    case "$CARMODE" in install*) CARMODE=install ;; remove*) CARMODE=remove ;; *) CARMODE=run ;; esac
    # 2. the logs of the version in the car, before anything is changed. install and remove say so on the screen: car-mode.sh
    : > "$1/car-mode.txt"; cp "$1/carplay/car.sh" /fs/tmpfs/car.sh
    [ $CARMODE = run ] && ksh /fs/tmpfs/car.sh logs "$1" >> "$1/car-mode.txt" 2>&1
    echo "mode=$CARMODE" >> "$1/car-mode.txt"
    # what the car's position service publishes: read only, at the lowest priority, next to everything else
    [ -f "$1/carplay/gps.sh" ] && cp "$1/carplay/gps.sh" /fs/tmpfs/gps.sh && { ( cd /; exec nice -n5 ksh /fs/tmpfs/gps.sh "$1" ) > /dev/null 2>&1 & }
    # 3. what is made from this MMI's own files, the first time the card is in
    if [ $CARMODE != remove ] && [ -f "$1/carplay/prepare.sh" ]; then
        cp "$1/carplay/prepare.sh" /fs/tmpfs/prepare.sh; ksh /fs/tmpfs/prepare.sh "$1" >> "$1/car-mode.txt" 2>&1 || export NOCERT=1; rm -f /fs/tmpfs/prepare.sh
    fi
    # 4. the installed version, if it runs, makes room
    : > /dev/shmem/smartphone-leave
fi
export CARMODE
# one at a time: Audi's card launcher and our own start after a restart may both come here
R=/fs/tmpfs/carplay-run.sh; O=/fs/tmpfs/carplay-one; cd /; i=0
until mkdir $O 2> /dev/null; do
    op=; [ -s $O/pid ] && read op < $O/pid
    [ $i -ge 2 ] && { [ -z "$op" ] || kill -0 $op 2> /dev/null || { rm -R -f $O; continue; }; }
    i=$((i+1)); [ $i -le 60 ] || { [ "$1" != $HOME_SD ] && { echo "mode=not_done another_carplay_is_running"; [ $CARMODE = run ] || ksh /fs/tmpfs/car.sh logs "$1"; } >> "$1/car-mode.txt" 2>&1; exit 0; }; sleep 1
done
echo $$ > $O/pid
if [ "$1" != $HOME_SD ]; then
    rm -f /dev/shmem/smartphone-leave
    if [ $CARMODE != run ]; then ksh "$1/carplay/car-mode.sh" "$1" $CARMODE >> "$1/car-mode.txt" 2>&1; rc=$?; rm -R -f $O /fs/tmpfs/car.sh; echo "run_finished mode=$CARMODE rc=$rc" >> "$1/MMI3G_AUDIO_BOOT.txt"; exit $rc; fi
fi
cp "$1/carplay/carplay.sh" $R || { rm -R -f $O; exit 70; }
cd /
ksh $R "$1"
rc=$?
rm -R -f $R $O
# not on a card that was pulled out; the result is in /dev/shmem/carplay-result.txt too
[ -f "$1/carplay/settings.txt" ] && echo "run_finished carplay_rc=$rc" >> "$1/MMI3G_AUDIO_BOOT.txt" 2>/dev/null
exit $rc
