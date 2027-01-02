# What to try in a car

Versions 1.0 to 1.8 have been tested in cars. M3 works in a BMW F22 with `NBTevo_C14484J` and CarPlay. For M1 a MINI and that F22 have shown that our program gets the gear at its start; nobody has reported on R selected before our program runs. N3 works in a BMW F34 with `NBTevo_E16382A` and Android Auto, in a BMW F36 with `NBTevo_E16202A` and CarPlay and in a MINI with `NBTevo_E17235A` and CarPlay, and N5 in a BMW F36. Z5 to Z8 work in a MINI with CarPlay without a cable (Z6 without a route). Z2 and Z3 work in a BMW F36 by cable, in the head-up display. X1 to X3 work in a MINI with CarPlay without a cable, and X4 with CarPlay. In a BMW F36 with 1.7.2 F works for music, and T with
Side View. A Wi-Fi adapter (W2 to W5, without details) works in a BMW 428i. The other steps in the first eight tables have no report from a car yet. The tables after them are for another car or software, and to see that what worked before still does. Reports are welcome, good and bad.

Park the car, gear in P, for everything that does not need a drive. On a drive the passenger does the testing, never the driver.

**In the next version**

| | Do this | Should happen |
|---|---|---|
| V1 | A phone without a cable over the car's hotspot, for an hour or more, parked or on a drive | The connection stays. If the car's Wi-Fi goes off, the phone is back by itself within about a minute. Save logs in any case, please |
| V2 | The same: switch the ignition off, wait a minute, and switch it on again. Then the same, but leave the car and lock it | The phone comes back after the first. After the second the head unit goes to sleep as always |

**New in 1.8.4**

| | Do this | Should happen |
|---|---|---|
| T1 | A car whose controller has a touchpad, parked, a phone's picture on the screen, Settings > **Touchpad (test)**: On. Swipe down slowly, then quickly, then up. Then left and right. With each phone | Down and up move the highlight or the list as a turn of the controller does, a long swipe by several steps. Left and right do what a tilt does, once for each swipe |
| T2 | The same: tap once. Then tap twice, quickly | Once: nothing. Twice: as a push of the controller |
| T3 | The same: turn, push and tilt the controller for a few minutes as usual, with the hand on it | Nothing moves twice, and nothing opens that you did not choose |
| T4 | MENU twice. In iDrive, write a letter on the touchpad where you can enter text, for example a destination. Then back to the phone | iDrive reads the letter as before. The swipes work the phone again |
| T5 | Settings > **Touchpad (test)**: Off | The touchpad does nothing on the phone's screen |
| T6 | Radio on, then leave the car parked for an hour or more. Start it with the radio still on, and let Android Auto start by itself. If the phone does not play, press play | The phone's music plays within about 15 seconds, not the radio. Save logs in any case, please |
| T7 | CarPlay, "Sound and calls" on CarPlay: a call of 2 minutes, parked, the volume as usual. First the other person speaks alone for 20 seconds while you say nothing, then the same with both of the car's microphones covered. Then you speak, then both at once. Ask about echo and about missing words | Little or no echo. No words of yours missing, except perhaps while both speak at once. Save logs in any case, please |
| T8 | CarPlay, "Sound and calls" on CarPlay, music: turn the volume from the middle slowly down to the lowest | It gets quieter evenly, and is silent at the lowest. At a low volume it is about as loud as over Bluetooth |
| T9 | Android Auto by cable with a phone that is locked and has never been used with the car. Wait two minutes, then unlock it and answer its questions | Android Auto starts by itself within about a minute, or the menu says "Unplug the phone and plug it in again" and that helps |

If the touchpad does nothing, or too much: swipe and tap a few times, then Save logs, please.

**New in 1.8.3**

