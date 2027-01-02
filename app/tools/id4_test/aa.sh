#!/bin/sh
# SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
# Required Notice: Copyright (c) 2026 nanaisu - NBT-AAD (https://github.com/Sq00ky/Supra-iDrive6-Android-Auto)
# Runs on an iDrive 4 unit, on hu-omap, from /dev/shmem (RAM): a restart of the unit removes everything.
#   aa.sh start usb|wlan|bt|stick [NBT_NAME=value ...]     aa.sh probe | stop | restore | btlog | status | clean
#   aa.sh restart | later <seconds> | reboot         (the iDrive menu page: Restart, "Start with the car", Reboot)
#   aa.sh cp-start | cp-stop | cp-restart | cp-later <seconds> | cplog      (the CarPlay menu entry)   aa.sh stop-all
# Android Auto and CarPlay are two separate menu entries, each switched on and off alone. They share what the car has only
# once: the hotspot (--id4-bt run) and the program that shows the picture (nbt-aad). These run while either is on (apply).
# reboot: Android Auto stopped and the car's hotspot settings back first, then the unit's own
# `OnOffDSICommander ecureset` (BMW's planned restart: mute, ordered stop, settings saved; docs/idrive-reboot.md).
# Installed with the menu app (menu.sh install-aa), it lives in iDrive's Plugins/NbtAad4 folder on the disk and is run
# by the menu app: the program is taken from that folder, settings from its file "settings" (NBT_NAME=value lines), and
# the copy of the car's hotspot settings is kept there too (ap.bak), so a power-off mid-run cannot lose it.
# bt: wireless Android Auto. `--id4-bt run` announces it over Bluetooth and sets the hotspot up, and puts both back on stop.
# CarPlay (nbt-carplay, menu.sh install-carplay) has two processes of its own, which cannot stop Android Auto.
# By cable: the file "connection" in an entry's own folder says wired (its Connection row). Each entry has its own, read when
# it starts. The hotspot is only set up while an entry that is on goes without a cable.
# Over a USB Wi-Fi stick (menu.sh install-wifi): the same file says stick. nbt-wifi makes a network of its own on the stick, for
# cars without a Wi-Fi antenna, and the car's hotspot is left alone. It runs while an entry that is on needs it (wifilog).
# probe: asks the car about its hotspot, changes nothing. restore: puts the hotspot back if bt could not.
# Parked tests only. car.sh (on the PC) calls it.
D=/dev/shmem
case "$0" in */*) HERE=${0%/*} ;; *) HERE=. ;; esac   # no dirname on the unit
HERE=`cd $HERE && pwd`
BIN=$D/nbt-aad-id4
[ "$HERE" != $D ] && [ -x $HERE/nbt-aad-id4 ] && BIN=$HERE/nbt-aad-id4
PIDF=$D/nbt-aad-id4.pid
BTPID=$D/nbt-aad-id4-bt.pid
BTLOG=$D/nbt-aad-id4-bt.log
CLPID=$D/nbt-aad-id4-cluster.pid   # the directions in the instrument cluster, a process of its own
CLLOG=$D/nbt-aad-id4-cluster.log
APCFG=$D/nbt-aad-id4-ap.cfg      # written by --id4-bt run once the hotspot is ours
APBAK=$D/nbt-aad-id4-ap.bak      # the car's own hotspot settings, there until they are back
if [ "$BIN" != $D/nbt-aad-id4 ]; then
    APBAK=$HERE/ap.bak               # on the disk: survives a power-off mid-run
    NBT_ID4_AP_BAK=$APBAK; NBT_ID4_AP_KEY=$HERE/ap.key; export NBT_ID4_AP_BAK NBT_ID4_AP_KEY
fi
LGPID=$D/nbt-aad-id4-logs.pid     # copies the logs to the disk, into the folder logs (src/log_keep.hpp); off: the file logs.off
LGLOG=$D/nbt-aad-id4-logs.log
WATCHLOG=$D/nbt-aad-id4-watch.log # nbt-aad ended by itself or hung (watch_daemon)
CPBIN=$HERE/nbt-carplay          # CarPlay: the program; next to it --id4-bt: carplay = its Bluetooth link, by cable sound (sound over CarPlay)
CPCONN=${HERE%/*}/NbtCarPlay4/connection   # says wired: CarPlay by cable
CPSOUND=${HERE%/*}/NbtCarPlay4/sound-bluetooth   # there: music and calls over the car's Bluetooth, not over CarPlay
CPPID=$D/nbt-aad-id4-cp.pid
CPNAV=$D/nbt-carplay-nav.state   # the iPhone's directions; Android Auto's are in nbt-aad-nav.state
CPLOG=$D/nbt-aad-id4-cp.log
CPBTPID=$D/nbt-aad-id4-cpbt.pid
CPBTLOG=$D/nbt-aad-id4-cpbt.log
WFOLD=$D/nbt-aad-id4-wifi.old    # the pid of an nbt-wifi that did not go at the last stop: not waited for again
CPOLD=$D/nbt-aad-id4-cp.old      # the pid of an nbt-carplay that did not go at the last stop: it does not count as running
CPCFG=$D/nbt-aad-id4-cp.cfg      # hotspot name and password for nbt-carplay; gone after stop
AAON=$D/nbt-aad-id4.aa-on        # Android Auto is switched on; the word in it: usb, wlan, bt or stick
CPON=$D/nbt-aad-id4.cp-on        # CarPlay is switched on; the word in it: usb, bt or stick
WFBIN=$HERE/nbt-wifi             # the network on a USB Wi-Fi stick; its firmware in the folder wifi
WFPID=$D/nbt-aad-id4-wifi.pid
WFLOG=$D/nbt-aad-id4-wifi.log
WFON=$D/nbt-aad-id4.wifi-on      # who keeps it running (start_wifi); gone = it ends
STCFG=$D/nbt-aad-id4-stick.cfg   # the stick's network for nbt-aad, written by --id4-bt run
RUNF=$D/nbt-aad-id4.hotspot      # what --id4-bt run was started for: 1 = with the hotspot, 0 = without
BACK=$D/nbt-aad-id4-hotspot.back # another text in it each time the hotspot was off and is back (--id4-bt run)
MODEF=$D/nbt-aad-id4.mode        # what nbt-aad was started for: usb, wlan, bt or stick
STATE=$D/nbt-aad-state           # nbt-aad's record: "<state> <pid> <overlay> <beat> ..."
WATCH=$D/nbt-aad-id4.watch       # the pid of the nbt-aad that is looked after (watch_daemon); gone = it was stopped on purpose
AGAIN=$D/nbt-aad-id4.again       # how often it was started again by itself
ANN=$D/nbt-aad-id4.announce      # there: the Bluetooth helper announces Android Auto (the word stick in it: while the stick's network is up)
LOCK=$D/nbt-aad-id4.lock         # one change at a time: both entries may start with the car
GUARD=$HERE/start.guard          # quick restarts of the head unit in a row (guard)
GUARD1=$D/nbt-aad-id4.guard      # this start of the head unit: ok, blocked or lifted
AALATER=$D/nbt-aad-id4.aa-later  # "Start with the car" waits (later); Stop takes it away, and nothing starts then
CPLATER=$D/nbt-aad-id4.cp-later
EARLY=$HERE/start.early          # there: "Start with the car" asks the car whether it is ready, else it waits the whole time (car_wait)
BYHAND=$D/nbt-aad-id4.by-hand    # the driver pressed Open or Restart: car_wait keeps off the lock
ASKF=$D/nbt-aad-id4.ready        # the car's answers for car_wait
OWNAME=$HERE/start.name          # the name of the car's own hotspot at the last start after the whole time (car_wait, keep_name)
GEAR=$D/nbt-aad-gear             # "gear <n>", from the menu
NOBOOT=$D/nbt-aad-id4.no-reboot  # why the last reboot did not happen: gear, update or failed. The menu shows it
LM=/opt/sys/bin/LayerManagerControl
PATH=/bin:/usr/bin:/sbin:/usr/sbin:/opt/sys/bin
LD_LIBRARY_PATH=/boot/lib:/lib:/usr/lib:/opt/sys/lib:/opt/mm/lib:/opt/os/lib:/opt/car/lib
export PATH LD_LIBRARY_PATH

# Our own process only: the pid we noted, and only while it still is our program.
running() {
    pid=
    [ -f ${1:-$PIDF} ] && pid=`cat ${1:-$PIDF}`
    [ -n "$pid" ] || return 1
    case "`pidin -p $pid ar 2>/dev/null`" in *nbt-aad-id4*|*nbt-carplay*|*nbt-wifi*) return 0 ;; esac
    return 1
}
# KILL for the one in the pid file $1 ($pid, from running), $2: s it has for that. One that waits for the video or the USB goes only when that lets go of
# it: then its pid file stays, so that nobody takes it for gone and starts a second one beside it. 1 = still there.
# (nbt-wifi and the cluster: a new one is started all the same; nbt-wifi gets the adapter once the old one lets go of it.)
kill_it() {
    kill -KILL $pid
    k=0
    while running $1 && [ $k -lt ${NBT_GONE_S:-${2:-30}} ]; do sleep 1; k=$((k+1)); done
    if running $1; then echo "WARNING: pid $pid is still there $k s after that"; return 1; fi
    return 0
}
# Replaces the (sub)shell, so that $! is the program itself.
helper() {
    LD_LIBRARY_PATH=/opt/conn/lib:$LD_LIBRARY_PATH
    NBT_SPP_REREG_S=${NBT_ID4_ANNOUNCE_S:-5}    # announces the service again until the phone asks; the daemon itself never does (0)
    NBT_ID4_AA_FLAG=$ANN
    export LD_LIBRARY_PATH NBT_SPP_REREG_S NBT_ID4_AA_FLAG
    exec $BIN --id4-bt "$@"
}
# The Bluetooth helper has to end by itself: it puts the car's settings back on the way out. Never killed here. A copy that is
# still there without it is from a power cut or from a helper that got no answer: one more try here, or every start that does
# not need the hotspot, Stop and Reboot would fail until something was started wirelessly.
stop_bt() {
    if running $BTPID; then
        kill -TERM $pid
        n=0
        while running $BTPID && [ $n -lt 60 ]; do sleep 1; n=$((n+1)); done
        if running $BTPID; then echo "WARNING: the Bluetooth helper (pid $pid) has not ended after $n s"; return 1; fi
        echo "Bluetooth helper ended after $n s"
    fi
    rm -f $BTPID
    if [ -f $APBAK ]; then ( helper restore ) </dev/null; fi
    if [ -f $APBAK ]; then echo "WARNING: the hotspot settings of the car are not back: run restore"; return 1; fi
    return 0
}

have_carplay() { [ "$BIN" != $D/nbt-aad-id4 ] && [ -x $CPBIN ]; }
cp_usb() { grep "^usb" $CPON >/dev/null 2>&1; }           # CarPlay is on, by cable
cp_stick() { grep "^stick" $CPON >/dev/null 2>&1; }       # CarPlay is on, over a USB Wi-Fi stick
cp_hotspot() { [ -f $CPON ] && ! cp_usb && ! cp_stick; }                # CarPlay is on, over the hotspot
cp_up() { running $CPPID && [ "`cat $CPOLD 2>/dev/null`" != $pid ] && { cp_usb || running $CPBTPID; }; }
# In $HERE: it reads the file car.brand there.
start_carplay() {
    stop_carplay || return 1
    rm -f $CPBTLOG
    sound=--sound; [ -f $CPSOUND ] && sound=
    if cp_usb; then
        # keeps the car's hands-free and music links to that iPhone off meanwhile; CarPlay runs without it too
        if [ -n "$sound" ]; then
            ( trap - 0; trap "" 1; helper sound ) </dev/null >$CPBTLOG 2>&1 &
            echo $! > $CPBTPID
        fi
        ( trap - 0; trap "" 1; cd $HERE; exec $CPBIN --usb --state $HERE/carplay-state --nav $CPNAV $sound ) </dev/null >$CPLOG 2>&1 &
        echo $! > $CPPID
        sleep 1
        if cp_up; then echo "CarPlay started, by cable"; return 0; fi
        echo "CarPlay did not start (Android Auto is not affected): see cplog"
        stop_carplay
        return 1
    fi
    way=; NBT_ID4_CP_STICK=0
    if cp_stick; then way=--stick; NBT_ID4_CP_STICK=1; fi
    export NBT_ID4_CP_STICK
    ( trap - 0; trap "" 1; helper carplay ) </dev/null >$CPBTLOG 2>&1 &
    echo $! > $CPBTPID
    ( trap - 0; trap "" 1; cd $HERE; exec $CPBIN $way --cfg $CPCFG --state $HERE/carplay-state --nav $CPNAV $sound ) </dev/null >$CPLOG 2>&1 &
    echo $! > $CPPID
    sleep 1
    if cp_up; then echo "CarPlay started${way:+, over the USB Wi-Fi adapter}"; return 0; fi
    echo "CarPlay did not start (Android Auto is not affected): see cplog"
    stop_carplay
    return 1
}
# Both end by themselves: the Bluetooth part takes its services back first. 1 = nbt-carplay is still there.
stop_carplay() {
    rc=0
    for f in $CPPID $CPBTPID; do
        if running $f; then
            [ "`cat $CPOLD 2>/dev/null`" = $pid ] && { rc=1; continue; }     # has had its KILL
            kill -TERM $pid
            n=0
            while running $f && [ $n -lt 30 ]; do sleep 1; n=$((n+1)); done
            if running $f; then
                echo "CarPlay: no answer after $n s: killed"
                if ! kill_it $f && [ $f = $CPPID ]; then echo $pid > $CPOLD; rc=1; continue; fi
            fi
        fi
        rm -f $f
    done
    [ $rc = 0 ] && rm -f $CPOLD
    [ -f $D/nbt-carplay-address ] && $CPBIN --address-off   # killed: its second address on the hotspot (--sound)
    rm -f $CPCFG $D/nbt-carplay-*       # its own files in RAM
    return $rc
}

# nbt-wifi, started again when it ends by itself: it does so when the unit's USB does not let go of a transfer. The token in
# $WFON says which loop is the one in charge; without it the loop ends.
start_wifi() {
    if [ ! -x $WFBIN ]; then echo "nbt-wifi is not in $HERE: no USB Wi-Fi adapter"; return 1; fi
    [ -f $WFON ] && running $WFPID && return 0
    stop_wifi
    rm -f $WFLOG
    echo $$ > $WFON
    ( trap - 0; trap "" 1; cd $HERE
      quick=0
      while mine; do
          s=$SECONDS
          $WFBIN --dir $HERE </dev/null >>$WFLOG 2>&1 &
          w=$!
          echo $w > $WFPID
          mine || kill -TERM $w
          wait $w
          mine || break
          quick=$((quick+1))
          [ $((${SECONDS:-0}-${s:-0})) -gt 60 ] && quick=0
          if [ $quick -ge 5 ]; then sleep 30; else sleep 3; fi
      done ) </dev/null >/dev/null 2>&1 &
    sleep 1
    echo "USB Wi-Fi adapter: started"
    return 0
}
mine() { [ "`cat $WFON 2>/dev/null`" = $$ ]; }
stop_wifi() {
    rm -f $WFON
    if running $WFPID; then
        [ "`cat $WFOLD 2>/dev/null`" = $pid ] && return 1       # has had its KILL
        kill -TERM $pid
        n=0
        while running $WFPID && [ $n -lt 10 ]; do sleep 1; n=$((n+1)); done
        if running $WFPID; then echo "USB Wi-Fi adapter: no answer after $n s: killed"; kill_it $WFPID 5 || { echo $pid > $WFOLD; rm -f $D/nbt-wifi-ap; return 1; }; fi
    fi
    rm -f $WFPID $WFOLD $D/nbt-wifi-ap
}

# It clears what it drew on the way out.
stop_cluster() {
    if running $CLPID; then
        kill -TERM $pid
        n=0
        while running $CLPID && [ $n -lt 8 ]; do sleep 1; n=$((n+1)); done
        if running $CLPID; then echo "cluster: no answer after $n s: killed"; kill_it $CLPID 5 || return 1; fi
    fi
    rm -f $CLPID
}

# From the first start to the last stop: what a restart of the head unit would take away.
start_logs() {
    [ "$BIN" != $D/nbt-aad-id4 ] && [ ! -f $HERE/logs.off ] || return 0
    running $LGPID && return 0
    ( trap - 0; trap "" 1; exec $BIN --keep-logs $HERE/logs ) </dev/null >$LGLOG 2>&1 &
    echo $! > $LGPID
}
stop_logs() {       # it copies what is new once more
    if running $LGPID; then
        kill -TERM $pid
        n=0
        while running $LGPID && [ $n -lt 10 ]; do sleep 1; n=$((n+1)); done
        if running $LGPID; then kill_it $LGPID 5 || return 1; fi
    fi
    rm -f $LGPID
}

# What nbt-aad and the helpers get. $1: usb, wlan, bt or stick; then NBT_NAME=value, after the ones in the file settings.
set_env() {
    how=$1; shift
    NBT_WIRELESS=0                  # usb, wlan: no Bluetooth service, no hotspot changes (wlan = the car calls the phone)
    case "$how" in
    usb)  NBT_USB=1 ;;
    wlan) NBT_USB=0 ;;
    bt)   NBT_USB=0; NBT_WIRELESS=1
          NBT_BTSPP_DEV=/dev/nbtaa0; NBT_AP_CFG=$APCFG; NBT_SPP_REREG_S=0
          NBT_AP_IF=uap0; NBT_AP_IP=172.16.222.1       # the hotspot
          NBT_AA_PORT=8100          # the car's firewall lets the hotspot in on this one, and nothing else uses it
          export NBT_BTSPP_DEV NBT_AP_CFG NBT_SPP_REREG_S NBT_AP_IF NBT_AP_IP NBT_AA_PORT ;;
    stick) NBT_USB=0; NBT_WIRELESS=1; NBT_AA_STICK=1    # listens on 127.0.0.1 only: nbt-wifi hands the phone's connection on
          NBT_BTSPP_DEV=/dev/nbtaa0; NBT_AP_CFG=$STCFG; NBT_SPP_REREG_S=0
          NBT_AP_IP=192.168.105.1; NBT_AA_PORT=8100    # what the phone is told: nbt-wifi's
          export NBT_AA_STICK NBT_BTSPP_DEV NBT_AP_CFG NBT_SPP_REREG_S NBT_AP_IP NBT_AA_PORT ;;
    esac
    NBT_VEHICLE=bmw
    NBT_VOL_OSD=1                   # the volume bar
    NBT_KEY_MAP=65540               # the button our decoder calls MAP is TEL on these controllers: the phone app
    DSI_IP_ADDRESS=160.48.199.254   # what iDrive's own programs on hu-omap have
    export NBT_USB NBT_WIRELESS NBT_VEHICLE NBT_VOL_OSD NBT_KEY_MAP DSI_IP_ADDRESS
    # The menu's Settings page, one choice for both phones (picture.size: Android Auto only). The file settings goes over it.
    NBT_DRIVER_SIDE=left
    [ -f $HERE/driver.right ] && NBT_DRIVER_SIDE=right
    case "`cat $HERE/car.brand 2>/dev/null`" in mini) NBT_VEHICLE=mini ;; rr) NBT_VEHICLE=rollsroyce ;; esac
    case "`cat $HERE/picture.size 2>/dev/null`" in
    smallest) NBT_VID_DPI=110; export NBT_VID_DPI ;;
    medium) NBT_VID_DPI=130; export NBT_VID_DPI ;;
    small) NBT_VID_DPI=120; export NBT_VID_DPI ;;        # 140 is what fits best (sdr_builder.cpp); higher = everything bigger
    large) NBT_VID_DPI=150; export NBT_VID_DPI ;;        # at 160 the microphone slid under an app icon
    esac
    NBT_CALLS=0; [ -f $HERE/carplay-calls.on ] && NBT_CALLS=1    # the iPhone's calls for the cluster: nbt-carplay asks for them
    NBT_MINI=0; [ -f $HERE/mini-screen.on ] && NBT_MINI=1        # "MINI screen": 40 px black left and right in both phones' picture
    [ -f $HERE/car-position.off ] && { NBT_CAR_GPS=0; NBT_CAR_SPEED=0; export NBT_CAR_GPS NBT_CAR_SPEED; }   # "Car position and speed"
    export NBT_DRIVER_SIDE NBT_CALLS NBT_MINI
    [ -f $HERE/settings ] && [ "$BIN" != $D/nbt-aad-id4 ] && set -- `grep '^NBT_[A-Z0-9_]*=[^ ]*$' $HERE/settings | grep -v '^NBT_WIRELESS='` "$@"   # that one is ours
    for a in "$@"; do
        case "$a" in
        NBT_WIRELESS=*) echo "refused: $a"; rm -f $AAON; exit 2 ;;
        NBT_*=*) export "$a" ;;
        *) echo "not a setting: $a"; rm -f $AAON; exit 2 ;;
        esac
    done
    if have_carplay; then NBT_CARPLAY=1; export NBT_CARPLAY; fi   # it listens for CarPlay, on or not
    NBT_NAV_STATE=$D/nbt-aad-nav.state; NBT_CP_NAV_STATE=$CPNAV; NBT_CLUSTER_DIR=$HERE
    NBT_STEP_FILE=$D/nbt-aad-step       # what the connection is doing, for the menu's status line
    NBT_AA_SWITCH=$AAON     # no such file: nbt-aad takes no Android Auto phone
    export NBT_NAV_STATE NBT_CP_NAV_STATE NBT_CLUSTER_DIR NBT_AA_SWITCH NBT_STEP_FILE
}

# One change at a time. Gone after a restart of the unit (RAM); one left by a killed aa.sh is taken away.
# Found empty or gone, it has just been given back or is being taken: nothing is removed then, or the next one loses its lock.
lock() {   # $1: reboot = the menu waits for a reason
    n=0; gone=0; free=0
    while [ $n -lt 150 ]; do
        ( set -C; echo $$ > $LOCK ) 2>/dev/null && { trap 'rm -f $LOCK' 0; return 0; }
        n=$((n+1)); sleep 1
        o=`cat $LOCK 2>/dev/null`
        if [ -z "$o" ]; then
            free=$((free+1))
            [ $free -lt 5 ] && continue     # 5 s in a row: an empty one left behind, or none can be made here
        else
            free=0
            case "`pidin -p $o ar 2>/dev/null`" in *aa.sh*) gone=0; continue ;; esac
            [ "`cat $LOCK 2>/dev/null`" = "$o" ] || continue     # its owner ended meanwhile and the next one has it
        fi
        rm -f $LOCK; gone=$((gone+1))
        [ $gone -ge 3 ] && { echo "no lock possible: going on without"; return 0; }
    done
    echo "another start or stop has not ended after $n s"
    [ "$1" = reboot ] && no_reboot failed "no lock"
    exit 1
}
wanted() { [ -f $AAON ] || [ -f $CPON ]; }

start_bt() {   # 1 = with the car's hotspot, 0 = without (both phones on a stick or a cable)
    NBT_ID4_HOTSPOT=$1; export NBT_ID4_HOTSPOT
    echo $1 > $RUNF
    ( trap - 0; trap "" 1; helper run ) </dev/null >$BTLOG 2>&1 &
    echo $! > $BTPID
    n=0
    while [ $n -lt 90 ] && wanted; do      # switched off again meanwhile: no longer waited for
        sleep 1; n=$((n+1))
        grep "Id4Bt. ready" $BTLOG >/dev/null 2>&1 && break
        running $BTPID || break
    done
    if wanted && grep "Id4Bt. ready" $BTLOG >/dev/null 2>&1 && running $BTPID; then
        if [ $1 = 1 ]; then echo "Bluetooth and hotspot ready after $n s"; else echo "Bluetooth ready after $n s"; fi
        return 0
    fi
    echo "Bluetooth start failed:"; cat $BTLOG; stop_bt; return 1
}
start_daemon() {
    echo $how > $MODEF
    ( trap - 0; trap "" 1; exec $BIN </dev/null >/dev/null 2>&1 ) &
    echo $! > $PIDF
    sleep 3
    if running; then echo "started, pid $pid"; else echo "it ended at once: see the log"; return 1; fi
    watch_daemon $pid
    # waits without sending anything while the menu's Cluster row is off (no file cluster.type)
    stop_cluster
    ( trap - 0; trap "" 1; exec $BIN --id4-cluster </dev/null >$CLLOG 2>&1 ) &
    echo $! > $CLPID
}
# Looks after nbt-aad ($1: its pid). It may end by itself: a video decoder that never answers holds the phone's picture on the
# screen, and only the end of the program takes it away. Or it hangs: then its beat stands still. The car would stay without us, by
# cable and wirelessly, until somebody opens the menu. So it is started again, 3 times until the next start by hand.
watch_daemon() {
    echo $1 > $WATCH
    (   trap - 0; trap "" 1
        last=; still=0; said=
        seen=; [ -f $BACK ] && read seen < $BACK
        while sleep ${NBT_WATCH_S:-5}; do
            who=; [ -f $WATCH ] && read who < $WATCH
            [ "$who" = $1 ] || exit 0
            # the hotspot was off: nbt-carplay listens on addresses that were gone with it
            now=; [ -f $BACK ] && read now < $BACK
            if [ -n "$now" ] && [ "$now" != "$seen" ]; then seen=$now; cp_hotspot && sh $HERE/${0##*/} cp-back; fi
            if kill -0 $1 2>/dev/null; then
                p=; beat=; [ -f $STATE ] && read st p ov beat rest < $STATE
                if [ "$p" = $1 ] && [ -n "$beat" ] && [ "$beat" = "$last" ]; then still=$((still+1)); else still=0; fi
                last=$beat
                case "$beat" in ''|0|00000) still=0 ;; esac      # not running yet, or one that does not count
                [ $still -ge 5 ] || continue
                [ -n "$said" ] || echo "nbt-aad (pid $1) hangs: ended" >> $WATCHLOG
                kill -KILL $1
                # one that waits for the video or the USB goes only when that lets go of it: a second one beside it helps nobody
                n=0
                while kill -0 $1 2>/dev/null && [ $n -lt ${NBT_GONE_S:-60} ]; do sleep 1; n=$((n+1)); done
                if kill -0 $1 2>/dev/null; then
                    [ -n "$said" ] || echo "nbt-aad (pid $1) is still there after $n s: started again once it has gone" >> $WATCHLOG
                    said=1; still=0; continue
                fi
            fi
            exec sh $HERE/${0##*/} revive $1
        done
    ) </dev/null >/dev/null 2>&1 &
}
# CarPlay over the hotspot, started anew; everything else stays as it is.
cp_back() {
    if ! cp_hotspot || ! running; then return 0; fi     # stopped meanwhile
    echo "the hotspot was off: CarPlay is started again" >> $WATCHLOG
    stop_carplay && apply
}
# $1: the pid of the one that ended.
revive() {
    who=; [ -f $WATCH ] && read who < $WATCH
    if [ "$who" != "$1" ] || ! wanted || running; then return 0; fi    # stopped or started again meanwhile
    n=0; [ -f $AGAIN ] && read n < $AGAIN
    if [ $n -ge 3 ]; then echo "nbt-aad (pid $1) ended by itself again: left alone now" >> $WATCHLOG; return 1; fi
    echo $((n+1)) > $AGAIN
    echo "nbt-aad (pid $1) ended by itself: started again, $((n+1)) of 3" >> $WATCHLOG
    rm -f $PIDF $D/nbt-aad-nav.state      # its last arrow
    apply
}
stuck=
stop_daemon() {     # 1 = it is still there
    rm -f $WATCH
    stop_cluster
    if running; then
        [ "$pid" = "$stuck" ] && return 1       # waited for already, a moment ago
        kill -TERM $pid
        n=0
        while running && [ $n -lt 15 ]; do sleep 1; n=$((n+1)); done
        if running; then
            echo "no answer after $n s: killed"
            kill_it $PIDF || { stuck=$pid; rm -f $MODEF; return 1; }     # no $MODEF: the next start ends it first (apply)
        else echo "stopped after $n s"; fi
    else
        echo "not running"
    fi
    rm -f $PIDF $MODEF
}
stop_all() {
    rm -f $AAON $CPON $ANN
    left=0
    stop_carplay || left=1
    stop_daemon || left=1
    stop_wifi
    stop_bt || left=1
    stop_logs
    return $left
}
# An Android Auto phone is on right now (the last word of nbt-aad's record).
aa_phone() {
    [ -f $D/nbt-aad-state ] || return 1
    read st rest < $D/nbt-aad-state
    [ "$st" = connected ] || return 1
    case "$rest" in *" aa") return 0 ;; esac
    return 1
}
# Makes the car match the two switches, touching only what has to change: CarPlay going on or off leaves an Android Auto
# session alone, and the other way round. More words: NBT_NAME=value.
apply() {
    if ! wanted; then stop_all; return $?; fi
    aa=
    [ -f $AAON ] && aa=`cat $AAON`
    def=bt; cp_stick && def=stick
    set_env ${aa:-$def} "$@"
    cd $D
    start_logs
    case "$aa" in bt) echo on > $ANN ;; stick) echo stick > $ANN ;; *) rm -f $ANN ;; esac
    [ -f $CPON ] || stop_carplay
    if running && [ "`cat $MODEF 2>/dev/null`" != $how ]; then stop_daemon || { watch_daemon $stuck; return 1; }; fi     # started again once it has gone
    if [ "$aa" = stick ] || cp_stick; then start_wifi || return 1; else stop_wifi; fi
    hs=0
    if [ "$aa" = bt ] || cp_hotspot; then hs=1; fi
    if [ $hs = 1 ] || [ "$aa" = stick ]; then
        if running $BTPID && [ "`cat $RUNF 2>/dev/null`" != $hs ]; then stop_bt || return 1; fi
        running $BTPID || start_bt $hs || return 1
    else
        stop_bt || ! running $BTPID || return 1     # only the settings are not back: no reason against a cable, tried again next time
    fi
    running || start_daemon || return 1
    if [ -f $CPON ]; then
        if cp_up; then :; else start_carplay || { rm -f $CPON; return 1; }; fi
    fi
    return 0
}
# $1: the switch of the one that could not start. The other one goes on if it can.
failed() {
    rm -f $1
    if wanted; then apply; else stop_all; fi
    exit 1
}
# Start with the car, without a cable over the car's hotspot: not after a fixed time, but once the car answers what `--id4-bt run`
# needs first: its Bluetooth service, and its hotspot, which has to be off. `run` also keeps the car's own hotspot settings and puts
# them back later, so they have to be loaded: the hotspot's name is the same twice in a row (name: the last one), and the one it had at
# the last start after the whole time. That it is not empty would not do: the Wi-Fi chip has a name of its own, "Marvell Micro AP", and
# nobody knows whether a car shows that one while it loads.
# Three questions that change nothing. After $1 s we start anyway. Not tried in a car yet, so only with the file start.early (the menu's Settings page) next to
# this script. Without it, by cable, over a stick, or as long as that name is not known: always after $1 s.
hotspot_name() {     # name: that of the car's hotspot in the log $1, the first one there; as the log has it, the end of the VIN hidden
    name=`grep "getSSID: .*ssid='[^'].* result=0" $1 2>/dev/null`
    name=${name#*ssid=}; name=${name%%" result=0"*}
    [ -n "$name" ]
}
car_ready() {
    rm -f $ASKF
    u="interface='uap0'"; was=$name; name=
    ( trap - 0; trap "" 1; helper ask BSS_GAP_LocalNameGet "" NWS_IEEE80211_getRF "$u" NWS_IEEE80211_getSSID "$u" ) </dev/null >$ASKF 2>&1 &
    q=$!; k=0; yes=1
    while [ $k -lt 3 ] && [ $w -lt $1 ]; do     # an answer may take 20 s or never come: not waited for
        sleep 1; k=$((k+1)); w=$((w+1))
        grep -e "getSSID: " -e "cannot talk" $ASKF >/dev/null 2>&1 && break
    done
    if grep "LocalNameGet: .*BSS_GAP_ERROR_NONE" $ASKF >/dev/null 2>&1 && grep "getRF: .*rf_on=0" $ASKF >/dev/null 2>&1; then
        hotspot_name $ASKF && [ "$name" = "$was" ] && [ "$name" = "`cat $OWNAME 2>/dev/null`" ] && yes=0
    fi
    case "`pidin -p $q ar 2>/dev/null`" in *nbt-aad-id4*) kill -KILL $q 2>/dev/null ;; esac
    rm -f $ASKF
    return $yes
}
other_way() { grep -e "^wired" -e "^stick" $1 >/dev/null 2>&1; }      # $1: a file "connection": not over the car's hotspot
# The other entry, if it starts with the car too, and not over the hotspot: that one waits the whole time. If we were earlier, nbt-aad would
# be started for the hotspot first and once more for the other way, with an iPhone perhaps there already.
other_waits() {
    o=${CPCONN%/*}; [ $1 = $CPCONN ] && o=$HERE
    [ -f $o/autostart ] && other_way $o/connection
}
hotspot_up() { running $BTPID && [ "`cat $RUNF 2>/dev/null`" = 1 ] && grep "Id4Bt. ready" $BTLOG >/dev/null 2>&1; }
# $1: the most seconds, $2: the entry's file "connection", $3: its file that Stop takes away. left: what is left of the seconds.
# Two helpers must not ask at the same time, so only with the lock, and not while the other entry is on.
car_wait() {
    w=0; left=0; name=
    if [ ! -f $EARLY ] || [ "$BIN" = $D/nbt-aad-id4 ] || other_way $2 || other_waits $2; then sleep $1; w=$1; return 0; fi
    [ -s $OWNAME ] || echo "the name of the car's hotspot is not known yet: the whole $1 s"
    while [ $w -lt $1 ]; do
        [ -f $3 ] || return 0           # Stop, or the driver's Restart
        hotspot_up && return 0          # the other entry was first and has the car's hotspot: it is ready
        if [ -s $OWNAME ] && ! wanted && [ ! -f $BYHAND ] && ( set -C; echo $$ > $LOCK ) 2>/dev/null; then
            trap 'rm -f $LOCK' 0
            car_ready $1; ok=$?
            rm -f $LOCK; trap - 0
            if [ $ok = 0 ]; then left=$(($1-w)); echo "the car is ready after $w s"; return 0; fi
        fi
        [ $w -lt $1 ] && { sleep 1; w=$((w+1)); }     # between two questions too: the lock is free for a Stop of the other entry
    done
    [ -s $OWNAME ] && echo "the car was not ready in $w s: starting anyway"
    return 0
}
# After a start that waited the whole time ($w, at least 20 s) and that nobody was ahead of by hand: the name `run` found, for the
# next start with the car. For root only, and it is not in "Save logs". With NBT_VERBOSE the log has the end of the VIN too: not noted.
keep_name() {
    [ -f $EARLY ] && [ "${NBT_VERBOSE:-0}" = 0 ] && [ $w -ge ${NBT_NAME_S:-20} ] && [ ! -f $BYHAND ] && hotspot_name $BTLOG || return 0
    [ "$name" = "`cat $OWNAME 2>/dev/null`" ] && return 0
    rm -f $OWNAME
    ( umask 077; echo "$name" > $OWNAME ) 2>/dev/null && echo "the name of the car's hotspot is noted for the next start"
    return 0
}
# $1: the file that Stop takes away, then aa_start bt or cp_start. If that fails although the car had answered, it is tried once
# more at the old time.
car_start() {
    f=$1; shift
    if [ $left -gt 0 ]; then
        echo 1 > $f
        ( trap - 0; "$@" ); code=$?
        [ $code = 1 ] && [ -f $f ] || { rm -f $f; exit $code; }
        echo "started too early? once more in $left s"
        while [ $left -gt 0 ] && [ -f $f ] && [ ! -f $BYHAND ]; do sleep 1; left=$((left-1)); done
        [ -f $f ] || { echo "switched off meanwhile"; exit 0; }
        rm -f $f
    fi
    "$@"
}
# Restart guard, as the NBT's: a head unit that restarts again and again with a phone connected would never get out of it,
# if we start with the car. A start counts once a phone is there and is forgotten when the unit still runs 3 minutes later.
# After 3 in a row "Start with the car" is left out once; the next start of the unit tries again, and Open or Restart in
# the menu start it at once. "Reboot head unit" does not count. Off: the file start.guard.off next to this script.
guard() {
    if [ -f $GUARD1 ]; then
        case "`cat $GUARD1`" in blocked) echo "restart guard: not in this start of the head unit"; return 1 ;; esac
        return 0
    fi
    [ -f $GUARD.off ] && return 0
    fast=0
    [ -f $GUARD ] && read fast rest < $GUARD
    case "$fast" in ''|*[!0-9]*) fast=0 ;; esac
    if [ $fast -ge 3 ]; then
        disk 0; echo blocked > $GUARD1
        echo "restart guard: 3 quick restarts in a row with a phone, not started with the car this time"
        return 1
    fi
    echo ok > $GUARD1
    (   trap - 0; trap "" 1
        until phone_on; do sleep 3; done
        keep $((fast+1))
        sleep ${NBT_GUARD_S:-180}
        keep 0
    ) </dev/null >/dev/null 2>&1 &
    return 0
}
phone_on() { [ -f $D/nbt-aad-state ] && read st rest < $D/nbt-aad-state && [ "$st" = connected ]; }
disk() { { echo $1 > $GUARD; sync; } 2>/dev/null; }     # at once, if the unit has the command: the next start may be close
keep() { [ -f $GUARD1 ] && disk $1; }
guard_lift() { : > $BYHAND; rm -f $AGAIN; [ -f $GUARD1 ] && echo lifted > $GUARD1; return 0; }       # the driver asked for it
aa_start() {   # usb|wlan|bt|stick [NBT_NAME=value ...]
    h=$1
    # the menu's Connection row: the file "connection" says wired or stick
    if [ "$h" = bt ] && [ "$BIN" != $D/nbt-aad-id4 ]; then
        if grep "^wired" $HERE/connection >/dev/null 2>&1; then h=usb; fi
        if grep "^stick" $HERE/connection >/dev/null 2>&1; then h=stick; fi
    fi
    case "$h" in usb|wlan|bt|stick) ;; *) echo "start usb, start wlan, start bt or start stick"; exit 2 ;; esac
    shift
    if [ -f $AAON ] && running; then echo "already running, pid $pid"; exit 1; fi
    echo $h > $AAON
    apply "$@" || failed $AAON
}
cp_start() {
    have_carplay || { echo "nbt-carplay is not in $HERE"; exit 1; }
    if [ -f $CPON ] && running && running $CPPID; then echo "already running, pid $pid"; exit 1; fi
    if grep "^wired" $CPCONN >/dev/null 2>&1; then echo usb > $CPON
    elif grep "^stick" $CPCONN >/dev/null 2>&1; then echo stick > $CPON
    else echo bt > $CPON; fi
    apply || failed $CPON
}
cp_stop() { apply; }
# First the service goes, then the phone: the other way round it is back before the service is gone (seen 2026-12-15).
unannounce() {
    [ -f $ANN ] || return 0
    rm -f $ANN
    n=0
    while running $BTPID && [ $n -lt 5 ]; do
        sleep 1; n=$((n+1))
        case "`grep 'Android Auto switched' $BTLOG 2>/dev/null | tail_1`" in *" off: "*) return 0 ;; esac
    done
}
tail_1() { l=; while read -r x; do l=$x; done; echo "$l"; }   # the unit has no tail
aa_stop() {
    unannounce
    if wanted && aa_phone; then stop_daemon; fi     # its phone has to go; CarPlay is not connected then
    apply
}

no_reboot() { echo "$2: no reboot"; echo $1 > $NOBOOT; exit 1; }
# Not while a software update runs, and not in R or a driving gear. No gear known: the menu has asked for a second press.
may_reboot() {
    pidin ar 2>/dev/null | grep -i '[s]wdl' >/dev/null && no_reboot update "a software update is running"
    g=; [ -f $GEAR ] && read w g rest < $GEAR
    case "$g" in 2|[4-9]|1[0-4]) no_reboot gear "gear $g, not in P" ;; esac
    return 0
}

case "$1" in
start)      guard_lift; lock; shift; aa_start "$@" ;;
stop)       rm -f $AAON $AALATER; lock; rm -f $AAON; aa_stop || exit 1 ;;
restart)
    guard_lift
    lock
    echo 1 > $AALATER       # Stop takes it away: no start then that it would have to wait for
    rm -f $AAON
    if wanted; then unannounce; stop_daemon; else stop_all; fi
    [ -f $AALATER ] || { echo "switched off meanwhile"; exit 0; }
    rm -f $AALATER
    aa_start bt
    ;;
later)
    echo 1 > $AALATER
    car_wait ${2:-20} $HERE/connection $AALATER
    lock
    [ -f $AALATER ] || { echo "switched off meanwhile"; exit 0; }
    rm -f $AALATER
    if [ -f $AAON ]; then echo "already running"; exit 0; fi
    guard || exit 0
    car_start $AALATER aa_start bt
    keep_name
    ;;
cp-start)   guard_lift; lock; cp_start ;;
cp-stop)    rm -f $CPON $CPLATER; lock; rm -f $CPON; cp_stop || exit 1 ;;
cp-restart)
    guard_lift
    lock
    echo 1 > $CPLATER
    rm -f $CPON
    if wanted; then stop_carplay; else stop_all; fi
    [ -f $CPLATER ] || { echo "switched off meanwhile"; exit 0; }
    rm -f $CPLATER
    cp_start
    ;;
cp-later)
    echo 1 > $CPLATER
    car_wait ${2:-20} $CPCONN $CPLATER
    lock
    [ -f $CPLATER ] || { echo "switched off meanwhile"; exit 0; }
    rm -f $CPLATER
    if [ -f $CPON ]; then echo "already running"; exit 0; fi
    guard || exit 0
    car_start $CPLATER cp_start
    keep_name
    ;;
revive)     lock; revive "$2" ;;     # from watch_daemon only
cp-back)    lock; cp_back ;;         # the same
stop-all)   rm -f $AAON $CPON $AALATER $CPLATER; lock; stop_all || exit 1 ;;
reboot)
    rm -f $NOBOOT
    may_reboot
    rm -f $AAON $CPON $AALATER $CPLATER
    lock reboot
    stop_all                                # one of ours that hangs is no reason against it: the restart takes it away
    running $BTPID && no_reboot failed "stop failed"
    # The car's own hotspot settings not back is no reason either: their copy is on the disk, and a restart may be what the car needs
    rm -f $GUARD1; disk 0                   # asked for: does not count
    may_reboot                              # once more: the stop above takes up to a minute
    for t in /opt/car/bin/OnOffDSICommander /opt/core/bin/OnOffDSICommander; do
        [ -x $t ] && { echo "reboot: $t ecureset"; $t ecureset || no_reboot failed "status $?"; trap - 0; exit 0; }
    done
    for t in /opt/car/bin/OnOffDSICommander /opt/core/bin/OnOffDSICommander; do   # on the Evo it is on hu-jacinto
        # /opt is a link there (-> /mnt/application/opt), which does not resolve over /net
        [ -x /net/hu-jacinto$t ] || [ -x /net/hu-jacinto/mnt/application$t ] || continue
        { echo "reboot: on hu-jacinto $t ecureset"; on -f /net/hu-jacinto $t ecureset || no_reboot failed "status $?"; trap - 0; exit 0; }
    done
    no_reboot failed "OnOffDSICommander not found"
    ;;
probe|restore)
    if running $BTPID; then echo "stop first"; exit 1; fi
    ( helper $1 ) </dev/null
    exit $? ;;
idrive-places) $BIN --idrive-places </dev/null ;;   # only reads iDrive's program file
btlog) cat $BTLOG ;;
clusterlog) cat $CLLOG ;;
wifilog) cat $WFLOG ;;
cplog) [ -f $CPBTLOG ] && cat $CPBTLOG; cat $CPLOG ;;
status)
    if running; then pidin -p $pid ar; else echo "not running"; fi
    if running $BTPID; then pidin -p $pid ar; fi
    for f in $CLPID $CPPID $CPBTPID $LGPID $WFPID; do running $f && pidin -p $pid ar; done
    [ -f $APBAK ] && echo "the hotspot has our settings"
    pidin in
    $LM get layer 0x80000000
    ls -d /opt/aa /var/opt/aa 2>/dev/null && echo "WARNING: files outside RAM"
    ;;
clean)
    if running || running $BTPID || running $CLPID || running $CPPID || running $CPBTPID || running $LGPID || running $WFPID; then echo "still running: stop first"; exit 1; fi
    if [ -f $APBAK ]; then echo "the hotspot settings of the car are not back: run restore first"; exit 1; fi
    # Every file name the program uses in RAM, and the files we copied.
    rm -f $D/nbt-aad-* $D/nbt-aa-* $D/nbt-carplay-* $D/nbt-wifi-* $D/nbt-aad.log $D/aa.sh
    echo "left in RAM:"; ls $D | while read f; do case "$f" in nbt-aa*|nbt-wifi*|aa.sh) echo "$f" ;; esac; done
    ls -d /opt/aa /var/opt/aa 2>/dev/null && echo "WARNING: files outside RAM"
    ;;
*)  echo "start usb|wlan|bt|stick [NBT_NAME=value ...], restart, later <s>, cp-start, cp-stop, cp-restart, cp-later <s>, stop-all, reboot, probe, stop, restore, btlog, clusterlog, cplog, wifilog, idrive-places, status, clean"; exit 2 ;;
esac
exit 0
