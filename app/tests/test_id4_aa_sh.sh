#!/bin/bash
# SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
# Required Notice: Copyright (c) 2026 nanaisu - NBT-AAD (https://github.com/Sq00ky/Supra-iDrive6-Android-Auto)
# Host test: tools/id4_test/aa.sh start bt / stop with stand-in programs: Android Auto and CarPlay are switched on
# and off alone, share the hotspot and nbt-aad, and neither disturbs the other, also when one fails.
# Without PART: all three at the same time, each with a folder of its own. PART: both (the two entries), stick (over a USB Wi-Fi
# stick), start (with the car, failures, the restart guard) or watch (nbt-aad ends by itself or hangs, the hotspot's settings are not back).
me=$(realpath "$0"); cd "$(dirname "$0")/.." || exit 1
if [ $# = 0 ]; then
    l=$(mktemp -d); bad=0
    for p in both stick start watch; do bash "$me" $p > "$l/$p" 2>&1 & echo $! > "$l/$p.pid"; done
    for p in both stick start watch; do wait "$(cat "$l/$p.pid")" || bad=1; cat "$l/$p"; done
    rm -rf "$l"; [ $bad = 0 ] && echo "test_id4_aa_sh: OK"; exit $bad
fi
t=$(mktemp -d); trap 'pkill -f "$t/" 2>/dev/null; rm -rf "$t"' EXIT
mkdir "$t/ram" "$t/plug" "$t/bin"
sed -e "s#^D=/dev/shmem#D=$t/ram#" -e "s#^PATH=/bin#PATH=$t/bin:/bin#" -e "s#^LD_LIBRARY_PATH=.*#LD_LIBRARY_PATH=#" tools/id4_test/aa.sh > "$t/plug/aa.sh"
printf '#!/bin/sh\n[ "$1" = -p ] && tr "\\0" " " < /proc/$2/cmdline && echo\nexit 0\n' > "$t/bin/pidin"
cat > "$t/plug/nbt-aad-id4" <<X
#!/bin/bash
w=\${2:-main}; [ "\$1" = --id4-cluster ] && w=cluster
[ "\$1" = --idrive-places ] && { echo "iDrive: looked"; exit 0; }
if [ "\$1" = --keep-logs ]; then
    echo "\$2" > $t/logs-to; echo x >> $t/logs-n
    trap 'echo "stop logs" >> $t/logs-end; exit 0' TERM
    while :; do sleep 0.1; done
fi
[ \$w = restore ] && { echo "start restore" >> $t/order; [ -e $t/deaf ] && exit 1; rm -f $t/plug/ap.bak; exit 0; }
if [ \$w = ask ]; then     # the car's answers: at once, or as the file $t/car says: late (from the 3rd time on), hotspot, silent,
                           # loading (the name of its hotspot: empty, another one, then its own), chip (the Wi-Fi chip's name 4 times)
    echo "ask" >> $t/asked; how=\$(cat $t/car 2>/dev/null); rf=0; ssid="My BMW"
    [ "\$how" = loading ] && case \$(grep -c . $t/asked) in 1|2) ssid= ;; 3) ssid="Micro AP" ;; esac
    [ "\$how" = chip ] && [ \$(grep -c . $t/asked) -le 4 ] && ssid="Marvell Micro AP"
    [ "\$how" = silent ] && exec -a $t/nbt-aad-id4-ask sleep 30
    [ "\$how" = late ] && [ \$(grep -c . $t/asked) -lt 3 ] && { echo "[Id4Bt] cannot talk to the car's connection services: x"; exit 1; }
    [ "\$how" = hotspot ] && rf=1
    echo "[Id4Bt] [    1.000] BSS_GAP_LocalNameGet: RESP me:1 BSS_GAP_LocalNameGet name='BMW 12345' error=BSS_GAP_ERROR_NONE;"
    echo "[Id4Bt] [    1.100] NWS_IEEE80211_getRF: RESP me:2 NWS_IEEE80211_getRF interface='uap0' rf_on=\$rf result=0;"
    echo "[Id4Bt] [    1.\$((200+\$(grep -c . $t/asked)))] NWS_IEEE80211_getSSID: RESP me:\$(grep -c . $t/asked) NWS_IEEE80211_getSSID interface='uap0' ssid='\$ssid' result=0;"
    exit 0
fi
echo "start \$w carplay=\$NBT_CARPLAY" >> $t/order
echo "\$NBT_AA_SWITCH" > $t/switch-\$w
echo "\$NBT_KEY_MAP" > $t/keys-\$w
echo "\$NBT_DRIVER_SIDE \$NBT_VEHICLE \$NBT_VID_DPI" > $t/looks-\$w; echo "\$NBT_MINI" > $t/mini-\$w; echo "\$NBT_CAR_GPS \$NBT_CAR_SPEED" > $t/car-\$w
echo "\$NBT_STEP_FILE" > $t/step-\$w
echo "\$NBT_WIRELESS \$NBT_USB \$NBT_AA_STICK \$NBT_AP_IP \$NBT_AA_PORT \${NBT_AP_CFG##*/} \$NBT_ID4_HOTSPOT \$NBT_ID4_CP_STICK" > $t/way-\$w
trap 'echo "stop \$w" >> $t/order; [ \$w = main ] && [ -e $t/ram/nbt-aad-id4.announced ] && touch $t/early; exit 0' TERM
[ \$w = run ] && [ -e $t/early-fails ] && { rm $t/early-fails; exit 1; }
if [ \$w = run ]; then     # the car's own name first, then ours read back
    for i in "My BMW" "Direct-BMW *****"; do echo "[Id4Bt] [    2.000] NWS_IEEE80211_getSSID: RESP me:2 NWS_IEEE80211_getSSID interface='uap0' ssid='\$i' result=0;"; done
    echo "[Id4Bt] ready"
fi
was=
while :; do
    sleep 0.1
    [ \$w = run ] || continue
    now=; [ -e $t/ram/nbt-aad-id4.announce ] && now=1
    [ "\$now" = "\$was" ] && continue
    was=\$now; sleep 0.7       # the car takes its time
    if [ -n "\$now" ]; then touch $t/ram/nbt-aad-id4.announced; echo "[Id4Bt] [  1.0] Android Auto switched on: announced"
    else rm -f $t/ram/nbt-aad-id4.announced; echo "[Id4Bt] [  2.0] Android Auto switched off: not announced any more"; fi
done
X
cat > "$t/plug/nbt-carplay" <<X
#!/bin/bash
echo "start nbt-carplay \$*" >> $t/order
echo "\$NBT_DRIVER_SIDE \$PWD" > $t/looks-cp; echo "\$NBT_CALLS" > $t/calls-cp; echo "\$NBT_MINI" > $t/mini-cp; echo "\$NBT_CAR_GPS \$NBT_CAR_SPEED" > $t/car-cp
[ "\$1" = --address-off ] && exit 0
[ -f $t/crash ] && exit 1
trap 'echo "stop nbt-carplay" >> $t/order; exit 0' TERM
while :; do sleep 0.1; done
X
cat > "$t/wifi-program" <<X
#!/bin/bash
echo "start nbt-wifi \$*" >> $t/order
trap 'echo "stop nbt-wifi" >> $t/order; exit 0' TERM
while :; do sleep 0.1; [ -e $t/wifi-ends ] && { rm $t/wifi-ends; echo "end nbt-wifi" >> $t/order; exit 1; }; done
X
chmod 755 "$t/bin/pidin" "$t/plug/"* "$t/wifi-program"
fails=0
check() { if eval "$2"; then :; else echo "FAIL: $1"; cat "$t/order" "$t/out"; fails=$((fails+1)); fi; }
aa() { sh "$t/plug/aa.sh" "$@" > "$t/out" 2>&1; rc=$?; }