| | Do this | Should happen |
|---|---|---|
| U1 | Android Auto with music. Press RADIO and wait until the radio plays. Then go back to Android Auto with NAV or Open, and press play if the phone does not start by itself | The music of the phone plays again within a few seconds, not the radio. Save logs in any case, please |
| U2 | Listen to the radio with Android Auto on the screen and the phone paused, for 5 minutes. Then press RADIO while the phone plays | The radio stays on, both times |
| U3 | `NBTevo_E15413A`, a phone's picture on the screen: turn, push and tilt the controller, press BACK, MENU once, MEDIA, TEL and NAV. Then MENU twice | They work only the phone. MENU twice opens iDrive's menu |
| U4 | Android Auto without a cable. Switch the ignition off, and on again after about 10 seconds, so that the head unit stays on | Android Auto connects again by itself, within about a minute. If not: Save logs before you press Restart |

**New in 1.8.2**

| | Do this | Should happen |
|---|---|---|
| Q1 | Android Auto by cable, no music app open and no route: select R (foot on the brake) or open iDrive's menu, and stay there for a minute. Then go back to the phone | The phone's picture is back at once, without unplugging. If not: Save logs |
| Q2 | CarPlay without a cable, "Sound and calls" on CarPlay, **Cluster** on Automatic or 6WA, Settings > **Song in cluster** On. Play a song for 3 minutes | The song shows, and stays. CarPlay, its sound and Siri work as before. Save logs in any case, please |
| Q3 | The same, with a route in Apple Maps, then in Google Maps | Arrow, distance and arrival time in the cluster or head-up display |
| Q4 | The same, with a call from outside. Then switch the iPhone's Wi-Fi off and on again, and wait for CarPlay | The call shows and works as before. After the return the song and the directions are there again |
| Q5 | **Cluster** on. Start a route in BMW's own navigation and one on the phone. Drive a stretch of some kilometres without a turn, then end BMW's route | The cluster and head-up display show BMW's route only, also on the long stretch. After its end the phone's directions come within half a minute. Save logs in any case, please |
| Q6 | Waze on CarPlay with a route, Settings > **Waze street names**: Off, then On again | Off: arrow and distance stay, the street name goes. On: it is back at the next turn |
| Q7 | Settings > **Car position and speed**: Off, then Restart. Drive with a route on the phone. Then On and Restart again | The phone finds its way with its own position. With On it is as before |
| Q8 | "Start with the car" on, without a cable, over the car's hotspot. First switch the faster start on: Settings > **Faster start (test)**, with 1.8.2 a file ([how](INSTALL.md#early-start)): without it the start waits 20 seconds as before. Do not press Open or Restart during the first start after that. Start the car four times, each time after it has slept, and take the time until the phone's picture | The first start as before. The next three are faster or as before, never slower |
| Q9 | Only in a car with a Wi-Fi menu: write down the name and password of the car's own hotspot. With the faster start on, after an early start as in Q8, press **Stop** in both entries and look again. Then the same with the car's own hotspot switched on before the car was switched off | Name and password are the same as before |
| Q10 | As Q8, with the faster start on, on a free, level place: select R right after the engine start, foot on the brake, and stay in R for a minute | The reversing camera stays on the screen all the time |
| Q11 | A route on the phone, **Cluster** on, Settings > **Arrival time** On. Look at the cluster's on-board computer and the head-up display for some minutes. Then end the route | Arrival time and distance to the destination show, and go at the end of the route. The arrow does not blink every 20 seconds. Please write where they show, or that they do not |
| Q12 | A 6WA cluster, **Song in cluster** On, no route: play a song for 3 minutes, then press Restart and play again | The first time the song can take 2 minutes. After the Restart it shows within about 20 seconds |
| Q13 | A car with a manual gearbox, on a free, level place, the phone's picture on the screen: select R for some seconds, then neutral, and wait until the parking view has closed. Then select R, press **Restart** while in R, and take R out again | In R the screen is the car's. Out of R, once the parking view has closed, the phone's picture is back, both times |

