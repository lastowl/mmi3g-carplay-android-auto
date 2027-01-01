# Wireless CarPlay and Android Auto, read by carplay.sh (AIR 1, off by default). Audi's phone program is asked to stop once, our copy of it (the
# owner's own file, changed in memory) runs instead until the MMI is switched off or this ends, and "btcar keep" calls the iPhone
# whenever it is connected. Nothing is written to the car. Uses w_pid, w_up, w_down and w_back from wireless.sh.
# The car's Wi-Fi name and password come from Audi's menus in memory (AIRWIFI); they are never shown, logged or copied to a card.
AIR=${AIR:-0}; AIRON=0; AIRK=""; AIRD=$RAM/air; AIRIF=uap0; AIRIP=192.168.1.1; AIRWIFI=/dev/shmem/smartphone-wifi; AIRWHY=""; AIRTOLD=""
# AIRBAD 1: it cannot work in this MMI until the next start; turning the setting off and on tries again
# AIRFAIL: wireless starts in a row that never showed a picture. After two, five minutes of peace: our page would come up again and again
AIRFAIL=0; AIRPAUSE=0
AIRBAD=0; AIRNOTE=$RAM/air-note; MMI_AIR_NOTE=$AIRNOTE; export MMI_AIR_NOTE
air_say() {
    [ "$AIRWHY" = "$1" ] && return 0; AIRWHY=$1; st "air=$1"
    # the same in plain words for our settings page
    case "$1" in
        on) an="Wireless: ready. Waiting for a paired phone." ;;
        off) an="" ;;
        wifi_is_off|wifi_not_known_yet|wifi_no_profile) an="Wireless: turn on Wi-Fi in the MMI's menu." ;;
        wifi_no_key|wifi_not_wpa) an="Wireless: the MMI's Wi-Fi needs a password (WPA2)." ;;
        wifi_*) an="Wireless: the MMI's Wi-Fi has no name yet." ;;
        pause_after_failures) an="Wireless: did not start. Trying again in 5 minutes." ;;
        waits_for_end_of_call) an="Wireless: starts after the call." ;;
        phone_program_not_up_yet|bluetooth_not_ready) an="Wireless: Bluetooth is still starting." ;;
        android_certificate_missing) an="Wireless: files for Android Auto are missing." ;;
        *) an="Wireless: not available ($1)." ;;
    esac
    echo "$an" > "$AIRNOTE"
}
# the part up to the running keeper. 0: on
air_start() {
    [ "$AIR" = 1 ] && [ "$AIRON" = 0 ] || return 1
    W=$RAM/w; rm -R -f "$W"; mkdir "$W" "$W/lib" || { air_say no_memory; return 1; }
    [ -d "$AIRD" ] || mkdir -m 700 "$AIRD" || { air_say no_memory; return 1; }
    cp "$SRC/wireless/btcar" "$W/btcar" && cp "$SRC/wireless/libbssservice.cfg" "$W/pss.cfg" || { air_say files_missing; return 1; }
    cp "$SRC/wireless/libbssservice.so" "$W/lib/" && chmod 700 "$W/btcar" "$W/lib/libbssservice.so" || { air_say files_missing; return 1; }
    { [ "$(sum "$W/lib/libbssservice.so")" = "$AIRLIB" ] && [ "$(sum "$W/pss.cfg")" = "4061018012 35337" ]; } || { air_say damaged_copy; return 1; }
    { [ "$(sum /usr/lib/libbssservice.so)" = "2508341686 1447656" ] && [ "$(sum /usr/data/pss.cfg)" = "3333261186 35176" ]; } || { air_say other_bluetooth_software; AIRBAD=1; return 1; }
    ps_save "$W/ps.txt" -e 'PSSBSSProcess -f /usr/data/pss.cfg'; read wp wb wl < "$W/ps.txt"
    [ -n "$wp" ] && [ -n "$wl" ] || { air_say phone_program_not_up_yet; return 1; }
    WLINE=""; while read wa; do case "$wa" in "$wl"*) WLINE=${wa%%&*}; break ;; esac; done < /usr/bin/PSSBSSProcess.sh
    [ -n "$WLINE" ] || { air_say start_line_not_found; AIRBAD=1; return 1; }
    pidin -p $wp env > "$W/env.txt" 2>&1
    for wa in $(grep -v Environment "$W/env.txt"); do case "$wa" in DSI_*=*|HB_*=*|MM_INIT=*|MMEDB_PATH=*|MALLOC_MMAP_NOZERO=*|COMPONENTS_CONFIG=*) export "$wa" ;; esac; done
    # our own Bluetooth address for the phone, and who is connected now: that one is called back after the change
    lim 60 "$W/btcar" list "$W/phones" > "$W/list.txt" 2>&1; ar=$?
    case "$ar" in 0|3) ;; *) air_say bluetooth_not_ready; return 1 ;; esac
    { read wa; echo "$wa"; } < "$W/phones" > "$AIRD/own"
    [ "$ar" = 0 ] && { read wa; read wa; echo "$wa"; } < "$W/phones" > "$AIRD/last"
    [ -s "$AIRD/last" ] || [ ! -s "$SRC/air-last" ] || cp "$SRC/air-last" "$AIRD/last"
    # a call in the car must not be cut off: wait for another moment
    if [ "$ar" = 0 ] && grep 'connected=1' "$W/list.txt" > /dev/null && air_call; then air_say waits_for_end_of_call; return 1; fi
    kill -TERM $wp; w_down /usr/data/pss.cfg 15 || { air_say audi_program_stays; AIRBAD=1; return 1; }
    WSTOP=1
    wa=${WLINE#*-f /usr/data/pss.cfg}
    ( umask 022; cd /; LD_LIBRARY_PATH=$W/lib:$LD_LIBRARY_PATH; export LD_LIBRARY_PATH; exec /usr/bin/PSSBSSProcess -f "$W/pss.cfg" $wa ) < /dev/null > /dev/null 2>&1 3<&- 4<&- 5<&- 6<&- 7<&- 8<&- 9<&- &
    w_up 30 && lim 40 "$W/btcar" open > "$W/open.txt" 2>&1 || { air_say ours_did_not_start; AIRBAD=1; w_back; return 1; }
    AIRON=1; LOOK=0; air_keeper; air_say on     # LOOK: the wireless check would talk to Audi's program under the same name
}
# Audi's program is asked. No answer counts as a call: then nothing is stopped
air_call() { lim 10 "$W/btcar" call > "$W/call.txt" 2>&1; [ $? != 1 ]; }
air_keeper() { rm -f "$AIRD/iphone" "$AIRD/android" "$AIRD/done"; "$W/btcar" keep "$AIRD" > "$AIRD/keep.txt" 2>&1 & AIRK=$!; }
air_stop() {
    air_rule_off
    [ -n "$AIRK" ] && { kill -TERM $AIRK 2> /dev/null; wait $AIRK 2> /dev/null; AIRK=""; }
    [ "$AIRON" = 1 ] && { AIRON=0; w_back; air_say off; }
    rm -R -f "$AIRD"
}
# the settings for one session, from what Audi's menus said last. 1: nothing a phone could join
air_settings() {
    ifconfig $AIRIF 2> /dev/null | grep 'inet ' > /dev/null || { rm -f "$AIRD/settings"; air_say wifi_is_off; return 1; }
    rm -f "$AIRD/settings"; AS=""; AE=0; ( umask 077; : > "$AIRD/new" )
    [ -f "$AIRWIFI" ] || { air_say wifi_not_known_yet; return 1; }
    while IFS= read -r al; do
        case "$al" in
            state=*) AS=${al#state=} ;;
            ssid=*|pass=*|channel=*|crypto=*) print -r -- "$al" >> "$AIRD/new" ;;
            end=1) AE=1 ;;
        esac
    done < "$AIRWIFI"
    al=""
    [ "$AE" = 1 ] || { rm -f "$AIRD/new"; return 1; }
    [ "$AS" = ok ] || { rm -f "$AIRD/new"; air_say "wifi_$AS"; return 1; }
    # the Wi-Fi card's own address: Android is told it, so that it joins this car and no other network of that name
    ab=""; ifconfig $AIRIF > "$AIRD/if" 2> /dev/null
    while read aw ax ay; do if [ "$aw" = link ] || [ "$aw" = address: ] || [ "$aw" = lladdr ]; then ab=$ax; break; fi; done < "$AIRD/if"
    { cat "$AIRD/own"; echo "name=MMI"; echo "bssid=$ab"; } >> "$AIRD/new"; mv "$AIRD/new" "$AIRD/settings"
}
# a phone is on the channel and the car's Wi-Fi is known: a session can begin. The iPhone's channel is spp1, Android's spp0
air_here() {
    [ "$AIRON" = 1 ] && [ "$SECONDS" -ge "$AIRPAUSE" ] && [ ! -e "$AIRD/done" ] || return 1
    if [ -s "$AIRD/iphone" ] && [ -e /dev/spp1 ]; then ak=air
    elif [ -s "$AIRD/android" ] && [ -e /dev/spp0 ]; then
        ak=airdroid; [ -s "$SD/android/cert.pem" ] && [ -s "$SD/android/key.pem" ] || { air_say android_certificate_missing; return 1; }
    else return 1; fi
    air_settings || return 1
    if [ "$ak" = airdroid ]; then air_rule_on || return 1; fi
    PHONE=$ak; return 0
}
# Android calls us over Wi-Fi on port 5288: one rule in a free anchor of Audi's own firewall, as link_on does, only during the session
AIRANCHOR=""; AIRRULE=""
air_rule_on() {
    [ -z "$AIRANCHOR" ] || return 0
    for aa in dnsRedirect4 dnsRedirect3 dnsRedirect2 dnsRedirect1; do
        an=$(nat $aa) || { air_say firewall_not_readable; return 1; }
        [ -z "$an" ] && { AIRANCHOR=$aa; break; }
    done
    [ -n "$AIRANCHOR" ] || { air_say firewall_full; return 1; }
    echo "rdr pass on $AIRIF inet proto tcp from any to $AIRIP port 5288 -> $AIRIP port 5288" | pfctl -a $AIRANCHOR -f - > "$W/rule.txt" 2>&1
    AIRRULE=$(nat $AIRANCHOR); [ -n "$AIRRULE" ] && return 0
    AIRANCHOR=""; air_say firewall_rule_refused; return 1
}
air_rule_off() {
    [ -n "$AIRANCHOR" ] || return 0
    if [ "$(nat $AIRANCHOR)" = "$AIRRULE" ]; then pfctl -a $AIRANCHOR -F nat > /dev/null 2>&1; else st "air=rule_changed_left_alone"; fi
    AIRANCHOR=""; AIRRULE=""
}
# after a session: the channel is closed and the phone called again a little later; the phone is remembered for the next start
air_done() {
    rm -f "$AIRD/settings"; air_rule_off
    al=$AIRD/iphone; [ -s "$al" ] || al=$AIRD/android
    if [ "$shown" = 1 ] && [ -s "$al" ] && card_here; then cmp -s "$al" "$SRC/air-last" || { cp "$al" "$SRC/air-last.new" && mv "$SRC/air-last.new" "$SRC/air-last"; }; fi
    if [ "$shown" = 1 ]; then AIRFAIL=0; else AIRFAIL=$((AIRFAIL+1)); fi
    [ "$AIRFAIL" -ge 2 ] && { AIRFAIL=0; AIRPAUSE=$((SECONDS+300)); : > "$AIRD/hold"; air_say pause_after_failures; }
    [ -s "$al" ] && : > "$AIRD/done"
    card_here && [ -f "$AIRD/keep.txt" ] && tail -40 "$AIRD/keep.txt" > "$DIR/air-keep.txt"
}
# looked at once in every round without a phone
# the setting may be changed on our page at any time; read only when the file is newer than at the last look
air_choice() {
    [ -f "$USERSET" ] || return 0
    [ -f "$RAM/air-seen" ] && [ ! "$USERSET" -nt "$RAM/air-seen" ] && return 0
    : > "$RAM/air-seen"; ao=$AIR
    while read ak av; do case "$ak=$av" in AIR=[01]) AIR=$av ;; esac; done < "$USERSET"
    [ "$ao" = "$AIR" ] || { st "air_setting=$AIR"; AIRBAD=0; AIRNEXT=0; AIRWHY=""; }
}
air_round() {
    air_choice
    if [ "$AIR" = 0 ]; then [ "$AIRON" = 1 ] && air_stop; return 0; fi
    [ "$AIRBAD" = 0 ] || return 0
    # no phone on the cable, and no pause after failures: phones may connect
    if [ "$SECONDS" -ge "$AIRPAUSE" ]; then rm -f "$AIRD/hold"; else [ -d "$AIRD" ] && : > "$AIRD/hold"; fi
    if [ "$AIRON" = 0 ]; then [ "$SECONDS" -lt "${AIRNEXT:-0}" ] && return 0; AIRNEXT=$((SECONDS+20)); air_start
    elif ! kill -0 $AIRK 2> /dev/null; then
        AIRF=$((${AIRF:-0}+1)); st "air=keeper_ended n=$AIRF"
        if [ "$AIRF" -le 3 ] && [ -e /dev/scp_pss ]; then air_keeper; else AIRBAD=1; air_stop; fi
    elif [ "$SECONDS" -ge "${AIRLOOK:-0}" ] && [ "$SECONDS" -ge "$AIRPAUSE" ]; then AIRLOOK=$((SECONDS+10)); air_settings && { rm -f "$AIRD/settings"; air_say on; }
    fi
}
