# Changelog

Every version up to 1.8.4 has run in cars. Where no owner has reported on a single point yet, its entry says so.

| Version | State |
|---|---|
| 1.8.4 beta | Tested in a car |
| 1.8.3 beta | Tested in a car |
| 1.8.2 beta | Tested in a car |
| 1.8.1 beta | Tested in a car |
| 1.8 beta | Tested in a car |
| 1.7.6 beta | Tested in a car |
| 1.7.5 beta | Tested in a car |
| 1.7.4 beta | Tested in a car |
| 1.7.3 beta | Tested in a car |
| 1.7.2 beta | Tested in a car |
| 1.7.1 beta | Tested in a car |
| 1.7 beta | Tested in a car |
| 1.6 pre-release | Tested in a car |
| 1.0 to 1.5 beta | Tested in a car |

## Next version

Not released yet. Tested on a PC, not in a car yet.

- Without a cable over the car's hotspot: in one car the hotspot goes off after 10 to 20 minutes, and only Restart helped ([discussion 79](../../discussions/79)). Why is not known yet. Now our program asks the car every 10 seconds whether its hotspot is on.
  If it is off and a phone is still connected to the car's Bluetooth, it is switched on again, with our name, password and WPA2, and the phone can come back. If it goes off three times in a row, it stays off until Restart. The log says when it went off.
  To switch this off: `NBT_HOTSPOT_CHECK_S=0` in the file `settings`

## 1.8.4 beta

Runs in two F30 with CarPlay without a cable. In one of them the directions and the song now show in the cluster and head-up display; the correction for that came with 1.8.2 ([report](../../discussions/78)). In the other one the car's hotspot goes off after 10 to 20 minutes ([report](../../discussions/79)). The points below have no report yet.

- The touchpad on top of the controller works the phone: a swipe up or down is a turn of the controller, a swipe to the left or right is a tilt, and a double tap is a push. In Android Auto and CarPlay, for cars whose controller has
  a touchpad. Off at first: Settings > "Touchpad (test)" in both menus, at once, without Restart. Wish of several owners ([issue 32](../../issues/32))
- Android Auto that starts while the radio plays, after the car was parked for a while: only the radio was heard ([issue 58](../../issues/58)). The car had not yet told our program what it plays. Now our program asks the car,
  at each start, to tell it what plays and every change of it, and takes that back when it ends. `NBT_PLAY_SOURCE=0` switches this off too
- CarPlay calls: the other person should hear less of an echo ([issue 60](../../issues/60)). The microphone goes further down while the other person speaks, and stays down a little longer. If both speak at once, some of your words can be lost. "Save logs" now shows which of the car's
  microphone channels brings the echo, and how late. If the microphone is not free during a call, it is tried on until the call ends
- CarPlay's music at a low or middle volume was quieter than over Bluetooth. Now it only fades out just above the car's lowest volume
- Android Auto by cable: after three starts that came to nothing the phone had to be unplugged. Now it is asked again from time to time, and the menu says that unplugging helps. A phone that stands still while Google Assistant listens, or after many
  broken messages, is now noticed as it is at other times, and the connection is built up again
- CarPlay without a cable: the log now says when no iPhone is connected to the car's Bluetooth. Then CarPlay cannot start, and the menu stays at "Waiting for the iPhone"
- CarPlay without a cable: if the car has forgotten our service, or CarPlay did not start twice, it is announced again. Before, that was done only for Android Auto
- "Phone to front": a connection that broke while a camera or the parking view was on the screen counts too, and the phone comes back to the front. Pressing Open before the phone is there works also if the car sets its clock meanwhile
- Cluster: with the faster start its program could end when the car was not ready yet, and there were no arrows until Restart. Now it waits
- "Save logs" also lists the newer settings. If the disk is full, a setting that cannot be saved goes back to its first value. Installing again gives the hold of the controller a new try, if it had switched itself off
- For an update by hand: `menu.sh` stops with a message if a file could not be replaced, and brings the version number with it, if the new files have one

## 1.8.3 beta

Runs in a 435d F32 ([report](../../discussions/35)) and a 340i F30 ([report](../../discussions/51)), both with Android Auto without a cable and the faster start, in an F20 with a manual gearbox and CarPlay, where the picture now comes back after R ([issue 60](../../issues/60)), and in a 2015 F34 with both by cable ([report](../../discussions/75)). The correction for the radio works only partly, see below. The other points have no report yet.