phone() { printf '%-11.11s %10d 0 0 0 0 %s\n' "$1" 1 "$2" > "$t/ram/nbt-aad-state"; }   # nbt-aad's record
n() { grep -c "^$1\$" "$t/order"; }
up() { sh "$t/plug/aa.sh" status 2>/dev/null | grep -q -- "$1"; }
MAIN='nbt-aad-id4 $'; HOT='--id4-bt run'; CPB='--id4-bt carplay'; CP='/nbt-carplay'
announced() { [ -e "$t/ram/nbt-aad-id4.announce" ]; }

conn="$t/NbtCarPlay4/connection"

if [ $1 = both ]; then
# Android Auto alone
aa start bt
check "Android Auto alone" '[ $rc = 0 ] && up "$MAIN" && up "$HOT" && announced && ! up "$CP" && ! up "$CPB" && grep -q "^start main carplay=1" "$t/order"'
check "the TEL button is the phone app's" '[ "$(cat "$t/keys-main")" = 65540 ]'
check "nothing chosen on the Settings page" '[ "$(cat "$t/looks-main")" = "left bmw " ] && [ "$(cat "$t/mini-main")" = 0 ]'
LOGS='--keep-logs'
check "the logs are kept in the folder logs, by one program" 'up "$LOGS" && [ "$(cat "$t/logs-to")" = "$t/plug/logs" ] && [ $(wc -l < "$t/logs-n") = 1 ]'
aa idrive-places; check "the search for the buttons' places, nothing else touched" '[ $rc = 0 ] && [ "$(cat "$t/out")" = "iDrive: looked" ] && up "$MAIN" && [ $(n "stop.*") = 0 ]'
aa start bt; check "twice: refused" '[ $rc = 1 ] && grep -q "already running" "$t/out"'
# CarPlay comes and goes next to it: nothing of Android Auto is touched
phone connected aa
aa cp-start
check "CarPlay added" '[ $rc = 0 ] && up "$CP" && up "$CPB" && [ $(n "stop.*") = 0 ] && grep -q -- "start nbt-carplay --cfg $t/ram/nbt-aad-id4-cp.cfg --state $t/plug/carplay-state --nav $t/ram/nbt-carplay-nav.state --sound\$" "$t/order"'
echo secret > "$t/ram/nbt-aad-id4-cp.cfg"
aa cp-stop
check "CarPlay away, Android Auto untouched" '[ $rc = 0 ] && ! up "$CP" && ! up "$CPB" && up "$MAIN" && up "$HOT" && announced && [ $(n "stop main") = 0 ] && [ $(n "stop run") = 0 ] && [ ! -e "$t/ram/nbt-aad-id4-cp.cfg" ]'
aa cp-start; phone idle -; rm "$t/order"
# Android Auto off while CarPlay is on: the hotspot stays, the service goes
aa stop
check "Android Auto off, CarPlay goes on" '[ $rc = 0 ] && up "$CP" && up "$MAIN" && up "$HOT" && ! announced && [ ! -e "$t/order" ]'
aa start bt; check "and on again without a restart" '[ $rc = 0 ] && announced && [ ! -e "$t/order" ]'
touch "$t/order"; phone connected aa
sleep 1.5; rm -f "$t/early"
aa stop; check "the service is gone before the phone is let go" '[ ! -e "$t/early" ] && [ "$(cat "$t/switch-main")" = "$t/ram/nbt-aad-id4.aa-on" ]'
check "off with its phone connected: nbt-aad started afresh, hotspot and CarPlay stay" '[ $rc = 0 ] && [ $(n "stop main") = 1 ] && up "$MAIN" && [ $(n "stop run") = 0 ] && up "$CP" && ! announced'
phone idle -; rm -f "$t/ram/nbt-aad-id4.announced"
echo right > "$t/plug/driver.right"; echo mini > "$t/plug/car.brand"; echo large > "$t/plug/picture.size"; echo on > "$t/plug/mini-screen.on"; echo off > "$t/plug/car-position.off"
aa restart; check "Android Auto's Restart leaves CarPlay" '[ $rc = 0 ] && up "$CP" && announced && [ $(n "stop nbt-carplay") = 0 ] && [ $(n "stop run") = 0 ]'
check "the Settings page's choices, after Restart" '[ "$(cat "$t/looks-main")" = "right mini 150" ] && [ "$(cat "$t/mini-main")" = 1 ] && [ "$(cat "$t/car-main")" = "0 0" ]'
echo rr > "$t/plug/car.brand"; echo NBT_VID_DPI=145 > "$t/plug/settings"
check "the calls in the car are off by default" '[ "$(cat "$t/calls-cp")" = 0 ]'; touch "$t/plug/carplay-calls.on"
aa cp-restart; check "the calls in the car, after CarPlay's Restart" '[ "$(cat "$t/calls-cp")" = 1 ]'; rm "$t/plug/carplay-calls.on"
check "the MINI's screen, for CarPlay too" '[ "$(cat "$t/mini-cp")" = 1 ]'; rm "$t/plug/mini-screen.on"
check "no position and speed of the car, for CarPlay too" '[ "$(cat "$t/car-cp")" = "0 0" ]'; rm "$t/plug/car-position.off"
check "CarPlay's Restart leaves Android Auto" '[ $rc = 0 ] && up "$CP" && announced && [ $(n "stop nbt-carplay") = 1 ] && [ $(n "stop main") = 2 ]'
check "CarPlay: the driver's side, and the folder with car.brand" '[ "$(cat "$t/looks-cp")" = "right $t/plug" ]'
rm "$t/plug/driver.right" "$t/plug/car.brand" "$t/plug/settings"
for x in "smallest 110" "small 120" "medium 130"; do
    echo ${x% *} > "$t/plug/picture.size"; aa restart; check "picture size ${x% *}" '[ $rc = 0 ] && [ "$(cat "$t/car-main")" = " " ] && [ "$(cat "$t/looks-main")" = "left bmw ${x#* }" ]'
