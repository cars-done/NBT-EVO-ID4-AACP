# How it works on iDrive 4

For developers: what is known about this head unit, and why the programs do things the way they do.

The project also runs on `NBTevo_D15182I`, `NBTevo_E15351B`, `NBTevo_E15413A`, `NBTevo_E15501A`, `NBTevo_E16202A`, `NBTevo_E16382A` and `NBTevo_E17235A`, but the details here come from **one car**: `NBTevo_D15252I`, HMI `3D1507-490-1508J Build 38`, 6WA instrument cluster. Versions 1.0 to 1.7.3 ran in cars. Points
marked **(open)** were read in BMW's programs or tested on a PC, and not confirmed one by one in the car. If you can confirm or
correct one, please [tell us](../../CONTRIBUTING.md).

## The parts

```
phone --Wi-Fi or USB--> nbt-aad      Android Auto; owns the picture, the controller, Bluetooth and the hotspot
iPhone -Wi-Fi or USB--> nbt-carplay  CarPlay; hands its picture to nbt-aad
                          |
iDrive menu: NbtAad4, NbtCarPlay4 --> aa.sh starts and stops the programs
```

| Part | Source | What it does |
|---|---|---|
| `nbt-aad` | `app/src` | Android Auto session, H.264 to the screen, controller and buttons, Bluetooth helper, instrument cluster |
| `nbt-carplay` | `app/src/carplay` | CarPlay session, sound, microphone, iPhone by cable |
| `nbt-wifi` | `app/src/wifi` | The network on a USB Wi-Fi adapter: driver, access point, DHCP. Runs only while an entry is set to it |
| `libNbtAad4.so`, `libNbtCarPlay4.so` | `app/rhmiapp_id4` | The two menu entries. They run inside iDrive |
| `aa.sh` | `app/tools/id4_test` | Start, stop, restart, settings, reboot |

## The head unit

| | |
|---|---|
| Hardware | OMAP5, 2x Cortex-A15 at 1.5 GHz, 2 GB memory, QNX 6.5.0 |
| Screen | 1280x480. iDrive is surface 256 on layer `0x80000000` |
| Two processors | SSH ends on `hu-jacinto`. iDrive, Bluetooth, the hotspot, USB and our programs are on `hu-omap` |

- The files of `hu-omap` are under `/net/hu-omap`. Links below `/opt` and `/var` do not resolve there: use `/net/hu-omap/fs/sda0/opt/...`
  (system, read only) and `/net/hu-omap/fs/sda1/opt/hmi/data/ID4` (the same as `/var/opt/hmi/data/rw`, writable).
- `on -f /net/hu-omap CMD` runs a command there.
- SSH is OpenSSH 5.2: `ssh-rsa` host key, `hmac-sha1`.
- Missing: `date`, `cksum`, `touch`, `head`, `tail`, `wc`, `dirname`. `grep` has no `\|`.
- `libc.so.3` has no `popen` / `pclose` (see `tools/nosdk/popen.c`). Link the GNU `libstdc++.so.6`.
- A library that iDrive has open cannot be written over ("Resource busy"). Renaming a new file over it works.
- `/dev/shmem` has no rename. Small state files there are written in one `write()`, filled up with line ends to the old length, then cut.
- Restart: `OnOffDSICommander ecureset` on `hu-jacinto`, BMW's own planned restart ([idrive-reboot.md](idrive-reboot.md)). **Never `/sbin/shutdown`.**

## Menu entries

- iDrive reads `Plugins/<Name>/<Name>.manifest` when it starts. A new or changed entry needs a restart of the head unit. A changed program
  only needs Restart in the menu.
- An app can have exactly one top page.
- The app framework is the one of 2015: `PluginApp` takes four arguments and its virtual table has 28 slots. The slots are compared with the
  framework's own functions at load. On other software there is then no entry, instead of a wrong call inside iDrive.
- An entry that did not get through its start twice in a row (files `loading`, then `loading2`) switches itself off (file `crashed` in its folder). Once alone can be a power cut. Installing again gives it a new try.

