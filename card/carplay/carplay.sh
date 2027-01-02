#!/bin/ksh
# CarPlay from the SD card. Installs nothing: the program and the certificate are
# only in memory and are gone after a restart. Written on the card: the log folder
# and, with REMEMBER 1, each phone's trust (trust/pair-*.plist, private: delete them
# to make the phones ask again). MIC_TEST 1 records 12 seconds from the car's
# microphones into the log folder at every start (two high beeps: speak now).
#   phone plugged in -> CarPlay opens; MEDIA or MENU -> back to the MMI;
#   plugging in again, or the menu entry, opens it again.
umask 077
SD=$1
SRC=$SD/carplay
# the same folder installed on the car's own disk: silent, no Mac link, only the last 12 logs
HOME_SD=/mnt/persistence/smartphone; INSTALLED=0; [ "$SD" = $HOME_SD ] && INSTALLED=1
LEAVE=/dev/shmem/smartphone-leave      # a card was put in: the installed version makes room
[ -d "$SD/logs" ] || mkdir "$SD/logs" || exit 73
# the newest logs stay: 12 in the car, 50 on a card that runs without installing
KEEPLOGS=50; [ $INSTALLED = 1 ] && KEEPLOGS=12
    n=0; [ -f "$SD/logs/next" ] && read n < "$SD/logs/next"
    case "$n" in ''|*[!0-9]*) n=0 ;; esac
    while [ -d "$SD/logs/carplay-$n" ]; do n=$((n+1)); done
    echo $((n+1)) > "$SD/logs/next"
    for od in "$SD"/logs/carplay-*; do on=${od##*-}; case "$on" in *[!0-9]*) ;; *) [ "$on" -le $((n-KEEPLOGS)) ] && rm -R -f "$od" ;; esac; done
DIR=$SD/logs/carplay-$n
mkdir "$DIR" || exit 73
exec > "$DIR/console.txt" 2>&1
GONE=0
st() { echo "$* t=$SECONDS"; echo "$* t=$SECONDS" >> "$DIR/status.txt"; }
st "phase=begin train=$(cat /dev/shmem/sw_trainname.txt)"
# settings, each with a safe default; only these names are read from the file
DECMEM=0 GPS=0 NAV=0 INTERNET=0 ANDROID_INTERNET=0 FPS=15 COPY=full SWAP=now LOW_DELAY=0 SLOW_USB=1 MENU=0 REMEMBER=1 MIC_TEST=0 DRAW=changed CHIP=0 SIZE=640x384 ANDROID_SIZE=800x480 MASTER=1 THREAD=1 LINK=0 QUIET=0 GATE=0 PINFRAMES=0 FASTNET=1 SENDTEST=0 DMATEST=0 SEND=gf DECODER=fast DEPTH=32 NIGHT=phone ENTRY=keep WIRELESS=0 MAX_SESSIONS=20
# what was chosen on the settings page; only these, whatever else is in the file
USERSET=$SD/user-settings.txt
user_settings() {
    [ -f "$USERSET" ] || return 0
    while read K V; do
        case "$K=$V" in
            SIZE=800x480|SIZE=720x432|SIZE=640x384) SIZE=$V ;;
            ANDROID_SIZE=800x480|ANDROID_SIZE=640x384) ANDROID_SIZE=$V ;;
            NIGHT=phone|NIGHT=[01]) NIGHT=$V ;;
            GPS=[01]) GPS=$V ;;
            NAV=[01]) NAV=$V ;;
            INTERNET=[01]) INTERNET=$V ;;
            ANDROID_INTERNET=[01]) ANDROID_INTERNET=$V ;;
            AIR=[01]) AIR=$V ;;
            UPDATES=[01]) UPDATES=$V ;;
        esac
    done < "$USERSET"
}
read_settings() {
while read K V; do
    case "$K=$V" in
        FPS=15|FPS=20|FPS=24|FPS=30) FPS=$V ;;
        COPY=full|COPY=parts) COPY=$V ;;
        SWAP=now|SWAP=ahead) SWAP=$V ;;
        LOW_DELAY=[01]) LOW_DELAY=$V ;;
        SLOW_USB=[01]) SLOW_USB=$V ;;
        CHIP=[01]) CHIP=$V ;;
        MENU=[01]) MENU=$V ;;
        REMEMBER=[01]) REMEMBER=$V ;;
        MIC_TEST=[01]) MIC_TEST=$V ;;
        DRAW=changed|DRAW=full) DRAW=$V ;;
        SIZE=800x480|SIZE=720x432|SIZE=640x384) SIZE=$V ;;
        ANDROID_SIZE=800x480|ANDROID_SIZE=640x384) ANDROID_SIZE=$V ;;
        MASTER=[01]) MASTER=$V ;;
        THREAD=[01]) THREAD=$V ;;
        LINK=[01]) LINK=$V ;;
        # 2: only from the first session that follows an unplugging, never in the first
        QUIET=[012]) QUIET=$V ;;
        GATE=[01]) GATE=$V ;;
        PINFRAMES=[01]) PINFRAMES=$V ;;
        FASTNET=[01]) FASTNET=$V ;;
        SENDTEST=[01]) SENDTEST=$V ;;
        SEND=auto|SEND=gf|SEND=pairs|SEND=burst) SEND=$V ;;
        DECODER=fast|DECODER=ffmpeg) DECODER=$V ;;
        DECMEM=[0-3]|DECMEM=test) DECMEM=$V ;;
        DEPTH=auto|DEPTH=16|DEPTH=32) DEPTH=$V ;;
        DMATEST=[01]) DMATEST=$V ;;
        NIGHT=phone|NIGHT=[01]) NIGHT=$V ;;
        ENTRY=keep|ENTRY=install|ENTRY=remove) ENTRY=$V ;;
        WIRELESS=[01]) WIRELESS=$V ;;
        GPS=[01]) GPS=$V ;;
        NAV=[01]) NAV=$V ;;
        INTERNET=[01]) INTERNET=$V ;;
        ANDROID_INTERNET=[01]) ANDROID_INTERNET=$V ;;
        # wireless CarPlay, off unless chosen
        AIR=[01]) AIR=$V ;;
    esac