done
check "the status line's file" '[ "$(cat "$t/step-main")" = "$t/ram/nbt-aad-step" ]'
rm "$t/plug/picture.size"
aa stop; rm "$t/order"; aa cp-stop
check "the last one off: all ends, CarPlay before the hotspot" '[ $rc = 0 ] && [ $(n "stop.*") = 5 ] && [ "$(grep -n "^stop carplay" "$t/order" | cut -d: -f1)" -lt "$(grep -n "^stop run" "$t/order" | cut -d: -f1)" ] && ! up "$MAIN" && ! up "$HOT"'
check "the logs are kept until then, still by the same program" '! up "$LOGS" && [ $(wc -l < "$t/logs-end") = 1 ] && [ $(wc -l < "$t/logs-n") = 1 ]'
touch "$t/plug/logs.off"; aa start bt; check "logs.off" 'up "$MAIN" && ! up "$LOGS"'; aa stop; rm "$t/plug/logs.off"; touch "$t/order"
# CarPlay alone
rm "$t/order"; aa cp-start
check "CarPlay alone: hotspot on, Android Auto not announced" '[ $rc = 0 ] && up "$CP" && up "$HOT" && up "$MAIN" && ! announced'
# wired Android Auto next to it
echo wired > "$t/plug/connection"; aa start bt
check "wired Android Auto added: hotspot stays for CarPlay" '[ $rc = 0 ] && [ "$(cat "$t/ram/nbt-aad-id4.mode")" = usb ] && up "$HOT" && up "$CP" && ! announced && [ $(n "stop run") = 0 ]'
aa cp-stop; check "CarPlay off: no hotspot for wired Android Auto" '[ $rc = 0 ] && up "$MAIN" && ! up "$HOT" && ! up "$CP"'
# CarPlay by cable: one program, no Bluetooth part, and a hotspot only if Android Auto needs it
mkdir "$t/NbtCarPlay4"; echo wired > "$conn"; SND="--id4-bt sound"; touch "$t/NbtCarPlay4/sound-bluetooth"
rm "$t/order"; aa cp-start
check "both by cable: no hotspot at all" '[ $rc = 0 ] && grep -q "by cable" "$t/out" && up "$CP --usb" && up "$MAIN" && ! up "$CPB" && ! up "$HOT" && ! announced && grep -q -- "^start nbt-carplay --usb --state $t/plug/carplay-state --nav $t/ram/nbt-carplay-nav.state\$" "$t/order" && [ $(n "st.* main.*") = 0 ]'
aa cp-start; check "by cable, twice: refused" '[ $rc = 1 ] && grep -q "already running" "$t/out"'
aa stop; rm "$t/plug/connection"
check "wired Android Auto off: CarPlay by cable goes on" '[ $rc = 0 ] && up "$CP --usb" && up "$MAIN" && ! up "$HOT"'
aa cp-stop; check "the last one, by cable, off" '[ $rc = 0 ] && ! up "$CP" && ! up "$MAIN" && [ $(n "stop nbt-carplay") = 1 ]'
rm "$t/NbtCarPlay4/sound-bluetooth" "$t/order"; aa cp-start
check "by cable with CarPlay's own sound: the helper that closes the car's links" '[ $rc = 0 ] && grep -q -- "^start nbt-carplay --usb .*nav.state --sound\$" "$t/order" && up "$SND" && ! up "$CPB" && ! up "$HOT"'
aa cplog; check "its log is shown too" '[ $rc = 0 ]'
aa cp-stop; check "both end" '[ $rc = 0 ] && ! up "$CP" && ! up "$SND" && [ $(n "stop sound") = 1 ] && [ "$(grep -n "^stop nbt-carplay" "$t/order" | cut -d: -f1)" -lt "$(grep -n "^stop sound" "$t/order" | cut -d: -f1)" ]'
touch "$t/NbtCarPlay4/sound-bluetooth"
rm "$t/order"; aa cp-start; check "CarPlay by cable alone: no hotspot" '[ $rc = 0 ] && up "$CP --usb" && up "$MAIN" && ! up "$HOT" && ! announced'
aa start bt; check "wireless Android Auto next to it: the hotspot comes, CarPlay is left alone" '[ $rc = 0 ] && up "$HOT" && announced && up "$CP --usb" && ! up "$CPB" && [ $(n "stop.*") = 0 ]'
touch "$t/ram/nbt-carplay-trust"; rm "$conn"; touch "$t/ram/nbt-carplay-address"; aa cp-stop; aa cp-start
check "a killed run's second address is taken away" '[ "$(n "start nbt-carplay --address-off")" = 1 ] && [ ! -e "$t/ram/nbt-carplay-address" ]'
check "sound over Bluetooth" 'grep -q -- "^start nbt-carplay --cfg .*nav.state\$" "$t/order"'; rm "$t/NbtCarPlay4/sound-bluetooth"
check "back to wireless: its Bluetooth part, nothing of the cable left" '[ $rc = 0 ] && up "$CP --cfg" && up "$CPB" && ! up "$CP --usb" && [ ! -e "$t/ram/nbt-carplay-trust" ] && [ $(n "stop run") = 0 ]'
echo wired > "$conn"; aa start bt; check "the row changed: nothing happens before CarPlay's Restart" 'up "$CP --cfg" && up "$CPB"'
aa cp-restart; check "Restart: now by cable, the hotspot stays for Android Auto" '[ $rc = 0 ] && up "$CP --usb" && ! up "$CPB" && up "$HOT" && up "$MAIN" && [ $(n "stop main") = 0 ]'
aa stop; check "Android Auto off: no hotspot for CarPlay by cable" '[ $rc = 0 ] && ! up "$HOT" && up "$CP --usb"'
touch "$t/crash"; aa cp-restart; check "by cable it ends at once: all off" '[ $rc = 1 ] && ! up "$CP" && ! up "$MAIN"'; rm "$t/crash"
aa stop-all
fi
if [ $1 = stick ]; then
mkdir "$t/NbtCarPlay4"
# over a USB Wi-Fi stick: nbt-wifi runs while an entry needs it, and the hotspot only for one that needs that
WIFI='/nbt-wifi --dir'; way() { cat "$t/way-$1"; }; sconn="$t/plug/connection"
rm -f "$t/order"; touch "$t/order"; echo stick > "$sconn"; aa start bt
check "stick without its program: says so, nothing is left running" '[ $rc = 1 ] && grep -q "nbt-wifi is not in" "$t/out" && ! up "$MAIN" && ! up "$HOT"'
cp "$t/wifi-program" "$t/plug/nbt-wifi"; rm -f "$t/order"; aa start bt
check "Android Auto over the stick" '[ $rc = 0 ] && up "$WIFI $t/plug" && up "$HOT" && up "$MAIN" && [ "$(cat "$t/ram/nbt-aad-id4.announce")" = stick ] && [ "$(cat "$t/ram/nbt-aad-id4.mode")" = stick ]'
check "nbt-aad and the helper know it" '[ "$(way main)" = "1 0 1 192.168.105.1 8100 nbt-aad-id4-stick.cfg 0 " ] && [ "$(way run | cut -d" " -f7)" = 0 ]'
check "nbt-wifi first" '[ "$(grep -n "^start nbt-wifi" "$t/order" | cut -d: -f1)" -lt "$(grep -n "^start run" "$t/order" | cut -d: -f1)" ]'
echo stick > "$conn"; aa cp-start
check "CarPlay over the stick too: nothing starts again" '[ $rc = 0 ] && up "$CP --stick --cfg" && up "$CPB" && [ "$(way carplay | cut -d" " -f8)" = 1 ] && [ $(n "stop.*") = 0 ] && [ $(n "start nbt-wifi.*") = 1 ] && [ $(n "start run.*") = 1 ]'
touch "$t/wifi-ends"; sleep 5
check "nbt-wifi ended by itself: started again" '[ $(n "end nbt-wifi") = 1 ] && [ $(n "start nbt-wifi.*") = 2 ] && up "$WIFI"'
aa wifilog; check "its log" '[ $rc = 0 ]'
aa stop; check "Android Auto off: CarPlay and the stick go on" '[ $rc = 0 ] && up "$CP --stick" && up "$WIFI" && ! up "$HOT" && ! announced && [ $(n "stop nbt-wifi") = 0 ] && [ $(n "stop main") = 0 ]'
rm "$sconn"; aa start bt
check "Android Auto over the hotspot next to it" '[ $rc = 0 ] && up "$HOT" && [ "$(way run | cut -d" " -f7)" = 1 ] && [ "$(cat "$t/ram/nbt-aad-id4.announce")" = on ] && up "$CP --stick" && up "$WIFI" && [ $(n "stop nbt-carplay") = 0 ]'
rm "$t/order"; echo stick > "$sconn"; aa restart
check "back to the stick: the helper again, now without the hotspot" '[ $rc = 0 ] && [ $(n "stop run") = 1 ] && [ $(n "start run.*") = 1 ] && [ "$(way run | cut -d" " -f7)" = 0 ] && up "$CP --stick" && [ $(n "stop nbt-wifi") = 0 ]'
rm "$conn"; rm "$t/order"; aa cp-restart
check "CarPlay over the hotspot next to it" '[ $rc = 0 ] && up "$CP --cfg" && [ "$(way run | cut -d" " -f7)" = 1 ] && up "$WIFI" && [ "$(way carplay | cut -d" " -f8)" = 0 ] && [ "$(cat "$t/ram/nbt-aad-id4.announce")" = stick ]'
aa stop; check "the last one on the stick off: nbt-wifi ends" '[ $rc = 0 ] && ! up "$WIFI" && [ $(n "stop nbt-wifi") = 1 ] && up "$CP --cfg" && up "$HOT"'
sleep 4; check "and stays off" '! up "$WIFI" && [ $(n "start nbt-wifi.*") = 0 ]'
echo wired > "$conn"; aa cp-restart; aa start bt
check "one by cable, one over the stick: no hotspot" '[ $rc = 0 ] && up "$CP --usb" && up "$WIFI" && [ "$(way run | cut -d" " -f7)" = 0 ]'
aa clean; check "clean refuses while it runs" '[ $rc = 1 ]'
aa stop-all; check "all off, nbt-wifi before the helper" '[ $rc = 0 ] && ! up "$WIFI" && ! up "$HOT" && ! up "$MAIN" && [ ! -e "$t/ram/nbt-aad-id4.wifi-on" ] && [ "$(grep -n "^stop nbt-wifi" "$t/order" | tail -1 | cut -d: -f1)" -lt "$(grep -n "^stop run" "$t/order" | tail -1 | cut -d: -f1)" ]'
aa start stick; check "start stick, by name" '[ $rc = 0 ] && up "$WIFI" && up "$MAIN"'; aa stop
fi
if [ $1 = start ]; then
# both start with the car at the same moment
touch "$t/order"; rm "$t/order"; sh "$t/plug/aa.sh" later 1 > "$t/o1" 2>&1 & a=$!; sh "$t/plug/aa.sh" cp-later 1 > "$t/o2" 2>&1 & b=$!
wait $a; ra=$?; wait $b; rb=$?
check "both start with the car: one of each" '[ $ra = 0 ] && [ $rb = 0 ] && up "$CP" && announced && [ $(n "start run.*") = 1 ] && [ $(n "start main.*") = 1 ] && [ $(n "start nbt-carplay.*") = 1 ] && [ ! -e "$t/ram/nbt-aad-id4.lock" ]'
aa stop-all; check "everything off" '[ $rc = 0 ] && ! up "$MAIN" && ! up "$HOT" && ! up "$CP"'
# with the car: once it answers, at the latest after the time given
took() { t0=$(date +%s); aa "$@"; s=$(($(date +%s)-t0)); }; L8="$t/ram/nbt-aad-id4.aa-later"
OWN="$t/plug/start.name"      # the hotspot's name at the last start after the whole time
FAST="$t/plug/start.early"; rm -f "$OWN"
NBT_NAME_S=2; export NBT_NAME_S; took later 2; check "without start.early: the whole time, nothing asked, nothing noted" '[ $rc = 0 ] && [ $s -ge 2 ] && up "$MAIN" && [ ! -e "$t/asked" ] && [ ! -e "$OWN" ]'; unset NBT_NAME_S
touch "$FAST"; mkdir -p "$t/NbtCarPlay4"
off() { aa stop-all; rm -f "$t/asked" "$t/order" "$t/car" "$t/ram/nbt-aad-id4.by-hand"; echo "'My BMW'" > "$OWN"; }
off; took later 20; check "the car answers at once: no fixed wait" '[ $rc = 0 ] && [ $s -lt 15 ] && up "$MAIN" && up "$HOT" && grep -q "the car is ready after 3 s" "$t/out" && [ "$(grep -c . "$t/asked")" = 2 ] && [ ! -e "$L8" ]'
off; echo late > "$t/car"; took later 20; check "it answers later: asked again" '[ $rc = 0 ] && [ $s -lt 17 ] && up "$MAIN" && [ "$(grep -c . "$t/asked")" = 4 ] && grep -q "ready after 7 s" "$t/out"'
off; echo loading > "$t/car"; took later 20; check "it is still loading its hotspot settings: until the name stays the same" '[ $rc = 0 ] && [ $s -lt 19 ] && up "$MAIN" && [ "$(grep -c . "$t/asked")" = 5 ] && grep -q "ready after 9 s" "$t/out"'
off; echo loading > "$t/car"; took later 4; check "still loading them at the end: the whole time" '[ $rc = 0 ] && [ $s -ge 4 ] && up "$MAIN" && grep -q "the car was not ready in 4 s" "$t/out"'
off; echo chip > "$t/car"; took later 20; check "the chip's own name again and again: not taken for the car's" '[ $rc = 0 ] && [ $s -lt 19 ] && up "$MAIN" && [ "$(grep -c . "$t/asked")" = 6 ] && grep -q "ready after 11 s" "$t/out"'
off; rm "$OWN"; export NBT_NAME_S=3; took later 3; check "the name not known yet: the whole time, nothing asked, then noted, for root only" '[ $rc = 0 ] && [ $s -ge 3 ] && up "$MAIN" && [ ! -e "$t/asked" ] && [ "$(cat "$OWN")" = "'"'My BMW'"'" ] && [ "$(stat -c %a "$OWN")" = 600 ] && grep -q "not known yet" "$t/out" && ! grep -q "My BMW" "$t/out"'
aa stop-all; took cp-later 20; check "the next start: at once" '[ $rc = 0 ] && [ $s -lt 15 ] && up "$CP" && grep -q "the car is ready after 3 s" "$t/out"'
off; echo "'Old name'" > "$OWN"; NBT_NAME_S=4; took later 4; check "another name than last time: the whole time, then the new one is noted" '[ $rc = 0 ] && [ $s -ge 4 ] && up "$MAIN" && [ -e "$t/asked" ] && [ "$(cat "$OWN")" = "'"'My BMW'"'" ]'
off; rm "$OWN"; rm "$FAST"; aa start bt; touch "$FAST"; NBT_NAME_S=2; took cp-later 2; check "started by hand before that: not noted" '[ $rc = 0 ] && up "$CP" && [ ! -e "$OWN" ]'
off; rm "$OWN"; echo NBT_VERBOSE=1 > "$t/plug/settings"; took later 2; check "NBT_VERBOSE=1: the name with the VIN's end is not noted" '[ $rc = 0 ] && up "$MAIN" && [ ! -e "$OWN" ]'; rm "$t/plug/settings"
off; rm "$OWN"; unset NBT_NAME_S; took later 2; check "a shorter wait: not noted" '[ $rc = 0 ] && up "$MAIN" && [ ! -e "$OWN" ]'
off; echo hotspot > "$t/car"; took later 5; check "its hotspot is in use: the whole time, then as before" '[ $rc = 0 ] && [ $s -ge 5 ] && up "$MAIN" && grep -q "the car was not ready in 5 s" "$t/out"'
off; echo silent > "$t/car"; took later 5; check "no answer at all: the whole time, no question left behind" '[ $rc = 0 ] && [ $s -ge 5 ] && up "$MAIN" && ! pgrep -f "$t/nbt-aad-id4-ask" >/dev/null'
off; touch "$t/early-fails"; took later 6; check "too early after all: once more at the old time" '[ $rc = 0 ] && [ $s -ge 6 ] && up "$MAIN" && [ $(n "start run.*") = 2 ] && grep -q "once more in 3 s" "$t/out" && [ ! -e "$L8" ]'
off; touch "$t/early-fails"; sh "$t/plug/aa.sh" later 20 > "$t/o1" 2>&1 & a=$!
for i in $(seq 100); do grep -q "once more" "$t/o1" && break; sleep 0.1; done; aa stop; wait $a
check "Stop before the second try: stays off" 'grep -q "switched off meanwhile" "$t/o1" && ! up "$MAIN" && [ $(n "start run.*") = 1 ]'
off; rm "$FAST"; took later 3; check "start.early taken away: the whole time, nothing asked" '[ $rc = 0 ] && [ $s -ge 3 ] && up "$MAIN" && [ ! -e "$t/asked" ]'; touch "$FAST"
# the other entry meanwhile: by cable it says nothing about the hotspot, and one that failed does not take ours along
off; echo hotspot > "$t/car"; echo wired > "$conn"; sh "$t/plug/aa.sh" later 8 > "$t/o1" 2>&1 & a=$!; t0=$(date +%s); sleep 1.2; aa cp-start; r1=$rc
while ! grep -q "^start run" "$t/order" && [ $(($(date +%s)-t0)) -lt 30 ]; do sleep 0.2; done; s=$(($(date +%s)-t0)); wait $a; rc=$?
check "CarPlay by cable opened by hand: Android Auto still waits for its hotspot" '[ $r1 = 0 ] && [ $rc = 0 ] && [ $s -ge 8 ] && up "$MAIN" && up "$HOT" && up "$CP"'; rm "$conn"
off; echo silent > "$t/car"; touch "$t/early-fails"; sh "$t/plug/aa.sh" later 8 > "$t/o1" 2>&1 & a=$!; t0=$(date +%s); sleep 1.2; aa cp-start; r1=$rc; wait $a; rc=$?; s=$(($(date +%s)-t0))
check "CarPlay by hand failed too early: Android Auto starts at the old time" '[ $r1 = 1 ] && [ $rc = 0 ] && [ $s -ge 8 ] && up "$MAIN" && up "$HOT" && announced'
off; echo wired > "$t/plug/connection"; touch "$t/plug/autostart"; sh "$t/plug/aa.sh" later 6 > "$t/o1" 2>&1 & a=$!; sh "$t/plug/aa.sh" cp-later 6 > "$t/o2" 2>&1 & b=$!; wait $a; ra=$?; wait $b; rb=$?
check "one by cable, one over the hotspot, both with the car: both come up, nothing asked" '[ $ra = 0 ] && [ $rb = 0 ] && up "$CP" && up "$HOT" && [ $(n "start main.*") -le 2 ] && [ ! -e "$t/asked" ]'; rm "$t/plug/connection" "$t/plug/autostart"
off; echo wired > "$t/plug/connection"; took later 3; check "by cable: the whole time, nothing asked" '[ $rc = 0 ] && [ $s -ge 3 ] && up "$MAIN" && [ ! -e "$t/asked" ]'; off; rm "$t/plug/connection"
echo silent > "$t/car"; sh "$t/plug/aa.sh" later 20 > "$t/o1" 2>&1 & a=$!; sleep 1.5; t0=$(date +%s); aa restart; s=$(($(date +%s)-t0)); wait $a
check "Restart while it waits: at once, started one time" '[ $rc = 0 ] && [ $s -lt 15 ] && up "$MAIN" && [ $(n "start main.*") = 1 ]'
off; sh "$t/plug/aa.sh" later 20 > "$t/o1" 2>&1 & a=$!; t0=$(date +%s); aa cp-later 20; wait $a; ra=$?; s=$(($(date +%s)-t0))
check "both over the hotspot with the car: the second one goes once it is up" '[ $ra = 0 ] && [ $rc = 0 ] && [ $s -lt 15 ] && up "$CP" && announced && [ $(n "start run.*") = 1 ] && [ $(n "start main.*") = 1 ]'
off; echo silent > "$t/car"; sh "$t/plug/aa.sh" later 20 > "$t/o1" 2>&1 & a=$!; sleep 1.5; t0=$(date +%s); aa cp-stop; s=$(($(date +%s)-t0)); aa stop; wait $a
check "a Stop of the other entry while the car does not answer: gets its turn" '[ $s -lt 10 ]'
off; took later 0; check "0: at once, nothing asked" '[ $rc = 0 ] && up "$MAIN" && [ ! -e "$t/asked" ]'; off
# a lock left behind by a killed aa.sh
echo 999999 > "$t/ram/nbt-aad-id4.lock"; aa start bt; check "stale lock" '[ $rc = 0 ] && up "$MAIN"'; aa stop
# many waiters on a slow unit (Restart pressed again and again): one at a time, and nobody goes on without the lock
mkdir "$t/many"; printf '#!/bin/sh\nsleep 0.4\n%s\n' "$(sed 1d "$t/bin/pidin")" > "$t/many/pidin"; chmod 755 "$t/many/pidin"
{ echo 'LOCK=$1/aa.sh-lock'; sed -n '/^lock() {/,/^}/p' tools/id4_test/aa.sh; echo 'lock; mkdir $1/in || echo "two at once"; sleep 0.7; rmdir $1/in'; } > "$t/many/aa.sh"
for i in 1 2 3 4 5 6 7 8 9 10 11 12; do PATH="$t/many:$PATH" sh "$t/many/aa.sh" "$t/many" >> "$t/many/out" 2>&1 & w="$w $!"; done; wait $w
cp "$t/many/out" "$t/out"; check "12 at the lock: one at a time" '[ ! -s "$t/many/out" ] && [ ! -e "$t/many/aa.sh-lock" ]'
# failures stay on their own side
touch "$t/crash"; rm "$t/order"; aa start bt; aa cp-start
check "CarPlay ends at once: Android Auto runs" '[ $rc = 1 ] && grep -q "Android Auto is not affected" "$t/out" && up "$MAIN" && up "$HOT" && announced && ! up "$CPB" && [ ! -e "$t/ram/nbt-aad-id4.cp-on" ]'
aa stop; aa cp-start; check "alone: nothing is left running" '[ $rc = 1 ] && ! up "$MAIN" && ! up "$HOT"'
rm "$t/crash"; mv "$t/plug/nbt-carplay" "$t/carplay-program"; rm "$t/order"
aa cp-start; check "not installed" '[ $rc = 1 ] && [ ! -e "$t/order" ]'
aa start bt; check "without nbt-carplay: Android Auto as before" '[ $rc = 0 ] && grep -q "^start main carplay=$" "$t/order"'
aa stop; aa clean
# the restart guard: counts only with a phone, forgotten when the unit goes on, left out after 3, back at the driver's word
boot() { aa stop-all; rm -f "$t/ram/nbt-aad-id4.guard"; }; G="$t/plug/start.guard"; export NBT_GUARD_S=4
boot; phone idle -; aa later 0; sleep 4
check "guard: no phone, not counted" '[ $rc = 0 ] && up "$MAIN" && [ ! -e "$G" ]'
phone connected aa; sleep 3.5; check "guard: counted once a phone is there" '[ "$(cat "$G")" = 1 ]'
sleep 4.5; check "guard: forgotten when the unit goes on" '[ "$(cat "$G")" = 0 ]'
echo 3 > "$G"; boot; aa later 0
check "guard: left out after 3" '[ $rc = 0 ] && ! up "$MAIN" && grep -q "restart guard: 3 quick" "$t/out" && [ "$(cat "$G")" = 0 ]'
aa cp-later 0; check "guard: the other entry too" '[ $rc = 0 ] && ! up "$MAIN"'
aa start bt; check "guard: Open starts it" '[ $rc = 0 ] && up "$MAIN" && [ "$(cat "$t/ram/nbt-aad-id4.guard")" = lifted ]'
boot; aa later 0; check "guard: the next start of the unit tries again" '[ $rc = 0 ] && up "$MAIN"'
touch "$G.off"; echo 3 > "$G"; boot; aa later 0; check "guard: switched off" '[ $rc = 0 ] && up "$MAIN"'
# Stop while "Start with the car" still waits: it does not start
aa stop-all; mv "$t/carplay-program" "$t/plug/nbt-carplay"; sh "$t/plug/aa.sh" later 2 > "$t/o1" 2>&1 & a=$!; sh "$t/plug/aa.sh" cp-later 2 > "$t/o2" 2>&1 & b=$!
sleep 1; aa stop; wait $a; wait $b
check "Stop while it waits: Android Auto stays off, CarPlay comes" '[ ! -e "$t/ram/nbt-aad-id4.aa-on" ] && grep -q "switched off meanwhile" "$t/o1" && [ -e "$t/ram/nbt-aad-id4.cp-on" ] && ! grep -q "switched off" "$t/o2"'
aa stop-all; sh "$t/plug/aa.sh" cp-later 2 > "$t/o2" 2>&1 & b=$!
sleep 1; aa stop-all; wait $b; check "everything off while it waits" '! up "$MAIN" && grep -q "switched off meanwhile" "$t/o2"'
# the restart: not in a gear and not during a software update, looked at again after everything is off
WHY="$t/ram/nbt-aad-id4.no-reboot"; gear() { echo "gear $1" > "$t/ram/nbt-aad-gear"; }
aa start bt; for g in 2 4 5 14; do gear $g; aa reboot; check "reboot in gear $g: refused, all goes on" '[ $rc = 1 ] && [ "$(cat "$WHY")" = gear ] && grep -q "no reboot" "$t/out" && up "$MAIN"'; done
gear 0; aa reboot; check "reboot with a manual gearbox out of R: as far as the car's own program" '[ $rc = 1 ] && [ "$(cat "$WHY")" = failed ] && grep -q "OnOffDSICommander not found" "$t/out"'; aa start bt
gear 3; aa reboot; check "reboot in P: as far as the car's own program, which is not here" '[ $rc = 1 ] && [ "$(cat "$WHY")" = failed ] && grep -q "OnOffDSICommander not found" "$t/out" && ! up "$MAIN"'
aa start bt; gear 3; sh "$t/plug/aa.sh" reboot > "$t/out" 2>&1 & a=$!; sleep 0.2; gear 5; wait $a; rc=$?
check "into D while it stops: refused at the end" '[ $rc = 1 ] && [ "$(cat "$WHY")" = gear ] && ! up "$MAIN"'
gear 3; cp "$t/bin/pidin" "$t/pidin-was"; printf '#!/bin/sh\necho "123 1 swdl-main"\n' > "$t/bin/pidin"
aa reboot; check "reboot during a software update: refused" '[ $rc = 1 ] && [ "$(cat "$WHY")" = update ]'
cp "$t/pidin-was" "$t/bin/pidin"; rm -f "$WHY" "$t/ram/nbt-aad-gear"
phone idle -; rm -f "$G" "$G.off"; pkill -f "$t/plug/aa.sh later" ; boot; aa start bt
aa clean; check "clean refuses while it runs" '[ $rc = 1 ]'; aa stop; aa clean; rm -f "$t/ram/nbt-aad-id4.announced"
check "clean" '[ $rc = 0 ] && [ -z "$(ls "$t/ram")" ]'
# the car's own program says no, or another aa.sh does not let go: the menu gets a reason. Taken: none, and the word the installer waits for
{ echo "NOBOOT=$WHY; LOCK=$t/ram/l"; sed -n -e '/^lock() {/,/^}/s/ -lt 150 / -lt 2 /' -e '/^lock() {/,/^}/p' -e '/^no_reboot() {/p' tools/id4_test/aa.sh; echo 'lock $1'; } > "$t/many/aa.sh"
echo 1 > "$t/ram/l"; printf '#!/bin/sh\necho aa.sh\n' > "$t/many/pidin"
PATH="$t/many:$PATH" sh "$t/many/aa.sh" > "$t/out" 2>&1; rc=$?; check "no lock for Restart: only ended" '[ $rc = 1 ] && [ ! -e "$WHY" ]'
PATH="$t/many:$PATH" sh "$t/many/aa.sh" reboot > "$t/out" 2>&1; rc=$?; check "no lock for the reboot: failed" '[ $rc = 1 ] && [ "$(cat "$WHY")" = failed ]'; rm -f "$t/ram/l" "$WHY"
sed -i "s#/opt/car/bin/OnOff#$t/OnOff#g" "$t/plug/aa.sh"; printf '#!/bin/sh\necho "asked: $1"; exit $(cat %s)\n' "$t/answer" > "$t/OnOffDSICommander"; chmod 755 "$t/OnOffDSICommander"
echo 3 > "$t/answer"; aa reboot; check "reboot: the car's program says no" '[ $rc = 1 ] && [ "$(cat "$WHY")" = failed ] && grep -q "asked: ecureset" "$t/out" && [ ! -e "$t/ram/nbt-aad-id4.lock" ]'
echo 0 > "$t/answer"; aa reboot; check "reboot: taken" '[ $rc = 0 ] && [ ! -e "$WHY" ] && grep -q "ecureset" "$t/out" && ! grep -q "no reboot" "$t/out"'; rm -f "$t/ram/nbt-aad-id4.lock"
# Stop in the first half of Restart: nothing is started that Stop would have to wait for
for x in "restart stop bt" "cp-restart cp-stop cp"; do set -- $x
    [ $3 = bt ] && aa start bt || aa cp-start
    rm "$t/order"; sed "s#^ *rm -f \$[AC][AP]ON\$#&; [ -e $t/slow ] \&\& sleep 3#" "$t/plug/aa.sh" > "$t/plug/slow-aa.sh"; touch "$t/slow"
    sh "$t/plug/slow-aa.sh" $1 > "$t/o1" 2>&1 & a=$!; sleep 1; rm "$t/slow"; aa $2; wait $a
    check "$2 during $1: not started again" '[ $rc = 0 ] && grep -q "switched off meanwhile" "$t/o1" && [ $(n "start [mrn].*") = 0 ] && ! up "$MAIN"'