## Controller and buttons

- The controller always reaches iDrive too. So the menu entry puts its own function into the event queue of iDrive's main thread (virtual function
  7 of `CHmiProcUnit`, `0xac9530` in this HMI) and leaves out turn, push, tilts and BACK while a phone's picture is on the screen. MENU, MEDIA, TEL and NAV
  only if they are the phone's (menu row). OPTION always goes through.
- It is put in only if the code at all known places is byte for byte the known one. **Every HMI version needs its own addresses**
  (`kLayouts` in `rhmiapp_id4/idrive_key_hold.hpp`). Known: `3D1507-490-1508J` (`NBTevo_D15252I`) and `3D1511-501-1533C`, which is the same
  file in `NBTevo_E16382A` and `NBTevo_E17235A`; "Save logs" of an `NBTevo_E16202A` shows the same version and the same places. Since 1.8 also `3D1503-490-1440H` (`NBTevo_C14484J`), from "Save logs" alone; it works in an F22. 1.8.3 adds `3D1511-501-1533B` (`NBTevo_E15413A`), also from "Save logs" alone, not in a car yet. Without them iDrive's menu moves behind the phone's picture.
- `nbt-aad` has to renew it: after 1.5 s without a sign of it, iDrive has the controller back. If iDrive goes down twice within 20 s, the file
  `keyhold-crashed` turns it off until the next install, which gives it a new try. The file `no-key-hold` turns it off by hand, for good.
- Another iDrive version has these places elsewhere. `nbt-aad-id4 --idrive-places` (`aa.sh idrive-places`, asked for by "Save logs") looks for them in iDrive's program file
  (`src/idrive_places.hpp`): it compares checksums of the instructions without their addresses. It only reads the file and prints addresses and checksums.
- MENU once is the phone's start screen, twice within 700 ms iDrive's menu. `nbt-aad` and the hold work that out each for themselves, with the
  same class (`MenuTwice` in `src/keys_back.hpp`). Settings, "MENU double press: Off" (file `menu-twice.off`): every press is iDrive's. `nbt-aad` looks at each press, the hold each second.
- MEDIA, TEL and NAV work the phone while it is on the screen. The TEL button comes as key bit 6, which the decoder calls MAP. The RADIO
  button comes as bit 3, which it calls COM: a MINI's log has both, and owners say that RADIO did what TEL does (up to 1.7.6). iDrive gets RADIO always.
- **The controller's touchpad** (`src/car/touch_pad.hpp`), not in a car yet. It says nothing until it is switched on: function C41 of block E5 instance 01, a Set to address 3002, the only request `nbt-aad` sends to the controller. It goes out
  when the phone's picture gets the controller and once more 3 s later, only with the file `touchpad.on` in `NbtAad4` (Settings, "Touchpad (test)"), and never as "off": iDrive uses the pad for its handwriting. With a finger on the pad, C44 then
  brings two positions every 80 ms. Swipes become turns (300 units, then every 500) and tilts (one for each touch), two short taps a push. A single tap does nothing, and for 0.7 s after the controller was used the pad does not count: the hand lies on it.
  The log has `[Pad]` lines, the first 150 messages as they came.
- The steering wheel's phone button is MOST message 15/02 function 400, the roller C30 / C31.

## Picture

- iDrive 4 has no `mm-renderer`. The picture goes through the OMAP5's own decoder
  (`libdce.so.1`, `src/video/dce_player.cpp`), straight into the buffers of an NV12 window: no copy, no conversion.
  1280x720 at 30 pictures a second takes about 6 ms per picture.
- The phone draws 1280x720 with everything that matters in the top 480 rows.
- **The reversing camera needs the same video pipeline.** Decoder and window exist only while a phone may be on the screen. Reverse gear, parking
  view, a camera, or a lost connection to the car close them. If the decoder stops answering, the program ends itself so that the camera gets the pipeline.