**New in 1.8.1**

| | Do this | Should happen |
|---|---|---|
| J1 | Connect each phone as you always do, without a cable, by cable or over a USB Wi-Fi adapter. Three times, also after the car has slept | It connects as before, not slower |
| J2 | CarPlay with its own sound: music, Siri, directions and a call. Then walk away with the iPhone and come back | All of it works as before |
| J3 | "Start with the car" on: start the car and press Stop within 20 seconds | It stays off |
| J4 | Parked, gear in P: Reboot head unit, twice | The head unit restarts as before. If the menu says *No reboot now*: Save logs |
| J5 | Finish a route, then start another one. A 6WA or 6WB cluster | The new route begins with its own arrow |
| J6 | A phone's picture on the screen: select R, then the side view camera if you have one, then drive on | The camera is there at once each time, and the phone's picture comes back |
| J7 | A USB Wi-Fi adapter plugged in, no phone near for half an hour, then a phone | It connects as before |
| J8 | Save logs with the installer, and look for the names of your hotspot and phones | They are taken out |
| J9 | A 6WA cluster that showed no song so far: Settings > **Song in cluster** On, **Cluster** on Automatic, no route running. Play a song for 3 minutes. Then the same with **Cluster** on 6WA | The song shows in the cluster or the head-up display, at the latest after about 2 minutes. If not: Save logs while it plays |
| J10 | CarPlay by cable: pull the cable out for a second, plug it in again, and wait half a minute | CarPlay comes back and stays |
| J11 | CarPlay's own sound without a cable: choose iDrive's radio, then go back to CarPlay and press play on its screen | The radio plays until then, and the music comes back |
| J12 | "Phone to front: Never": connect an Android phone, then press Open | The phone's picture comes, and the controller works it |

**New in 1.8**

| | Do this | Should happen |
|---|---|---|
| L1 | CarPlay with its own sound, with a cable and without: play a video with silent parts, or pause for 10 seconds and play on. Five times | Sound and picture stay together. Before, the sound could be 2 to 4 seconds late after a silence |
| L2 | An iPhone and an Android phone, both guiding a route, one of them on the screen, then the other | The arrow in the cluster is the one of the phone on the screen |
| L3 | A long drive with each phone | The picture never freezes for good. If it does: wait half a minute, note whether it comes back by itself, then Save logs |
| L4 | Stop, then wait 2 minutes | It stays off |
| L5 | Parked, gear in P: Reboot head unit, twice | The head unit restarts as before |
| L6 | Waze on CarPlay, a route with roundabouts (a passenger looks, or take a photo when parked) | Waze shows a number in a circle: the cluster shows the circle with the same number and no arrow. Waze shows an arrow out of the circle: the cluster's arrow points the same way |
| L7 | The speed limit sign beside the arrow, also with 100 or more | Smaller than before, and the number can still be read. A photo helps |
| L8 | The phone's picture on the screen: press RADIO. Then NAV. With each phone | RADIO: iDrive's radio opens and the phone's picture goes. NAV: the picture is back. TEL still opens the phone app |
| L9 | Settings > MENU double press: Off. The phone's picture on the screen: press MENU once, then NAV, then MEDIA. Then On again and press MENU once. In both entries | Off: MENU opens iDrive's menu at the first press, NAV brings the picture back, MEDIA works the phone. On: MENU opens the phone's start screen |

**New in 1.7.6**