done < "$1"
}
AIR=0 UPDATES=0
read_settings "$SRC/settings.txt"
[ $INSTALLED = 1 ] && { LINK=0; MIC_TEST=0; SENDTEST=0; DMATEST=0; WIRELESS=0; ENTRY=keep; MAX_SESSIONS=100000; }
# MODE run: nothing is installed, the row in the source list neither
[ $INSTALLED = 0 ] && [ "$CARMODE" = run ] && ENTRY=keep
read VERSION < "$SRC/version.txt"; st "version=$VERSION installed=$INSTALLED mode=${CARMODE:-none}"
say_settings() { st "settings air=$AIR gps=$GPS nav=$NAV internet=$INTERNET android_internet=$ANDROID_INTERNET fps=$FPS copy=$COPY swap=$SWAP low_delay=$LOW_DELAY slow_usb=$SLOW_USB menu=$MENU remember=$REMEMBER mic_test=$MIC_TEST draw=$DRAW size=$SIZE android_size=$ANDROID_SIZE master=$MASTER thread=$THREAD link=$LINK quiet=$QUIET gate=$GATE pinframes=$PINFRAMES fastnet=$FASTNET sendtest=$SENDTEST dmatest=$DMATEST send=$SEND decoder=$DECODER depth=$DEPTH night=$NIGHT entry=$ENTRY wireless=$WIRELESS"; }
say_settings
# Restarting Audi's menus froze the car (28 Dec), so the car never does it,
# whatever settings.txt says. Only the desk emulator has this file.
if [ "$MENU" = 1 ] && [ ! -f /dev/shmem/mmi-desk ]; then MENU=0; st "menu=not_in_the_car"; fi
RAM=/fs/tmpfs/carplay
REQ=/dev/shmem/smartphone-open       # the menu row was pressed
READY=/dev/shmem/smartphone-ready
NOPHONE=/dev/shmem/smartphone-nophone
REQB=/dev/shmem/carplay-buttons       # MENU twice
asked() { [ -f "$REQ" ] || [ -f "$REQB" ] || [ -f "$RAM/link/again" ]; }
if [ -d "$RAM" ]; then st "already_running=1"; exit 75; fi
# how the last session was left, each looked at by itself; kept in memory after this
# script ends and after the card is out: /dev/shmem/carplay-result.txt
RECEIVER=none DISPLAY=ok CONTROLS=normal USB=audi WSTOP=0
result() { echo "receiver=$RECEIVER display=$DISPLAY controls=$CONTROLS usb=$USB card_gone=$GONE sessions=$S t=$SECONDS" > /dev/shmem/carplay-result.txt; st "result receiver=$RECEIVER display=$DISPLAY controls=$CONTROLS usb=$USB"; }
S=0
HELD=""
RNG=""
CHILD=""
# run a command for at most $1 seconds, so nothing can freeze the script.
# Its answer is the command's own; 99 when the time was up.
lim() {
    lt=$1; shift
    rm -f "$RAM/lim.done"
    ( "$@"; echo $? > "$RAM/lim.done" ) & lp=$!
    li=0
    [ -x "$RAM/snooze" ] && "$RAM/snooze" 1000 "$RAM/lim.done" && li=0
    while [ ! -s "$RAM/lim.done" ] && [ "$li" -lt "$lt" ]; do sleep 1; li=$((li+1)); done
    [ -s "$RAM/lim.done" ] && { read lr < "$RAM/lim.done"; return $lr; }
    kill -9 $lp 2>/dev/null; st "time_limit=$1"; return 99
}
# Save only the matching lines of the program list: less on the memory disk.
ps_match() { pidin -faNA 2>/dev/null | grep "$@" | grep -v grep; }
ps_save() { psf=$1; shift; ps_match "$@" > "$psf"; }
find_pid() { rm -f "$RAM/ps1.txt"; lim 8 ps_save "$RAM/ps1.txt" -e "$1" > /dev/null; L=""; [ -f "$RAM/ps1.txt" ] || return 1; read L < "$RAM/ps1.txt"; set -- $L; echo "$1"; }
# Kept in the log folder when a session shows no picture (the first four times):
# the car's own log, the program list and the USB details, so one trip explains it.
slog_save() { sloginfo 2> /dev/null | grep -v 'Failing read with EINTR' | grep -i -e usb -e ehci -e ohci -e ipod -e iofs -e layer -e io-media -e nvidia -e h264 | sed -e 's/[0-9a-fA-F]\{24,\}/<id>/g' > "$1"; }
plist_save() { pidin -faNA > "$1" 2>&1; }
DIAGS=0
diag() {
    [ "$DIAGS" -lt 4 ] && [ "$GONE" = 0 ] || return 0
    DIAGS=$((DIAGS+1))
    settle
    lim 20 slog_save "$DIR/syslog-$S.txt"
    lim 8 plist_save "$DIR/processes-$S.txt"
    st "diagnostics=saved n=$S"
}
# While a program that owns one of our open files is closing, the MMI cannot start
# programs for a moment ("cannot fork", seen on the car 2026-12-26). The shell
# then gives up the function it is in, so try in a small one and wait without
# starting anything.
can_start() { ( : ); }
nap() { sleep 1; }
settle() {
    sn=0
    while [ "$sn" -lt 20 ]; do
        can_start 2> /dev/null && { [ "$sn" = 0 ] || st "waited_to_start=$sn"; return 0; }
        ss=$SECONDS; while [ "$SECONDS" -le "$ss" ]; do :; done
        sn=$((sn+1))
    done
    st "cannot_start_programs=1"; return 1
}
# 0: LP is its number, or empty when it is really gone; 1: could not look
launcher() { LP=unknown; LP=$(find_pid 'vdev-medialaunch '); }
# Start Audi's USB launcher again after a session.
# Why the old way never worked (found 2026-12-27): the MMI's boot image keeps this
# program's working data in place (QNX mkifs "data=uip", file without the sticky
# bit: -rwxrwxrwx, where ksh and the other tools are -rwxrwxrwt). QNX's process
# manager runs such a program once per boot and refuses it afterwards, so
# "exec /mnt/ifs-root/usr/bin/vdev-medialaunch" can never succeed after we closed
# the one that started at boot. A copy of the same program that is an ordinary
# file (here: in RAM) gets fresh data on every start, like our own programs.
# The copy must be the firmware's own, unused file: a copy taken from the running
# MMI would carry the data the first run left behind. It comes from the card:
# carplay/vdev-medialaunch (126976 bytes for K0942_4; not for publishing).
VML=/mnt/ifs-root/usr/bin/vdev-medialaunch
VMLA="-z -C -f /etc/umass-enum.cfg -R -I usbpfs -n 1 -H poll=1000,hub_detect"
VMLC=/fs/tmpfs/vdev-medialaunch          # not in $RAM: it must stay when this script ends
VMLO=/dev/shmem/carplay-launcher.txt
VMLWHY=""; VMLSAID=""; RTRIES=0; SLG=0; CHIPBAD=0; LOG=""; WATCH=""
fsize() { set -- $(ls -l "$1" 2> /dev/null); echo "$5"; }
# 0: the clean copy is in RAM and ready to run. Call it early (hold() does), so
# pulling the card during a session does not matter.
vml_copy() {
    [ -s "$VMLC" ] && return 0
    VMLWHY=no_copy_on_card; [ -s "$SRC/vdev-medialaunch" ] || return 1
    VMLWHY=copy_is_another_version
    if [ ! -e $VML ]; then
        # seen on the car 28 Dec: a run-once program is taken out of the boot image
        # once it has started, so there is no file to compare with. The copy is
        # from this firmware version, so the version name decides.
        [ "$(cat /dev/shmem/sw_trainname.txt 2> /dev/null)" = "HN+R_EU_AU_K0942_4" ] || return 1
        st "usb_launcher_car_file=gone_after_its_start"
    elif [ "$(fsize "$SRC/vdev-medialaunch")" != "$(fsize $VML)" ]; then
        # the car's file is changed in place once it has run and may be stored
        # without padding: the program code itself (its first 111468 bytes) decides
        st "usb_launcher_car_file=$(ls -l $VML 2>&1)"
        [ -f "$DIR/vdev-medialaunch.car" ] || cp $VML "$DIR/vdev-medialaunch.car" 2> /dev/null
        "$RAM/mmi-carplay-live" --same-start "$SRC/vdev-medialaunch" $VML 111468 > /dev/null 2>&1 || return 1
        st "usb_launcher_copy=same_code"
    fi
    VMLWHY=copy_failed
    cp "$SRC/vdev-medialaunch" "$VMLC.new" && same "$SRC/vdev-medialaunch" "$VMLC.new" && chmod 755 "$VMLC.new" && mv "$VMLC.new" "$VMLC" && { VMLWHY=""; return 0; }
    rm -f "$VMLC.new"; return 1
}
vml_ready() {
    [ -z "$VMLSAID" ] || return 0
    VMLSAID=1
    if vml_copy; then st "usb_launcher_copy=ready"; else st "usb_launcher_copy=missing why=$VMLWHY"; fi
}
# the launcher runs, and it has made its own device again. The device alone proves
# nothing (another program may own it), so both are written down.
vml_dev() { if [ -e /dev/medialauncher ]; then echo present; else echo missing; fi; }
# The restarted launcher ran in a loop at the desk, with the iPhone still plugged in
# (ship4, 28 Dec). In the car it has never come back so far, so nobody knows. If it does
# that, close it: Audi's USB and iPod function then waits for the next MMI restart.
vml_calm() {
    lim 15 "$RAM/mmi-carplay-live" --busy "$rp" > "$RAM/busy.txt" 2>&1; br=$?
    st "usb_launcher_load rc=$br $(cat "$RAM/busy.txt")"
    [ "$br" = 3 ] || return 0
    kill -TERM $rp; sleep 2; launcher; [ "$LP" = "$rp" ] && kill -9 $rp
    USB=closed_was_looping; HELD=none; st "usb_launcher=closed_again why=looping restart_mmi=needed"
}
vml_up() {
    for rn in 1 2 3; do settle; nap; done
    settle; launcher; rp=$LP
    [ "$rp" = unknown ] && rp=""
    settle
    [ -n "$rp" ]
}
# once: what the started launcher reports (does it find the card and the phone again?)
vml_seen() { [ "$RTRIES" = 1 ] || return 0; settle; lim 20 why_save "$DIR/launcher-started.txt"; }
# last resort and proof: the boot image's own file, with the refusal kept
vml_image_try() { ( umask 022; exec $VML $VMLA ) < /dev/null > $VMLO 2>&1; echo "rc=$?" >> $VMLO; }
resume() {
    [ -n "$HELD" ] || return 0
    HELD=""; settle
    RTRIES=$((RTRIES+1)); RO=$DIR/launcher-start-$RTRIES.txt
    [ "$RTRIES" -le 3 ] || RO=/dev/null
    st "usb_launcher_device=$(vml_dev) before_start=1"
    if vml_copy; then
        rm -f $VMLO
        # same command line as the MMI's own start configuration, service 60;
        # without the open files this script got from Audi's script launcher
        ( umask 022; cd /; exec $VMLC $VMLA ) < /dev/null > $VMLO 2>&1 3<&- 4<&- 5<&- 6<&- 7<&- 8<&- 9<&- &
        if vml_up; then st "usb_launcher=started_again pid=$rp how=clean_copy device=$(vml_dev)"; USB=audi; [ -e /dev/medialauncher ] || USB=launcher_without_device; vml_calm; vml_seen; return 0; fi
        VMLWHY=clean_copy_did_not_start
        { echo "clean copy did not start; its messages:"; cat $VMLO; } >> "$RO" 2>&1
    fi
    { echo "why=$VMLWHY"; ls -l $VML /mnt/ifs-root/bin/ksh "$SRC/vdev-medialaunch" $VMLC; echo "start from the boot image:"; } >> "$RO" 2>&1
    rm -f $VMLO; settle; lim 6 vml_image_try; cat $VMLO >> "$RO" 2>&1; rm -f $VMLO
    if vml_up; then st "usb_launcher=started_again pid=$rp how=boot_image device=$(vml_dev)"; USB=audi; [ -e /dev/medialauncher ] || USB=launcher_without_device; vml_calm; return 0; fi
    USB=NOT_RESTORED; HELD=none; st "usb_launcher=not_started why=$VMLWHY restart_mmi=needed"; why
}
WHYS=0
why_save() { sloginfo 2> /dev/null | grep -i -e medialaunch -e umass -e usbpfs > "$1"; }
why() {
    [ "$WHYS" -lt 1 ] || return 0
    WHYS=$((WHYS+1)); settle
    lim 20 why_save "$DIR/launcher-$S.txt"
    lim 8 plist_save "$DIR/processes-after-$S.txt"
}
GATED=0; PLEFT=$RAM/phone-left.txt; GB=/fs/tmpfs/usbgate; GOWN=/dev/shmem/usbgate.owner
gate_on() {
    [ "$GATE" = 1 ] || return 0
    rm -f /dev/shmem/usbgate.log
    cp "$SRC/usbgate" $GB.new && chmod 755 $GB.new && mv $GB.new $GB || { rm -f $GB.new "$GOWN"; st "gate=copy_failed using=old_way"; return 0; }
    lim 8 $GB on > "$DIR/gate.txt" 2>&1; gr=$?
    if [ "$gr" = 0 ]; then echo $$ > "$GOWN"; [ -s "$GOWN" ] || st "gate=NO_OWNER"; GATED=1; MMI_PHONE_LEFT=$PLEFT; export MMI_PHONE_LEFT; st "gate=on"; return 0; fi
    # refused by this MMI: what was changed is put back by the program itself; once more to be sure
    rm -f "$GOWN"; lim 8 $GB off >> "$DIR/gate.txt" 2>&1; st "gate=refused rc=$gr off_rc=$? using=old_way"
}
gate_off() {
    [ "$GATED" = 1 ] || return 0
    GATED=0
    # the phone back in the mode Audi's launcher had chosen, before Audi gets it
    pb=""; [ -s "$PLEFT" ] && read pb < "$PLEFT"
    if [ -n "$pb" ] && [ "$RECEIVER" != would_not_close ]; then
        lim 12 "$RAM/mmi-carplay-live" --phone-back "$pb" > "$RAM/phone-back.txt" 2>&1; st "phone_back=$pb rc=$?"
        if [ "$GONE" = 1 ]; then cat "$RAM/phone-back.txt"; else cp "$RAM/phone-back.txt" "$DIR/"; fi
    fi
    rm -f "$PLEFT"
    # a receiver that would not close still has the phone: Audi gets it when that ends
    if [ "$RECEIVER" = would_not_close ] && [ -n "$sp" ]; then echo $sp > "$GOWN"; else rm -f "$GOWN"; fi
    lim 8 $GB off > "$RAM/gate-off.txt" 2>&1; gr=$?
    [ "$GONE" = 1 ] || { cat "$RAM/gate-off.txt"; cat /dev/shmem/usbgate.log; } >> "$DIR/gate.txt" 2>/dev/null
    st "gate=off rc=$gr"; [ "$gr" = 0 ] || USB=NOT_RESTORED
}
hold() {
    if [ "$GATED" = 1 ]; then
        launcher
        if [ -n "$LP" ]; then st "usb_launcher=kept pid=$LP"; return 0; fi
    fi
    vml_ready
    HELD=$(find_pid 'vdev-medialaunch ')
    # already closed (or could not be started again): the phone is free to use
    [ -n "$HELD" ] || { HELD=none; st "usb_launcher=not_running"; return 0; }
    kill -TERM $HELD
    hi=0; LP=unknown
    while [ "$hi" -lt 8 ]; do
        settle; launcher && [ -z "$LP" ] && break
        [ "$hi" = 5 ] && kill -9 $HELD 2>/dev/null
        nap; hi=$((hi+1))
    done
    if [ "$hi" -ge 8 ]; then st "usb_launcher=would_not_close pid=$LP"; HELD=""; return 1; fi
    USB=ours; st "usb_launcher=closed pid=$HELD"
}
# The card was pulled out: from here on nothing is read from it or written to it.
# What is still needed (our program, Audi's USB launcher) is already in memory.
card_here() { [ -f "$SRC/settings.txt" ] && { [ $INSTALLED = 0 ] || [ ! -f $LEAVE ]; }; }
card_gone() {
    [ "$GONE" = 0 ] || return 0
    GONE=1; DIR=$RAM/after; mkdir "$DIR" 2> /dev/null; KEEP=/dev/null
    # our own messages went to the card too: from now on to memory
    exec > /dev/shmem/carplay-after.txt 2>&1
    st "card=removed"
}
# LINK 1: the owner's computer can drive tests over the car's own Wi-Fi while this
# card is in (link/mmi-link.c). Only a computer with the key on this card gets in.
# One redirect (Wi-Fi port 5000 to our program) goes into an empty redirect anchor
# of the MMI's firewall, in memory; its own rules are not touched.
LINKPID=""; ANCHOR=""; RULE=""
nat() { pfctl -a "$1" -s nat 2> /dev/null; }      # fails when the firewall cannot be read
link_on() {
    [ "$LINK" = 1 ] || return 0
    mkdir -m 700 "$RAM/link" && cp "$SD/link/link.key" "$RAM/link/key" && cp "$SRC/mmi-link" "$RAM/link/mmi-link" && chmod 700 "$RAM/link/mmi-link" || { st "link=files_missing"; return 0; }
    "$RAM/link/mmi-link" 5001 "$RAM/link/key" "$RAM/link" "$SRC/settings.txt" > "$RAM/link/log.txt" 2>&1 &
    LINKPID=$!
    for la in dnsRedirect4 dnsRedirect3 dnsRedirect2 dnsRedirect1; do
        ln=$(nat $la) || { st "link=firewall_not_readable"; break; }
        [ -z "$ln" ] && { ANCHOR=$la; break; }
    done
    if [ -n "$ANCHOR" ]; then
        echo "rdr pass on uap0 inet proto tcp from any to 192.168.1.1 port 5000 -> 192.168.1.1 port 5001" | pfctl -a $ANCHOR -f - > "$DIR/link.txt" 2>&1
        lr=$?; RULE=$(nat $ANCHOR); st "link=started redirect_rc=$lr anchor=$ANCHOR"
    else st "link=started redirect=none"; fi
}
link_off() {
    # only our own rule, and only if it is still the one we put there
    if [ -n "$ANCHOR" ]; then
        if [ -n "$RULE" ] && [ "$(nat $ANCHOR)" = "$RULE" ]; then pfctl -a $ANCHOR -F nat > /dev/null 2>&1; else st "link=rule_changed_left_alone"; fi
        ANCHOR=""
    fi
    [ -n "$LINKPID" ] && { kill -TERM $LINKPID 2> /dev/null; LINKPID=""; [ "$GONE" = 1 ] || cp "$RAM/link/log.txt" "$DIR/link-log.txt" 2> /dev/null; }
}
# before a session: what the computer sent for it
link_take() {
    [ -n "$LINKPID" ] || return 0
    rm -f "$RAM/link/again" "$RAM/link/do"
    [ -s "$RAM/link/settings.txt" ] && { read_settings "$RAM/link/settings.txt"; rm -f "$RAM/link/settings.txt"; LINK=1; [ "$CONTROLS" = normal ] || QUIET=0; say_settings; give_settings; }
    [ -s "$RAM/link/mmi-carplay-live" ] && mv "$RAM/link/mmi-carplay-live" "$RAM/mmi-carplay-live" && chmod 700 "$RAM/mmi-carplay-live" && st "program=from_link $(cksum < "$RAM/mmi-carplay-live")"
    MMI_CONTROL=$RAM/link/do; export MMI_CONTROL
}
watch_on() {
    [ -z "$WATCH" ] || return 0
    "$RAM/mmi-carplay-live" --menu-watch "$REQB" > "$RAM/watch.txt" 2>&1 &
    WATCH=$!
}
# during a session our program reads the buttons itself: one reader is enough
watch_off() { [ -n "$WATCH" ] || return 0; kill -TERM $WATCH 2> /dev/null; wait $WATCH 2> /dev/null; WATCH=""; }
# Audi's menus get the knob back however a session ended. Our program does it itself;
# this proves it, or does it when the program was killed. Without it no more CarPlay.
menus_normal() {
    [ "$QUIET" = 1 ] || return 0
    CONTROLS=normal; nt=0
    while [ "$nt" -lt 5 ]; do
        lim 10 "$RAM/mmi-carplay-live" --menus-normal >> "$LOG" 2>&1 && return 0
        # never silenced in this session: nothing to put back
        grep -e '^menus_quiet=1 ' -e 'rollback=failed' "$LOG" > /dev/null || return 0
        sleep 1; nt=$((nt+1))
    done
    CONTROLS=NOT_RESTORED; QUIET=0; st "controls=NOT_RESTORED restart_mmi=needed"; return 1
}
receiver_pid() { rq=$(find_pid 'mmi-carplay-live.*--receiver'); [ -n "$rq" ] || rq=$(find_pid 'mmi-carplay-live.*--android'); [ -n "$rq" ] || rq=$(find_pid 'mmi-carplay-live.*--wireless'); echo $rq; }
# ask it to stop, give it $1 seconds, then close it. The phone and the USB launcher
# are not touched before it is gone. Sets RECEIVER.
receiver_stop() {
    sp=$(receiver_pid); [ -n "$sp" ] || return 0
    kill -TERM $sp; rn=0
    while [ "$rn" -lt "$1" ]; do sleep 1; rn=$((rn+1)); [ -n "$(receiver_pid)" ] || return 0; done
    RECEIVER=killed; kill -9 $sp 2> /dev/null; sleep 1
    [ -z "$(receiver_pid)" ] && return 0
    RECEIVER=would_not_close; st "receiver=would_not_close"; return 1
}
cleanup() {
    [ "$AIRON" = 1 ] && air_stop
    [ "$WSTOP" = 1 ] && w_back
    link_off
    if [ -n "$CHILD" ]; then RECEIVER=ended; receiver_stop 20; menus_normal; fi
    gate_off
    if [ "$RECEIVER" = would_not_close ]; then USB=NOT_RESTORED; else resume; fi
    result
    [ -n "$RNG" ] && kill -TERM $RNG 2>/dev/null
    [ -n "$WATCH" ] && kill -TERM $WATCH 2>/dev/null
    rm -f "$REQ" "$REQB" $NOPHONE $READY
    rm -R -f "$RAM"
}
trap cleanup EXIT
trap 'exit 1' HUP INT TERM
mkdir "$RAM" || exit 73
for f in snooze mmi-carplay-live libmmi-tlscrypto.so random usbwatch toneplay tone880.wav plug.wav done.wav; do
    cp "$SRC/$f" "$RAM/$f" || { st "copy_failed=$f"; exit 70; }
    chmod 700 "$RAM/$f"