- iDrive changes its layer order on its own, for example for a call. The picture is put back.
- Android Auto by cable: while iDrive has the screen, a phone without music and without a route sends nothing at all, not even a ping (seen in an F36's log). `nbt-aad` then sends pings of its own
  (`askSilentPhone` in `src/aa_session.cpp`). It also asks up to five times early in the session, until the phone has answered once: otherwise a phone that dies while it still plays would
  hold its place. A phone that has never answered one is not taken for gone while iDrive has the screen; a pulled cable ends the session by itself. Whether real phones answer is not known yet.
  Otherwise 15 s of silence end the session, and the USB connection is reset.
- `src/video/frame_pace.h` holds early pictures back for up to 60 ms, so that uneven ones over Wi-Fi are shown evenly.
- Day / night, Automatic: `controls.headlights` says 0 for lights off and 1 for on, seen in cars. On is night, off is day. `controls.lights` is only written to the menu entry's log.

## When the program ends or hangs

- `nbt-aad` writes a number that goes on once a second into `/dev/shmem/nbt-aad-state` (the fourth word). When it stands still for 8 s, the menu entry gives the controller back to iDrive. When it stands
  still for 25 s, `aa.sh` (`watch_daemon`) ends the program, and waits until it has really gone: one that waits for the video or the USB can take longer, and a second one beside it would not work.
- Stop and Restart send TERM, then KILL, and wait up to 30 s after that for `nbt-aad` and `nbt-carplay` (5 s for `nbt-wifi` and the cluster's). If one is still there, no second one is started beside it; `nbt-aad` comes back by itself once
  the old one has gone. Only a new `nbt-wifi` or cluster process may start beside an old one.
- A program that ended without Stop is started again by `aa.sh`, up to 3 times until the next start by hand. What happened is in `nbt-aad-id4-watch.log`.

## Bluetooth and hotspot

- The router for the car's services (`/dev/scp_pss`) can end our connection. `src/gcf_client.cpp` then opens a new one, and `src/id4_bt.cpp` registers everything again. The hotspot stays as it is meanwhile.
  Why a car would do that is not known, and it is not seen in a car **(open)**.
- The Bluetooth service takes only one service that phones can call (type DevB). Android Auto has it. CarPlay's are only published (DevA), and the
  car calls the iPhone.
- Withdraw a service **before** disconnecting its phone. The other way round the phone is back at once.
- After a link that ended, the car can refuse the same Android phone for about half a minute (`NBTevo_E16382A`; the reason is not known). `src/id4_bt.cpp` closes the ended link
  with `BSS_USPP_Disconnect`, and after the first refusal withdraws and announces the service once. CarPlay's are announced again after the 2nd and every 4th refused call, and after two starts that came to nothing. Whether that ends the refusals is not seen in a car yet **(open)**.
- An iPhone has one iAP2 link, and BMW's music program takes it right after pairing. To get it: `BSS_GAP_ServiceDisconnect` for `BtCtrl` / `IAP1`,
  then `BSS_USPP_Connect`.
- The car's own hotspot settings are saved before ours are set, and put back on Stop (`src/id4_bt.cpp`). A name or password with an apostrophe cannot be put back by that way, so then nothing is changed and the start fails.
- The hotspot can go off while we run: in one car after 10 to 20 minutes (the cause is not known), and the car does it with the ignition. Since the version after 1.8.4 `src/id4_bt.cpp` (`HotspotWatch`) asks `IEEE80211_getRF` every 10 s (`NBT_HOTSPOT_CHECK_S`, 0: never). Off twice in a row, and a phone on the
  car's Bluetooth: our settings are read back, set again if the car has dropped them, and the radio goes on. Three times at most until it has stayed on for 5 minutes. The file `nbt-aad-id4-hotspot.back` then tells nbt-aad to make a new listening socket, and `aa.sh` to start
  nbt-carplay anew (`cp-back`), as both listen on addresses that went with the hotspot. Not in a car yet **(open)**.
- "Start with the car" waits 20 s (`aa.sh`, `car_wait`). **Early start**, off at first: only with the file `start.early` in `NbtAad4` (the menu's row Settings > "Faster start (test)" makes it), and only over the car's hotspot. The car is then asked each second, for at most 20 s, whether Bluetooth answers, the hotspot is off, and its name is the same twice in a row and the one of the last start after the
  whole time. That one is in the file `start.name` (for root only, the end of the VIN hidden). Why: the settings that are saved have to be the car's own. In many cars the hotspot is called "Marvell Micro AP", the Wi-Fi chip's own name; whether other cars
  show that one while they load is not known **(open)**. Without `start.name` or with another name it takes the whole 20 s. Another name is noted by itself at that start. Not covered: a name given for the first time after the last start (delete `start.name` then), and a hotspot that the owner
  left on, but that the car has not switched on yet when it is asked.
- With both entries on "Start with the car", one by cable or USB Wi-Fi adapter and one over the hotspot, both take the whole time. An entry goes at once only when the other one's hotspot is up already. With `NBT_VERBOSE=1` the name is not
  noted, as the log has it in full then, and so there is no early start.
- The firewall lets phones in on TCP 80, 8082 and 8100 and on UDP 53 only, and is **not changed**. 80 is BMW's, CarPlay uses 8082, Android Auto 8100.

## CarPlay

- The Apple chip is at `/dev/i2c/i2c_1/acp` on `hu-omap`. Its certificate ended in 2022; the iPhone accepts it.
  `acp: write of register 0x10 failed` in the log is harmless.
- Start: iAP2 link, identification, authentication, hotspot name and password (5702 / 5703), start (4301), then pairing and an encrypted session.
- iOS offers sound only as a full set: music, Siri, directions and calls together.
- **Sound without a cable:** UDP 53 on the car's address is taken, so CarPlay gets a second address on the hotspot's network and
  sends sound, microphone and clock over port 53 there. The sound goes to `input_stereo_3`, with connection `b8` of BMW's ConnectionMaster (MOST function
  block 03, build 0x053, remove 0x054).
- **Android Auto's sound** is the car's own Bluetooth source, `c7` in the original NBT. When the phone starts to play and the car has been on another source for a second, `src/phone_source.hpp` asks the same block once to build `c7` (again
  if refused, three times in all), not in a call and not when the driver chooses a source meanwhile. Nothing is removed. Each change of the car's sources is a line "[Sound]" in `nbt-aad.log`. The car sends its table of sources (C03) only when it changes, so after a cold
  start with the radio on nothing came. Since 1.8.4 `nbt-aad` puts itself on the block's list for this one property (03/00, 0x001 Set: 01, our address, 0C 03): the answer is the table as it is, then one with each change. Three times at most without an answer, again when MOST was away, and taken back at the end (02). A plain Get is refused by the original NBT. `NBT_PLAY_SOURCE=0` in the file `settings`: only the line, nothing is asked. After RADIO it works in an F30 with 1.8.3; the list works in an original NBT, in an iDrive 4 **(in a car: open)**.
- The car turns `b8` down to 25 of 100 at most, and that is still heard. So `nbt-carplay` fades the music out over the car's last 6 steps above it (25 to 31; up to 1.8.3 16 steps, and music at a low volume was too quiet): silence
  at 25, full loudness from 31 on. Directions, Siri and calls are left as they are **(how it feels in a car: open)**.
- During such a session the car's own hands-free and music links to the iPhone are closed, and asked for again afterwards. They come back within seconds, so they are
  looked for five times a second and closed again: with the music link there for some seconds, the iPhone moves its music to it. What makes them come back is not
  known **(open)**.
- Siri has no sound stream while it thinks, up to 10 s in a log. The car's connection is kept for that time, by the iPhone's speech state (`speechMode` in
  `modesChanged`), at most 20 s. In that log Siri's answers were only 0.2 to 1 s long or missing. That the hands-free link takes them is likely, not proven **(open)**.
- After next / previous on the steering wheel all sound is played on; the stream does not say where the new song starts. For tests: a number of
  milliseconds (100 to 3000) in `/dev/shmem/nbt-carplay-skip-ms` drops the waiting sound and what arrives for that long, as before (1000).
- After three refusals of the sound in a row, the next session leaves sound and calls on Bluetooth.
- The microphone has no echo canceller of the car's in its way, so it is turned down while the other person speaks. Speaking is what stands out of the other side's
  steady noise. Up to 1.7.1 that noise counted too, and chopped the driver's words: seen on a PC with made-up levels, in a car **(open)**. The log line
  `mic: down ... % of the last 10 s` tells how much. Since 1.8.4 it goes down to a fortieth, until 350 ms after the other side's last word, and the other side's peak is kept for 350 ms: on a PC
  about 90 % of an echo is then held back also when it comes 300 ms late **(in a car: open)**. While both speak at once, part of the driver's words is lost, as before, and now they are fainter. The line `mic: the far end ...; channel: its level, how late, how much alike` gives those three for each of the microphone's four channels. It counts only
  while the other side speaks or has just spoken. The car's own sound on a channel is 50 to 100 ms late, near 100 % alike and not on the channel next to it; an echo through the air is later, less alike and on both microphones. Only channels 0 and 1 go to the iPhone. The sound router's setup names an
  `output_mono_MIC_Prepro`, a microphone the car has worked on (44100 Hz). `NBT_CALL_MIC` tries it for calls; whether programs like ours may open it, and what it brings, is
  not known **(open)**. If it brings nothing, the usual microphone is taken within the same call. The log line `mic: ... level` tells.

## The iPhone in the car's Bluetooth settings

While CarPlay has its own sound, the car connects its hands-free and music links to the iPhone again and again. `src/id4_bt.cpp` closes them, but the iPhone moves Siri to the
hands-free link as soon as that is there. So `src/car/phone_link.hpp` takes the ticks off in the car's Bluetooth settings, as iDrive's own menu does it. The numbers and the
order are the same in iDrive 4's program. **Not seen in a car yet (open).**

- MOST function block 54, instance 00: C13 sets the ticks (01 telephone, 02 audio, 04 data, 10 additional telephone), C12 disconnects, C11 connects (1 telephone, 3 audio).
- `id4_bt.cpp` says which iPhone in `/dev/shmem/nbt-carplay-bt-phone`, and how far: `tel` while our iAP2 link over Bluetooth is alive, which needs Audio and carries song,
  calls and directions; `both` when it has ended, and by cable. In the logs of four cars (MINI F54, F36, F22, F32) it ended 0.05 to 0.5 s after the car's last sound link to the iPhone had been closed,
  nearly every time. See the next section.
- Given back 4 s after CarPlay, and when `nbt-aad` ends. `phone-ticks.off` in the folder `NbtAad4` is there from before the first request until the car has answered the last
  one, so after a power cut the next start does it. `phone-ticks.user` has the driver's own choice, if he made one in iDrive while `nbt-aad` ran; else both go on. Both files have the
  phone's Bluetooth address in them and are not part of "Save logs".
- `NBT_PHONE_TICKS=0` in the file `settings` leaves the ticks alone. The closing of the links goes on either way.

## Song, calls and directions without Bluetooth

While CarPlay has its own sound, the iPhone's iAP2 link over Bluetooth ends right after the start (the section above), and with it song, calls and the directions of Apple and Google Maps.
The iPhone means that link to go on inside the CarPlay session. `src/carplay/cp_iap2_air.c` does that. **Tested with a pretend iPhone on a PC only (open).**

- The iPhone names `iAPChannel` in its first SETUP (iOS 26.6 to 27.2.1 in our logs). We take it, only with CarPlay's own sound and without a cable. Then it asks for a stream of type 130 and
  connects to the port in our answer. Our bytes go to it as the command `iAPSendMessage`.
- `cp_iap2.c` begins on it from the start, with identification and the chip, but without a CarPlay start. The Bluetooth link is let go for it. If nothing comes within 20 s, Bluetooth is tried again.
- With the car's hotspot there is one port for all connections. This one is known by its key, so it can't be taken for the picture's. One that says nothing is kept until it is clear.
- `NBT_CP_IAP_WIFI` in the file `settings`: `0` = off, as up to 1.8.1; `2` = the iPhone's messages are not answered, in case an iPhone does not like that.
- Inside the session nothing is sent twice and the link is not given up for a missing acknowledgement: TCP brings it, and an iPhone can stop reading for 25 s.
- The Wi-Fi lost and the iPhone back over Bluetooth, with nothing over the Wi-Fi since and for 3 s: the old session ends at once, and the new Bluetooth link is served. A session that was heard after Bluetooth had come back is left alone, also in a gap later on.
- When the session is over and an old Bluetooth link is still there, `nbt-carplay` asks for a new one with `/dev/shmem/nbt-carplay-relink`; `id4_bt.cpp` does it only when no session is up.
- In the log `nbt-aad-id4-cp.log`: "the iPhone's data link goes on over the Wi-Fi", then "identification accepted" and "authentication succeeded" once more.

## MINI screen

Settings, "MINI screen" (file `mini-screen.on`, `NBT_MINI=1` for the programs), read at each phone's Restart. Android Auto: insets of 40 px left and right,
the video stays 1280 x 720. CarPlay: a view area 1200 wide that starts at 40. The Waze reader looks 40 px further in.

## The iPhone's calls in the car

Off at first: Settings, "CarPlay calls in car" (file `carplay-calls.on`). The way is the original NBT's, tested in a car there. Function blocks and layouts were compared
with iDrive 4's own program and are the same. **Not seen in an iDrive 4 car yet (open).**

- `src/carplay/cp_phone.h` asks the iPhone for its recent calls, favourites and signal, and hands over "call this number" and "end". If the iPhone refuses that,
  CarPlay starts without it.
- `src/car/car_calls.hpp`: the list and the call, sent to the cluster as iDrive does it (MOST function block CA, C01 to C03).
- `src/car/phone_show.hpp`: the car's hands-free link to the iPhone is closed then, and iDrive would say that no phone is there. It is told what it hears
  with a phone connected (blocks 50 and 54). When a phone really connects, or CarPlay is over and none comes, it has the truth again.
- `allowExact()` in `src/most/client.*` lists the only functions `nbt-aad` may send for this, for the ticks above, and for the arrival time in the cluster (`src/id4_cluster.cpp`), for the controller's touchpad (`src/car/touch_pad.hpp`), and for being told the car's table of sources (`src/phone_source.hpp`).
- Names and numbers are in RAM only, readable by root, gone with the session, and never in a log.

## Cameras

Reverse is the gear's message. The car sends it only when the selector moves, so until then iDrive's own `driving.gear` counts: the menu entry writes it to
`/dev/shmem/nbt-aad-gear` and sends it (`gearKnown` in `src/car/gear.hpp`). iDrive said it in the second it started, in the logs of three cars, always in P. A manual gearbox
says only 2 in R and 0 out of it (log of an F20): 0 straight after R is the way out of reverse there, and says nothing in a car that has said N, P or D (`src/car/manual_gear.hpp`).
The menu entries decide it, with `/dev/shmem/nbt-aad-automatic` for both, as one of them often misses the first P. Side view is block E2 function 691, night vision E2 / 663 (`src/car/cameras.hpp`): read out of iDrive's program. Side view
works in an F36 with `NBTevo_E16202A` (log and report, 1.7.2). Night vision was **not seen in a car yet (open)**: cars with iDrive 4 only have it if it was retrofitted. Each change is logged. Open in the menu brings the phone's picture back over a camera until that closes.

## Position and speed

`src/car/gps.*` and `src/car/vehicle.*` read what the car's own programs send each other. Android Auto gets it as sensor messages, CarPlay as the NMEA sentences it asks for
(`src/carplay/cp_location.c`). Positions are never written to a log.

## By cable

- Android Auto uses USB accessory mode (`src/usb_direct.cpp`, `src/usb_accessory.cpp`). iPhones are never touched by it.
- For an iPhone, BMW's iPod handler is ended first, then the iPhone is asked for its CarPlay mode (request 0x52). It leaves and comes back; the car stays
  the USB host. "Trust This Computer?" is asked once.
- CarPlay's network over the cable is the program's own (lwIP). The car's network and firewall are not used.
- BMW's USB program grants extra current, which makes some iPhones leave USB again. `cp_power.c` takes it back.
- CarPlay's own sound and calls (`nbt-carplay --usb --sound`) go through the same network, no hotspot needed. `nbt-aad --id4-bt sound` closes the
  car's own hands-free and music links to that iPhone and asks for them again afterwards. Works in an F36 and a MINI F54 (reports); in an M235i with `NBTevo_E15501A` the sound did not play, cause not known **(open)**.
- Android Auto's sound and calls stay on Bluetooth, so that phone has to be paired too.

## USB Wi-Fi adapter

Works in cars since 1.7, with the adapters marked in the [README](../../README.md#wi-fi-adapters). The same drivers run on the original NBT (x86, QNX 6.5).

```
phone --Wi-Fi--> adapter --USB--> nbt-wifi --TCP 8100 ended here, relayed--> nbt-aad on 127.0.0.1:8100
                                     |
                                     +--all other frames, 127.0.0.1:30571--> nbt-carplay --stick (its own lwIP)
```

- `nbt-wifi` drives the adapter through `libusbdi`, in its own process. The head unit's network, firewall and hotspot know nothing of this network, and no file of BMW's is changed.
  So a hole in the firewall is not needed either.
- The network: 192.168.105.1/24, the phone gets .10 to .99 by DHCP, one phone at a time. WPA2 with AES. Channel 36, or 6 for an adapter without 5 GHz.
  The password is made once and kept in `NbtAad4/wifi.psk`.
- **Android Auto:** `nbt-wifi` has an lwIP of its own with the only listener, port 8100, and hands each connection on to `nbt-aad`. That one then listens on 127.0.0.1 only and
  takes nobody else (`NBT_AA_STICK=1`). `nbt-wifi` also answers ARP, so both phones' programs can come and go.
- **CarPlay:** every other frame goes to `nbt-carplay --stick`. It has a second lwIP with IPv4 for them, next to the IPv6 one for the cable. The start of the session (4301) is
  held back until the iPhone is heard on the Wi-Fi.
- **Bluetooth** stays the car's. While the network is up, `/dev/shmem/nbt-wifi-ap` has its name, password, channel and address; `nbt-aad --id4-bt` gives the phones these instead of the
  hotspot's. The hotspot's settings are not touched then, unless the other entry uses it.
- `aa.sh` starts `nbt-wifi` with the first entry that needs it and ends it with the last. It ends itself after the adapter was pulled out, because the USB stack only then lets go of everything, and
  is started again.
- The USB watchers for phones skip every adapter `nbt-wifi` knows (`src/usb_sticks.hpp`), as some stop answering when asked whether they are a phone.
- An adapter is left alone for its first 5 seconds (not one with an RTL8821AU, whose start is not hurt by it). On the original NBT, BMW's media launcher resets an unknown USB device 2 to 3 seconds after it appears.
- **Adapters with Wi-Fi and Bluetooth in one** (TP-Link Archer T2UB Nano, `0bda:c820` or `2357:013c`): `nbt-wifi` finds the Wi-Fi part, which is not the first interface. On the original NBT, `io-usb` refused
  the whole device, because the Bluetooth sound has endpoints of size 0 ("Endpoint has wMaxPacketSize of zero" in the system log). With that check changed the adapter ran there. Nothing like it is done
  here, and it is not needed: iDrive 4's `io-usb` (ARM, 2014-11-12, the same file in `NBTevo_E16202A`, `NBTevo_E16382A` and `NBTevo_E17235A`) has the same words, but writes them into the system log and goes
  on; the original NBT's (6.5.0 SP1, January 2013) goes back with an error at that place. Afterwards the size is only divided by when something is sent to such an endpoint, and nobody uses the adapter's
  Bluetooth. This was read in the program; in a car the adapter is tested with `NBTevo_D15252I`, whose `io-usb` we have not seen. "Save logs" of the installer tells which one a head unit has (`usb_program` in
  `installer/headunit.py`). In 1.7.1 it found no `io-usb`, though it runs: it read over `/net`, where a folder that is a link leads elsewhere.
- Linux's drivers read numbers at odd addresses. ARM allows that if the system does. `nbt-wifi` tries it at its start, asks the system for it if needed, and says the result in its log
  ("reading numbers at odd addresses").
- `aa.sh wifilog` shows the log; `nbt-wifi --probe` names the adapter that the USB stack sees.

## Instrument cluster

- 6WA or 6WB is told from the cluster's answers. Only the 6WA was seen in a car **(6WB open)**. There are three kinds of 6WA: with the newer fields, with only the older ones, and one that answers 0 x 0 for field 15 and about
  176 x 126 for the picture in field 5. The third is believed only after 5 such answers, at least 15 s apart, so the song needs about 2 min there; then it is kept in the file `cluster.third` (`yes`). If the cluster later gives other sizes, that is taken back (`no`), and it goes the long way again. The song was seen on it in a 420d F33 with 1.8.1.
- iDrive's own route goes first. The cluster program sees iDrive draw (its answers from the cluster) and gives way for 20 s, but between two turns iDrive draws nothing for minutes. So the menu entry also watches
  iDrive's property `navigation.guidanceStatus` and writes it to `/dev/shmem/nbt-aad-bmwroute` with iDrive's process number; a file from an iDrive that is gone does not count. While it says 1, no directions, song or arrival time of ours are
  sent. At the route's start iDrive has 3 s to draw over what is ours, then it is cleared. That 1 means a running route is not seen in a car yet **(open)**; each value is in the menu entry's log.
- Waze on CarPlay gives the car no directions. Its turn card, street name and speed limit are read off the picture (`src/cluster/screen_nav.cpp`), at low
  priority and only while the Cluster row is on. A street name is shown only if every letter is clear, and is never written to a log.
- Each phone's directions have a file of their own in `/dev/shmem`: `nbt-aad-nav.state` (Android Auto, or Waze's card in a CarPlay session) and `nbt-carplay-nav.state` (the iPhone). The cluster shows those of
  the phone whose session is on.

## Switches for testing

One `NBT_NAME=value` per line in the file `settings` in the folder `NbtAad4` on the head unit. They count from the next Restart and go over the menu's Settings page.
`NBT_WIRELESS` is not one of them: the row **Connection** decides that, and a line with it is left out.

| Switch | |
|---|---|
| `NBT_VIDEO_SMOOTH=0` | Show pictures as they come |
| `NBT_WAZE=0` | Read nothing off the picture |
| `NBT_WAZE_NAMES=0` | No street names from Waze; `1`: always, whatever the Settings page says |
| `NBT_BMW_ROUTE_FIRST=0` | iDrive's own route has the cluster only while it draws, and 20 s after |
| `NBT_SPEED_LIMIT=0` | No speed limit sign |
| `NBT_CAR_GPS=0` | The phones use their own position only |
| `NBT_CAR_SPEED=0` | No speed, gear and handbrake for the phones |
| `NBT_CAMERA_ACTION=0` | The phone's picture stays over side cameras and night vision |
| `NBT_MIC_ECHO=0` | CarPlay calls: the microphone is never turned down. The other person may hear an echo |
| `NBT_CALL_MIC=/output_mono_MIC_Prepro` | CarPlay calls: the microphone after the car's own processing, for one test call |
