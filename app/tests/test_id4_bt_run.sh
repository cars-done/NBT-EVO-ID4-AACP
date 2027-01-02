#!/bin/bash
# SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
# Required Notice: Copyright (c) 2026 nanaisu - NBT-AAD (https://github.com/Sq00ky/Supra-iDrive6-Android-Auto)
# Host test: `--id4-bt probe|run|restore` from start to end against fake_sac.cpp instead of the car's router.
# Every way out has to leave the hotspot and the Bluetooth service as they were.
cd "$(dirname "$0")/.." || exit 1
t=$(mktemp -d); trap 'rm -rf "$t"' EXIT
: "${CXX:=g++}"
f="-std=gnu++0x -Wall -DNBT_HOST_TEST -Isrc -Iinclude -DNBT_ID4_RAM=\"$t\""
$CXX $f -o "$t/app" tests/test_id4_bt.cpp src/id4_bt.cpp src/wireless_setup.cpp src/gcf_client.cpp -ldl -lpthread || exit 1
$CXX $f -shared -fPIC -o "$t/libsac.so" tests/fake_sac.cpp src/gcf_client.cpp -ldl -lpthread || exit 1
echo | $CXX -shared -fPIC -x c++ - -o "$t/libtools_common.so" || exit 1
export LD_LIBRARY_PATH=$t FAKE_LOG=$t/calls
fails=0
check() { if eval "$2"; then :; else echo "FAIL: $1"; fails=$((fails+1)); fi; }
was="broadcast_on=1 channel=6 dhcp=2 encryption=0 keylist= rf_on=0 ssid='Marvell Micro AP' service=0"
same() { [ "$(cat "$t/calls.state")" = "$was" ] && [ ! -e "$t/nbt-aad-id4-ap.cfg" ] && [ ! -e "$t/nbt-aad-id4-ap.bak" ]; }
full() {   # run, wait until it is ready, stop
    rm -f "$t/calls"*; "$t/app" --id4-bt run > "$t/log" 2>&1 & p=$!
    for i in $(seq 50); do grep -q "): BSS_USPP_OK\|): BSS_GAP_ERROR_NONE" "$t/log" && break; sleep 0.1; done
    [ -n "$1" ] && eval "$1"
    kill -TERM $p; wait $p; rc=$?
}


# ---- Android Auto switched off and on while the hotspot stays (NBT_ID4_AA_FLAG: the file says on) ----
rm -f "$t/calls"* "$t/aa-on"
NBT_ID4_AA_FLAG=$t/aa-on "$t/app" --id4-bt run > "$t/log" 2>&1 & p=$!
for i in $(seq 50); do grep -q "ready: the hotspot is on, Android Auto is off" "$t/log" && break; sleep 0.1; done; sleep 1
check "Android Auto off: hotspot on, nothing announced, no phone taken" 'grep -q "rf_on=1" "$t/calls.state" && ! grep -q "SppUuidRegister\|USPP_Connect" "$t/calls"'
touch "$t/aa-on"; for i in $(seq 50); do grep -q "): BSS_USPP_OK" "$t/log" && break; sleep 0.1; done
check "switched on: announced and the phone taken" 'grep -q "switched on: announced" "$t/log" && grep -q "): BSS_USPP_OK" "$t/log"'
rm "$t/aa-on"; for i in $(seq 50); do grep -q "switched off: not" "$t/log" && break; sleep 0.1; done
check "switched off: link closed, service gone, hotspot still on" 'grep -q "switched off: not announced" "$t/log" && grep -q "^BSS_USPP_Disconnect handle=3" "$t/calls" && grep -q "rf_on=1" "$t/calls.state"'
kill -TERM $p; wait $p; rc=$?
check "and ends with the car as before" '[ $rc = 0 ] && same'
rm -f "$t/calls"*

# ---- a USB Wi-Fi stick instead of the hotspot (the word stick in the switch, NBT_ID4_HOTSPOT=0; nbt-wifi's file) ----
net() { printf 'ssid=NBT Wi-Fi 05A8\nkey=abcdefgh12345678\nchannel=36\nbssid=02:ab:cd:00:05:a8\nend\n' > "$t/nbt-wifi-ap"; }
S="$t/nbt-aad-id4-stick.cfg"; until_log() { for i in $(seq 60); do grep -q "$1" "$t/log" && return 0; sleep 0.1; done; return 1; }
rm -f "$t/calls"*; echo stick > "$t/aa-on"
NBT_ID4_HOTSPOT=0 NBT_ID4_AA_FLAG=$t/aa-on "$t/app" --id4-bt run > "$t/log" 2>&1 & p=$!
until_log "ready: Android Auto is announced when"; sleep 1
check "no stick yet: ready, nothing announced, the hotspot untouched" 'grep -q "Id4Bt. ready" "$t/log" && ! grep -q "NWS_\|SppUuidRegister" "$t/calls" && [ ! -e "$S" ]'
printf 'ssid=NBT Wi-Fi 05A8\nkey=abcd' > "$t/nbt-wifi-ap"; sleep 1; check "a file half written is no network" '[ ! -e "$S" ] && ! grep -q "SppUuidRegister" "$t/calls"'
net; until_log "): BSS_USPP_OK"
check "its network is up: announced, the phone taken" 'grep -q "switched on: announced" "$t/log" && grep -q "): BSS_USPP_OK" "$t/log"'
check "what nbt-aad gives the phone" '[ "$(cat "$S")" = "$(printf "[WiFi]\nSSID=NBT Wi-Fi 05A8\nPassphrase=abcdefgh12345678\nSecurityType=WPA2\nBSSID=02ABCD0005A8")" ] && [ "$(stat -c %a "$S")" = 600 ]'
rm "$t/nbt-wifi-ap"; until_log "switched off: not"
check "unplugged: not announced any more" 'grep -q "stick.s network is gone" "$t/log" && grep -q "switched off: not announced" "$t/log" && [ ! -e "$S" ]'
net; for i in $(seq 130); do [ "$(grep -c "switched on: announced" "$t/log")" = 2 ] && break; sleep 0.1; done
check "plugged in again" '[ "$(grep -c "switched on: announced" "$t/log")" = 2 ] && [ -e "$S" ]'
kill -TERM $p; wait $p; rc=$?
check "the hotspot was never asked for anything, the password is not in the log" '[ $rc = 0 ] && ! grep -q "NWS_" "$t/calls" && [ ! -e "$S" ] && ! grep -q "abcdefgh12345678" "$t/log"'
rm -f "$t/calls"* "$t/aa-on" "$t/nbt-wifi-ap"

