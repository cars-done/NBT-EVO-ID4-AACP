#!/bin/bash
# SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
# iDrive 4's "Android Auto" menu row (rhmiapp_id4/) on the unit, over the SSH connection of car.sh.
#   SOCK=<control socket> HOST=root@<unit> ./menu.sh install <folder NbtAad4 or NbtCarPlay4 from build-id4-menu.sh> | remove | status | log
#        | hold page|child   (iDrive is parked under Android Auto on the app's page (default), or on an empty
#                                   sub-page of it; no restart needed)
#        | cmd event 54|55   (test: iDrive to the app's page, or to the empty sub-page)
#        | install-aa <nbt-aad> | remove-aa   (the program and aa.sh into the same folder: the page's Open / Restart /
#                                   Stop start it from there; remove-aa refuses while the car's hotspot copy is there)
#        | install-carplay <nbt-carplay> | remove-carplay   (next to them; its menu entry is a folder of its own)
#        | install-wifi <nbt-wifi> <firmware folder> | remove-wifi   (next to them: the USB Wi-Fi adapter's program)
#        | autostart on|off       (start Android Auto with the car, 20 s after iDrive; also the page's checkbox)
# The plug-in goes to iDrive's writable data (/var/opt/hmi/data/rw/Plugins/NbtAad4 on hu-omap): no system partition is
# remounted, nothing of BMW's is changed. iDrive reads it when it starts, so a restart of the head unit follows an
# install or a remove. Files .installed-by-nbt-aad mark the folders this script made; remove takes away only those.
set -e
: "${SOCK:?control socket}" "${HOST:?root@address}"
P=/net/hu-omap/fs/sda1/opt/hmi/data/ID4/Plugins   # /var/opt/hmi/data/rw on hu-omap; its links do not resolve over /net
N=NbtAad4
case "$1:$2" in install:*NbtCarPlay4|install:*NbtCarPlay4/) N=NbtCarPlay4 ;; esac   # the CarPlay entry
[ "$ENTRY" = carplay ] && N=NbtCarPlay4        # ENTRY=carplay: remove, status, log, hold and autostart for CarPlay's
case "$1:$N" in *-aa:NbtCarPlay4|*-carplay:NbtCarPlay4|*-wifi:NbtCarPlay4) echo "the programs are in NbtAad4: without ENTRY"; exit 2 ;; esac
D=$P/$N
FILES="lib$N.so $N.manifest $N.xml ${N}_ALL_Texts.zip ${N}_ALL_Images.zip"
car() { timeout "${T:-200}" ssh -S "$SOCK" -O proxy -o BatchMode=yes "$HOST" "$1"; }
# the compared copy $1 takes the place of the old file
switch() {
    car "on -f /net/hu-omap mv -f ${D#/net/hu-omap}/$1.new ${D#/net/hu-omap}/$1 && [ ! -f $D/$1.new ]" < /dev/null ||
        { echo "not switched over: $1. Do not restart the head unit, run this again"; exit 1; }
    echo "copied and compared: $1"
}
case "$1" in
install)
    src=${2:?the NbtAad4 folder}
    for f in $FILES; do [ -f "$src/$f" ] || { echo "missing: $src/$f"; exit 1; }; done
    car "[ -d $P ] || { mkdir $P && echo nbt-aad > $P/.installed-by-nbt-aad; }; mkdir -p $D && echo nbt-aad > $D/.installed-by-nbt-aad && rm -f $D/loading $D/loading2 $D/crashed $D/keyhold-crashed $D/keyhold-try $D/keyhold-try2" < /dev/null
    for f in $FILES; do
        # a new name first: the running iDrive keeps the old library open (Resource busy), the swap still works
        car "cat > $D/$f.new" < "$src/$f"
        car "cat $D/$f.new" < /dev/null | cmp - "$src/$f" || { echo "copy differs: $f"; exit 1; }
        switch $f
    done
    # the version for the menu's About and the logs, as the installer writes it; an old one would be wrong
    if [ -f "$src/VERSION" ]; then car "cat > $D/VERSION" < "$src/VERSION"; else car "rm -f $D/VERSION" < /dev/null; fi
    car "on -f /net/hu-omap chmod 755 ${D#/net/hu-omap}/lib$N.so; ls -la $D" < /dev/null
    echo "installed: iDrive shows the row after the next restart of the head unit" ;;