| | Do this | Should happen |
|---|---|---|
| K1 | Multimedia menu, highlight Android Auto, hold key 1 until iDrive confirms. The same with Apple CarPlay and key 2 | iDrive stores both. Please tell us which name and icon it shows when you touch the key |
| K2 | No phone connected: press key 1 from the radio, the map and the main menu | Android Auto's page opens each time |
| K3 | Phone connected, iDrive on the screen: press the key of that phone's entry, again from the radio, the map and the main menu | The phone's picture comes at once. If only the page opens: wait 10 seconds and Save logs |
| K4 | Phone connected: open the entry with the controller | Its page opens, not the phone's picture |
| K5 | One phone connected: press the key of the other entry | That entry's page opens, and the connected phone is not disturbed |
| K6 | On a free, level place, foot on the brake, phone connected: select R, then press the key | The reversing camera stays on the screen |
| K7 | Switch the car off, wait until the head unit sleeps, start again | Both keys are still stored |
| P1 | Android Auto without a cable: connect as always, drive for a while, stop and connect again | It connects as before. Please save the logs: they name the phone's certificate. "This phone is not accepted" is a fault, please report it |
| P2 | If you have a USB Wi-Fi adapter: the same over the adapter | The same |
| P3 | Android Auto by cable, and with a wireless Android Auto adapter in the USB port if you have one | Both connect as before |
| P4 | CarPlay without a cable: play music for some minutes, use Siri, leave the car and come back a few times | Sound without gaps, and it connects each time |
| G1 | CarPlay without a cable, parked: switch the iPhone's Wi-Fi off in its Settings, not in the Control Center. Wait 20 seconds | After about 10 seconds iDrive is back on the screen, nothing is frozen |
| G2 | Then switch Wi-Fi on again and wait a minute. If CarPlay does not come: press **Restart** once | CarPlay connects. Please tell us whether Restart was needed |
| G3 | After that: play music, use Siri, make a call | All of it in CarPlay. Telephone and Audio in the car's Bluetooth settings go off and come back as before |
| G4 | Press **Restart** five times quickly | The menu says "Starting...", the head unit stays quick, and CarPlay connects once |
| G5 | CarPlay without a cable on a long drive, also with the iPhone locked and without music | It never ends by itself. If it does: Save logs |
| G6 | On a free, level place, foot on the brake, phone connected, parking sensors on: select R, then N, and wait 20 seconds | The parking view stays on the screen. The phone's picture is back when park assist ends, or with **Open** |

**New in 1.7.5**

| | Do this | Should happen |
|---|---|---|
| M1 | "Start with the car" on, the phone paired. On a free, level place: start the car, select R at once, foot on the brake, and stay in R for a minute while the phone connects | The reversing camera stays on the screen all the time. The phone's picture comes only after you leave R. If not: Save logs |
| M2 | The same, but select P or N after half a minute | The phone's picture comes when iDrive closes the camera or the parking view, as before |
| M3 | Only without a USB Wi-Fi adapter: switch off "Install the files for USB Wi-Fi adapters" in the installer, then Install. Later install again with the switch on | The phone works as before, and Connection offers no Wi-Fi adapter. The second time it asks whether to leave them out again |

**New in 1.7.4**

| | Do this | Should happen |
|---|---|---|
| N1 | Android Auto without a cable, three cold starts: note the time from the start of the car to the phone's picture. If one takes longer than a minute: Save logs before you switch the car off | The picture comes by itself. If the first try fails, the second follows soon |
| N2 | `NBTevo_E16202A`, `NBTevo_E16382A`, `NBTevo_E17235A`, or since 1.8 `NBTevo_C14484J`, since 1.8.3 `NBTevo_E15413A`, a phone's picture on the screen: turn, push and tilt the controller, press BACK, then open iDrive's menu with MENU twice | The controller works only the phone. iDrive's menu is where you left it |
| N3 | The same cars, "MENU, MEDIA, TEL, NAV" on Phone: press each of them once, with each phone | MENU: the phone's start screen. MEDIA: what is playing. TEL: the phone app. NAV: the navigation app. If one still opens iDrive's menu: Save logs |
| N4 | The same cars: drive for half an hour as usual, also with the reversing camera | iDrive does not restart by itself. If it does, please tell us at once and send the logs |
| N5 | Only if the installer says that the disk is full and offers to move the recorded trips: say yes, wait for the restart, open SSH again if needed, press Install once more | It installs. The navigation works as before |