done
beep() { [ $INSTALLED = 1 ] && return 0; "$RAM/toneplay" run 0 0x80080f20 mixer:DSPOUT_TDM1_20_SAD "file:$RAM/$1.wav" "$2" > /dev/null 2>&1; }
beep tone880 3

# certificate: straight from the card into memory, never into the car
ID=$RAM/id
mkdir "$ID"
if [ -f "$SD/mfi/identity.pk8" ] && [ -f "$SD/mfi/certificate.p7b" ]; then
    cp "$SD/mfi/identity.pk8" "$SD/mfi/certificate.p7b" "$ID/" && chmod 600 "$ID/identity.pk8" "$ID/certificate.p7b" && st "identity=memory_only"
fi
[ -s "$ID/identity.pk8" ] && [ -s "$ID/certificate.p7b" ] || { st "identity=missing"; beep done 3; exit 71; }

rand_up() { i=0; while [ ! -e /dev/random ] && [ $i -lt 15 ] && kill -0 $RNG 2>/dev/null; do sleep 1; i=$((i+1)); done; [ -e /dev/random ]; }
if [ ! -e /dev/random ]; then "$RAM/random" > "$RAM/random.txt" 2>&1 & RNG=$!; rand_up
    # QNX's own program, only when the owner has put it on the card: ours found too little noise
    [ -e /dev/random ] || [ ! -s "$SRC/random-qnx" ] || { kill -TERM $RNG 2>/dev/null; cp "$SRC/random-qnx" "$RAM/random-qnx" && chmod 700 "$RAM/random-qnx" && { "$RAM/random-qnx" -p -t > /dev/null 2>&1 & RNG=$!; rand_up && st "random=qnx_program"; }; }