remove)
    car "if [ -f $D/.installed-by-nbt-aad ]; then rm -rf $D && echo removed $D; else echo 'not installed by this script: nothing touched'; fi;
         if [ -f $P/.installed-by-nbt-aad ] && [ \"\$(ls -A $P)\" = .installed-by-nbt-aad ]; then rm -rf $P && echo removed $P; fi" < /dev/null
    echo "iDrive drops the row after the next restart of the head unit" ;;
status) car "ls -la $D 2>&1; on -f /net/hu-omap pidin -p HmiMain3D mem 2>&1 | grep -i -E '$N|pid' ; true" < /dev/null ;;
log) car "cat /net/hu-omap/dev/shmem/$([ $N = NbtAad4 ] && echo nbt-aad4 || echo nbt-cp4)-app.log 2>&1" < /dev/null ;;
hold)
    case "$2" in
    child) car "echo nbt-aad > $D/hold-child && ls $D" < /dev/null ;;
    page) car "rm -f $D/hold-child; ls $D" < /dev/null ;;
    *) echo "hold child|page"; exit 1 ;;
    esac
    echo "taken the next time Android Auto comes on screen" ;;
cmd) car "echo '$2 $3' > /net/hu-omap/dev/shmem/$([ $N = NbtAad4 ] && echo nbt-aad4 || echo nbt-cp4)-cmd" < /dev/null ;;
install-aa|install-carplay)
    bin=${2:?the program}
    here=$(cd "$(dirname "$0")" && pwd)
    name=nbt-aad-id4; [ "$1" = install-carplay ] && name=nbt-carplay
    for pair in "$bin:$name" "$here/aa.sh:aa.sh"; do
        src=${pair%%:*}; f=${pair##*:}
        car "cat > $D/$f.new" < "$src"
        car "cat $D/$f.new" < /dev/null | cmp - "$src" || { echo "copy differs: $f"; exit 1; }
        switch $f
        car "on -f /net/hu-omap chmod 755 ${D#/net/hu-omap}/$f" < /dev/null
    done ;;
install-wifi)
    bin=${2:?the program}; fw=${3:?the folder with its firmware}
    car "mkdir -p $D/wifi" < /dev/null
    for src in "$bin" "$fw"/*; do
        f=wifi/${src##*/}; [ "$src" = "$bin" ] && f=nbt-wifi
        car "cat > $D/$f.new" < "$src"
        car "cat $D/$f.new" < /dev/null | cmp - "$src" || { echo "copy differs: $f"; exit 1; }
        switch $f
    done
    car "on -f /net/hu-omap chmod 755 ${D#/net/hu-omap}/nbt-wifi" < /dev/null
    # up to 1.7 beta these were files of their own; now they are in the one file
    [ ! -f "$fw/wifi-firmware.pack" ] || car "cd $D/wifi && rm -f mt7610u.bin mt7662.bin mt7662_rom_patch.bin rtl8188eufw.bin rtl8821aufw.bin rtw8812a_fw.bin rtw8814a_fw.bin rtw8821c_fw.bin rtw8822b_fw.bin rtw8822c_fw.bin" < /dev/null ;;
remove-wifi) car "rm -rf $D/nbt-wifi $D/wifi $D/wifi.conf $D/wifi.psk; ls $D" < /dev/null ;;
remove-aa)
    car "[ -f $D/ap.bak ] && { echo 'the copy of the car hotspot settings is still there: run aa.sh restore first'; exit 1; }; rm -f $D/nbt-aad-id4 $D/aa.sh $D/autostart; ls $D" < /dev/null ;;
remove-carplay) car "rm -rf $D/nbt-carplay $D/carplay-state; ls $D" < /dev/null ;;
autostart)
    case "$2" in
    on) car "echo nbt-aad > $D/autostart && ls $D" < /dev/null ;;
    off) car "rm -f $D/autostart; ls $D" < /dev/null ;;
    *) echo "autostart on|off"; exit 1 ;;
    esac ;;
*) sed -n '4,21p' "$0"; exit 2 ;;
esac