**New in 1.7.3**

| | Do this | Should happen |
|---|---|---|
| Z1 | Start the installer first, then plug in the ENET cable, ignition on | Within a minute or two: "Head unit found at ...", and the right address in the field |
| Z2 | A 6WA cluster, no route: Settings > Song in cluster: On, play music with a phone | The song's name in the cluster or head-up display, and a bar. **On a 6WA with only the older fields this is a trial.** Please tell us what you see, also "nothing", with a photo |
| Z3 | The same, then start a route, end it, and switch the setting Off | The directions look as before. After the route the song is back. Off: BMW's own display is back |
| Z4 | Any software other than `NBTevo_D15252I`: open SSH, press Save logs, and send the zip | `overview.txt` has a part "Places for the buttons in iDrive". It changes nothing in the car |
| Z5 | CarPlay without a cable, "Sound and calls" on CarPlay, wait a minute, then look at the iPhone in the car's Bluetooth settings | "Telephone" is off. "Audio" is off too, or still on: both are right, please tell us which |
| Z6 | The same: ask Siri five things with long answers, then make a call of 2 minutes. A route too, if you have a 6WA cluster | Every answer is whole, the call stays in CarPlay, and the directions are in the cluster as before |
| Z7 | CarPlay > Stop, or walk away with the iPhone. Wait half a minute and come back | "Telephone" and "Audio" are as they were before, and a normal call over the car's Bluetooth works. CarPlay connects by itself the next time |
| Z8 | CarPlay runs: park, switch the ignition off and leave. Next drive | CarPlay connects by itself as before. If not: look whether "Telephone" and "Audio" are on, and Save logs |

**New in 1.7.2**

| | Do this | Should happen |
|---|---|---|
| Y1 | Settings > Volume bar: Off, back to the phone's picture, turn the volume. Then On again | No bar over the picture, and the volume still changes. With On it is back, without a Restart |
| Y2 | CarPlay without a cable, music playing before it connects: play / pause on the steering wheel, and again after 2 to 5 seconds | The music goes on at once, nothing is missing |
| Y3 | CarPlay without a cable, "Sound and calls" on CarPlay, the iPhone also on the car's Bluetooth, music on: hold the voice button and ask Siri something with a long answer, such as the weather. Five times | The whole answer comes from the car's speakers, no other source plays in between, and the music goes on after it. If not: Save logs, and note the time |
| Y4 | "Sound and calls" on CarPlay: a call of 3 minutes with somebody in a noisy place, such as a street or another car. Let the passenger do the talking, also longer sentences | The other person hears whole sentences, nothing cut out, and does not hear themself. If not: Save logs, and note the time |
| Y5 | CarPlay, "Cluster" on Automatic, a route with several left and right turns, with the app you use | The arrow in the cluster is the one CarPlay shows. If not: Save logs soon after, and note the app, the time and both arrows |

**New in 1.7.1**

| | Do this | Should happen |
|---|---|---|
| X1 | CarPlay without a cable, "Sound and calls" on CarPlay: turn the music down all the way, then up again | It gets quieter step by step down to silence, and comes back. The volume bar may stop before silence |
| X2 | The same, 15 minutes of music, with the iPhone also on the car's Bluetooth | The music does not pause or move to Bluetooth by itself |
| X3 | The same: next and previous on the steering wheel, ten times, also quickly | Each song starts from its beginning, nothing is cut |
| X4 | A MINI: Settings > MINI screen: On, Restart, once with each phone | The round frame hides nothing at the left and right edge. Waze's arrow and speed limit still come to the cluster |
| X5 | Update from 1.7 with a USB Wi-Fi adapter, then use the adapter | It works as before. `nbt-aad-id4-wifi.log` names `wifi-firmware.pack` |

**New in 1.7**

