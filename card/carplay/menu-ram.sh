# Restart the MMI's menus from memory with the CarPlay / Android Auto entry.
# Writes nothing to the MMI: a restart brings back Audi's own menus.
# $1 = folder with displayfree and, below it, entry/smartphone.jar and entry/28981.png, $2 = memory folder; prints menu=...
# process number(s) of the menus only, not of any other Java program
menus_pid() { pidin -p j9 ar 2>/dev/null | grep "de.dreisoft.lsd.LSD" | while read mp mrest; do echo $mp; done; }
menus_running() { pidin -p j9 ar 2>/dev/null | grep "de.dreisoft.lsd.LSD" > /dev/null; }
menu_start() {
    [ -s "$1/entry/smartphone.jar" ] && [ -s "$1/entry/28981.png" ] && [ -s "$1/displayfree" ] || { echo "menu=files_missing"; return 1; }
    # the MMI's cksum pads its numbers, so compare the two fields
    ms=$(cksum < /mnt/ifs-root/lsd/lsd.jxe | while read a b c; do echo "$a $b"; done)
    [ "$ms" = "518341705 28149423" ] || { echo "menu=other_version"; return 1; }
    grep '^DSITRACER=/lsd/DSITracer.jar' /lsd/lsd.sh > /dev/null || { echo "menu=other_script"; return 1; }
    cp "$1/entry/smartphone.jar" "$2/smartphone.jar" && cp "$1/entry/28981.png" "$2/28981.png" && cp "$1/displayfree" "$2/displayfree" || { echo "menu=copy_failed"; return 1; }
    chmod 644 "$2/smartphone.jar" "$2/28981.png"; chmod 700 "$2/displayfree"
    sed -e "s#^DSITRACER=/lsd/DSITracer.jar#BOOTCLASSPATH=\"\$BOOTCLASSPATH:$2/smartphone.jar\"; DSITRACER=/lsd/DSITracer.jar#" /lsd/lsd.sh > "$2/menus.sh"
    grep "$2/smartphone.jar" "$2/menus.sh" > /dev/null || { echo "menu=script_failed"; return 1; }
    ln -sPf "$2/28981.png" /lsd/images/HMIMediaD4/28981.png
    mo=$(menus_pid)
    [ -n "$mo" ] || { echo "menu=not_found"; return 1; }
    kill -TERM $mo
    mi=0
    while [ "$mi" -lt 8 ] && menus_running; do sleep 1; mi=$((mi+1)); done
    if menus_running; then echo "menu=forced_close"; kill -9 $mo; sleep 2; fi
    if menus_running; then echo "menu=would_not_close"; return 1; fi
    # the screen manager still holds the closed menus' display (number 16)
    "$2/displayfree" 16 || echo "menu=display_not_released"
    ( umask 022; cd /; exec ksh "$2/menus.sh" ) < /dev/null > /dev/null 2>&1 &
    # releasing the display also took it off the screen: put the new one back
    "$2/displayfree" -show 16 || { echo "menu=not_shown"; return 1; }
    pidin -p j9 ar 2>/dev/null | grep "de.dreisoft.lsd.LSD" > "$2/menus.txt"
    mn=0; while read ma; do mn=$((mn+1)); done < "$2/menus.txt"
    if [ "$mn" = 1 ] && grep "$2/smartphone.jar" "$2/menus.txt" > /dev/null; then echo "menu=restarted"; else echo "menu=failed copies=$mn"; return 1; fi
}
