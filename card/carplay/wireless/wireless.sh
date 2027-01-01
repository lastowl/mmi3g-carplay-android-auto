# Wireless CarPlay check, read by carplay.sh (WIRELESS 1): does a real iPhone, already paired with the MMI over
# Bluetooth, take the CarPlay channel from this car and ask for its Wi-Fi details? It never sends any.
# Audi's phone program is asked to stop, our copy of it runs from memory for about two minutes, and Audi's is
# started again. Nothing is written to the car. If Audi's program does not stop when asked, nothing else happens.
WSTOP=0; WNONE=0; WRES="not run"
w_pid() { find_pid "PSSBSSProcess -f $1"; }
w_up() { wi=0; while [ ! -e /dev/scp_pss ] && [ "$wi" -lt "$1" ]; do sleep 1; wi=$((wi+1)); done; [ -e /dev/scp_pss ]; }
w_down() { wi=0; while [ "$wi" -lt "$2" ]; do [ -z "$(w_pid "$1")" ] && return 0; sleep 1; wi=$((wi+1)); done; return 1; }
# Audi's own program again, with Audi's own start line
w_back() {
    [ "$WSTOP" = 1 ] || return 0
    wp=$(w_pid "$W/pss.cfg"); if [ -n "$wp" ]; then kill -TERM $wp; w_down "$W/pss.cfg" 12 || { kill -KILL $wp; w_down "$W/pss.cfg" 5; }; fi
    [ -n "$(w_pid /usr/data/pss.cfg)" ] || ( umask 022; cd /; exec $WLINE ) < /dev/null > /dev/null 2>&1 3<&- 4<&- 5<&- 6<&- 7<&- 8<&- 9<&- &
    sleep 1; w_up 30; st "wireless_audi_back rc=$?"; WSTOP=0
    lim 40 "$W/btcar" open > "$W/back.txt" 2>&1; st "wireless_audi_bluetooth rc=$?"
}
# facts about the car's own Wi-Fi, without its name or password
w_wifi() {
    ifconfig uap0 2>&1 | grep -v -e ether -e address
    for wf in /etc/ppp/hostapd.conf /mnt/efs-system/pss/nws/usr/bin/hostapd.conf; do [ -f $wf ] && { echo "== $wf"; grep -e '^channel=' -e '^hw_mode=' -e '^wpa=' -e '^wpa_key_mgmt=' -e '^wpa_pairwise=' -e '^rsn_pairwise=' -e '^ieee80211' -e '^country_code=' -e '^ignore_broadcast_ssid=' -e '^wmm_enabled=' $wf; }; done
    pidin -faNA | grep -e hostapd -e dhcpd | grep -v grep | while read wa wb wc; do echo "running $wb"; done
    for wn in 0 1 2 3 4 5 6 7 8 9 10; do ping -c 1 -w 1 192.168.1.1$wn > /dev/null 2>&1 && { [ $wn = 10 ] || { echo "a device answers on the car's Wi-Fi"; ping -c 10 -i 0.2 -w 4 192.168.1.10$wn | grep -e loss -e round; }; }; done
}
# only looks: which phones are connected and what they offer, and the car's Wi-Fi. Asks Audi's program, stops nothing.
# In a subshell of its own, so its settings stay there.
w_look() {
    (
        W=$RAM/wl; mkdir "$W" && RAM=$W && cp "$SRC/wireless/btcar" "$W/btcar" && chmod 700 "$W/btcar" || exit 1
        w_wifi > "$W/wifi.txt" 2>&1
        ps_save "$W/ps.txt" -e 'PSSBSSProcess -f /usr/data/pss.cfg'; read wp wb wl < "$W/ps.txt"
        if [ -n "$wp" ]; then
            pidin -p $wp env > "$W/env.txt" 2>&1
            for wa in $(grep -v Environment "$W/env.txt"); do case "$wa" in DSI_*=*|HB_*=*|MM_INIT=*|MMEDB_PATH=*|MALLOC_MMAP_NOZERO=*|COMPONENTS_CONFIG=*) export "$wa" ;; esac; done
            lim 60 "$W/btcar" list "$W/phones" > "$W/look.txt" 2>&1; echo "rc=$?" >> "$W/look.txt"
        else echo "phone_program_not_found" > "$W/look.txt"; fi
        rm -f "$W/phones"
        card_here && cp "$W/look.txt" "$DIR/wireless-look.txt" && cp "$W/wifi.txt" "$DIR/wireless-wifi.txt"
        rm -R -f "$W"
    ) < /dev/null > /dev/null 2>&1
    st "wireless_look=done"
}
w_run() {
    W=$RAM/w; WRES="could not start"; mkdir "$W" "$W/lib" || return 1
    for wf in btcar wlink; do cp "$SRC/wireless/$wf" "$W/$wf" || return 1; done; cp "$SRC/wireless/libbssservice.cfg" "$W/pss.cfg" || return 1
    cp "$SRC/wireless/libbssservice.so" "$W/lib/" && chmod 700 "$W/btcar" "$W/wlink" "$W/lib/libbssservice.so" || return 1
    [ "$(sum "$W/lib/libbssservice.so")" = "485982441 1447656" ] && [ "$(sum "$W/pss.cfg")" = "4061018012 35337" ] || { st wireless=damaged_copy; return 1; }
    [ "$(sum /usr/lib/libbssservice.so)" = "2508341686 1447656" ] && [ "$(sum /usr/data/pss.cfg)" = "3333261186 35176" ] || { st wireless=other_software; WRES="other Bluetooth software in this car"; return 1; }
    ps_save "$W/ps.txt" -e 'PSSBSSProcess -f /usr/data/pss.cfg'; read wp wb wl < "$W/ps.txt"
    [ -n "$wp" ] && [ -n "$wl" ] || { st wireless=phone_program_not_found; return 1; }
    WLINE=""; while read wa; do case "$wa" in "$wl"*) WLINE=${wa%%&*}; break ;; esac; done < /usr/bin/PSSBSSProcess.sh
    [ -n "$WLINE" ] || { st wireless=start_line_not_found; return 1; }
    pidin -p $wp env > "$W/env.txt" 2>&1
    for wa in $(grep -v Environment "$W/env.txt"); do case "$wa" in DSI_*=*|HB_*=*|MM_INIT=*|MMEDB_PATH=*|MALLOC_MMAP_NOZERO=*|COMPONENTS_CONFIG=*) export "$wa" ;; esac; done
    lim 100 "$W/btcar" list "$W/phones" > "$DIR/wireless-phones.txt" 2>&1; wr=$?; st "wireless_phones rc=$wr"
    # nothing was stopped yet: Bluetooth stays exactly as it is, and MENU twice may try again
    [ "$wr" = 3 ] && { WRES="no iPhone is connected to the MMI by Bluetooth"; WNONE=1; return 1; }
    [ "$wr" = 0 ] || { WRES="no paired phone found: pair the iPhone with the MMI first"; return 1; }
    { read wa; echo "$wa"; } < "$W/phones" > "$W/settings"; echo "name=MMI" >> "$W/settings"
    card_here || return 1
    kill -TERM $wp; w_down /usr/data/pss.cfg 15 || { st wireless=audi_program_stays; WRES="Audi's program did not stop, left alone"; return 1; }
    WSTOP=1; st wireless=audi_program_stopped
    wa=${WLINE#*-f /usr/data/pss.cfg}
    ( umask 022; cd /; LD_LIBRARY_PATH=$W/lib:$LD_LIBRARY_PATH; export LD_LIBRARY_PATH; exec /usr/bin/PSSBSSProcess -f "$W/pss.cfg" $wa ) < /dev/null > /dev/null 2>&1 3<&- 4<&- 5<&- 6<&- 7<&- 8<&- 9<&- &
    w_up 30 || { st wireless=ours_did_not_start; return 1; }
    lim 40 "$W/btcar" open > "$W/open.txt" 2>&1; wr=$?; st "wireless_open rc=$wr"
    [ "$wr" = 0 ] || return 1
    WRES="the iPhone did not take the channel"
    "$W/btcar" connect "$W/phones" 80 > "$W/connect.txt" 2>&1 & wc=$!
    wi=0; while [ ! -e /dev/spp1 ] && [ "$wi" -lt 85 ]; do sleep 1; wi=$((wi+1)); done
    if [ -e /dev/spp1 ]; then
        st "wireless_channel=open after=$wi"; WRES="channel open, no agreement"
        lim 75 "$W/wlink" /dev/spp1 "$ID" "$RAM/libmmi-tlscrypto.so" "$W/settings" 60 > "$W/link.txt" 2>&1; st "wireless_link rc=$?"
        grep 'link=1 identification=1 certificate=1' "$W/link.txt" > /dev/null && WRES="the iPhone accepted the car, but did not ask for Wi-Fi"
        grep 'wifi_asked=1' "$W/link.txt" > /dev/null && WRES="YES: the iPhone accepted the car and asked for its Wi-Fi"
    else st "wireless_channel=none after=$wi"; fi
    kill -TERM $wc 2> /dev/null
    return 0
}
wireless_test() {
    {
        echo "Wireless CarPlay check. Only while parked. About 3 minutes."
        echo "The iPhone must be CONNECTED to this MMI by Bluetooth now."
        echo "Unlock it, keep it near, and answer YES if it asks about CarPlay."
        echo "Bluetooth and phone in the MMI stop meanwhile."
        echo "To cancel: pull the SD card out now."
    } > "$RAM/none.txt"
    lim 40 "$RAM/mmi-carplay-live" --notice "$MANAGER" "$RAM/none.txt" 14 > "$DIR/notice-wireless.txt" 2>&1
    card_here || return 0
    st wireless=starting; WNONE=0
    w_wifi > "$DIR/wireless-wifi.txt" 2>&1
    w_run; w_back
    for wf in open connect link back; do [ -f "$W/$wf.txt" ] && card_here && cp "$W/$wf.txt" "$DIR/wireless-$wf.txt"; done
    rm -R -f "$W"; st "wireless=$WRES"
    if [ "$WNONE" = 1 ]; then
        WDONE=0
        { echo "Wireless check not started:"; echo "$WRES."; echo " "; echo "Connect it in the MMI's TEL menu first,"; echo "then press MENU twice again. Nothing was changed."; } > "$RAM/none.txt"
    else { echo "Wireless check finished:"; echo "$WRES"; echo " "; echo "Now restart the MMI, so Bluetooth is as before:"; echo "hold MENU, the knob and the top right button together."; } > "$RAM/none.txt"; fi
    lim 40 "$RAM/mmi-carplay-live" --notice "$MANAGER" "$RAM/none.txt" 20 >> "$DIR/notice-wireless.txt" 2>&1
    beep done 2
}