| | Do this | Should happen |
|---|---|---|
| A | Phone's picture on the screen: press MENU once, with each phone | The phone's start screen. With `NBTevo_D15252I`, and since 1.7.4 also `NBTevo_E16202A`, `NBTevo_E16382A` and `NBTevo_E17235A`, since 1.8 `NBTevo_C14484J`, since 1.8.3 `NBTevo_E15413A`. On other software MENU stays iDrive's |
| B | Press MENU twice, quickly | iDrive's main menu |
| C | Menu row "MENU, MEDIA, TEL, NAV" on iDrive, then MENU once with the phone's picture on. Then back to Phone | iDrive's menu |
| D | Wireless CarPlay runs with "Sound and calls: Bluetooth". Switch Bluetooth off on the iPhone, wait 15 seconds, connect an Android phone | CarPlay ends and Android Auto starts within about a minute |
| E | Wireless CarPlay runs, the iPhone's Bluetooth is on. Connect an Android phone | CarPlay stays |
| F | CarPlay by cable, the iPhone's Bluetooth off: music, Siri, directions, then a call of 2 minutes | All of it from the car's speakers, Siri and the other person hear you. Note any echo |
| G | The same with the iPhone's Bluetooth on and connected to the car | The same, and the music does not pause by itself |
| H | Pull the cable, wait half a minute | The iPhone is back on the car's Bluetooth, a normal call works |
| I | "Sound and calls: Bluetooth", Restart CarPlay, cable in | Sound and calls over the car's Bluetooth |
| J | Settings > Arrival time: Off, then On, with a route running | The arrival time leaves the cluster and comes back |
| K | Android phone by cable, 10 minutes | It stays connected |
| L | Android Auto: say "Hey Google" or hold the voice button, and ask something | It hears you through the car's microphone |
| M | Maps on each phone in a tunnel or a car park, or with the phone in a bag | The position goes on |
| N | Waze on Android Auto on a road with a limit | The speed limit sign in the cluster |
| O | Settings > Song in cluster: On, play music with each phone | The song's name in the cluster. BMW's own lines come back when it is Off. On a 6WA with only the older fields: see Z2 |
| P | Settings > CarPlay calls in car: On, Restart CarPlay ("Sound and calls" on CarPlay). iDrive's phone screen | The iPhone is shown as connected |
| Q | The same, then the steering wheel's phone button, the roller, and a push on someone who expects it | The recent calls in the cluster. The push calls |
| R | The same, and somebody calls you: once Accept, once Reject, with the roller | Name or number in the cluster, and both do what they say |
| S | Turn the setting Off, end CarPlay, wait a minute | iDrive's phone list and normal calls over Bluetooth work as before |
| T | A car with side cameras, or with retrofitted night vision: open them with the phone's picture on | The camera shows at once, and the phone's picture comes back after it |
| U | iDrive in another language | The menu entries are in it. Tell us what reads wrong |
| V | Restart the head unit, then "Save logs" | The zip has a folder `kept` |

