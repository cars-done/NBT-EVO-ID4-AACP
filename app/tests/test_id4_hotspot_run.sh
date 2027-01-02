#!/bin/bash
# SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
# Copyright (c) 2027 Kordoff @ Cars Done
# Host test: the car's hotspot goes off while `--id4-bt run` is running (HotspotWatch), against fake_sac.cpp. Each case has a folder of its
# own, and they run side by side.
me=$(realpath "$0"); cd "$(dirname "$0")/.." || exit 1
if [ $# = 0 ]; then
    d=$(mktemp -d); trap 'rm -rf "$d"' EXIT; bad=0; all="again reset refuse thrice nobody own renamed never silent"
    for c in $all; do bash "$me" $c > "$d/$c" 2>&1 & echo $! > "$d/$c.pid"; done
    for c in $all; do wait "$(cat "$d/$c.pid")" || bad=1; cat "$d/$c"; done
    [ $bad = 0 ] && echo "test_id4_hotspot_run: OK"; exit $bad
fi
t=$(mktemp -d); trap 'rm -rf "$t"' EXIT
: "${CXX:=g++}"
f="-std=gnu++0x -Wall -DNBT_HOST_TEST -DNBT_HOTSPOT_STAY_S=4 -Isrc -Iinclude -DNBT_ID4_RAM=\"$t\""
$CXX $f -o "$t/app" tests/test_id4_bt.cpp src/id4_bt.cpp src/wireless_setup.cpp src/gcf_client.cpp -ldl -lpthread || exit 1
$CXX $f -shared -fPIC -o "$t/libsac.so" tests/fake_sac.cpp src/gcf_client.cpp -ldl -lpthread || exit 1
echo | $CXX -shared -fPIC -x c++ - -o "$t/libtools_common.so" || exit 1
export LD_LIBRARY_PATH=$t FAKE_LOG=$t/calls FAKE_IPHONE=i NBT_HOTSPOT_CHECK_S=1 NBT_ID4_AA_FLAG=$t/aa-on
fails=0
check() { if eval "$2"; then :; else echo "FAIL: $1"; fails=$((fails+1)); fi; }
until_log() { for i in $(seq 100); do [ "$(grep -c "$1" "$t/log")" -ge ${2:-1} ] && return 0; sleep 0.1; done; return 1; }
count() { grep -c "$1" "$t/calls"; }
state() { grep -q "$1" "$t/calls.state"; }
back=$t/nbt-aad-id4-hotspot.back
begin() { "$t/app" --id4-bt run > "$t/log" 2>&1 & p=$!; until_log "Id4Bt. ready" || check "ready" false; : > "$t/calls"; }
end() {
    kill -TERM $p; wait $p; rc=$?
    check "ends with the car as before" '[ $rc = 0 ] && state "^broadcast_on=1 channel=6 dhcp=2 encryption=0 keylist= rf_on=0 ssid=.Marvell Micro AP. " && [ ! -e "$t/nbt-aad-id4-ap.bak" ] && [ ! -e "$back" ]'
}
ours='dhcp=0 encryption=5 keylist={ .*[A-Za-z0-9].* } rf_on=1 ssid=.Direct-BMW '

case $1 in
again)      # off with our settings still there: on again, and the others are told
    begin; sleep 2.5
    check "on: only asked, nothing in the log" '[ $(count "_getRF") -ge 2 ] && [ $(count "_set") = 0 ] && ! grep -q "is on again\|gone off" "$t/log" && [ ! -e "$back" ]'
    touch "$t/calls.rfoff"; until_log "is on again, try 1"
    check "off: on again with our name and password" 'grep -q "has gone off" "$t/log" && state "$ours"'
    check "only the radio was touched, after a look at the settings" '[ $(count "_set") = 1 ] && [ $(count "setRF rf_on=1") = 1 ] && [ "$(grep -n _getKeylist "$t/calls" | head -1 | cut -d: -f1)" -lt "$(grep -n setRF "$t/calls" | cut -d: -f1)" ]'
    check "the others are told" '[ -s "$back" ] && [ "$(stat -c %a "$back")" = 600 ]'; a=$(cat "$back")
    check "the password is not in the log" '! grep -qF "$(sed -n "s/^Passphrase=//p" "$t/nbt-aad-id4-ap.cfg")" "$t/log"'
    sleep 5.5; touch "$t/calls.rfoff"; until_log "is on again, try 1" 2
    check "off again after it has stayed on: counted from the start, and told with another text" '[ "$(grep -c "is on again, try 1" "$t/log")" = 2 ] && [ "$(cat "$back")" != "$a" ]' ;;