done; set -- start
fi
if [ $1 = watch ]; then
export NBT_WATCH_S=0.3; L="$t/ram/nbt-aad-id4-watch.log"
main() { cat "$t/ram/nbt-aad-id4.pid"; }; starts() { for i in $(seq 100); do [ $(n "start main.*") -ge $1 ] && break; sleep 0.1; done; sleep 4; }
beat() { printf 'idle        %10d 0 %05d 0 0 -\n' "$(main)" "$1" > "$t/ram/nbt-aad-state"; }
touch "$t/order"; rm "$t/order"; aa start bt; a=$(main); sleep 1; check "runs: left alone" '[ $(n "start main.*") = 1 ] && [ ! -e "$L" ]'
kill -KILL $a; starts 2
check "ended by itself: started again, the hotspot stays" '[ $(n "start main.*") = 2 ] && up "$MAIN" && [ "$(main)" != $a ] && [ $(n "stop run") = 0 ] && grep -q "started again, 1 of 3" "$L"'
kill -KILL $(main); starts 3; kill -KILL $(main); starts 4; check "3 times" '[ $(n "start main.*") = 4 ] && up "$MAIN"'
kill -KILL $(main); sleep 5; check "then no more" '[ $(n "start main.*") = 4 ] && ! up "$MAIN" && grep -q "left alone now" "$L"'
aa stop-all; rm "$t/order"; aa start bt; kill -KILL $(main); starts 2; check "started by hand: looked after again" '[ $(n "start main.*") = 2 ] && up "$MAIN"'
aa stop-all; sleep 1; check "stopped on purpose: stays off" '[ $rc = 0 ] && ! up "$MAIN" && [ $(n "start main.*") = 2 ] && [ ! -e "$t/ram/nbt-aad-id4.watch" ]'
rm "$t/order" "$L"; aa start bt; a=$(main); for i in $(seq 1 30); do beat $i; sleep 0.1; done
check "its beat goes on: left alone" '[ "$(main)" = $a ] && [ $(n "start main.*") = 1 ] && [ ! -e "$L" ]'
starts 2; check "its beat stands still: ended and started again" '[ "$(main)" != $a ] && up "$MAIN" && grep -q "(pid $a) hangs" "$L" && [ $(n "start main.*") = 2 ]'
printf 'idle        %10d 0 0 0 0 -\n' "$(main)" > "$t/ram/nbt-aad-state"; sleep 3; check "one that does not count: left alone" '[ $(n "start main.*") = 2 ]'
aa stop-all
# one that hangs so deep that KILL does not end it at once: no second one beside it, and the next once it is gone
sed -i "s#kill -KILL \$1\$#[ -e $t/deep ] || kill -KILL \$1#" "$t/plug/aa.sh"; grep -q "$t/deep" "$t/plug/aa.sh" || { echo "FAIL: aa.sh has no KILL to hold back"; fails=1; }
rm "$t/order" "$L"; touch "$t/deep" "$t/ram/nbt-aad-nav.state"; export NBT_GONE_S=2; aa start bt; a=$(main); beat 7; beat 8; sleep 7
check "still there after the KILL: watched on, no second one" '[ "$(main)" = $a ] && [ $(n "start main.*") = 1 ] && [ $(grep -c "is still there" "$L") = 1 ]'
rm "$t/deep"; starts 2; check "gone at last: started again, without the old arrow" '[ "$(main)" != $a ] && up "$MAIN" && [ $(n "start main.*") = 2 ] && [ ! -e "$t/ram/nbt-aad-nav.state" ]'
unset NBT_GONE_S; aa stop-all
# the hotspot was off and is back (--id4-bt run says so): CarPlay's two programs start anew, once for each time, and nothing else does
back="$t/ram/nbt-aad-id4-hotspot.back"; cpn() { for i in $(seq 100); do [ $(n "start nbt-carplay.*") -ge $1 ] && break; sleep 0.1; done; sleep 2; }
echo 100.5 > "$back"; rm -f "$t/order" "$L"; aa start bt; aa cp-start; a=$(main); sleep 2
check "what was before the start does not count" '[ $(n "start nbt-carplay.*") = 1 ] && up "$CP --cfg"'
echo 200.5 > "$back"; cpn 2
check "the hotspot was off: CarPlay starts anew, once" '[ $(n "start nbt-carplay.*") = 2 ] && [ $(n "start carplay.*") = 2 ] && up "$CP --cfg" && up "$CPB" && grep -q "the hotspot was off" "$L"'
check "... Android Auto and the hotspot go on" '[ "$(main)" = $a ] && [ $(n "start main.*") = 1 ] && [ $(n "stop run") = 0 ] && up "$HOT"'
aa cp-stop; echo 300.5 > "$back"; sleep 2; check "CarPlay is off: nothing starts" '[ $(n "start nbt-carplay.*") = 2 ] && ! up "$CP" && up "$MAIN"'
mkdir -p "$t/NbtCarPlay4"; echo wired > "$conn"; aa cp-start; echo 400.5 > "$back"; sleep 2
check "CarPlay by cable: it goes on" '[ $(n "start nbt-carplay.*") = 3 ] && up "$CP --usb"'
aa stop-all; rm -r "$t/NbtCarPlay4"; rm "$back"
# the same at Stop and Restart: its pid file stays, nothing is started beside it, and once it has gone all is as before
cp "$t/plug/aa.sh" "$t/aa-was"; sed -i -e "s#kill -KILL \$pid#{ [ -e $t/deep ] || & ; }#" -e "s#kill -TERM \$pid#{ [ -e $t/deep ] || & ; }#" -e 's# -lt \(15\|30\|60\) \]# -lt 1 ]#' "$t/plug/aa.sh"
export NBT_GONE_S=1; phone idle -; rm "$t/order"; aa start bt; a=$(main); touch "$t/deep"; aa restart
check "Restart, and the old one does not go: no second one" '[ $rc = 1 ] && [ "$(main)" = $a ] && [ $(n "start main.*") = 1 ] && [ ! -e "$t/ram/nbt-aad-id4.aa-on" ]'
aa start bt; check "Open: not taken for running" '[ $rc = 1 ] && [ "$(main)" = $a ] && [ $(n "start main.*") = 1 ] && [ ! -e "$t/ram/nbt-aad-id4.aa-on" ]'
aa clean; check "clean refuses" '[ $rc = 1 ] && up "$MAIN"'
aa stop; check "Stop says so" '[ $rc = 1 ] && grep -q "is still there" "$t/out"'
rm "$t/deep"; aa start bt; check "gone: Open starts the next one" '[ $rc = 0 ] && [ "$(main)" != $a ] && [ $(n "start main.*") = 2 ] && up "$MAIN"'
# CarPlay's program by cable, where one process is all there is
mkdir -p "$t/NbtCarPlay4"; echo wired > "$conn"; touch "$t/NbtCarPlay4/sound-bluetooth"; aa cp-start; a=$(cat "$t/ram/nbt-aad-id4-cp.pid"); touch "$t/deep"; aa cp-restart
check "CarPlay's Restart: no second one, Android Auto goes on" '[ $rc = 1 ] && [ $(n "start nbt-carplay.*") = 1 ] && [ "$(cat "$t/ram/nbt-aad-id4-cp.pid")" = $a ] && up "$MAIN" && [ ! -e "$t/ram/nbt-aad-id4.cp-on" ]'
aa cp-start; check "CarPlay's Open: not taken for running" '[ $rc = 1 ] && [ $(n "start nbt-carplay.*") = 1 ]'
rm "$t/deep"; kill -KILL $a; aa cp-start; check "gone: CarPlay starts" '[ $rc = 0 ] && [ $(n "start nbt-carplay.*") = 2 ] && up "$CP --usb"'
# Android Auto off while nbt-aad hangs and CarPlay is on: CarPlay gets its new nbt-aad once the old one has gone
aa stop-all; rm "$conn"; aa start bt; aa cp-start; phone connected aa; a=$(main); touch "$t/deep"; aa stop; check "Stop with CarPlay on, and the old one does not go: watched" '[ "$(main)" = $a ] && [ -e "$t/ram/nbt-aad-id4.cp-on" ] && [ "$(cat "$t/ram/nbt-aad-id4.watch")" = $a ]'
phone idle -; rm "$t/deep"; kill -KILL $a; for i in $(seq 1 60); do [ "$(main)" != $a ] && up "$MAIN" && break; sleep 0.2; done
check "gone: a new one for CarPlay by itself" '[ "$(main)" != $a ] && up "$MAIN" && up "$CP --cfg"'
# an nbt-wifi that does not go is waited for once, and does not keep the next one from starting
aa stop-all; cp "$t/plug/aa.sh" "$t/aa-deep"; sed -i -e '/^stop_wifi/,/^}/s#kill -TERM $pid#:#' -e 's#kill -KILL $pid#{ [ $1 = $WFPID ] || & ; }#' "$t/plug/aa.sh"
cp "$t/wifi-program" "$t/plug/nbt-wifi"; echo stick > "$t/plug/connection"; rm "$t/order"; aa start bt; a=$(cat "$t/ram/nbt-aad-id4-wifi.pid"); aa stop
check "nbt-wifi does not go: kept in mind" 'kill -0 $a && [ "$(cat "$t/ram/nbt-aad-id4-wifi.old")" = $a ]'
aa stop; check "the next Stop does not wait for it" '! grep -q "USB Wi-Fi adapter: no answer" "$t/out"'
aa start bt; check "the next start gets one of its own" '[ $rc = 0 ] && [ $(n "start nbt-wifi.*") = 2 ] && [ "$(cat "$t/ram/nbt-aad-id4-wifi.pid")" != $a ]'
kill -KILL $a; cp "$t/aa-deep" "$t/plug/aa.sh"; aa stop-all; check "all gone" '[ $rc = 0 ] && ! up "/nbt-wifi --dir" && [ ! -e "$t/ram/nbt-aad-id4-wifi.old" ]'
rm "$t/plug/nbt-wifi" "$t/plug/connection"; aa start bt
# one that hangs is no reason against the restart of the head unit
touch "$t/deep"; pkill -f -- "$t/.*--id4-bt" ; aa reboot; check "reboot with one that hangs: as far as the car's own program" '[ $rc = 1 ] && grep -q "OnOffDSICommander not found" "$t/out"'
rm "$t/deep"; pkill -KILL -f "$t/plug/nbt-"; unset NBT_GONE_S; cp "$t/aa-was" "$t/plug/aa.sh"; aa stop-all; rm -r "$t/NbtCarPlay4"
# NBT_WIRELESS in the file settings is ours: left out, and the rest of the file counts
rm "$t/order"; printf 'NBT_WIRELESS=0\nNBT_VID_DPI=145\n' > "$t/plug/settings"; aa start bt
check "NBT_WIRELESS in the file settings: left out" '[ $rc = 0 ] && up "$MAIN" && [ "$(cut -d" " -f1 "$t/way-main")" = 1 ] && [ "$(cat "$t/looks-main")" = "left bmw 145" ]'
aa stop-all; aa cp-start; check "and for CarPlay" '[ $rc = 0 ] && up "$CP"'; aa stop-all; rm "$t/plug/settings"
aa start bt NBT_WIRELESS=0; check "by hand: refused" '[ $rc = 2 ]'
# a power cut left the car's own hotspot settings behind: put back first; the cable does not have to wait for that
rm "$t/order"; touch "$t/plug/ap.bak"; aa start usb
check "the settings are put back before a start by cable" '[ $rc = 0 ] && [ $(n "start restore.*") = 1 ] && [ ! -e "$t/plug/ap.bak" ] && up "$MAIN"'
aa stop-all; touch "$t/plug/ap.bak" "$t/deaf"; aa start usb
check "the car does not take them: by cable it runs, with a warning" '[ $rc = 0 ] && grep -q "WARNING: the hotspot settings" "$t/out" && up "$MAIN" && [ -e "$t/plug/ap.bak" ]'
aa reboot; check "and it is no reason against a restart of the head unit" '[ $rc = 1 ] && grep -q "OnOffDSICommander not found" "$t/out" && [ -e "$t/plug/ap.bak" ]'
mkdir -p "$t/NbtCarPlay4"; echo wired > "$conn"; aa cp-start; check "CarPlay by cable too" '[ $rc = 0 ] && up "$CP --usb" && up "$MAIN"'; aa stop-all; rm -r "$t/NbtCarPlay4"
rm "$t/deaf"; aa stop-all; check "off: tried again" '[ $rc = 0 ] && [ ! -e "$t/plug/ap.bak" ] && ! up "$MAIN"'
fi
[ $fails = 0 ] && echo "$1: OK" || { echo "test_id4_aa_sh, $1: $fails FAILED"; exit 1; }