fi
rw=""; [ -s "$RAM/random.txt" ] && read rw < "$RAM/random.txt"   # how much noise was counted, never the numbers
[ -e /dev/random ] && st "random=ok $rw" || st "random=missing $rw"
MANAGER=$(find_pid '/usr/bin/layermanagerV2 ')
[ -n "$MANAGER" ] || MANAGER=0
"$RAM/mmi-carplay-live" --check-platform > "$DIR/check.txt" 2>&1
r=$?
st "check_rc=$r display_manager=$MANAGER"
[ "$r" = 0 ] || { st "phase=wrong_unit"; beep done 3; exit 72; }
link_on; [ "$LINK" = 1 ] && MAX_SESSIONS=60

# our row in the MMI's own source list (MENU 1): restarts only the menus, from
# memory. Its folder stays until the next restart because the menus use it.
# A failed restart of the menus needs a restart of the MMI, which runs this card
# again: so the card remembers that it tried. "trying" left behind means it went
# wrong; "restarted" means the menus came back but the row was never pressed;
# "proven" is written when the row has opened us once. Only then it is repeated.
MSTATE=$SD/menu-state.txt
mst=""; [ -f "$MSTATE" ] && read mst < "$MSTATE"
case "$mst" in
    trying|restarted|failed*) st "menu=skipped last=$mst"; MENU=0 ;;
esac
if [ "$MENU" = 1 ]; then
    M=/fs/tmpfs/menu
    if [ -d "$M" ]; then st "menu=already_loaded"
    elif mkdir "$M" && cp "$SRC/menu-ram.sh" "$M/start.sh"; then
        pidin times > "$DIR/menu-times-before.txt" 2>&1
        . "$M/start.sh"
        [ "$mst" = proven ] || echo trying > "$MSTATE"
        menu_start "$SRC" "$M" > "$DIR/menu.txt" 2>&1; mr=$?
        st "menu_rc=$mr"
        if [ "$mr" = 0 ]; then [ "$mst" = proven ] || echo restarted > "$MSTATE"; else rm -f "$MSTATE"; echo "failed rc=$mr" > "$MSTATE"; fi
        # did Audi's network program become busy after the restart?
        sleep 20; pidin times > "$DIR/menu-times-after.txt" 2>&1
    else st "menu=copy_failed"; fi
fi

MMI_REQUEST=$REQ; export MMI_REQUEST      # during a session our program answers the menu row
MMI_USB_HELD=1 MMI_R8_PAIR=1 MMI_PAIR_SAVE=1 MMI_PAIR_PROBE=0
FRESH=1; BESTWAY=burst; BESTDEPTH=32
give_settings() { MMI_COPY=$COPY MMI_SWAP=$SWAP MMI_GPS=$GPS MMI_NAV=$NAV MMI_INTERNET=$INTERNET MMI_ANDROID_DEBUG=0 MMI_FPS=$FPS MMI_LOW_DELAY=$LOW_DELAY MMI_SLOW_USB=$SLOW_USB MMI_DRAW=$DRAW MMI_SIZE=$SIZE MMI_ANDROID_SIZE=$ANDROID_SIZE MMI_MASTER=$MASTER MMI_DRAW_THREAD=$THREAD MMI_QUIET=0; [ "$QUIET" = 1 ] && MMI_QUIET=1
    # Android gives its internet through USB debugging, with a choice of its own; the key for it stays in the car
    [ "$PHONE" = android ] && MMI_INTERNET=$ANDROID_INTERNET MMI_ANDROID_DEBUG=$ANDROID_INTERNET
    case "$PHONE" in air*) MMI_INTERNET=0 ;; esac     # the iPhone is on the car's Wi-Fi: its internet does not come this way
    MMI_FRAME_REF=$PINFRAMES; MMI_SEND=$SEND; [ "$SEND" = auto ] && MMI_SEND=$BESTWAY; MMI_DECODER=$DECODER; MMI_DECMEM=$DECMEM; MMI_NIGHT=$NIGHT; MMI_DEPTH=$DEPTH; [ "$DEPTH" = auto ] && MMI_DEPTH=$BESTDEPTH
    if [ "$FASTNET" = 1 ] && [ "$FRESH" = 1 ]; then MMI_NOTICE_MS=3000 MMI_LINK_MS=1800 MMI_FAST_ADDR=auto MMI_SILENT_MS=4000; else MMI_NOTICE_MS=3000 MMI_LINK_MS=1800 MMI_FAST_ADDR=0 MMI_SILENT_MS=20000; fi; }
give_settings
MMI_USER_SETTINGS=$USERSET; read MMI_VERSION < "$SRC/version.txt"; export MMI_USER_SETTINGS MMI_VERSION
# Audi's menus read this file: "online" as long as the program keeps writing it. Never left over from before.
MMI_ONLINE_FILE=/dev/shmem/smartphone-online; rm -f "$MMI_ONLINE_FILE"; MMI_ADB_KEY=$SD/android/adbkey
export MMI_ONLINE_FILE MMI_ADB_KEY MMI_ANDROID_DEBUG
export MMI_DECMEM MMI_COPY MMI_SWAP MMI_GPS MMI_NAV MMI_INTERNET MMI_USB_HELD MMI_R8_PAIR MMI_PAIR_SAVE MMI_PAIR_PROBE MMI_FPS MMI_LOW_DELAY MMI_SLOW_USB MMI_DRAW MMI_SIZE MMI_ANDROID_SIZE MMI_MASTER MMI_DRAW_THREAD MMI_QUIET MMI_FRAME_REF MMI_SEND MMI_DECODER MMI_NIGHT MMI_DEPTH MMI_NOTICE_MS MMI_LINK_MS MMI_FAST_ADDR MMI_SILENT_MS