Steps O to T send or read things nobody has tried on this head unit yet. If one goes wrong, switch the setting off and send the log. For step T, `NBT_CAMERA_ACTION=0`
([switches](app/docs/how-it-works.md#switches-for-testing)) turns it off.

If the sound by cable is the trouble, step I is the way around it.

**USB Wi-Fi adapter, new in 1.7** (which ones: [INSTALL.md](INSTALL.md#usb-wi-fi-adapters))

| | Do this | Should happen |
|---|---|---|
| W1 | Before anything else, with the adapter in: iDrive's own menus, radio and the controller for a minute | Nothing unusual. iDrive may say that it does not know the USB device |
| W2 | Android Auto > Connection: Wi-Fi adapter (USB), Restart. No phone near | "Waiting for the Wi-Fi adapter", then after about 10 seconds "Waiting for the phone" |
| W3 | Android phone near, its Wi-Fi on | It connects by itself. On the phone the network is *NBT Wi-Fi* and four characters |
| W4 | Music and navigation for 15 minutes, half of it on a drive | No breaks in picture or sound. Note the adapter's name and where the phone lay |
| W5 | The same with Apple CarPlay and an iPhone, with a call and Siri | The same, and CarPlay's own sound |
| W6 | Pull the adapter out while the phone is on the screen, wait 5 seconds, plug it in again | iDrive shows up at once. The phone comes back within about half a minute |
| W7 | Lock the car, come back after an hour and start it, adapter still in | The phone connects by itself |
| W8 | One entry on the adapter, the other on Wireless | Each phone comes over its own way |
| W9 | Connection: Wireless again, Restart in both entries, adapter out | As before, over the car's hotspot |

**TP-Link Archer T2UB Nano, or another adapter with Bluetooth in it:** it works in a car with `NBTevo_D15252I`. If you have other software and such an adapter, please tell us whether it works.
The line "Adapters with Bluetooth in them" in `overview.txt` of
**Save logs** helps us, also without an adapter.

Save the logs after W2 and W3, whatever happened: `nbt-aad-id4-wifi.log` names the adapter's chip and every step. The adapter may get warm.

**New in 1.5**

| | Do this | Should happen |
|---|---|---|
| 1 | Both entries in the menu > About | The same version as at the top of the installer's window |
| 2 | Forget the car on the iPhone and pair it again | It pairs at the first try |
| 3 | Watch the status line in the menu while a phone connects | It names the steps. Once the phone is there, they are gone |
| 4 | Settings > Day / night: Day, Night, then Automatic with the lights on and off | The look changes. Automatic: night with the lights on |
| 5 | Settings > Phone to front: Never, then reconnect the phone | It stays behind iDrive until you press Open |
| 6 | Settings > Voice button held: Car, then Phone | The car's voice control, then the phone's assistant |
| 7 | Android Auto > Settings > Picture size: each of the five, Restart after each | Five different sizes, and nothing lies over the microphone |
| 8 | Apple Maps, a route with a roundabout | The arrow in the cluster leaves the ring at the right exit |
| 9 | Ask Siri something just before a turn is announced | Both can be heard |
| 10 | A CarPlay call of 5 minutes | The other person hears you all the time |

**On another car or other software, also**

| | Do this | Should happen |
|---|---|---|
| 11 | Android Auto and CarPlay without a cable, also after a restart of the head unit | They connect by themselves |
| 12 | CarPlay: music, pause, next, then Siri and a call | Sound within about a second, and a call without an echo |
| 13 | MEDIA, TEL and NAV with the phone on the screen | With `NBTevo_D15252I`, and since 1.7.4 also `NBTevo_E16202A`, `NBTevo_E16382A` and `NBTevo_E17235A`, since 1.8 `NBTevo_C14484J`, since 1.8.3 `NBTevo_E15413A`: what is playing, the phone app, the navigation app, and iDrive's menu does not move behind the picture. Other software: they stay iDrive's |
| 14 | Connection: Wired (USB), Restart, plug in the phone. For an iPhone tap Trust | The phone's picture. Android Auto's sound comes over Bluetooth, so that phone has to be paired |
| 15 | A route, cluster row on Automatic | Arrow, distance and arrival time in the cluster. With Waze on CarPlay also street name and speed limit |
| 16 | Reverse gear and the parking sensors, with Android Auto on the screen | The camera or the sensor picture shows at once, and Android Auto comes back after it |
| 17 | Stop in both entries, wait a minute, then Open | The phone stays away until Open |

If something fails, save the logs **before** you restart the head unit (see [INSTALL.md](INSTALL.md)). In a report, name:

- the car, its software (for example `NBTevo_D15252I`) and the cluster (6WA or 6WB)
- the phone and its version, with or without a cable
- the number of the step and what happened instead

**Take private things out of a log first:** names, addresses, the VIN and hotspot passwords.