reset)      # the car has its own settings again: never on the air with those
    begin; touch "$t/calls.reset" "$t/calls.rfoff"; until_log "is on again, try 1"
    check "our settings first, then the radio" 'grep -q "has dropped our name" "$t/log" && state "$ours" && [ "$(grep -n setKeylist "$t/calls" | cut -d: -f1)" -lt "$(grep -n "setRF" "$t/calls" | cut -d: -f1)" ]' ;;
refuse)     # the car does not take the security: the radio stays off
    begin; touch "$t/calls.ignores" "$t/calls.reset" "$t/calls.rfoff"; until_log "stays off: it went off three"
    check "WPA2 not taken: never on the air" '[ "$(grep -c "could NOT be switched on again" "$t/log")" = 3 ] && [ $(count "setRF") = 0 ] && state "rf_on=0" && [ ! -e "$back" ]'; rm "$t/calls.ignores" ;;
thrice)     # goes off again and again: left alone after three times, until it is on by itself
    begin; for i in 1 2 3; do touch "$t/calls.rfoff"; until_log "is on again, try $i"; done
    touch "$t/calls.rfoff"; until_log "three times in a row"; sleep 2.5
    check "left off after three times, said once" '[ $(count "setRF rf_on=1") = 3 ] && state "rf_on=0" && [ "$(grep -c "stays off" "$t/log")" = 1 ]'
    touch "$t/calls.rfon"; until_log "not by us"; sleep 5.5; touch "$t/calls.rfoff"; until_log "is on again, try 1" 2
    check "on by itself and stayed: looked after again" '[ $(count "setRF rf_on=1") = 4 ]' ;;
nobody)     # no phone on the car's Bluetooth, as in a car that is being switched off: not ours to switch on
    touch "$t/calls.away"; begin; touch "$t/calls.rfoff"; until_log "stays off: no phone"; sleep 2.5
    check "no phone: left off, said once" '[ $(count "setRF") = 0 ] && [ "$(grep -c "stays off" "$t/log")" = 1 ]'
    rm "$t/calls.away"; until_log "is on again, try 1"; check "a phone is there: on again" 'state "$ours"' ;;
own)        # the car switches it on again itself
    printf 'connected 1 0 00001 carplay\n' > "$t/nbt-aad-state"; NBT_HOTSPOT_CHECK_S=2; begin
    touch "$t/calls.rfoff"; until_log "has gone off"; touch "$t/calls.rfon"; until_log "not by us"; sleep 2.5
    check "a CarPlay session still counts: nobody is told yet" '[ $(count "setRF") = 0 ] && [ ! -e "$back" ]'
    printf 'waiting 1 0 00002\n' > "$t/nbt-aad-state"; for i in $(seq 40); do [ -e "$back" ] && break; sleep 0.1; done
    check "it has ended: told" '[ -s "$back" ]' ;;
renamed)    # on, but not with our name: only a line in the log
    begin; touch "$t/calls.reset" "$t/calls.rfoff" "$t/calls.rfon"; until_log "has another name"; sleep 1
    check "another name: said, nothing done" 'grep -q "has another name" "$t/log" && [ $(count "_set") = 0 ]' ;;
never)      # NBT_HOTSPOT_CHECK_S=0
    NBT_HOTSPOT_CHECK_S=0; begin; touch "$t/calls.rfoff"; sleep 3
    check "switched off: never asked" '[ $(count "_getRF") = 0 ] && [ $(count "_set") = 0 ]' ;;
silent)     # no answer says nothing
    begin; touch "$t/calls.mute"; sleep 6
    check "no answer: nothing done" '[ $(count "_getRF") -ge 1 ] && [ $(count "_set") = 0 ] && ! grep -q "gone off" "$t/log"'; rm "$t/calls.mute" ;;
esac
end
[ $fails = 0 ] && echo "$1: OK" || { echo "$1: $fails FAILED"; tail -25 "$t/log"; exit 1; }