# ---- wireless CarPlay's link (--id4-bt carplay): called by the iPhone, or called by us (i: BMW holds the link, as in the car) ----
g++ $f -DNBT_ID4_DEV="\"$t\"" -o "$t/cpapp" tests/test_id4_bt.cpp src/id4_bt.cpp src/wireless_setup.cpp src/gcf_client.cpp -ldl -lpthread || exit 1
# over a stick: nobody is called before its network is there; nbt-carplay may ask for a new link
rm -f "$t/calls"* "$t/nbtcp0"
NBT_ID4_CP_STICK=1 FAKE_IPHONE=i FAKE_NODE=$t/nbtcp0 "$t/cpapp" --id4-bt carplay > "$t/log" 2>&1 & p=$!
until_log "Id4Cp. ready"; sleep 6
check "CarPlay over a stick, none there: ready, not called" 'grep -q "Id4Cp. ready" "$t/log" && ! grep -q "USPP_Connect\|NWS_" "$t/calls" && [ "$(cut -d= -f1 "$t/nbt-aad-id4-cp.cfg" | tr "\n" " ")" = "bt name " ]'
net; until_log "took our call"; sleep 1
check "there: called" 'grep -q "took our call" "$t/log" && [ ! -e "$S" ]'
touch "$t/nbt-carplay-relink"; until_log "CarPlay starts again"; for i in $(seq 100); do [ "$(grep -c "took our call" "$t/log")" = 2 ] && break; sleep 0.1; done
check "a new link when nbt-carplay asks" 'grep -q "^BSS_USPP_Disconnect" "$t/calls" && [ "$(grep -c "took our call" "$t/log")" = 2 ] && [ ! -e "$t/nbt-carplay-relink" ]'
kill -TERM $p; wait $p; check "ends" '[ $? = 0 ] && [ ! -e "$t/nbt-aad-id4-cp.cfg" ]'
rm -f "$t/calls"* "$t/nbt-wifi-ap" "$t/nbtcp0"
for w in p a i s n; do
    rm -f "$t/calls"* "$t/nbtcp0"
    printf '[WiFi]\nSSID=Direct-BMW 12345\nPassphrase=abcdefgh12345678\nSecurityType=WPA2\n' > "$t/nbt-aad-id4-ap.cfg"
    srv=; [ $w = p ] && srv=1
    short=; [ $w = s ] && short=FAKE_SHORT=1; way=$w; [ $w = s ] && way=i
    env $short NBT_ID4_CP_SERVER=$srv FAKE_IPHONE=$way FAKE_NODE=$t/nbtcp0 "$t/cpapp" --id4-bt carplay > "$t/log" 2>&1 & p=$!
    for i in $(seq 200); do [ -e "$t/nbtcp0" ] && break; [ $w = n ] && [ "$(grep -c "did not work" "$t/log")" -ge 3 ] && break; sleep 0.1; done
    cp "$t/nbt-aad-id4-cp.cfg" "$t/cp" 2>/dev/null; mode=$(stat -c %a "$t/nbt-aad-id4-cp.cfg")
    if [ $w = i ]; then   # the session is up: the link goes back to BMW and nobody is called; the session over: called again
        sleep 3; check "no session yet: the link is kept" '! grep -q "link closed, for BMW" "$t/log"'
        printf "connected 12 1 0 0 0 carplay\n" > "$t/nbt-aad-state"
        for i in $(seq 100); do grep -q "BMW.s music link is back" "$t/log" && break; sleep 0.1; done
        check "CarPlay up: the link closed, BMW's connected again" 'grep -q "link closed, for BMW" "$t/log" && grep -q "^BSS_USPP_Disconnect handle=7" "$t/calls" && grep -q "music link is back, 0\.[0-9] s" "$t/log"'
        sleep 12; check "and left alone while CarPlay is up" '[ "$(grep -c "^BSS_USPP_Connect" "$t/calls")" = 1 ]'
        printf "idle 12 0 0 0 0 -\n" > "$t/nbt-aad-state"
        for i in $(seq 200); do [ "$(grep -c "took our call" "$t/log")" = 2 ] && break; sleep 0.1; done
        check "a session that ended soon after: the link is kept longer" 'grep -q "kept for 8 s" "$t/log"'
        printf "connected 12 1 0 0 0 carplay\n" > "$t/nbt-aad-state"
        sleep 4; check "... not closed at once this time" '[ "$(grep -c "link closed, for BMW" "$t/log")" = 1 ]'
        for i in $(seq 100); do [ "$(grep -c "link closed, for BMW" "$t/log")" = 2 ] && break; sleep 0.1; done
        check "... but after that time" '[ "$(grep -c "link closed, for BMW" "$t/log")" = 2 ]'
        rm -f "$t/nbt-aad-state"
    fi
    if [ $w = a ]; then   # the iPhone's Bluetooth switched off in a CarPlay session, and on again: nbt-aad's file
        printf "connected 12 1 0 0 0 carplay\n" > "$t/nbt-aad-state"; sleep 7
        check "the iPhone on Bluetooth: CarPlay stays" '[ ! -e "$t/nbt-carplay-alone" ]'
        touch "$t/calls.away"; sleep 2; check "not at once" '[ ! -e "$t/nbt-carplay-alone" ]'
        for i in $(seq 100); do [ -e "$t/nbt-carplay-alone" ] && break; sleep 0.1; done
        check "gone: an Android phone may take over" '[ -e "$t/nbt-carplay-alone" ] && [ "$(grep -c "may take over" "$t/log")" = 1 ]'
        rm "$t/calls.away"; sleep 4; check "back: no longer" '[ ! -e "$t/nbt-carplay-alone" ]'
        echo both > "$t/nbt-aad-phone-off"; touch "$t/calls.away"; sleep 9
        check "nbt-aad has taken it off the car's Bluetooth for CarPlay: not gone" '[ ! -e "$t/nbt-carplay-alone" ]'
        rm "$t/nbt-aad-phone-off" "$t/calls.away"; sleep 4
        touch "$t/calls.away"; for i in $(seq 100); do [ -e "$t/nbt-carplay-alone" ] && break; sleep 0.1; done
        printf "connected 12 1 0 0 0 aa\n" > "$t/nbt-aad-state"; sleep 1.5
        check "Android Auto runs: over" '[ ! -e "$t/nbt-carplay-alone" ]'
        rm -f "$t/calls.away" "$t/nbt-aad-state"
    fi
    if [ $w = s ]; then   # CarPlay with its own sound and calls
        touch "$t/nbt-carplay-sound"; printf "connected 12 1 0 0 0 carplay\n" > "$t/nbt-aad-state"
        for i in $(seq 100); do [ "$(grep -c "link to the iPhone closed" "$t/log")" = 2 ] && break; sleep 0.1; done
        sleep 4; check "CarPlay has the sound: the car's hands-free and music links closed, once" '[ "$(grep -c "link to the iPhone closed (short form)" "$t/log")" = 2 ]'
        check "and the iPhone's link kept" '! grep -q "link closed, for BMW" "$t/log" && ! grep -q "^BSS_USPP_Disconnect" "$t/calls"'
        check "the closed telephone link's iPhone is noted for nbt-aad, for root only, not in the log" '[ "$(stat -c %a "$t/nbt-carplay-tel-phone")" = 600 ] && grep -q "^..:..:..:..:..:..$" "$t/nbt-carplay-tel-phone"'
        check "which iPhone, for nbt-aad: Audio is needed as long as our link is there; for root only" '[ "$(stat -c %a "$t/nbt-carplay-bt-phone")" = 600 ] && [ "$(cat "$t/nbt-carplay-bt-phone")" = "02:AB:CD:00:05:A8 tel" ]'
        echo tel > "$t/nbt-aad-phone-off"
        rm "$t/nbt-carplay-sound"; printf "idle 12 0 0 0 0 -\n" > "$t/nbt-aad-state"
        sleep 7; check "after it: not before nbt-aad has given the ticks back" '! grep -q "service=.HFPGW" <(grep "^BSS_GAP_ServiceConnect" "$t/calls") && [ ! -e "$t/nbt-carplay-bt-phone" ]'
        rm "$t/nbt-aad-phone-off"
        for i in $(seq 200); do [ "$(grep -c "the car has the iPhone's" "$t/log")" = 2 ] && break; sleep 0.1; done
        check "and no longer noted" '[ ! -e "$t/nbt-carplay-tel-phone" ]'
        check "the session over: both come back" '[ "$(grep -c "the car has the iPhone.s" "$t/log")" = 2 ]'
        touch "$t/nbt-carplay-sound"; printf "connected 12 1 0 0 0 carplay\n" > "$t/nbt-aad-state"
        for i in $(seq 100); do [ "$(grep -c "link to the iPhone closed" "$t/log")" = 4 ] && break; sleep 0.1; done
        mv "$t/nbtcp0" "$t/node.was"
        for i in $(seq 50); do grep -q both "$t/nbt-carplay-bt-phone" && break; sleep 0.1; done
        check "our link has ended: Audio is not needed either" '[ "$(cat "$t/nbt-carplay-bt-phone")" = "02:AB:CD:00:05:A8 both" ]'
        mv "$t/node.was" "$t/nbtcp0"
        # the iPhone left the Wi-Fi in the middle: nbt-carplay ends the session and asks for a new link over Bluetooth
        for i in $(seq 200); do [ "$(grep -c "took our call\|the iPhone calls: accepted" "$t/log")" -ge 2 ] && break
            [ $i = 20 ] && { rm "$t/nbt-carplay-sound"; printf "idle 12 0 0 0 0 -\n" > "$t/nbt-aad-state"; }; sleep 0.1; done
        k=$(grep -c "took our call" "$t/log"); touch "$t/nbt-carplay-sound"; printf "connected 12 1 0 0 0 carplay\n" > "$t/nbt-aad-state"
        touch "$t/nbt-carplay-relink"; sleep 3
        check "over the hotspot: no new link while the session is up" '! grep -q "CarPlay starts again" "$t/log"'
        rm "$t/nbt-carplay-sound"; printf "idle 12 0 0 0 0 -\n" > "$t/nbt-aad-state"; until_log "CarPlay starts again"
        for i in $(seq 200); do [ "$(grep -c "took our call" "$t/log")" -gt $k ] && break; sleep 0.1; done
        check "over the hotspot: the session over, a new link" 'grep -q "CarPlay starts again" "$t/log" && [ "$(grep -c "took our call" "$t/log")" -gt $k ] && [ ! -e "$t/nbt-carplay-relink" ]'
        touch "$t/nbt-carplay-sound"; printf "connected 12 1 0 0 0 carplay\n" > "$t/nbt-aad-state"
        n=$(grep -c "link to the iPhone closed" "$t/log"); for i in $(seq 100); do [ "$(grep -c "link to the iPhone closed" "$t/log")" -ge $((n+2)) ] && break; sleep 0.1; done
        : > "$t/calls"
    fi
    sleep 0.6; kill -TERM $p; wait $p; rc=$?
    [ $w = s ] && check "stopped in the middle: given back on the way out" '[ ! -e "$t/nbt-carplay-tel-phone" ] && [ ! -e "$t/nbt-carplay-bt-phone" ] && [ "$(grep -c "^BSS_GAP_ServiceConnect.*\(HFPGW\|A2DP_SOURCE\)" "$t/calls")" = 2 ]'
    rm -f "$t/nbt-carplay-sound" "$t/nbt-aad-state"
    if [ $w = n ]; then check "CarPlay: refused, goes on" '[ $rc = 0 ] && [ ! -e "$t/nbtcp0" ] && grep -q "did not work, try 3" "$t/log"'
    else check "CarPlay link, way $w" '[ $rc = 0 ] && [ -e "$t/nbtcp0" ]'; fi
    [ $w = i ] && check "BMW's link closed once per call of the iPhone" 'grep -q "link: closed" "$t/log" && [ "$(grep -c "^BSS_GAP_ServiceDisconnect" "$t/calls")" = 2 ] && [ "$(grep -c "^BSS_USPP_Connect" "$t/calls")" = 2 ]'
    [ $w = p ] || check "CarPlay next to Android Auto's service: both announced ($w)" 'grep -q "ready: iAP2 service announced, CarPlay mark announced" "$t/log" && ! grep -q "name=.CarPlay.*type=DevB" "$t/calls"'
    check "CarPlay settings file ($w)" '[ "$mode" = 600 ] && [ ! -e "$t/nbt-aad-id4-cp.cfg" ] && printf "ssid=Direct-BMW 12345\nkey=abcdefgh12345678\nchannel=6\nbt=02:AB:CD:00:07:64\nname=BMW 12345\n" | cmp -s - "$t/cp"'
    check "CarPlay: the password is not in the log ($w)" '! grep -q abcdefgh "$t/log"'
done
# ---- CarPlay by cable with its own sound (--id4-bt sound): only that iPhone's sound links, nothing announced or called ----
rm -f "$t/calls"* "$t/nbt-aad-id4-ap.cfg"
snd() { FAKE_IPHONE=i "$t/cpapp" --id4-bt sound > "$t/log" 2>&1 & p=$!; sleep 1.5; }
snd; check "by cable: waits, asks nothing" '[ ! -s "$t/calls" ]'
echo A0:00:00:00:00:01 > "$t/nbt-carplay-phone"; touch "$t/nbt-carplay-sound"; printf "connected 12 1 0 0 0 carplay\n" > "$t/nbt-aad-state"; sleep 3
check "by cable: another iPhone is on Bluetooth: its links stay" '! grep -q "Disconnect" "$t/calls"'
echo 02:AB:CD:00:05:A8 > "$t/nbt-carplay-phone"
for i in $(seq 100); do [ "$(grep -c "link to the iPhone closed" "$t/log")" = 2 ] && break; sleep 0.1; done
check "by cable: the hands-free and music links of the iPhone on it closed" '[ "$(grep -c "link to the iPhone closed" "$t/log")" = 2 ] && ! grep -q "Register\|USPP\|IAP" <(grep -v "^BSS_GAP_ServiceListGet" "$t/calls") && [ ! -e "$t/nbt-carplay-alone" ]'
check "by cable: Audio is not needed" '[ "$(cat "$t/nbt-carplay-bt-phone")" = "02:AB:CD:00:05:A8 both" ]'
rm "$t/nbt-carplay-sound" "$t/nbt-carplay-phone"; printf "idle 12 0 0 0 0 -\n" > "$t/nbt-aad-state"
for i in $(seq 200); do [ "$(grep -c "the car has the iPhone's" "$t/log")" = 2 ] && break; sleep 0.1; done
check "by cable: given back after the session" '[ "$(grep -c "the car has the iPhone.s" "$t/log")" = 2 ]'
touch "$t/nbt-carplay-sound"; printf "connected 12 1 0 0 0 carplay\n" > "$t/nbt-aad-state"
for i in $(seq 100); do [ "$(grep -c "link to the iPhone closed" "$t/log")" = 4 ] && break; sleep 0.1; done
check "by cable: an iPhone that does not say who it is, alone on Bluetooth: it is the one" '[ "$(grep -c "link to the iPhone closed" "$t/log")" = 4 ]'
: > "$t/calls"; kill -TERM $p; wait $p; rc=$?
check "by cable: stopped in the middle: given back" '[ $rc = 0 ] && [ "$(grep -c "^BSS_GAP_ServiceConnect.*\(HFPGW\|A2DP_SOURCE\)" "$t/calls")" = 2 ]'
# links that come back at once, as in a car: closed at once for good, and the log grows by a line a minute only
rm -f "$t/calls"*; echo 02:AB:CD:00:05:A8 > "$t/nbt-carplay-phone"
FAKE_BACK=1 snd; sleep 11.5; n1=$(grep -c "^BSS_GAP_ServiceDisconnect.*A2DP_SOURCE" "$t/calls"); l1=$(wc -l < "$t/log")
sleep 6; n2=$(grep -c "^BSS_GAP_ServiceDisconnect.*A2DP_SOURCE" "$t/calls"); l2=$(wc -l < "$t/log")
check "links that keep coming back: still closed at once after the first 20 times ($n1, 6 s later $n2)" '[ $n1 -ge 25 ] && [ $((n2-n1)) -ge 12 ]'
check "and not a line more in the log ($l1, $l2)" '[ $l1 = $l2 ] && [ "$(grep -c "link to the iPhone closed" "$t/log")" = 20 ]'
rm "$t/nbt-carplay-sound"; sleep 1
check "their times are in the log, in one line" '[ "$(grep -c "came back, [0-9]* so far, closed at [0-9.]*[AH] " "$t/log")" = 1 ]'
kill -TERM $p; wait $p
rm -f "$t/nbt-carplay-sound" "$t/nbt-aad-state" "$t/nbt-carplay-phone"
rm -f "$t/nbt-aad-id4-ap.cfg" "$t/calls"*
"$t/app" --id4-bt probe > "$t/log" 2>&1
check "probe changes nothing" '! grep -q -E "_set|Register|Connect" "$t/calls"'
FAKE_WPA2=1 "$t/app" --id4-bt probe > "$t/log" 2>&1
check "probe hides the password" 'grep -q "keylist=(hidden)" "$t/log" && ! grep -q "car password" "$t/log"'

full 'stat -c %a "$t/nbt-aad-id4-ap.cfg" "$t/nbt-aad-id4-ap.bak" > "$t/mode"; key=$(sed -n "s/^Passphrase=//p" "$t/nbt-aad-id4-ap.cfg"); cp "$t/calls.state" "$t/during"'
check "ends cleanly" '[ $rc = 0 ] && same'
check "hotspot on while running" 'grep -q "dhcp=0 encryption=5 keylist={ .$key. } rf_on=1 ssid=.NBT-AA-" "$t/during"'
check "files are private" '[ "$(sort -u "$t/mode")" = 600 ]'
check "our password is not in the log" '[ ${#key} = 16 ] && ! grep -q "$key" "$t/log"'
check "only our service is accepted, at the first try" '[ "$(grep -c -E "^BSS_(USPP_Connect|GAP_ServiceConnect)" "$t/calls")" = 1 ] && grep "^BSS_USPP_Connect" "$t/calls" | grep -q "4DE17A00"'
check "and closed at the end" 'grep -q "^BSS_USPP_Disconnect handle=3" "$t/calls"'
FAKE_LATE=2 full
check "refused twice, then accepted" '[ $rc = 0 ] && same && [ "$(grep -c "^BSS_USPP_Connect" "$t/calls")" = 3 ] && grep -q "): BSS_USPP_OK" "$t/log"'
FAKE_LATE=3 FAKE_GAP=1 full
check "the long way after three refusals" '[ $rc = 0 ] && same && grep -q "(gap, .*): BSS_GAP_ERROR_NONE" "$t/log" && grep -q "^BSS_GAP_ServiceDisconnect" "$t/calls"'
NBT_ID4_ACCEPT=gap FAKE_GAP=1 full
check "only the long way on request" '[ $rc = 0 ] && same && ! grep -q "^BSS_USPP" "$t/calls"'
check "WPA2 and the password before the radio" '[ "$(grep -n "setKeylist" "$t/calls" | head -1 | cut -d: -f1)" -lt "$(grep -n "rf_on=1" "$t/calls" | head -1 | cut -d: -f1)" ]'
check "the radio off before the car's own settings" '[ "$(grep -n "rf_on=0" "$t/calls" | head -1 | cut -d: -f1)" -lt "$(grep -n "setEncryptionMode encryption=0" "$t/calls" | head -1 | cut -d: -f1)" ]'
check "nothing is saved to disk" '! grep -q "saveSettings" "$t/calls"'

NBT_ID4_CHANNEL=11 full 'cp "$t/calls.state" "$t/during"'
check "another channel, and back" '[ $rc = 0 ] && grep -q "channel=11" "$t/during" && same'
FAKE_WPA2=1 full
check "the car's own password is put back" '[ $rc = 0 ] && grep -q "broadcast_on=0 .*encryption=5 keylist={ .car password. } rf_on=0 ssid=.Marvell" "$t/calls.state" && ! grep -q "car password" "$t/log"'

rm -f "$t/calls"*; FAKE_RF=1 timeout 20 "$t/app" --id4-bt run > "$t/log" 2>&1; rc=$?
check "hotspot in use: nothing changed" '[ $rc = 1 ] && ! grep -q -E "_set|Spp" "$t/calls"'
for m in Encryption:NWS_IEEE80211_setEncryptionMode Keylist:NWS_IEEE80211_setKeylist SSID:NWS_IEEE80211_setSSID; do
    rm -f "$t/calls"* "$t"/nbt-aad-id4-ap.*
    FAKE_IGNORE=${m#*:} timeout 20 "$t/app" --id4-bt run > "$t/log" 2>&1
    check "${m%%:*} not taken: never on the air" '! grep -q "rf_on=1" "$t/calls"'
done

FAKE_DEAF=3 NBT_SPP_REREG_S=1 full
check "announced again until the phone asks" '[ $rc = 0 ] && same && [ "$(grep -c "^BSS_GAP_SppUuidRegister" "$t/calls")" -ge 3 ] && grep -q "accepting" "$t/log"'
FAKE_STALE=1 full
check "a service left from a killed run" '[ $rc = 0 ] && grep -q "accepting" "$t/log"'
FAKE_AGAIN=11000 full 'for i in $(seq 250); do [ "$(grep -c "): BSS_USPP_OK" "$t/log")" -ge 2 ] && break; sleep 0.1; done'
check "the link ends, the phone asks again: accepted again" '[ $rc = 0 ] && same && [ "$(grep -c "): BSS_USPP_OK" "$t/log")" -ge 2 ] && grep -q "never appeared; new in /dev since the start: none" "$t/log"'
check "the ended link is closed on our side too, with its number" 'grep -q "closed on our side too: RESP" "$t/log" && grep -q "^BSS_USPP_Disconnect handle=3" "$t/calls"'
FAKE_STUCK=1 FAKE_AGAIN=60000 full 'for i in $(seq 250); do [ "$(grep -c "): BSS_USPP_OK" "$t/log")" -ge 2 ] && break; sleep 0.1; done'
check "refused after a link that ended: announced anew, once, and the phone is taken" '[ $rc = 0 ] && same && [ "$(grep -c "): BSS_USPP_OK" "$t/log")" -ge 2 ] && [ "$(grep -c "the service is announced anew" "$t/log")" = 1 ]'
check "the car's whole answer in the log, without the phone's address" 'grep -q "whole answer: RESP.*BSS_USPP_ERROR_DEFAULT" "$t/log" && ! grep "whole answer" "$t/log" | grep -q "00:11:22:33:44:55"'
rm -f "$t/calls"*; FAKE_SILENT=BSS_USPP_Connect "$t/app" --id4-bt run > "$t/log" 2>&1 & p=$!
for i in $(seq 50); do grep -q "^BSS_USPP_Connect" "$t/calls" 2>/dev/null && break; sleep 0.1; done
sleep 1; kill -TERM $p; s=$(date +%s); wait $p; rc=$?; s=$(( $(date +%s) - s ))
check "stopped while the car does not answer the accept: ends within 10 s, car as before" '[ $rc = 0 ] && [ $s -le 10 ] && same'
rm -f "$t/calls"*; FAKE_SILENT=BSS_USPP_Connect FAKE_GAP=1 "$t/app" --id4-bt run > "$t/log" 2>&1 & p=$!
for i in $(seq 600); do grep -q "): BSS_GAP_ERROR_NONE" "$t/log" && break; sleep 0.1; done
kill -TERM $p; wait $p; rc=$?
check "no answer to the accept: logged, and it goes on" '[ $rc = 0 ] && same && grep -q "(direct, .*): no reply" "$t/log" && grep -q "(gap, .*): BSS_GAP_ERROR_NONE" "$t/log"'

# the car says yes only after our wait for it: the link is known all the same, and closed at the end
rm -f "$t/calls"*; NBT_SPP_REREG_S=1 FAKE_SLOW=BSS_USPP_Connect FAKE_SLOW_MS=6500 "$t/app" --id4-bt run > "$t/log" 2>&1 & p=$!
for i in $(seq 120); do grep -q "late answer" "$t/log" && break; sleep 0.1; done; sleep 3
check "a late yes: taken, the service stays announced" 'grep -q "(direct, .*): no reply" "$t/log" && grep -q "late answer: RESP.*BSS_USPP_OK" "$t/log" && [ "$(grep -c "SppUuidRegister" "$t/calls")" = 1 ] && ! grep -q "00:11:22:33:44:55" "$t/log"'
kill -TERM $p; wait $p; rc=$?
check "a late yes: the link closed at the end" '[ $rc = 0 ] && same && grep -q "^BSS_USPP_Disconnect handle=3" "$t/calls"'
rm -f "$t/calls"*; FAKE_SSID="Tom's BMW" timeout 20 "$t/app" --id4-bt run > "$t/log" 2>&1; rc=$?
check "a name of the car's own hotspot that could not be put back: nothing changed" '[ $rc = 1 ] && ! grep -q -E "_set|SppUuid" "$t/calls" && grep -q "with an apostrophe" "$t/log"'

for m in NWS_IEEE80211_setSSID NWS_IEEE80211_setEncryptionMode NWS_IEEE80211_setKeylist NWS_IEEE80211_setRF NWS_DHCP_setMode BSS_GAP_RegisterEvents BSS_GAP_SppUuidRegister; do
    rm -f "$t/calls"* "$t"/nbt-aad-id4-ap.*
    FAKE_FAIL=$m timeout 20 "$t/app" --id4-bt run > "$t/log" 2>&1; rc=$?
    check "$m fails: ends by itself with an error" '[ $rc = 1 ]'
    check "$m fails: not offered to the phone" '[ ! -e "$t/nbt-aad-id4-ap.cfg" ]'
done
rm -f "$t/calls"* "$t"/nbt-aad-id4-ap.*
FAKE_FAIL=NWS_IEEE80211_getEncryptionMode timeout 20 "$t/app" --id4-bt run > "$t/log" 2>&1
check "unknown answers: nothing changed" '! grep -q -E "_set|SppUuid" "$t/calls"'

# killed, then restore
rm -f "$t/calls"* "$t"/nbt-aad-id4-ap.*; "$t/app" --id4-bt run > "$t/log" 2>&1 & p=$!
for i in $(seq 50); do grep -q accepting "$t/log" && break; sleep 0.1; done
kill -KILL $p; wait $p 2>/dev/null
check "the copy survives a kill" '[ -e "$t/nbt-aad-id4-ap.bak" ]'
rm -f "$t/calls"*; "$t/app" --id4-bt restore > "$t/log" 2>&1; rc=$?
check "restore" '[ $rc = 0 ] && [ ! -e "$t/nbt-aad-id4-ap.bak" ] && grep -q "setSSID ssid=.Marvell Micro AP" "$t/calls" && grep -q "rf_on=0" "$t/calls"'
# a copy cut off by a power failure (until 1.7.6): dropped once the hotspot is off for certain, or it would stop every later start
head -c 20 > "$t/nbt-aad-id4-ap.bak" <<< "$(printf 'ssid=\047Marvell Micro AP\047\nchannel=6\n')"
FAKE_FAIL=NWS_IEEE80211_setRF "$t/app" --id4-bt restore > "$t/log" 2>&1; rc=$?
check "damaged copy, the hotspot not off: kept" '[ $rc != 0 ] && [ -e "$t/nbt-aad-id4-ap.bak" ]'
FAKE_SILENT=NWS_IEEE80211_setRF "$t/app" --id4-bt restore > "$t/log" 2>&1; rc=$?
check "damaged copy, the car does not answer: kept" '[ $rc != 0 ] && [ -e "$t/nbt-aad-id4-ap.bak" ]'
rm -f "$t/calls"*; "$t/app" --id4-bt restore > "$t/log" 2>&1; rc=$?
check "damaged copy: the hotspot off, the copy dropped" '[ $rc = 0 ] && [ ! -e "$t/nbt-aad-id4-ap.bak" ] && grep -q "rf_on=0" "$t/calls" && ! grep -q "setSSID" "$t/calls"'

# the car refuses to take the service anew: the hotspot, which a phone may be using, stays on and it is tried again
rm -f "$t/calls"* "$t"/nbt-aad-id4-ap.*
FAKE_DEAF=99 NBT_SPP_REREG_S=2 "$t/app" --id4-bt run > "$t/log" 2>&1 & p=$!
until_log "Id4Bt. ready"; touch "$t/calls.refuses"; until_log "the car refused the service"; sleep 1
check "refused anew: the hotspot stays on" 'grep -q "the car refused the service" "$t/log" && kill -0 $p && grep -q "rf_on=1" "$t/calls.state"'
rm "$t/calls.refuses"; for i in $(seq 150); do grep -q "service=1" "$t/calls.state" && break; sleep 0.1; done
check "and it is announced again" 'grep -q "service=1" "$t/calls.state" && ! grep -q "rf_on=0" "$t/calls"'
kill -TERM $p; wait $p; rc=$?; check "ends with the car as before" '[ $rc = 0 ] && same && [ ! -e "$t/nbt-aad-id4-ap.bak.new" ]'

# the car's router ends the connection: no busy loop, a new connection, everything registered again, the hotspot on all the time
rm -f "$t/calls"*; "$t/app" --id4-bt run > "$t/log" 2>&1 & p=$!
until_log "): BSS_USPP_OK"; touch "$t/calls.closed" "$t/calls.dies"; sleep 1
ticks() { awk '{print $14+$15}' /proc/$1/stat; }
a=$(ticks $p); sleep 3; b=$(ticks $p)
check "connection lost: hardly any processor time ($((b-a)) ticks in 3 s)" '[ $((b-a)) -lt 30 ] && kill -0 $p'
n=$(grep -c "^BSS_GAP_RegisterEvents" "$t/calls"); rm "$t/calls.closed"; until_log "connection: connected again"
for i in $(seq 100); do [ "$(grep -c "): BSS_USPP_OK" "$t/log")" = 2 ] && break; sleep 0.1; done
check "connected again: registered anew, the phone is taken" '[ "$(grep -c "^BSS_GAP_RegisterEvents" "$t/calls")" -gt $n ] && [ "$(grep -c "): BSS_USPP_OK" "$t/log")" = 2 ]'
check "the hotspot was on all the time" '! grep -q "rf_on=0" "$t/calls"'
touch "$t/calls.dies"; sleep 1; kill -TERM $p; wait $p; rc=$?
check "stopped while the connection is gone: the car as before" '[ $rc = 0 ] && same'
# the ignition off while the head unit stays on: the car forgets the service and the events, and does not take back what it does not know
rm -f "$t/calls"*
FAKE_DEAF=2 NBT_SPP_REREG_S=2 "$t/app" --id4-bt run > "$t/log" 2>&1 & p=$!
until_log "Id4Bt. ready"; touch "$t/calls.forgets"; until_log "): BSS_USPP_OK"
check "forgotten by the car: announced again, and the phone is taken" 'grep -q "had forgotten the service: announced again" "$t/log" && grep -q "): BSS_USPP_OK" "$t/log" && [ "$(grep -c "^BSS_GAP_RegisterEvents" "$t/calls")" = 6 ]'
kill -TERM $p; wait $p; rc=$?; check "... and ends with the car as before" '[ $rc = 0 ] && same'
# the car does not take it back, but still has it: nothing changes, and the next round works
rm -f "$t/calls"*
FAKE_DEAF=99 NBT_SPP_REREG_S=1 "$t/app" --id4-bt run > "$t/log" 2>&1 & p=$!
until_log "Id4Bt. ready"; touch "$t/calls.keeps"; until_log "SppUuidDeregister.*ERROR_DEFAULT"; sleep 1.5
check "not taken back, still there: left as it is" 'grep -q "service=1" "$t/calls.state" && ! grep -q "forgotten\|refused the service" "$t/log" && [ "$(grep -c "^BSS_GAP_RegisterEvents" "$t/calls")" = 3 ]'
rm "$t/calls.keeps"; until_log "SppUuidDeregister.*ERROR_NONE"; sleep 0.5; check "... and made new later" 'grep -q "service=1" "$t/calls.state"'
kill -TERM $p; wait $p; rc=$?; check "... and ends with the car as before" '[ $rc = 0 ] && same'

# Android Auto switched off after the car forgot it: announced once to be taken back, not asked about again and again
rm -f "$t/calls"*; touch "$t/aa-on"
FAKE_DEAF=99 NBT_SPP_REREG_S=60 NBT_ID4_AA_FLAG=$t/aa-on "$t/app" --id4-bt run > "$t/log" 2>&1 & p=$!
until_log "Id4Bt. ready"; : > "$t/calls"; touch "$t/calls.forgets"; rm "$t/aa-on"; until_log "switched off: not announced"; sleep 2
check "forgotten, then switched off: settled at once" '[ "$(grep -c "switched off" "$t/log")" = 1 ] && [ "$(grep -c "SppUuid" "$t/calls")" = 3 ] && grep -q "service=0" "$t/calls.state"'
touch "$t/aa-on"; until_log "switched on: announced"; check "... and on again" 'grep -q "switched on: announced" "$t/log"'
touch "$t/calls.keeps" "$t/calls.refuses"; rm "$t/aa-on"; until_log "did NOT take"; sleep 4
check "a car that refuses it all: asked every 10 s, not each second" '[ "$(grep -c "did NOT take" "$t/log")" = 1 ]'
rm "$t/calls.keeps" "$t/calls.refuses"; kill -TERM $p; wait $p; rc=$?; check "... and ends with the car as before" '[ $rc = 0 ] && same'
# the same for CarPlay: the iPhone's link is gone, and the calls do not work until both are announced anew
rm -f "$t/calls"* "$t/nbtcp0"
printf '[WiFi]\nSSID=Direct-BMW 12345\nPassphrase=abcdefgh12345678\nSecurityType=WPA2\n' > "$t/nbt-aad-id4-ap.cfg"
FAKE_IPHONE=i FAKE_NODE=$t/nbtcp0 "$t/cpapp" --id4-bt carplay > "$t/log" 2>&1 & p=$!
until_log "took our call"; ev=$(grep -c "RegisterEvents" "$t/calls"); touch "$t/calls.forgets"; mv "$t/nbtcp0" "$t/node.was"
for i in $(seq 450); do [ "$(grep -c "took our call" "$t/log")" = 2 ] && break; sleep 0.1; done
check "CarPlay forgotten by the car: announced anew after two calls, and the iPhone takes the third" '[ "$(grep -c "took our call" "$t/log")" = 2 ] && [ "$(grep -c "did not work" "$t/log")" = 2 ] && [ "$(grep -c "announced anew (the car had forgotten it)" "$t/log")" = 1 ] && [ "$(grep -c "RegisterEvents" "$t/calls")" -gt $ev ]'; ev=$(grep -c "RegisterEvents" "$t/calls")
# two starts in a row that come to nothing
for k in 1 2; do n=$(grep -c "took our call" "$t/log"); sleep 1; touch "$t/nbt-carplay-relink"; for i in $(seq 200); do [ "$(grep -c "took our call" "$t/log")" -gt $n ] && break; sleep 0.1; done; done
check "CarPlay did not start twice: announced anew once more" '[ "$(grep -c "it did not start twice: CarPlay is announced anew$" "$t/log")" = 1 ] && [ "$(grep -c "RegisterEvents" "$t/calls")" = $ev ] && [ "$(grep -c "took our call" "$t/log")" = 4 ]'
# the car takes the service neither back nor anew, but still has it: it stays, nothing is registered twice, and it is not asked about every 10 s
touch "$t/calls.cpkeeps"
for k in 1 2; do n=$(grep -c "took our call" "$t/log"); sleep 1; touch "$t/nbt-carplay-relink"; for i in $(seq 200); do [ "$(grep -c "took our call" "$t/log")" -gt $n ] && break; sleep 0.1; done; done
n=$(grep -c "SppUuid" "$t/calls"); sleep 12
check "CarPlay neither taken back nor anew: left as it is" '[ "$(grep -c "neither back nor anew" "$t/log")" = 1 ] && [ "$(grep -c "RegisterEvents" "$t/calls")" = $ev ] && [ "$(grep -c "took our call" "$t/log")" = 6 ] && [ "$(grep -c "SppUuid" "$t/calls")" = $n ]'
rm "$t/calls.cpkeeps"
kill -TERM $p; wait $p; check "... and ends" '[ $? = 0 ] && [ ! -e "$t/nbt-aad-id4-cp.cfg" ]'
rm -f "$t/calls"* "$t/nbtcp0" "$t/node.was" "$t/nbt-aad-id4-ap.cfg"

[ $fails = 0 ] && echo "test_id4_bt_run: OK" || { echo "test_id4_bt_run: $fails FAILED"; tail -20 "$t/log"; exit 1; }