# is an iPhone plugged in? $1 = seconds to look
PHONE=iphone
phone_here() {
    rm -f "$RAM/usb.txt"
    # its answer goes to a file of its own at the end, so a phone that is there is known within a fraction of a second
    rm -f "$RAM/usb.end"; rm -f "$RAM/usb.pid"; ( "$RAM/usbwatch" "$1" 0 > "$RAM/usb.txt" 2>&1 & echo $! > "$RAM/usb.pid"; wait $!; echo $? > "$RAM/usb.end" ) & w=$!
    i=0
    while [ "$i" -lt $((($1+3)*4)) ]; do "$RAM/snooze" 250 "$RAM/usb.end" && break; [ "$2" = ask ] && [ "$i" -ge 3 ] && { asked || [ -s "$AIRD/iphone" ] || [ -s "$AIRD/android" ]; } && break; i=$((i+1)); done
    [ -s "$RAM/usb.end" ] || { wu=""; [ -s "$RAM/usb.pid" ] && read wu < "$RAM/usb.pid"; [ -n "$wu" ] && kill -9 $wu 2> /dev/null; }
    kill -9 $w 2>/dev/null
    PHONE=iphone; grep APPLE "$RAM/usb.txt" > /dev/null && return 0
    [ -s "$SD/android/cert.pem" ] && [ -s "$SD/android/key.pem" ] && grep ANDROID "$RAM/usb.txt" > /dev/null || return 1
    PHONE=android; return 0
}
# Audi's own iPod-over-USB programs take the phone as soon as it is plugged in.
# Ask them to close; one of them does not listen (car, 2026-12-27), so look
# again and then close it the hard way. 0: none left, 1: still there.
close_ipod() {
    ct=0
    # with a phone that was there when the MMI started, one helper needs several seconds to end even when forced (it waits for
    # the phone). A session before that is refused, so wait for it: about 10 s more at most
    while [ "$ct" -lt 16 ]; do
        settle
        rm -f "$RAM/ipod.txt"
        lim 8 ps_save "$RAM/ipod.txt" -e 'io-fs-media.*transport=usb' -e 'io-audio.*-dipod'
        [ -f "$RAM/ipod.txt" ] || { st "ipod_helpers=could_not_look"; return 1; }
        if [ ! -s "$RAM/ipod.txt" ]; then [ "$ct" = 0 ] || st "ipod_helpers=gone tries=$ct"; return 0; fi
        while read PI REST; do
            case "$PI" in ''|*[!0-9]*) continue ;; esac
            if [ "$ct" = 0 ]; then st "ipod_helper_asked=$PI"; kill -TERM $PI
            else [ "$ct" -lt 4 ] && st "ipod_helper_forced=$PI"; kill -9 $PI; fi
        done < "$RAM/ipod.txt"
        # 0.3 s is enough for a program that listens; the other is forced next
        if [ "$ct" -lt 4 ]; then "$RAM/snooze" 300 || sleep 1; else "$RAM/snooze" 500 || sleep 1; fi; ct=$((ct+1))
    done
    st "ipod_helpers=still_running"; return 1
}
# the phones' trust on the card, one file each (pair-<tag>.plist). Always one
# whole copy there: the new one is written and checked before the old one goes.
TRUST=$SD/trust
PAIRS=$RAM/trust
PAIR=$PAIRS/pair.plist
[ -d "$PAIRS" ] || mkdir -m 700 "$PAIRS"
# the MMI's cksum pads its numbers and adds a name, so compare the two numbers
sum() { cksum < "$1" | while read a b c; do echo "$a $b"; done; }
same() {
    [ -s "$1" ] && [ -s "$2" ] || return 1
    s1=$(sum "$1"); s2=$(sum "$2")
    [ -n "$s1" ] && [ "$s1" = "$s2" ]
}
trust_load() {
    [ "$REMEMBER" = 1 ] || return 0
    n=0
    # a .new without its .plist: the card was pulled out while it was swapped
    for tf in "$TRUST"/pair-*.plist "$TRUST"/pair-*.new; do
        [ -s "$tf" ] || continue
        to=${tf##*/}; to=$PAIRS/${to%.*}.plist
        [ -f "$to" ] && continue
        if cp "$tf" "$to" && chmod 600 "$to" && same "$tf" "$to"; then n=$((n+1)); else rm -f "$to"; fi
    done
    st "trust=loaded phones=$n"
}
trust_sync() {
    [ "$REMEMBER" = 1 ] && [ "$GONE" = 0 ] || return 0
    # the phone has forgotten us, or the file is damaged: ask that phone again
    grep '^pair_forgotten=pair-' "$LOG" | while IFS='=' read a f; do
        case "$f" in */*) continue ;; esac
        [ -f "$PAIRS/$f" ] && continue
        [ -f "$TRUST/$f" ] && { rm -f "$TRUST/$f" "$TRUST/${f%.*}.new"; st "trust=forgotten"; }
    done
    for tf in "$PAIRS"/pair-*.plist; do
        [ -s "$tf" ] || continue
        f=${tf##*/}; to=$TRUST/$f; tn=$TRUST/${f%.*}.new
        same "$tf" "$to" && continue
        [ -d "$TRUST" ] || mkdir "$TRUST"
        if cp "$tf" "$tn" && same "$tf" "$tn"; then
            rm -f "$to"; mv "$tn" "$to"
            if same "$tf" "$to"; then st "trust=saved"; continue; fi
        fi
        st "trust=not_saved"
    done
}
# The MMI's video chip plays Baseline video only and the iPhone sends High
# (car runs of 28 Dec): CarPlay uses software unless settings.txt says CHIP 1
VIDEO=software; [ "$CHIP" = 1 ] && VIDEO=chip
LAST="none yet"
# the lines above the steps on the status page
page() {
    np=0; for tf in "$PAIRS"/pair-*.plist; do [ -s "$tf" ] && np=$((np+1)); done
    {
        if [ "$VIDEO" = chip ]; then echo "Video: trying the car's video chip"; else echo "Video: ready"; fi
        if [ "$PHONE" = android ]; then echo "Phone: Android"
        elif [ "$PHONE" = air ]; then echo "Phone: iPhone, wireless"
        elif [ "$PHONE" = airdroid ]; then echo "Phone: Android, wireless"
        elif [ "$np" = 0 ]; then echo "Trust: no phone saved yet"; else echo "Trust: $np phone(s) saved on the card"; fi
        echo "Attempt $1 of 2, session $((S+1))"
        echo "MENU twice: CarPlay / Android Auto.  MENU once: Audi's screens."
    } > "$RAM/page.txt"
}
program() {
    if [ "$PHONE" = android ]; then MMI_TLS_LIBRARY="$RAM/libmmi-tlscrypto.so" "$RAM/mmi-carplay-live" --android "$MANAGER" "$SD/android/cert.pem" "$SD/android/key.pem"
    elif [ "$PHONE" = air ]; then MMI_AIR_IF=$AIRIF MMI_TLS_LIBRARY="$RAM/libmmi-tlscrypto.so" "$RAM/mmi-carplay-live" --wireless "$MANAGER" "$ID" "$RAM/libmmi-tlscrypto.so" "$AIRD/settings" /dev/spp1
    elif [ "$PHONE" = airdroid ]; then MMI_TLS_LIBRARY="$RAM/libmmi-tlscrypto.so" MMI_ANDROID_AIR=$AIRIP:5288 MMI_ANDROID_BT=/dev/spp0 MMI_ANDROID_WIFI="$AIRD/settings" "$RAM/mmi-carplay-live" --android "$MANAGER" "$SD/android/cert.pem" "$SD/android/key.pem"
    else "$RAM/mmi-carplay-live" --receiver "$ID" "$PAIR" "$RAM/libmmi-tlscrypto.so" "$MANAGER"; fi
}
# Android's debugging key takes minutes to make the first time. Made as soon as the choice is on, phone or no phone, by a
# program of its own at low priority that goes on through sessions; a session waits for it.
key_early() {
    [ -s "$MMI_ADB_KEY" ] && return
    ki=$ANDROID_INTERNET; [ -s "$USERSET" ] && { grep '^ANDROID_INTERNET 1' "$USERSET" > /dev/null && ki=1; grep '^ANDROID_INTERNET 0' "$USERSET" > /dev/null && ki=0; }
    [ "$ki" = 1 ] && [ -d "$SD/android" ] || return
    [ -n "$MMI_ADB_KEY_MAKER" ] && kill -0 $MMI_ADB_KEY_MAKER 2> /dev/null && return
    MMI_TLS_LIBRARY="$RAM/libmmi-tlscrypto.so" "$RAM/mmi-carplay-live" --make-key "$MMI_ADB_KEY" > "$DIR/android-key.txt" 2>&1 &
    MMI_ADB_KEY_MAKER=$!; export MMI_ADB_KEY_MAKER; st "android_key=being_made"
}
# a newer version: looked for and fetched over the phone's internet, when chosen, at low priority, next to a session. Never installed here
FETCH= FETCHES=0 FETCHAT=40
fetch_step() {   # SECONDS_WITH_A_PICTURE
    [ "$UPDATES" = 1 ] && [ $INSTALLED = 1 ] && [ "$1" -ge "$FETCHAT" ] && [ $(($1%10)) = 0 ] || return 0
    if [ -n "$FETCH" ]; then
        kill -0 $FETCH 2> /dev/null && return 0
        wait $FETCH; fr=$?; FETCH=; st "update_online=ended rc=$fr"
        # 2: cut or no answer. Again in five minutes, three times at most; anything else is an answer for this start
        [ $fr = 2 ] && [ $FETCHES -lt 3 ] && FETCHAT=$(($1+300)) || FETCHAT=999999
        return 0
    fi
    grep -e '^internet_state=2' -e '^android_internet_state=online' "$LOG" > /dev/null || return 0
    [ -d "$SD/download" ] || mkdir "$SD/download" || return 0
    FETCHES=$((FETCHES+1)); st "update_online=started"
    ( cd /; LD_LIBRARY_PATH="$RAM"; MMI_TLS_LIBRARY="$RAM/libmmi-tlscrypto.so"; export LD_LIBRARY_PATH MMI_TLS_LIBRARY; exec nice -n50 "$RAM/mmi-carplay-live" --update-fetch 80 "$SD/download" "$VERSION" ) >> "$DIR/update-online.txt" 2>&1 &
    FETCH=$!
}
# its internet went with the session: what it has stays on the disk for the next time
fetch_end() { [ -n "$FETCH" ] || return 0; kill -TERM $FETCH 2> /dev/null; wait $FETCH; FETCH=; FETCHAT=40; [ $FETCHES -lt 3 ] || FETCHAT=999999; st "update_online=stopped"; }
session() {
    link_take
    user_settings; give_settings; key_early; [ "$MMI_FAST_ADDR" = auto ] && st "fastnet=this_session"; FRESH=0
    [ "$PHONE" = android ] && st "android_internet_chosen=$MMI_ANDROID_DEBUG"
    S=$((S+1)); [ -n "$LOG" ] && rm -f "$LOG"
    LOG=$RAM/session-$S.txt; KEEP=$DIR/session-$S.txt
    MMI_VIDEO=$VIDEO; MMI_STATUS_FILE=$RAM/page.txt; export MMI_VIDEO MMI_STATUS_FILE
    st "phase=session n=$S phone=$PHONE video=$VIDEO"
    [ "$S" -le 4 ] && [ -f "$RAM/usb.txt" ] && cp "$RAM/usb.txt" "$DIR/usb-$S.txt"
    rm -f "$RAM/rc"; watch_off
    ( LD_LIBRARY_PATH="$RAM" program > "$LOG" 2>&1; echo $? > "$RAM/rc" ) &
    CHILD=$!
    TA=0
    # only a session without a picture has a time limit
    i=0; shown=0; e=0; over=0; dur=0; c=0; out=0
    while [ ! -s "$RAM/rc" ]; do
        sleep 1
        # three looks in a row, so that one failed read does not end the session.
        # Our program gives the screen, the sound and the phone back when asked
        # to stop; it leaves a camera picture or warning in front alone.
        if [ "$GONE" = 0 ]; then
            if card_here; then out=0; else out=$((out+1)); fi
            if [ "$out" -ge 3 ]; then
                card_gone
                sp=$(receiver_pid); [ -n "$sp" ] && kill -TERM $sp
            fi
        else
            out=$((out+1)); [ "$out" -ge 25 ] && break
        fi
        c=$((c+1)); [ $((c%30)) = 0 ] && cp "$LOG" "$KEEP" 2> /dev/null
        # once: what the MMI itself logged when its video chip refused our video
        if [ "$SLG" = 0 ] && [ $((c%3)) = 0 ] && grep 'oem_worker_exit=' "$LOG" > /dev/null; then
            SLG=1; sloginfo 2> /dev/null | sed -e 's/[0-9a-fA-F]\{24,\}/<id>/g' > "$DIR/slog-chip-$S.txt"
        fi
        [ "$shown" = 1 ] && { dur=$((dur+1)); fetch_step $dur; }
        # which programs use the processor behind CarPlay: two looks, a minute apart
        if [ "$GONE" = 0 ] && [ "$S" -le 4 ]; then
            if [ "$TA" = 0 ] && [ "$dur" -ge 15 ]; then TA=1; pidin times > "$DIR/times-$S-a.txt" 2>&1
            elif [ "$TA" = 1 ] && [ "$dur" -ge 75 ]; then TA=2; pidin times > "$DIR/times-$S-b.txt" 2>&1; fi
        fi
        if [ "$shown" = 0 ]; then
            i=$((i+1))
            if [ $((i%3)) = 0 ] && grep '^receiver_first_frame=1' "$LOG" > /dev/null; then shown=1; st "picture=1 after=$i"; trust_sync; fi
            [ "$i" -ge 210 ] && break
        fi
        # its last step is letting go of the phone; if it has not ended 20
        # seconds after that, close it, so plugging in again still works
        e=$((e+1))
        if [ "$e" -ge 5 ]; then
            e=0
            # a second try lets go of the phone too, then says fresh_mux=1 and goes on: that is not the end
            [ "$(grep -c '^mux_release=device' "$LOG")" -gt "$(grep -c 'fresh_mux=1' "$LOG")" ] && { over=$((over+1)); [ "$over" -ge 4 ] && break; }
        fi
    done
    fetch_end; RECEIVER=ended
    if [ -s "$RAM/rc" ]; then r=$(cat "$RAM/rc")
    else st "receiver=stuck n=$S"; r=stuck; receiver_stop 3; fi
    CHILD=""
    menus_normal
    # what the program itself proved about the screen; killed before that: not known
    DISPLAY=unknown
    if grep 'cleanup_verified=1' "$LOG" > /dev/null; then DISPLAY=ok
    elif grep -e 'display_cleanup=0' "$LOG" > /dev/null; then DISPLAY=ok
    elif grep 'display_cleanup=' "$LOG" > /dev/null; then DISPLAY=NOT_RESTORED; fi
    result
    cp "$LOG" "$KEEP" 2> /dev/null
    if [ "$shown" = 0 ] && grep '^receiver_first_frame=1' "$LOG" > /dev/null; then shown=1; fi
    st "session_end n=$S rc=$r picture=$shown lasted=$dur"
    [ "$GONE" = 0 ] && [ -f /dev/shmem/smartphone-notes.txt ] && cp /dev/shmem/smartphone-notes.txt "$DIR/menu-notes.txt"
    trust_sync
    # The video chip has never been proven: after a chip session that fell back,
    # showed nothing or was ended within a minute, the next one uses software;
    # after a software session the chip gets another try.
    # A chip that refused the video is not tried again while this card runs.
    was=$VIDEO
    if grep 'oem_video=vcap_enabled' "$LOG" > /dev/null && ! grep 'video_fallback=' "$LOG" > /dev/null; then used=chip; else used=software; fi
    if [ "$VIDEO" = chip ]; then
        if grep -e 'video_fallback=' -e 'oem_worker_exit=' "$LOG" > /dev/null; then VIDEO=software; CHIPBAD=1
        elif grep 'oem_video=live_start' "$LOG" > /dev/null && { [ "$shown" = 0 ] || [ "$dur" -lt 60 ]; }; then VIDEO=software; fi
    elif [ "$CHIPBAD" = 0 ] && [ "$CHIP" = 1 ]; then VIDEO=chip; fi
    [ "$S" -le 4 ] && [ "$GONE" = 0 ] && lim 20 keys_save "$DIR/keys-$S.txt"
    LAST="session $S: picture=$shown, $dur s, video $used, code $r"
    st "video_used=$used next=$VIDEO"
    watch_on
    [ "$shown" = 1 ] && PSHOWN=1
    if [ "$shown" = 0 ] && [ "$FASTNET" = 1 ] && [ "$GONE" = 0 ]; then FASTNET=0; give_settings; st "fastnet=off_after_failure"; fi
    if [ "$shown" = 0 ] && [ "$GONE" = 0 ] && [ "$MMI_SEND" != gf ] && ! phone_lost && grep "^stage=video_session" "$LOG" > /dev/null; then SEND=gf; BESTWAY=gf; give_settings; st "send=gf_after_failure"; fi
    [ "$shown" = 0 ] && diag
}
# the phone dropped off or its connection ended: that says nothing about the way pictures go to the screen
phone_lost() { [ "$r" = 49 ] || grep ' rc=19 ' "$LOG" > /dev/null 2>&1; }
# which knob and button events Audi's menus got: with QUIET 1 no main knob (0x10)
# lines may come while CarPlay was in front
keys_save() { sloginfo 2> /dev/null | grep -e '\[KEY\]' > "$1"; }
# what the car's microphones and Audi's own noise cancelling give us, once
mic_test() {
    M=$RAM/mic; mkdir "$M" || return 0
    beep tone880 2
    st "phase=mic_test speak_now=1"
    if lim 40 mic_run; then st "mic_rc=$(cat "$M/rc") $(grep '^MIC_CHECK=' "$DIR/mic.txt")"
    else mp=$(find_pid 'mmi-carplay-live.*--mic-check'); [ -n "$mp" ] && kill -9 $mp; settle; st "mic_rc=stuck"; fi
    for mf in mic-all.raw mic-clean.raw; do [ -s "$M/$mf" ] && cp "$M/$mf" "$DIR/$mf"; done
    rm -R -f "$M"
    beep done 2
}
# its log goes to memory first: writing to the card while recording stalls the microphone
mic_run() { "$RAM/mmi-carplay-live" --mic-check "$M" > "$M/mic.txt" 2>&1; echo $? > "$M/rc"; cp "$M/mic.txt" "$DIR/mic.txt"; }
rm -f "$REQ" "$REQB"
trust_load
[ "$MIC_TEST" = 1 ] && mic_test
# Switching with the car's buttons, without touching Audi's menus: in CarPlay any
# of MENU, RADIO, MEDIA, NAV, TEL, CAR shows the MMI and CarPlay stays connected;
# MENU twice within a second brings CarPlay back (our program does both while a
# session runs). This watcher asks for CarPlay the same way when none is running.
gate_on
# hidden pictures only, before a phone is there: how fast is 32-bit and 16-bit colour, and is it right?
if [ "$SENDTEST" = 1 ] && cp "$SRC/sendtest" "$RAM/sendtest" && chmod 700 "$RAM/sendtest"; then
    lim 20 "$RAM/sendtest" pic > "$DIR/send-pic.txt" 2>&1; pr=$?; st "sendtest_pic rc=$pr"
    if [ "$DEPTH" = auto ] && [ "$pr" = 0 ] && grep -q '^finished' "$DIR/send-pic.txt" && grep -q '^best_depth=16 ' "$DIR/send-pic.txt"; then BESTDEPTH=16; give_settings; fi
    st "depth_from_now=$MMI_DEPTH"
    lim 8 "$RAM/sendtest" look > "$DIR/send-look.txt" 2>&1; st "sendtest_look rc=$?"
