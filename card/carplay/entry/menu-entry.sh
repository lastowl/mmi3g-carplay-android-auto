# menu-entry.sh install|remove|status FOLDER LOG_FOLDER
# Puts our start step into the MMI (any MMI 3G+ version) and, where Audi's menus are the ones it was made for, the
# CarPlay / Android Auto row of the MEDIA source list. Or takes both out again.
# Changes one line of /lsd/lsd.sh and adds files; Audi's own files stay as they are. Everything is compared before and after.
R=${CARROOT:-}
D=$R/mnt/efs-system/lsd; P=$D/images/HMIMediaD4/28981.png; HB=$R/HBpersistence; B=$HB/lsd.sh.audi; TRY=$HB/smartphone-trying
JXE=$R/lsd/lsd.jxe; [ -f $JXE ] || JXE=$R/mnt/ifs-root/lsd/lsd.jxe; TRAIN=$R/dev/shmem/sw_trainname.txt
OLDICON="3113143248 458"   # the icon of our versions before 0.9.1
LINE='MODULAR=no; if \[ -f /lsd/smartphone.sh \]; then \. /lsd/smartphone.sh; fi'
sum() { [ -f "$1" ] || { echo none; return; }; cksum < "$1" | while read a b c; do echo "$a $b"; done; }
say() { echo "menu_entry=$1"; }
same() { [ -f "$1" ] && [ "$(sum "$1")" = "$(sum "$2")" ]; }
# copy, look at the copy, and only then give it its name
put() { rm -f "$2.new"; cp "$1" "$2.new" && same "$1" "$2.new" && chmod $3 "$2.new" && mv -f "$2.new" "$2" && same "$1" "$2"; }
count() { grep -c "$1" "$2" 2> /dev/null; }
# audi: the one line we change is there once, as Audi wrote it. ours: changed. unknown: neither
kind() {
  if [ "$(count '^MODULAR=no$' "$1")" = 1 ] && [ "$(count smartphone "$1")" = 0 ]; then echo audi
  elif [ "$(count "^$LINE\$" "$1")" = 1 ] && [ "$(count '^MODULAR=no$' "$1")" = 0 ]; then echo ours; else echo unknown; fi
}
hook() { sed -e 's#^MODULAR=no$#MODULAR=no; if [ -f /lsd/smartphone.sh ]; then . /lsd/smartphone.sh; fi#' "$1" > "$2"; }
state() { kind $D/lsd.sh; }
# a kept copy counts only when changing it again gives exactly the script that is in use (or that one is damaged)
right_copy() {
  [ "$(kind "$1")" = audi ] || return 1
  [ "$(state)" = ours ] || return 0
  hook "$1" "$L/check.ours" && same "$L/check.ours" $D/lsd.sh; q=$?; rm -f "$L/check.ours"; return $q
}
script_back() {
  [ "$(state)" = audi ] && return 0
  for f in "$B" "$L/lsd.sh.audi"; do
    right_copy "$f" && put "$f" $D/lsd.sh 755 && [ "$(state)" = audi ] && return 0
  done
  return 1
}
# the row replaces classes of Audi's menus, so it goes only into the menus it was made from
row_fits() {
  [ -f $TRAIN ] && [ "$(cat $TRAIN)" = "HN+R_EU_AU_K0942_4" ] && return 0
  [ "$(sum $JXE)" = "518341705 28149423" ]
}
row_away() { rm -f $D/smartphone.jar $D/smartphone.jar.new $P.new; { same $P "$F/28981.png" || [ "$(sum $P)" = "$OLDICON" ]; } && rm -f $P; :; }
files_away() { row_away; rm -f $D/smartphone.sh $D/smartphone-card.sh $D/smartphone.sh.new $D/smartphone-card.sh.new $D/lsd.sh.new $TRY; }
F=$2; L=$3; now=$(state); say "found_$now"
case $1 in
status) for f in $D/lsd.sh $D/smartphone.sh $D/smartphone-card.sh $D/smartphone.jar $P $B $TRY; do echo "$f $(sum $f)"; done; exit 0;;
check)   # is all of it there already? With a row only where one belongs
  f=0; [ "$now" = ours ] && same "$F/smartphone.sh" $D/smartphone.sh && same "$F/smartphone-card.sh" $D/smartphone-card.sh || f=1
  if row_fits; then same "$F/smartphone.jar" $D/smartphone.jar && same "$F/28981.png" $P || f=1; fi
  say "check bad=$f"; exit $f;;
install)
  [ "$now" = unknown ] && { say refused_start_script_not_understood; exit 1; }
  for f in smartphone.sh smartphone-card.sh; do [ -s "$F/$f" ] || { say "refused_missing_$f"; exit 1; }; done
  row=no; row_fits && [ -s "$F/smartphone.jar" ] && [ -s "$F/28981.png" ] && row=yes
  # an icon of that name that is not ours belongs to somebody else
  [ $row = yes ] && [ -f $P ] && { same $P "$F/28981.png" || [ "$(sum $P)" = "$OLDICON" ] || { say row_left_out_icon_in_use; row=no; }; }
  if [ "$now" = audi ]; then
    cp $D/lsd.sh "$L/lsd.sh.audi" && same $D/lsd.sh "$L/lsd.sh.audi" || { say refused_no_copy_on_card; exit 1; }
    put $D/lsd.sh $B 644 || { say refused_no_copy_on_mmi; exit 1; }
    hook $D/lsd.sh "$L/lsd.sh.ours"; [ "$(kind "$L/lsd.sh.ours")" = ours ] || { say refused_script_differs; exit 1; }
  fi
  mount -uw /mnt/efs-system
  # the start script last: until then nothing uses the new files
  ok=1
  if [ $row = yes ]; then put "$F/28981.png" $P 644 && put "$F/smartphone.jar" $D/smartphone.jar 644 || ok=0; else row_away; fi
  if [ $ok = 1 ] && put "$F/smartphone-card.sh" $D/smartphone-card.sh 644 && put "$F/smartphone.sh" $D/smartphone.sh 644 &&
     { [ "$now" = ours ] || put "$L/lsd.sh.ours" $D/lsd.sh 755; } && [ "$(state)" = ours ]; then
    rm -f $TRY; mount -ur /mnt/efs-system; say "installed row=$row"; exit 0
  fi
  if script_back; then files_away; mount -ur /mnt/efs-system; say failed_taken_back; else say FAILED_SCRIPT_NOT_BACK; fi
  exit 1;;
remove)
  mount -uw /mnt/efs-system
  # a start script without our line: only our files can be there
  if [ -f $D/lsd.sh ] && [ "$(count smartphone $D/lsd.sh)" = 0 ]; then files_away; mount -ur /mnt/efs-system; say removed; exit 0; fi
  if script_back; then files_away; rm -f $B; mount -ur /mnt/efs-system; say removed; exit 0; fi
  # without the start step Audi's menus start as always, whatever else is there
  rm -f $D/smartphone.sh; mount -ur /mnt/efs-system; say not_removed_start_step_gone; exit 1;;
esac
say usage; exit 1
