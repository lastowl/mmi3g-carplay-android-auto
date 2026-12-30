# gps.sh CARD: reads what Audi's own position service (ndr) publishes, for about 20 seconds, and keeps it on the card.
# Reads only /dev/ndr/name. Never /dev/flexgps: that takes one program at a time, and the navigation needs it.
# The files hold the car's position: they stay on the card.
S=$1; W=/fs/tmpfs/gps-check; N=/dev/ndr/name/sensor
# once at a time and once per start of the MMI: the card's start can come twice
[ -f /dev/shmem/gps-checked ] && exit 0
mkdir $W 2> /dev/null || exit 0
: > /dev/shmem/gps-checked
T0=$SECONDS; OUT=
# group SECONDS NAME...: a few values side by side. A reader gets each new value until it is stopped
group() {
    gs=$1; shift; ps=
    for v in "$@"; do ( exec cat "$N/$v" > "$W/${v##*/}" 2>> $W/errors.txt ) & ps="$ps $!"; done
    sleep $gs; left=
    for p in $ps; do kill $p 2> /dev/null; done; sleep 1
    for p in $ps; do kill -0 $p 2> /dev/null && { kill -9 $p 2> /dev/null; left="$left $p"; }; done
    echo "group seconds=$gs would_not_stop=${left:-none} t=$((SECONDS-T0)) values=$*" >> $W/summary.txt
    [ -n "$OUT" ] && [ -f "$S/carplay/version.txt" ] && cp $W/* "$OUT/"
    [ -z "$left" ]
}
echo "gps_check=started" > $W/summary.txt
k=0; while [ -d "$S/gps-check/$k" ] && [ $k -lt 50 ]; do k=$((k+1)); done
[ -d "$S/gps-check" ] || mkdir "$S/gps-check"; mkdir "$S/gps-check/$k" && OUT=$S/gps-check/$k
ls -l $N $N/GPS $N/WheelCounter > $W/list.txt 2>&1
if [ -e $N/GPS/Latitude ]; then
    group 8 GPS/Latitude GPS/Longitude GPS/Speed GPS/Heading WheelCounter/AllWheels &&
    group 4 GPS/Fix GPS/SatellitesUsed GPS/HorizontalPositionError GPS/Height GPS/AllGps &&
    group 3 GPS/Time GPS/Date ReverseGear Gyro/InternalGyro
else echo "gps_check=not_published" >> $W/summary.txt; fi
echo "gps_check=finished t=$((SECONDS-T0))" >> $W/summary.txt
[ -n "$OUT" ] && [ -f "$S/carplay/version.txt" ] && cp $W/* "$OUT/"
rm -R -f $W