fi
# our entry in the MEDIA source list: written once, only when it is not there yet; seen after the next restart of the MMI
entry() {
    es=$(sum /mnt/efs-system/lsd/lsd.sh); en=no
    [ "$es" = "831779080 3743" ] && [ "$(sum /mnt/efs-system/lsd/smartphone.jar)" = "$(sum "$SRC/entry/smartphone.jar")" ] && [ "$(sum /mnt/efs-system/lsd/smartphone.sh)" = "$(sum "$SRC/entry/smartphone.sh")" ] && [ "$(sum /mnt/efs-system/lsd/smartphone-card.sh)" = "$(sum "$SRC/entry/smartphone-card.sh")" ] && en=yes
    case "$ENTRY$en" in installno|removeyes) ;; *) st "entry=$ENTRY there=$en nothing_to_do"; return 0 ;; esac
    mkdir "$RAM/entry" && cp "$SRC"/entry/* "$RAM/entry/" || { st entry=copy_failed; return 1; }
    # from memory, so that pulling the card out now does no harm; never stopped half way
    ( umask 022; ksh "$RAM/entry/menu-entry.sh" $ENTRY "$RAM/entry" "$RAM/entry" ) > "$RAM/entry.txt" 2>&1; er=$?
    ksh "$RAM/entry/menu-entry.sh" status "$RAM/entry" "$RAM/entry" >> "$RAM/entry.txt" 2>&1
    card_here && cp "$RAM/entry.txt" "$DIR/entry.txt" && [ -f "$RAM/entry/lsd.sh.audi" ] && [ ! -f "$SD/lsd.sh.audi" ] && cp "$RAM/entry/lsd.sh.audi" "$SD/lsd.sh.audi"
    rm -R -f "$RAM/entry" "$RAM/entry.txt"; st "entry=$ENTRY rc=$er"
}
[ "$ENTRY" = keep ] || entry
WSTOP=0; WDONE=0; WTOLD=0
[ -f /dev/shmem/smartphone-start.txt ] && while read sl; do st "this_start $sl"; done < /dev/shmem/smartphone-start.txt
LOOK=$((1-INSTALLED)); WLOOK=0; cp "$SRC/wireless/wireless.sh" "$RAM/wireless.sh" && . "$RAM/wireless.sh" || { WIRELESS=0; LOOK=0; AIR=0; }
# wireless CarPlay itself; without its file everything works as before
AIRON=0; AIRLIB="2455809370 1447656"; cp "$SRC/wireless/air.sh" "$RAM/air.sh" && . "$RAM/air.sh" || { AIR=0; air_round() { :; }; air_here() { return 1; }; air_stop() { :; }; air_done() { :; }; }
watch_on
st "phase=ready menu_twice_watch=$WATCH"
: > $READY      # the row in the menus is no longer grey
[ $INSTALLED = 1 ] && { [ -f "$SRC/ok" ] || echo 1 > "$SRC/ok"; rm -f "$SD/trying"; }
beep plug 4
ready=1
key_early
# the menu row was pressed with no phone plugged in: say so, with what we know
notice() {
    st "settings_page=asked"; rm -f "$RAM/page-end"; menus_page=1
    : > $NOPHONE       # the dash says "Phone not connected" as long as the page is there
    # updates are offered by the installed version only
    MMI_UPDATE=$INSTALLED; MMI_UPDATE_NOTE=$RAM/update-note; export MMI_UPDATE MMI_UPDATE_NOTE
    ( MMI_QUIET=1; [ "$QUIET" = 0 ] && MMI_QUIET=0; export MMI_QUIET; exec "$RAM/mmi-carplay-live" --settings "$MANAGER" "$RAM/page-end" > "$DIR/settings.txt" 2>&1 ) & np=$!
    n=0
    # it ends by itself after a minute without a touch; a phone, a pulled card or another press of the row ends it too
    while kill -0 $np 2> /dev/null; do
        phone_here 1 && : > "$RAM/page-end"
        # a phone is ready over the air: our page must not keep it waiting
        [ "$AIRON" = 1 ] && [ "$SECONDS" -ge "$AIRPAUSE" ] && { [ -s "$AIRD/iphone" ] || [ -s "$AIRD/android" ]; } && [ ! -e "$RAM/page-end" ] && { : > "$RAM/page-end"; st "settings_page=ends_for_wireless"; }
        card_here || : > "$RAM/page-end"
        n=$((n+1)); [ "$n" -ge 400 ] && { kill -TERM $np; sleep 3; kill -9 $np; break; } 2> /dev/null
    done
    wait $np; st "settings_page rc=$? $(grep settings_end= "$DIR/settings.txt") $(grep settings_shown "$DIR/settings.txt")"; rm -f "$RAM/page-end" "$REQ" "$REQB" $NOPHONE
    menus_normal; key_early; rm -f "$RAM/update-note"
    [ $INSTALLED = 1 ] && [ -f "$SRC/update.sh" ] || return 0
    if grep '^settings_end=update_look' "$DIR/settings.txt" > /dev/null; then
        ksh "$SRC/update.sh" look "$RAM/mmi-carplay-live" "$RAM/update-note" > "$DIR/update-look.txt" 2>&1; st "update=looked $(grep -c . "$DIR/update-look.txt") files"
        card_here && [ -s "$RAM/update-note" ] && notice
    elif grep '^settings_end=update_install' "$DIR/settings.txt" > /dev/null && [ -s "$RAM/update-note.file" ]; then
        # on its own from here: it waits until this version has made room, and starts what is installed afterwards
        read uf < "$RAM/update-note.file"; cp "$SRC/update.sh" /fs/tmpfs/carplay-update.sh; : > $LEAVE; st "update=starting"
        ( cd /; exec ksh /fs/tmpfs/carplay-update.sh install "$uf" ) < /dev/null > "$SD/logs/update.txt" 2>&1 &
    fi
}
# The copy engine test: only after CarPlay worked, only with the phone out, only when asked
# with MENU twice, once. It drives hardware directly, so everything is saved first.
PSHOWN=0; DMADONE=0
dma_test() {
    DMADONE=1
    {
        echo "Speed test. Only while parked."
        echo "It starts in 10 seconds and takes up to a minute."
        echo "If the MMI freezes: restart it. Nothing is changed for good."
        echo "To stop it: pull the SD card out now."
    } > "$RAM/none.txt"
    lim 30 "$RAM/mmi-carplay-live" --notice "$MANAGER" "$RAM/none.txt" 10 > "$DIR/notice-dma.txt" 2>&1
    card_here || return 0
    if phone_here 1; then DMADONE=0; st "dmatest=phone_is_back"; return 0; fi
    st "dmatest=starting"
    for dv in O3 O2 Os; do
        cp "$SRC/dec-$dv" "$SRC/testpage.264" "$RAM/" && chmod 700 "$RAM/dec-$dv" && lim 25 "$RAM/dec-$dv" "$RAM/testpage.264" > "$DIR/dec-$dv.txt" 2>&1; st "decoder_$dv rc=$?"
        rm -f "$RAM/dec-$dv" "$RAM/testpage.264"
        phone_here 1 && { DMADONE=0; st "dmatest=phone_is_back"; return 0; }
    done
    # in memory first, copied after each line would be too late: the program writes to the card itself
    lim 25 "$RAM/sendtest" run > "$DIR/send-dma.txt" 2>&1; dr=$?
    st "dmatest rc=$dr"
    # the next sessions send pictures the way that was clearly fastest and correct, only if the whole test ended well
    if [ "$SEND" = auto ] && [ "$dr" = 0 ] && grep -q '^finished' "$DIR/send-dma.txt"; then
        for bw in pairs burst; do grep -q "^best_way=$bw " "$DIR/send-dma.txt" && BESTWAY=$bw; done
        give_settings; st "send_from_now=$MMI_SEND"
    fi
    { echo "Speed test finished, code $dr."; echo " "; grep -e whole -e stop -e gf_draw -e free_channel "$DIR/send-dma.txt"; } > "$RAM/none.txt"
    lim 30 "$RAM/mmi-carplay-live" --notice "$MANAGER" "$RAM/none.txt" 8 >> "$DIR/notice-dma.txt" 2>&1
    beep done 2
}
told=0; idle=0; pend=0; DROPS=0
while [ "$S" -lt "$MAX_SESSIONS" ] && [ "$GONE" = 0 ] && card_here; do
    # a session that left the knob dead or itself running: no other one after it
    if [ "$CONTROLS" != normal ] || [ "$RECEIVER" = would_not_close ]; then st "phase=stopped_for_safety restart_mmi=needed"; beep done 3; break; fi
    # "ask": a press on our row ends the wait, so the settings page comes at once
    if ! phone_here 4 ask; then
        [ "$ready" = 0 ] && { st "phase=phone_unplugged"; rm -f "$PLEFT"; FRESH=1; give_settings; [ "$QUIET" = 2 ] && [ "$PSHOWN" = 1 ] && { QUIET=1; give_settings; st "quiet=on_from_next_session"; }; }
        ready=1
        # after CarPlay, once: say that the wireless check can be started now
        if [ "$WIRELESS" = 1 ] && [ "$WDONE" = 0 ] && [ "$WTOLD" = 0 ] && [ "$S" -ge 1 ] && ! asked; then
            WTOLD=1; { echo "The iPhone is unplugged."; echo " "; echo "Wireless CarPlay check: press MENU twice now."; echo "Plug the iPhone in again to use CarPlay."; } > "$RAM/none.txt"
            lim 30 "$RAM/mmi-carplay-live" --notice "$MANAGER" "$RAM/none.txt" 8 > "$DIR/notice-told.txt" 2>&1; st "wireless=told rc=$?"
        fi
        if [ "$pend" = 1 ]; then
            idle=$((idle+1))
            [ "$idle" -ge 9 ] && { pend=0; st "phase=idle_restart_usb_launcher"; resume; }
        fi
        if asked; then
            if [ -f "$REQ" ] && [ "$mst" != proven ] && [ -f "$MSTATE" ]; then echo proven > "$MSTATE"; mst=proven; st "menu=proven"; fi
            twice=0; [ -f "$REQB" ] && twice=1
            # the press itself stays for our page: it reads from it how long opening took, and removes it
            rm -f "$REQB"; [ "$DMATEST$WIRELESS" = 00 ] || rm -f "$REQ"
            if [ "$DMATEST" = 1 ] && [ "$DMADONE" = 0 ] && [ "$PSHOWN" = 1 ] && [ -x "$RAM/sendtest" ]; then dma_test
            elif [ "$WIRELESS" = 1 ] && [ "$WDONE" = 0 ] && [ "$twice" = 1 ]; then WDONE=1; wireless_test; rm -f "$REQ" "$REQB"
            else notice; AIRPAUSE=0; fi      # looked at our page: wireless may try again at once
        fi
        # about 40 s without a phone: Bluetooth has had time to connect by itself
        [ "$LOOK" = 1 ] && { WLOOK=$((WLOOK+1)); [ "$WLOOK" -ge 20 ] && { LOOK=0; w_look & }; }
        air_round
        if ! asked && air_here; then
            st "phase=wireless_phone"; told=0
            page 1; session; air_done; PHONE=iphone
            : > /dev/shmem/smartphone-gone
            rm -f "$REQ" "$REQB" /dev/shmem/smartphone-showing /dev/shmem/smartphone-siri /dev/shmem/smartphone-front /dev/shmem/smartphone-left
            sleep 2; continue
        fi
        asked || sleep 1; continue
    fi
    # a phone on the cable: nobody is called over Bluetooth meanwhile
    [ "$AIRON" = 1 ] && : > "$AIRD/hold"
    if [ "$ready" = 0 ] && ! asked; then
        [ "$told" = 0 ] && { told=1; st "phase=waiting_for_replug_or_menu"; }
        sleep 2; continue
    fi
    if [ -f "$REQ" ] && [ "$mst" != proven ] && [ -f "$MSTATE" ]; then echo proven > "$MSTATE"; mst=proven; st "menu=proven"; fi
    rm -f "$REQ" "$REQB"; ready=0; told=0
    st "phase=phone_seen"
    # if it will not close, try the session anyway: our program checks for itself
    MMI_OWNER_PAUSE=300; hold || { st "usb_launcher=still_running going_on=1"; MMI_OWNER_PAUSE=2000; }; export MMI_OWNER_PAUSE
    # closing them can make the phone drop off for a moment: wait until it is back
    close_ipod; [ "$ct" -gt 0 ] && phone_here 6
    page 1; session
    if [ "$GONE" = 0 ] && [ "$CONTROLS" = normal ] && [ "$RECEIVER" != would_not_close ] && [ "$shown" = 0 ] && [ "$S" -lt "$MAX_SESSIONS" ]; then
        # once more, a little later; Audi's launcher stays closed in between
        sleep 5
        close_ipod; page 2; session
    fi
    # CarPlay was showing and the session then failed (not MEDIA, not unplugged):
    # keep what the MMI logged and start again by itself, twice at most
    again=0
    while [ "$GONE" = 0 ] && [ "$CONTROLS" = normal ] && [ "$RECEIVER" != would_not_close ] && [ "$shown" = 1 ] && [ "$r" != 0 ] && [ "$again" -lt 2 ] && [ "$S" -lt "$MAX_SESSIONS" ]; do
        if grep 'usb_bulk .* rc=19 ' "$LOG" > /dev/null; then st "phone=was_unplugged"
        else again=$((again+1)); st "session_failed rc=$r again=$again"; diag; fi
        phone_here 4 || { st "phone=gone_after_failure"; break; }
        sleep 2; close_ipod; page 1; session
    done
    # Audi's own USB launcher is started again only when no phone has been
    # there for about a minute, so plugging in again soon stays quick
    idle=0; pend=1
    : > /dev/shmem/smartphone-gone; sleep 2
    [ -f /dev/shmem/smartphone-notes.txt ] && card_here && cp /dev/shmem/smartphone-notes.txt "$DIR/menu-notes.txt"
    rm -f "$REQ" "$REQB" /dev/shmem/smartphone-showing /dev/shmem/smartphone-siri /dev/shmem/smartphone-front /dev/shmem/smartphone-left
    # "Reconnect now" on the settings page: the phone is still plugged in, so do not wait for a replug
    if grep 'session_end=settings' "$LOG" > /dev/null 2>&1 && [ "$GONE" = 0 ]; then ready=1; st "phone=reconnect_chosen"; fi
    # the phone dropped off for a moment and is already back (its own software restarted):
    # that is a replug nobody saw. Short sessions in a row: three times at most
    if grep 'session_end=unplugged' "$LOG" > /dev/null 2>&1 && [ "$GONE" = 0 ] && [ "$CONTROLS" = normal ] && [ "$RECEIVER" != would_not_close ]; then
        if grep 'android_pictures=[0-9][0-9][0-9][0-9]' "$LOG" > /dev/null; then DROPS=0; fi
        DROPS=$((DROPS+1))
        if [ "$DROPS" -le 3 ] && phone_here 6; then ready=1; st "phone=back_after_drop n=$DROPS"; fi
    fi
    [ "$AIRON" = 1 ] && rm -f "$AIRD/hold"
    [ "$shown" = 0 ] && beep done 3
done
card_here || card_gone
st "phase=finished sessions=$S"
cleanup; trap - EXIT
[ "$RECEIVER" != would_not_close ] && [ "$DISPLAY" != NOT_RESTORED ] && [ "$CONTROLS" = normal ] && [ "$USB" != NOT_RESTORED ] || exit 76
exit 0