- Settings: "Faster start (test): On / Off" in both menus, for the faster "Start with the car" of 1.8.2. Before, it needed a file over SSH. Off at first. It counts for both entries, from the next start of the car ([how](INSTALL.md#early-start)). Idea of ascapemusic ([discussion 35](../../discussions/35))
- CarPlay's directions in the cluster and head-up display, three small faults ([issue 69](../../issues/69)). If the end of a route could not be written, the old turn could stay for up to 2 minutes: now it is tried again after
  a second. A new route no longer begins with the distance and arrival time of the old one. When the iPhone names the next turn without a distance, the old turn's distance no longer stands beside it
- The controller, MENU, MEDIA, TEL and NAV work the phone in `NBTevo_E15413A` too, HMI version `3D1511-501-1533B Build 33`. The places come from an owner's "Save logs" ([discussion 43](../../discussions/43))
- Android Auto without a cable: when the ignition goes off and the head unit stays on, the car can forget our Bluetooth service, and the phone did not find us until Restart. Now it is announced again. Found and corrected by ascapemusic
  ([discussion 35](../../discussions/35), [pull request 73](../../pull/73)). Sometimes the phone also does not ask although the service is there: cause not known yet
- Android Auto: after RADIO the radio kept playing when Android Auto was back, although the phone played again ([issue 58](../../issues/58)). Now, when the phone starts to play while the car plays something else, our program asks the
  car once for the phone's sound. It does not in a call, or when you choose another source yourself. To switch it off: `NBT_PLAY_SOURCE=0` in the file `settings`. "Save logs" shows which sources the car plays.
  In a 340i F30 the phone's sound comes back after RADIO once play is pressed. If Android Auto starts by itself while the radio plays, the radio still goes on: 1.8.4 has a correction

## 1.8.2 beta

Runs in three cars. With Android Auto, F36: the buttons and cameras work, and BMW's own route stays in the head-up display ([discussion 70](../../discussions/70)). F33, by cable: the connection stays after a minute in iDrive's menu, and the arrival time shows ([discussion 43](../../discussions/43)). With CarPlay by cable, F21: music, messages and the buttons work ([discussion 71](../../discussions/71)). The other points have no report yet.

- Android Auto by cable: the connection was lost when iDrive had the screen for more than 15 seconds (reversing camera, parking view, iDrive's menu) and neither music nor a route was running on the phone. The phone
  sends nothing then, and our program took it for gone. Now it asks the phone, and while iDrive has the screen it ends the connection only if a phone that has answered before stops answering ([discussion 53](../../discussions/53))
- If a connection by cable does end because the phone went silent, the USB connection is reset, so that the phone can come back without being unplugged
- CarPlay without a cable, with CarPlay's own sound: the song, the iPhone's calls in the cluster and the directions of Apple Maps and Google Maps could be missing in the cluster and head-up display. The iPhone ends its
  Bluetooth link for them soon after CarPlay has started. Now they come over the Wi-Fi ([discussion 18](../../discussions/18), [discussion 46](../../discussions/46)). To switch it off: `NBT_CP_IAP_WIFI=0` in the file `settings`
- **Cars with a manual gearbox:** after the first R, the picture of CarPlay and Android Auto stayed away until the head unit was restarted, also with Open and Restart. Such a car says only "R" and "not R", and our program did not
  understand "not R". Now the picture comes back when the car is out of R and the parking view has closed. "Reboot head unit" in the menu works after R too. Cars with an automatic work as before ([issue 60](../../issues/60))
- Android Auto: a button pressed in the very moment when the phone got ready for the buttons could be lost
- A route in BMW's own navigation now goes first in the cluster and head-up display for as long as it runs. Before, the phone's route took the display back on long stretches without a turn, because BMW's navigation
  draws nothing there. When BMW's route ends, the phone's directions and the song come back ([discussion 53](../../discussions/53)). To have it as before: `NBT_BMW_ROUTE_FIRST=0` in the file `settings`
- Song in the cluster, 6WA clusters such as those of the 420d F32 and F33: our program needed 80 seconds to 2 minutes after every start before it showed a song, and a Restart or a route often began before that. Now it notes this
  kind of cluster once. From the next start on the song shows within seconds, as long as no route is running ([discussion 45](../../discussions/45))
- Directions in the cluster and head-up display: with a route that has an arrival time, 1.8.1 cleared them and drew them again every 20 seconds. Corrected ([discussion 45](../../discussions/45), [discussion 53](../../discussions/53))
- The arrival time and the distance to the destination never reached the cluster, in any version so far: our program stopped them by its own rules. Now it sends them. In an F33 they show in the cluster's on-board computer ([discussion 43](../../discussions/43)). To switch them off:
  Settings > **Arrival time**
- Settings: "Waze street names: On / Off" in both menus. Off: the cluster shows Waze's arrow and distance on CarPlay without the street name. It counts at once
- Settings: "Car position and speed: On / Off" in both menus. Off: the phone gets no position, speed, gear and handbrake from the car and uses its own position only. It counts from the next Restart of each entry
- "Start with the car", without a cable over the car's hotspot: it can begin as soon as the car's Bluetooth and hotspot are ready, instead of after a fixed 20 seconds, by ascapemusic ([pull request 55](../../pull/55)). Thank you!
  **Off at first**, until it has been tried in more cars. To switch it on: an empty file `start.early` in the folder `NbtAad4` ([how](INSTALL.md#early-start)). The first start after that still waits 20 seconds, to note the name of the car's own hotspot. An early start
  needs that same name, so that the car gets its own hotspot settings back. If an early start fails, it is tried once more at the old time. By cable and with a USB Wi-Fi adapter nothing changes
- The installer knows the software `NBTevo_E16072A`

## 1.8.1 beta

This version closes security gaps and corrects faults from three new checks of the whole code. We know of nobody who has used one of the gaps. It runs in ten cars. Reports: ([discussion 72](../../discussions/72), [discussion 35](../../discussions/35), [issue 60](../../issues/60), [discussion 53](../../discussions/53), [discussion 56](../../discussions/56), [discussion 43](../../discussions/43), [discussion 17](../../discussions/17)). In the last one, a 420d F33, the song now shows in the cluster. The other points below have no report yet.

**The song in more 6WA clusters** ([discussion 17](../../discussions/17), [discussion 46](../../discussions/46))

- Some 6WA clusters give other sizes for their fields than the ones we knew, so our program never dared to show the song there. Logs from two cars showed it. Now it knows this third kind, also with **Cluster** on
  Automatic. After each start the song can take about 2 minutes to appear, and while a route is running the directions use that place
- The 420d F32 without a cable needs a second correction, because the song does not arrive over Bluetooth there. That one is not in this version

**Security**

- CarPlay without a cable: another device that knows the hotspot's password could disturb a session, take a part of it, or ask for things that only the iPhone in use may have. Now only the iPhone of the session
  gets them, and only from its own address
- Android Auto without a cable: a device that is not a phone could fill the memory during the first messages. There is a limit now, and a connection that fails there ends at once
- The network library for the cable and for USB Wi-Fi adapters has the correction of a published fault, and a limit for packets that arrive in the wrong order
- USB Wi-Fi adapter: a device without the password could keep phones out by asking again and again. This is much harder now: one device can hold the place for 6 seconds at most
- The installer connects only over the car's cable when it found the head unit there, and it remembers the head units that have this project on them. If another one answers, it asks before it sends the password
- "Save logs" also takes out a name you gave the hotspot or a phone, the hotspot's key, the network name of a USB Wi-Fi adapter, and VINs that begin with LB or X4. Three lines of our logs no longer have such details

**Faults**

- When the program behind the picture hung so deep that it needed more than a second to end, nobody started it again. Now it is started when it is gone, also after Stop or Restart, and never a second one beside it
- CarPlay by cable could stop about 15 seconds after it had come back by itself, and several new connections in a row could disturb each other
- When a second iPhone took over, the first one's Telephone and Audio could stay off in the car. They are also put back after a power cut
- Music could start by itself on the next iPhone, after a call on the one before
- An Android phone that connected while iDrive had the screen (reversing camera, parking view, "Phone to front: Never") was told the wrong thing about who has the screen. What phones do then is not known
- An Android phone that is connected but shows no picture yet, for example a locked one: the controller stays with iDrive now
- When an Android phone left while an iPhone was waiting, CarPlay could stay behind iDrive until Open
- Cluster: after a short dropout nothing was drawn until the next turn. It is drawn again now. The street of the turn before no longer stays, and no "straight on" shows before the first turn
- CarPlay's sound: when the car's sound output was away for some seconds, it could stay silent. Now it is asked for again
- A menu entry could switch itself off after one power cut while iDrive was starting. Now only two failed starts in a row do that. After a failed start you can press Open again at once
- "Reboot head unit" also works when the car does not take its own hotspot settings back. Before, it was refused, though a restart can help then
- "Reboot head unit" looks at the gear and at a running software update once more right before the restart, and the menu says if it did not happen
- The phone's picture could go 2 seconds late for the reversing camera when CarPlay's program hung
- CarPlay by cable did not start any more after its pairing file was damaged, for example by a power cut. Now it pairs again
- The wireless start of Android Auto could be held for ever by a phone that kept talking without an answer. The time limits no longer depend on the car's clock
- Stop within the first 20 seconds after the start did not stop "Start with the car"
- A controller button could stay pressed in the next CarPlay session, and the next route could begin with the last arrow of the one before
- With two cameras open one after the other, choosing the phone's picture over the first one also hid the second
- A USB Wi-Fi adapter of any kind that hangs is noticed after about 10 seconds and started again, also while no phone is connected. A single lost request no longer ends the connection
- A wireless connection over a USB Wi-Fi adapter could fail when the last message of its start got lost
- Without a cable over the car's own hotspot: if the car's own hotspot name or password has an apostrophe in it, our program cannot put it back later. So it leaves the hotspot alone now and does not start. Use a cable or a
  USB Wi-Fi adapter there, or take the apostrophe out if iDrive lets you change it
- German menu texts: eight of them corrected by ascapemusic ([pull request 49](../../pull/49)). Thank you!
- The installer: after a copy that was cut off, the disk looked full at every new try
- The installer says clearly not to restart when the connection is lost while the files are switched over. An uninstall that was cut off can be done again, and it says if the iPhone's Telephone and Audio are still off in the car

## 1.8 beta

One owner has run it in a BMW 420d F32 with CarPlay without a cable: the connection works as before ([report](../../discussions/45)), and the cluster shows the number of the exit at a roundabout and the smaller speed limit sign ([photo](../../discussions/46)). In a 420d F33, RADIO opens iDrive's radio again ([report](../../discussions/17)). The other points have no report yet.

- The controller, MENU, MEDIA, TEL and NAV work the phone in cars with `NBTevo_C14484J` too, and iDrive's menu should no longer move behind the phone's picture. This is a third HMI version,
  `3D1503-490-1440H Build 32`. The places come from an owner's "Save logs" ([report](../../discussions/41)). It works in that owner's F22; TEL was not pressed
- **Private details in the logs:** CarPlay's log named the iPhone's address, its device number and its owner's name for it, and "Save logs" left them in. The log no longer has them, and "Save logs" also takes them out of
  logs of older versions that are still on the head unit. If you have posted logs with CarPlay in them, you may want to delete the file from your post
- CarPlay refuses a session to a device that has not paired. Before, only its picture and sound were refused, but the session still opened ports and started threads ([issue 42](../../issues/42), found by vodaaak). Tested on a PC only
- **Roundabouts in the cluster** ([discussion 46](../../discussions/46)): when the phone gives only the exit's number, as Waze on CarPlay does with a number in a circle, the cluster now shows the circle with that
  number. Before, it guessed the direction from the number, which was wrong at many roundabouts and mirrored where they drive on the left. Where the phone gives the direction, the arrow stays. Seen in a 420d F32
- **The RADIO button** opens iDrive's radio again while a phone is on the screen. Before, it opened the phone app, as TEL does ([issue 7](../../issues/7), [discussion 17](../../discussions/17)). NAV, or MEDIA pressed
  twice, brings the phone's picture back. Seen in a 420d F33
- Settings: "MENU double press: On / Off" in both menus. On, as before: MENU once is the phone's start screen, twice iDrive's menu. Off: MENU opens iDrive's menu at the first press, and MEDIA, TEL and NAV
  still work the phone. It counts at once, for both phones. Tested on a PC only
- **Smaller speed limit sign** beside the arrow on 6WA clusters, about a quarter less wide and high, and a little more room for the arrow ([discussion 46](../../discussions/46)). Seen in a 420d F32
- **Faults found when we went through the whole code again.** None of them was reported from a car, and the fixes are tested on a PC only:
  - Android Auto: after one refused wireless connection every later one was refused too, until Restart
  - Android Auto without a cable: a phone that left while its microphone was open could keep the session for minutes. A connection that never becomes a phone ends too
  - The hotspot went off under a phone that was using it when the car refused to announce Android Auto anew. Now it stays on, and we ask again
  - When the car's own connection service ended, our Bluetooth helper took a whole processor and no phone could connect any more. Now it connects again by itself
  - A power cut while the car's hotspot settings were being saved could stop every later start, also by cable
  - After Android Auto or CarPlay without a cable, when the car was switched off without Stop, a later start by cable could fail every time, and "Reboot head unit" too. An owner's log with 1.7.4 shows it. Now the car's
    hotspot settings are put back first, and the cable does not wait for that
  - CarPlay: when a new session broke off early, the last picture of the one before stayed on the screen
  - CarPlay without a cable: when a new session took over from an old one, the old one could take a connection that the new one needs, and the new one then failed
  - CarPlay's own sound came up to 2 seconds late by cable and 4 seconds late without one, after some seconds of silence in the music
  - CarPlay's own sound could switch itself off for good when it started before the car's sound system was ready
  - Directions and the song in the cluster are now those of the phone on the screen. With an iPhone and an Android phone both guiding, they could get mixed up
  - "Reboot head unit" could be allowed while driving, when the car for a moment sent no gear
  - If the program behind the picture ends by itself or hangs, it is started again, up to three times, and iDrive gets the controller back meanwhile
  - "Save logs" left the next street and the song that is playing in the zip, and street names in logs of 1.6 and older. It takes them out now

## 1.7.6 beta

- iDrive's keys 1 to 8 can open Android Auto and Apple CarPlay: highlight the entry in the Multimedia menu and hold a key until iDrive has stored it. With the entry's phone connected, the key should go straight
  to the phone's picture; without a phone it opens the entry's page, where Settings and the other rows are. Choosing the entry with the controller always opens the page. A key does not bring the picture
  over the reversing camera, the parking view or another camera. No owner has reported on the keys yet, so we do not know whether iDrive tells our program about them. If it does not, a
  key opens the page
- **Security:** a device that knows the Wi-Fi password could crash CarPlay with a damaged sound packet, or worse. This needed CarPlay's own sound without a cable. Such packets are now refused. Found by TJ of
  Mini Tuna in a security review of the code
- From the same review: Android Auto takes nothing but the first messages before the connection is encrypted, and unfinished messages can no longer fill the memory. CarPlay keeps at most 8 connections open
  and closes old ones that are not in use. It also closes a connection that has not paired within 60 seconds, and the old one when a new session takes over ([issue 42](../../issues/42)). With a USB Wi-Fi adapter, a known trick for slipping in foreign packets is refused, and no password is made without real random numbers. CarPlay runs with this in a MINI F54 and a 420d F33; no report for Android Auto and for the adapter yet
- Android Auto without a cable, or over a USB Wi-Fi adapter, now takes only a phone that shows a certificate signed by Google for Android Auto. Other devices are refused, and the menu says *this phone is not
  accepted*. By cable nothing changes, so wireless Android Auto adapters still work. If a real phone should be refused, `NBT_AA_ANY_PHONE=1` in the file `settings` of `NbtAad4` turns the check off; please send
  us the logs. No owner has reported on this yet
- CarPlay without a cable: when the iPhone's Wi-Fi was switched off, or the iPhone was carried away, its last picture stayed on the screen for good. Now the session ends after about 10 seconds
  without a sign of the iPhone, iDrive has the screen again, and CarPlay waits for the iPhone. `NBT_CP_GONE_S` in the file `settings` changes the time, 0 turns it off ([issue 7](../../issues/7)).
  Works in a MINI, and CarPlay comes back by itself when the Wi-Fi is on again
- **Restart** pressed several times started as many restarts, one after the other: the head unit got very slow, and the phone was cut off again each time. Now there is one at a time, and the
  menu says *Starting...* until it is done (issue 7). No owner has reported on this yet
- CarPlay's own sound: after some restarts a car refused the address it needs, and sound and calls stayed on Bluetooth. Now another address is tried (issue 7). No owner has reported on this yet
- R, then N: the phone's picture came over the parking view after 5 seconds. Now the parking view stays for as long as park assist is on. With a manual gearbox the picture is back when park assist
  ends, or with **Open** ([issue 38](../../issues/38)). No owner has reported on this yet
- The installer knows the software `NBTevo_C14484J`

## 1.7.5 beta

- The reversing camera: with the car in reverse already when our program starts, the phone's picture could cover the camera until the next gear change, unless the parking sensors were on. The car
  tells a gear only when the selector moves. Now the menu entry hands over the gear that iDrive knows from its start on, and the picture stays away in reverse, also after a lost connection to the
  car's bus. Found by TJ of Mini Tuna in the code ([issue 37](../../issues/37)). If iDrive does not say the gear either, it is as before. In a MINI F54 and an F22 our program gets the gear
  from iDrive at its start (P and N), and in the MINI the picture goes away in reverse. No owner has reported yet on selecting R
  right after the engine start, before our program runs
- The installer can leave out the files for USB Wi-Fi adapters: a switch in its window, or `--no-wifi-adapter` on the command line. That saves about 5 MB on the head unit, and files from an earlier
  installation are removed. The next update asks whether to leave them out again. If the Connection row in the car says *Wi-Fi adapter (USB)*, the installer stops and changes nothing. In
  use in an F22, where CarPlay works without these files
- "Save logs" takes one more private thing out: the head unit's hardware address in the name it gives itself on the network. And the part "Settings" in `overview.txt` now lists what is
  chosen in the menu; until now it was always empty. Passwords stay out. Seen in the logs of an F22

## 1.7.4 beta

- The controller, MENU, MEDIA, TEL and NAV work the phone in cars with `NBTevo_E16202A`, `NBTevo_E16382A` and `NBTevo_E17235A` too, and iDrive's menu no longer moves behind the phone's picture. All three have the same
  HMI version, `3D1511-501-1533C Build 45`. The places come from two owners' "Save logs" and were checked in the program itself. Owners of an F34 with
  `NBTevo_E16382A`, an F36 with `NBTevo_E16202A` and a MINI with `NBTevo_E17235A` say that the buttons work the phone
- Android Auto without a cable: when the phone's first try to join the car's Wi-Fi fails, the next one should come sooner. In the log of an `NBTevo_E16382A` the car then refused the phone for
  31 seconds. Now the old Bluetooth link is closed on our side too, the service is announced anew after the first refusal, and nothing waits 20 seconds for a phone that has said it did not get in.
  Why the first try fails is not known, and that part can still take about half a minute. The log now has the car's whole answer. No owner has reported on this yet
- The installer knows the software `NBTevo_D15182I` and `NBTevo_E15501A`
- If the head unit's data disk is full, the installer offers to move the navigation's recorded trips (`trails.sqlite`, `trips.sqlite`) to the head unit's hard disk. It copies them, compares the
  copies, removes the originals and restarts the head unit; then you press Install again. Without your yes nothing is touched. It worked in an F36
- Correction: iDrive 4 does not refuse USB adapters with Wi-Fi and Bluetooth in one, such as the TP-Link Archer T2UB Nano. "Save logs" said so in 1.7.1 to 1.7.3 wherever the head unit's USB program has
  a certain message in it. That program only writes the message and goes on

## 1.7.3 beta

- CarPlay with its own sound and calls: while it runs, the iPhone's "Telephone" and "Audio" are switched off in the car's Bluetooth settings, and afterwards back to
  what they were. Before, the car connected them again every second or two, and Siri moved there and was cut off. As long as CarPlay's data for the cluster comes over
  Bluetooth, "Audio" stays on; by cable both go off at once. After a power cut they are put back at the next start
- Because of that, an Android phone no longer takes over by itself from such a CarPlay when the iPhone's Bluetooth is switched off. Press Stop in Apple CarPlay first
- The installer finds the head unit's IP address by itself, on the ENET cable only. It asks for no password for that and sends none. An address that you typed stays
- Song in cluster: tried now also on a 6WA cluster that has only the older fields, such as in an F36, while no route is running. A trial: it may not show there. The setting is
  Off at first, as before. It shows in the head-up display of that F36 by cable; three other cars with a 6WA report no song
- "Save logs" looks in iDrive's program file for the places that MEDIA, NAV, TEL and MENU need to work the phone. It only reads, and writes addresses and checksums into
  `overview.txt`. The buttons themselves still work the phone only with the software `NBTevo_D15252I`
- The TP-Link Archer T2UB Nano, Wi-Fi and Bluetooth in one, is tested in a car with `NBTevo_D15252I`, and owners report that a T2U and a T2U Nano work
- README and guides: where the buttons and the song work, the first reports with a USB Wi-Fi adapter and with CarPlay's own sound by cable, and that "Save logs" needs SSH open

## 1.7.2 beta

- Settings: "Volume bar: On / Off" in both menus. Off: our bar is not drawn over the phone's picture, for example in a MINI, which shows the volume in its light
  ring. iDrive's own bar on its own screens stays. Counts at once
- CarPlay's own sound, without a cable: play / pause goes by whether music really plays. Before, play soon after a pause could lose up to 1.5 seconds of the music
- CarPlay's own sound and Siri: the car's Bluetooth links to the iPhone are closed again within about 0.2 seconds, not up to 3, so Siri should no longer move to
  them. And while Siri thinks, the car's own source no longer plays in between
- Calls over CarPlay: background noise from the other person, such as a street or a car, no longer turns your microphone down in the middle of your words. And
  less of the other person's voice should come back to them as an echo
- CarPlay's log says for every turn what the iPhone sent and which arrow was made of it, without street names
- "Save logs" found no USB program on the first head unit it was tried on. It now looks on the head unit's own side, in more folders
- The installer knows the software `NBTevo_E17235A`

## 1.7.1 beta

New:

- Settings: "MINI screen: Off / On" in both menus, for a MINI's round frame. On: the phone's picture is 1200 wide, with 40 px black on the left and right. Off at
  first. Restart Android Auto or CarPlay after a change
- "Save logs" says whether the head unit's USB program refuses adapters with Wi-Fi and Bluetooth in one, such as the TP-Link Archer T2UB Nano. It only
  reads, and nothing of BMW's file goes into the logs. (Its answer "refuses" was wrong, see 1.7.4)
- USB Wi-Fi adapters: the firmware for all of them is one file on the head unit, not ten. An update deletes the ten old ones. Firmware for Wi-Fi 6 and 7 that you
  added yourself stays
- The installer knows the software `NBTevo_E15413A`

Fixed:

- CarPlay's own sound: the music can be turned down to silence. Before, the car stopped at 25%
- CarPlay's own sound: the car's Bluetooth music link is kept closed all the time, so the iPhone should no longer move its music there by itself
- CarPlay without a cable: next / previous on the steering wheel no longer cuts the start of the song. The old song plays on for a moment, as after a skip on the iPhone

## 1.7 beta

New:

- The MENU button while a phone's picture is on the screen: once opens the phone's start screen, twice within 0.7 seconds opens iDrive's
  menu. On iDrive's own screens, after you left the phone's picture, once brings the phone back. Only with the HMI version the
  controller hold knows. The row "MENU, MEDIA, TEL, NAV" gives
  all four back to iDrive
- CarPlay by cable has its own sound and calls, with the microphone. The iPhone need not be on the car's Bluetooth. The row "Sound and calls"
  now counts for the cable too. If the car refuses the sound three times, it goes back to Bluetooth until CarPlay's Restart
- An Android phone gets in while CarPlay runs and the iPhone's Bluetooth is off. An iPhone that is still on Bluetooth keeps its place
- Settings: "Arrival time: On / Off" for the instrument cluster
- USB Wi-Fi adapters, for cars without a Wi-Fi antenna: a third choice in the row "Connection", "Wi-Fi adapter (USB)". Android Auto and CarPlay then run
  without a cable over the adapter's own network, and the car's hotspot is left alone. For most Wi-Fi 4 and 5 adapters with a Realtek or MediaTek chip
  ([INSTALL.md](INSTALL.md#usb-wi-fi-adapters))
- Android Auto: Google Assistant hears the car's microphone
- The phones get the car's position, direction and speed, for their maps
- Speed limit in the cluster from Waze on Android Auto too, not only on CarPlay
- Settings: "Song in cluster: On / Off": the song's name and how far it is. Off at first
- Settings: "CarPlay calls in car: On / Off". Off at first. While CarPlay has the calls, the steering wheel's phone button shows the
  iPhone's recent calls in the cluster: the roller chooses, a push calls. A call shows who it is, with Accept, Reject and Hang up. iDrive
  goes on showing the iPhone as connected
- The phone's picture steps aside for the side cameras and night vision
- The menu speaks the language of the car: English, German, Spanish, French, Italian, Portuguese, Russian, Polish, Hungarian or Turkish
- The logs of the last starts are kept on the head unit after a restart, and "Save logs" takes them along
- For testing only: a switch that takes the microphone for CarPlay calls after the car's own processing, see [How it works](app/docs/how-it-works.md)
- The Windows installer looks at the free space first. If the head unit's data disk is full, it says so and changes nothing
- The installer knows the software `NBTevo_E16202A`

Fixed:

- Waze on CarPlay: distances in Cyrillic letters
- The iPhone is asked again for its directions when none come
- Android Auto by cable waits 15 seconds for a slow phone, not 5. Over Wi-Fi it stays at 5
- An iPhone that comes up at the slow USB speed
- The logs leave out more: the end of the VIN in the car's and the hotspot's name, street names, and speed and direction while driving
- CarPlay's second address on the hotspot is taken back when CarPlay ends

## 1.6 pre-release

The same functions as 1.5 beta. It was made as a test build and has been tested in cars since, also with the head unit software
`NBTevo_E15413A`, `NBTevo_E16202A`, `NBTevo_E16382A` and `NBTevo_E17235A`.

- The Android Auto program is smaller and does the same as before

## 1.5 beta

New:

- Settings: "Day / night: Automatic / Day / Night". Automatic follows the car's lights once their values can be read, until then the phone decides
- Settings: "Phone to front: Always / At start / Never": whether a phone that connects takes the screen
- Settings: "Voice button held: Phone / Car"
- Settings: Android Auto's picture size in five steps: Smallest, Small, Medium, Normal, Large
- The status line says which step a connection is at, for example "CarPlay: the iPhone joins the Wi-Fi"
- Siri and the voice of the directions can speak at the same time
- A Windows installer of its own, with its source

Fixed:

- The first pairing of an iPhone failed about once in 128 times. It is also faster now
- The car setting its clock while CarPlay runs no longer disturbs the connection
- Long CarPlay routes: arrows after the 64th turn, lanes after the 16th lane picture
- CarPlay's arrows: roundabouts by the number of the exit, ramps, U-turns and roundabouts in left-hand traffic. Turns the iPhone has not
  described yet show no arrow instead of a wrong one
- The microphone is opened again when the car takes it away in a call, or refuses it at first
- The logs in memory have a size limit
- Small state files can no longer be read half written

## 1.4 beta

New:

- Android Auto's picture moves evenly over Wi-Fi: each picture is shown when it is due, held 60 ms at most (`NBT_VIDEO_SMOOTH=0` turns it off)
- The steering wheel's phone button answers and ends calls over CarPlay. Only without a cable, with CarPlay's own sound
- CarPlay's pictures take less work

Fixed:

- Waze's arrow, distance and speed limit on CarPlay were not found with "Driver's side: Right"
- An iPhone that falls behind no longer holds up the keys or a new connection. Quick turns of the knob are added up, and an iPhone that has
  stopped answering is given up after 20 s
- The arrival time in the cluster no longer runs away while the phone sends nothing new
- An old CarPlay connection can no longer get in the way of the next one

## 1.3 beta

New:

- CarPlay's own sound without a cable: music, Siri, directions and calls. If the car refuses it, the sound goes back to Bluetooth
- Menu row "Sound and calls: CarPlay / Bluetooth", for Apple CarPlay only
- The microphone is turned down while the other person speaks, against echo
- MEDIA, TEL and NAV work the phone from the start while its picture is on the screen: what is playing, the phone app, the navigation app. The
  menu row can still give them to iDrive
- NAV, and MEDIA pressed twice, bring the phone's picture back from iDrive's own screens
- The steering wheel's roller changes songs while CarPlay's own sound plays: up next, down previous, press play / pause
  (`NBT_WHEEL_SONGS=0` turns it off)
- Waze's street names in the cluster, Latin and Cyrillic (`NBT_WAZE_NAMES=0` turns them off)
- The speed limit in the cluster is a round sign with a red ring
- New page **Settings** in both menu entries, one choice for both phones: speed limit in the cluster, driver's side, car brand BMW / MINI /
  Rolls-Royce (the icon on CarPlay's home screen, and what Android Auto is told). For Android Auto also the picture size

Fixed:

- TEL opened the phone's map instead of its phone app
- CarPlay by cable: a network fault no longer crashes the CarPlay program

By cable, sound and calls stay on Bluetooth.

## 1.2 beta

New:

- The MEDIA, TEL and NAV keys can work the phone (menu row)
- BACK with nothing to go back to opens the phone's home screen, in Android Auto and CarPlay
- Instrument cluster: its type is found automatically (Off / Automatic / 6WA / 6WB), new arrows, and the arrival time
- Waze on CarPlay: arrow, distance and speed limit are read off the picture
- CarPlay picture for MINI screens (`NBT_MINI=1`)
- Protection against restart loops: after three quick restarts in a row, the head unit starts once without Android Auto and CarPlay

Fixed:

- The controller no longer moves iDrive's menu behind the phone's picture, also in a call
- iPhone 17 / 18 Pro stay connected on the cable
- Two security holes in CarPlay's connection closed

## 1.1 beta

New:

- Apple CarPlay and Android Auto by cable
- Menu row "Connection: Wireless / Wired (USB)" in both menu entries

## 1.0 beta

The first version:

- Android Auto and Apple CarPlay without a cable, over the car's own hotspot, each with its own menu entry
- Directions in the instrument cluster
