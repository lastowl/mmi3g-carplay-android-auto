# Starts the CarPlay card when it was already in while the MMI started: Audi's card launcher does not look
# at cards during its first 30 seconds. Runs by itself, ends after a few minutes, starts the installed version when there is no card.
SPT=/HBpersistence/smartphone-trying; SPL=/dev/shmem/smartphone-start.txt
unset LD_PRELOAD MALLOC_ARENA_SIZE MALLOC_ARENA_CACHE_MAXSZ MALLOC_ARENA_CACHE_MAXBLK EMP_PARAMS JAVA_HOME
LD_LIBRARY_PATH=/proc/boot:/lib:/lib/dll:/usr/lib:/usr/lib/dll; export LD_LIBRARY_PATH
cd /
# car-start.sh: which installed version to run: prints its folder, or nothing. Read by smartphone-card.sh.
car_pick() {
    H=${CARROOT}/mnt/persistence/smartphone
    [ -s $H/run.sh ] && [ -s $H/mfi/identity.pk8 ] || return 1
    n=0; [ -f $H/trying ] && read n < $H/trying
    case "$n" in [0-9]) ;; *) n=0 ;; esac
    if [ ! -f $H/carplay/complete ] || { [ ! -f $H/carplay/ok ] && [ $n -ge 2 ]; }; then
        # cut during an update, or this version never got ready: back to the one before
        [ -f $H/carplay.old/complete ] || return 1
        rm -R -f $H/carplay.bad; [ -d $H/carplay ] && mv $H/carplay $H/carplay.bad
        mv $H/carplay.old $H/carplay || return 1
        rm -R -f $H/carplay.bad; n=0; echo "car=back_to_version_before" >> $SPL
    fi
    [ -f $H/carplay/ok ] || echo $((n+1)) > $H/trying
    return 0
}
# the menus first: the mark goes away when they have been up for 20 seconds
# Earlier than that when our row in the menus says that the menus are up (MENUS); without that mark, as always.
# Until then only one thing: a phone that is already plugged in waits for us instead of Audi's iPod programs
# (usbgate, straight from the disk: the RAM folder comes later). It gets them after all as soon as this script or the version it starts is gone.
A=/mnt/persistence/smartphone; GB=$A/carplay/usbgate; GOWN=/dev/shmem/usbgate.owner; MENUS=/dev/shmem/smartphone-menus
held=0
# EARLY 0 in the installed settings.txt: everything as before 0.8.1 (no early gate, the long wait)
early_off() { grep '^EARLY 0' $A/carplay/settings.txt > /dev/null 2>&1; }
early_gate() {
    [ $held = 0 ] && [ -s $A/run.sh ] && [ -s $A/mfi/identity.pk8 ] && [ -f $A/carplay/ok ] && [ -x $A/carplay/usbgate ] || return 0
    early_off && { held=2; return 0; }
    grep '^GATE 1' $A/carplay/settings.txt > /dev/null 2>&1 || { held=2; return 0; }
    held=2; echo $$ > $GOWN
    if $GB on $GB > /dev/null 2>&1; then held=1; echo "gate=early s=$SECONDS" >> $SPL; else rm -f $GOWN; $GB off > /dev/null 2>&1; echo "gate=early_refused" >> $SPL; fi
}
# without the mark: 40 s, and then until the menus have been up for 20 s (SPT gone), two minutes more at most
while [ ! -f $MENUS ] || early_off; do
    early_gate
    [ $SECONDS -ge 160 ] && break
    [ $SECONDS -ge 40 ] && [ ! -f $SPT ] && break
    sleep 1
done
if [ -f $MENUS ] && ! early_off; then echo "menus=up s=$SECONDS" >> $SPL; sleep 3; else echo "menus=usual_wait s=$SECONDS" >> $SPL; fi
i=0; if [ -f /mnt/persistence/smartphone/run.sh ]; then turns=1; else turns=45; fi     # installed: no long wait for a card
while [ $i -lt $turns ]; do
  [ -d /fs/tmpfs/carplay-one ] && { echo "card=started_by_audi" >> $SPL; exit 0; }
  for c in /mnt/sdcard*; do
    if [ -s $c/run.sh ] && [ -s $c/carplay/carplay.sh ] && [ -s $c/carplay/settings.txt ]; then
      # Audi's launcher runs cards at priority 64; this script has 9
      # cards are read-only until somebody asks; Audi's way in does the same before run.sh
      mount -uw $c
      N="nice -n-55"; $N ls / > /dev/null 2>&1 || N=
      echo "card=started_here with=${N:-plain} $($N pidin -p pidin 2>&1 | grep -e pidin)" >> $SPL
      exec $N ksh $c/run.sh $c
    fi
  done
  sleep 2; i=$((i+1))
done
echo "card=none s=$SECONDS" >> $SPL
if car_pick; then
  N="nice -n-55"; $N ls / > /dev/null 2>&1 || N=
  read v < $H/carplay/complete; echo "installed=started version=$v" >> $SPL
  exec $N ksh $H/run.sh $H
fi
# nothing of ours to start: the phone belongs to Audi's iPod programs again
[ $held = 1 ] && { rm -f $GOWN; $GB off > /dev/null 2>&1; echo "gate=given_back" >> $SPL; }
