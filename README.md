<div align="center">

<h1><img src="docs/images/banner.jpg" width="100%" alt="NBT Evo ID4: Android Auto and Apple CarPlay for BMW with iDrive 4"></h1>

[![Newest version](https://img.shields.io/github/v/release/cars-done/NBT-EVO-ID4-AACP?include_prereleases&label=newest&color=0a84ff)](../../releases)
[![Downloads](https://img.shields.io/github/downloads/cars-done/NBT-EVO-ID4-AACP/total?label=downloads&color=2ea44f)](../../releases)
[![Head unit](https://img.shields.io/badge/head%20unit-NBT%20Evo%20(iDrive%204)-8e5cf7)](#is-it-for-my-car)
[![Licence](https://img.shields.io/badge/licence-PolyForm%20NC%20%7C%20GPL--3.0-5b7083)](#licence)

[![Is it for my car?](https://img.shields.io/badge/Is%20it%20for%20my%20car%3F-0a84ff?style=for-the-badge)](#is-it-for-my-car)
[![Install](https://img.shields.io/badge/Install-2ea44f?style=for-the-badge)](#install)
[![Wi-Fi adapters](https://img.shields.io/badge/Wi--Fi%20adapters-0b7f96?style=for-the-badge)](#wi-fi-adapters)
[![Troubleshooting](https://img.shields.io/badge/Troubleshooting-d07f00?style=for-the-badge)](#troubleshooting)
[![Report how it works](https://img.shields.io/badge/Report%20how%20it%20works-cf222e?style=for-the-badge)](#report)
[![myEVO4Apps](https://img.shields.io/badge/myEVO4Apps-8e5cf7?style=for-the-badge)](#myevo4apps)

[![Donate with PayPal](https://img.shields.io/badge/Donate-PayPal-0070ba?style=for-the-badge&logo=paypal&logoColor=white)](https://paypal.me/carsdone)

**Android Auto and Apple CarPlay on the car's own screen, with the iDrive controller.**<br>
No extra box and no new screen. iDrive stays as it was. Runs in BMW and MINI.

</div>

> [!IMPORTANT]
> This adds files to your head unit, which may stop working, and nobody here can repair it for you. You install it
> **[at your own risk](#risk)**.

> [!NOTE]
> **Every version up to 1.7.6 beta has run in cars**, 1.7.5 in a MINI F54 and an F22, 1.7.6 in a MINI F54 and a 420d F33: see the [reports from owners](#reports).
> **1.8.4 beta is new and has only been tested on a PC**, not in a car yet. It adds swipes on the controller's touchpad (a test, off at first), should make the echo in CarPlay calls less, and has a correction for the radio that goes on when Android Auto starts. Reports are welcome.
> **1.8.3 beta runs in four cars**, two of them with Android Auto without a cable and the faster start. In a 435d F32 it connected by itself each time, also after the ignition was off for about 10 seconds and after the car had slept. In a 340i F30 the phone's sound comes back after RADIO once you press play, but if Android Auto starts while the radio plays, only the radio is heard; 1.8.4 has a correction ([issue](../../issues/58)). In an F20 with a manual gearbox CarPlay's picture now comes back after R every time. In a 2015 F34 Android Auto and CarPlay by cable work. Its other new functions have no report yet.
> **1.8.2 beta runs in three cars**. With Android Auto: in a 440i F36 the buttons and the cameras work, and a route in BMW's navigation stays in the head-up display. In a 435i F33 the connection by cable stays after a minute in iDrive's menu, and the cluster shows the arrival time. With CarPlay by cable: in a 125d F21 music, messages and the buttons work. Its other new functions have no report yet. It corrects a serious fault for cars with a manual gearbox, where the picture stayed away after R: an F20 confirms it with 1.8.3.
> 1.8.1 beta runs in ten cars: an F36, an F30, an F31, a 435d F32 and a 435i F33 with Android Auto, and two F20, another 435d F32, a 420d F32 and a 420d F33 with CarPlay, where the song now shows in the cluster of the 420d F33. It closes security gaps, so please update. Seen in cars from 1.8: the new roundabouts and the smaller speed limit sign (420d F32), RADIO opens iDrive's radio again (420d F33), and MENU pressed twice opens iDrive's menu (F36). The other new functions have no report yet. Older functions that no owner has reported on yet are marked below.
> **1.7.6 and newer have security fixes, so please update.** What changed: [CHANGELOG.md](CHANGELOG.md).

<a name="features"></a>
## <img src="docs/images/icons/phone.svg" width="28" align="top" alt=""> What you get

<table>
<tr>
<td width="50%" valign="top"><img src="docs/images/icons/phone.svg" width="30" align="middle" alt="">&nbsp;&nbsp;<b>iPhone and Android</b><br>Two entries in the Multimedia menu, Android Auto and Apple CarPlay. Each connects by itself when the car starts.<br><sub>New in 1.7.6: CarPlay without a cable ends by itself when the iPhone has left the Wi-Fi, and comes back with it. Works in a MINI. No report from a car yet: without a cable, Android Auto takes only phones with a certificate from Google</sub></td>
<td width="50%" valign="top"><img src="docs/images/icons/wireless.svg" width="30" align="middle" alt="">&nbsp;&nbsp;<b>Wireless or cable</b><br>Over the car's own Wi-Fi hotspot, or with a USB cable.<br><sub>New in 1.7: a <a href="#wi-fi-adapters">USB Wi-Fi adapter</a> for cars without a Wi-Fi antenna. It works in seven cars so far</sub></td>
</tr>
<tr>
<td valign="top"><img src="docs/images/icons/controller.svg" width="30" align="middle" alt="">&nbsp;&nbsp;<b>Worked with iDrive</b><br>Controller, BACK, volume bar and the wheel's roller.<br><sub>MEDIA, TEL, NAV and MENU work the phone while it is on the screen, <a href="#known-limits">not with every software</a>. New in 1.7.4: three more versions, all seen working in cars. New in 1.7.6, no report from a car yet: iDrive's keys 1 to 8 open both entries. New in 1.8: RADIO opens iDrive's radio, seen in a car. MENU can open iDrive's menu at the first press, no report yet</sub></td>
<td valign="top"><img src="docs/images/icons/sound.svg" width="30" align="middle" alt="">&nbsp;&nbsp;<b>Sound and calls</b><br>CarPlay has its own sound for music, Siri, directions and calls, by cable since 1.7. Android Auto uses the car's Bluetooth.<br><sub>New in 1.7: Google Assistant with the car's microphone. It works in an F33 and picks up the voice well</sub></td>
</tr>
<tr>
<td valign="top"><img src="docs/images/icons/cluster.svg" width="30" align="middle" alt="">&nbsp;&nbsp;<b>Instrument cluster</b><br>Directions and arrival time, and the song if you want it (<a href="#known-limits">where it shows</a>). From Waze on CarPlay also the street name and a speed limit sign.<br><sub>New in 1.7, no report from a car yet: iPhone calls, and Waze's limit from Android Auto. New in 1.8, seen in a car: a smaller speed limit sign, and the exit's number at roundabouts</sub></td>
<td valign="top"><img src="docs/images/icons/camera.svg" width="30" align="middle" alt="">&nbsp;&nbsp;<b>Makes room for the car</b><br>The phone's picture steps aside for the reversing camera, the parking sensors and the side cameras, and comes back. Works in cars.<br><sub>New in 1.7.5: our program knows the gear from its start on, seen in a MINI and an F22. New in 1.7.6, no report from a car yet: the parking view stays in neutral too</sub></td>
</tr>
<tr>
<td valign="top"><img src="docs/images/icons/languages.svg" width="30" align="middle" alt="">&nbsp;&nbsp;<b>Settings in the car</b><br>Day or night, picture size, car brand, driver's side and more, all in iDrive's menu. For a MINI's round frame: a narrower picture.<br><sub>New in 1.7, no report from a car yet: the menu in ten languages</sub></td>
<td valign="top"><img src="docs/images/icons/undo.svg" width="30" align="middle" alt="">&nbsp;&nbsp;<b>Nothing of BMW's is changed</b><br>Two new folders in iDrive's data, nothing else. The installer can take them out again. Only if the disk is full, it offers to move the navigation's recorded trips.</td>
</tr>
</table>

<a name="is-it-for-my-car"></a>
## <img src="docs/images/icons/check.svg" width="28" align="top" alt=""> Is it for my car?

| Head unit | Works? | |
|---|:---:|---|
| **NBT Evo with iDrive 4** | ![works](https://img.shields.io/badge/works-2ea44f?style=flat-square) | Software `NBTevo_C14484J`, `NBTevo_D15182I`, `NBTevo_D15252I`, `NBTevo_E15351B`, `NBTevo_E15413A`, `NBTevo_E15501A`, `NBTevo_E16072A`, `NBTevo_E16202A`, `NBTevo_E16382A`, `NBTevo_E17235A` |
| NBT Evo with iDrive 4, other software | ![not tried](https://img.shields.io/badge/not%20tried-6e7781?style=flat-square) | It may work. If iDrive's internal interface differs, the menu entries do not appear |
| NBT Evo with iDrive 5 or 6 | ![no](https://img.shields.io/badge/no-cf222e?style=flat-square) | Use [NBT-AAD](https://github.com/Sq00ky/Supra-iDrive6-Android-Auto) |
| Original NBT | ![no](https://img.shields.io/badge/no-cf222e?style=flat-square) | Use [nbt-android-auto](https://github.com/JayJay3071/nbt-android-auto) |
| CIC | ![no](https://img.shields.io/badge/no-cf222e?style=flat-square) | Use [bmw-cic-mmi](https://github.com/wdijahah/bmw-cic-mmi) |
| EntryNav2 (EntryEvo) | ![no](https://img.shields.io/badge/no-cf222e?style=flat-square) | Use [EntryNav2-Android-Auto](https://github.com/Jiraiya43/EntryNav2-Android-Auto) |

**You also need SSH access to the head unit as root.** This project does not open it for you. Some programs open it only until the head unit restarts. Then open it again each time you need the installer, also for **Save logs**.

**Not sure about the software?** The installer reads it first. On another head unit it stops, and with software nobody has tried it asks before it goes on.

<a name="reports"></a>
### Reports from owners

| Car | Software | Cluster | What was tried, with 1.6 if nothing else is said |
|---|---|---|---|
| BMW 428i F32, 2015 | `NBTevo_E15413A` | 6WA | Android Auto and CarPlay by cable: work. With 1.7 also without a cable, over a TP-Link T2U Wi-Fi adapter ([report](../../discussions/9)) |
| BMW 435i F33, 2016 | `NBTevo_E15413A` | 6WA, HUD | With 1.7.3 and 1.8.1, Android Auto by cable: works, with the controller, directions in the head-up display (not in the cluster itself), music, calls and Google Assistant. After RADIO the car's radio keeps playing when Android Auto is back ([issue](../../issues/58)); 1.8.3 has a correction, not in a car yet. With 1.8.2, tried while parked: the connection stays after a minute in iDrive's menu, the on-board computer in the cluster shows the arrival time and the remaining distance, and the head-up display shows the song, best with **Cluster** on Automatic. The distance to the next turn was not shown, because the phone gives none before you drive off ([report](../../discussions/43)) |
| BMW 420d F36, 2015 | `NBTevo_E16202A` | 6WA, HUD | With 1.7.2 and 1.7.3, CarPlay by cable: CarPlay's own sound, directions in the head-up display, camera and Side View work, with 1.7.3 also the song in the head-up display. Android Auto by cable works too. Without a cable CarPlay starts, but the song is missing, and the Wi-Fi is weak: no antenna in the car. With 1.7.4 the iDrive buttons work in CarPlay ([report](../../discussions/18), [first report](../../discussions/10)) |
| BMW 440i F36, 2016 | `NBTevo_E16202A` | 6WA, HUD | With 1.7.4, Android Auto by cable: everything tried works, also calls and the route in the head-up display. The disk was full: the installer moved the recorded trips, then installed without problems ([report](../../discussions/36)). With 1.8.1 it works too, and MENU pressed twice opens iDrive's menu. The connection was lost twice while iDrive had the screen: the cause is found and corrected in 1.8.2, no report on that yet ([report](../../discussions/53)). With 1.8.2 the buttons, the reversing camera and the side and top view work, and a route in BMW's navigation stays in the head-up display when one on the phone is started after it ([report](../../discussions/70)) |
| BMW 420d F32, 2016 | `NBTevo_E16382A` | 6WA | With 1.7.4, 1.7.6 and 1.8, CarPlay without a cable, over the car's hotspot with a retrofitted Wi-Fi antenna: works, with arrows and speed limits in the cluster. The song does not show there. With 1.8.1 CarPlay by cable works too, but the song is still missing: the log shows why, and 1.8.2 corrects it, no report on that yet. The arrows were wrong at some roundabouts. With 1.8 the cluster shows the number of the exit there, and the speed limit sign is smaller. Street names from Waze show only sometimes, at roundabouts not at all so far ([report](../../discussions/45), [more](../../discussions/46)) |
| BMW 435d F32, 2015 | `NBTevo_D15252I` | 6WA, HUD | With 1.7.2, Android Auto without a cable, over a retrofitted BMW Wi-Fi antenna, nothing coded: works, with arrows in the head-up display. With 1.8.1 it works too: it stays connected when the ignition is off and on again for a moment, and the parking view comes and goes as it should. Once with each version, and with 1.8.2 too, the phone did not connect by itself, and Restart helped. With 1.8.3 it connected by itself each time so far. The faster start works: timed with 1.8.2, Android Auto shows 24 seconds after unlocking instead of 39 ([report](../../discussions/35)) |
| BMW F20, 2015 | `NBTevo_E16202A` | 6WA | With 1.8.1, CarPlay without a cable: works very well, with two faults. The steering wheel's phone button does not answer a call, only the controller does. After a song is changed with the wheel's roller, the cluster shows the radio station, not the song: 1.8.2 may help. Causes not known yet ([report](../../discussions/72)) |
| BMW 125d F21, 2016 | `NBTevo_E16382A` | 6WA | With 1.8.2, CarPlay by cable: music, messages and the buttons work, no faults found ([report](../../discussions/71)) |
| BMW F20, manual gearbox | `NBTevo_E16382A` | not said | CarPlay by cable and without, over a TP-Link Archer T1300U Nano: works. With 1.8.1 the picture stayed away after the first R. With 1.8.3 it comes back every time. In calls with CarPlay's own sound the other person hears an echo, but not with **Sound and calls** on Bluetooth. 1.8.4 should make it less ([issue](../../issues/60)) |
| BMW 435d F32, 2016 | `NBTevo_E16072A` | not said, HUD | With 1.8.1, CarPlay without a cable: works, also the reversing camera, and speed and directions in the head-up display. CarPlay's own sound is not as loud as Bluetooth or the radio, and the music stops when the iPhone is plugged in to charge ([report](../../discussions/64)) |
| BMW F80, 2016 | `NBTevo_E16202A` | 6WA, HUD | Android Auto without a cable: works with 1.7.1. The directions show in the head-up display with **Cluster** on Automatic or 6WA, not with 6WB ([report](../../discussions/16)) |
| BMW F36, 2016 | "NBT EVO KOREA" | 6WA | With 1.7.1, Android Auto by cable and without, over a TP-Link Archer T3U: works, after the Bluetooth pairing was deleted and made anew. The head unit restarted once by itself, cause not known ([report](../../discussions/30)) |
| BMW F34, 2016 | `NBTevo_E16382A` | 6WA | Android Auto by cable: Google Maps, Waze and music work with 1.7.3 and 1.7.4. With 1.7.4 MENU, MEDIA, TEL and NAV work the phone ([report](../../discussions/29)) |
| BMW F34, 2015 | `NBTevo_E16382A` | 6WA | With 1.8.3, Android Auto and CarPlay by cable: both work. Without a cable neither works there yet, cause not known ([report](../../discussions/75)) |
| BMW F34, 2015 | `NBTevo_E16382A` | not said | CarPlay without a cable: works, without crashes or restarts. With 1.7.4 the picture came over the parking view in neutral, 1.7.6 should help ([report](../../issues/5), [issue](../../issues/38)) |
| BMW, model not said | `NBTevo_E16382A` | not said | With 1.5, Android Auto: works ([report](../../issues/5)) |
| BMW 420d F33 | `NBTevo_E16382A` | 6WA | CarPlay by cable: works with 1.7.1. Google Maps' directions show in the cluster. With 1.8 RADIO opens iDrive's radio again. With 1.8.1 the song shows in the cluster too ([report](../../discussions/17)) |
| BMW F33, 2015 | `NBTevo_E16382A` | 6WA, HUD | With 1.7.4, Android Auto (POCO F8 Ultra) and CarPlay, both with and without a cable: all four work, also calls and the MENU, MEDIA, TEL and NAV buttons. Directions and the song show in the head-up display, not in the cluster itself. Now and then switching to Android Auto with MENU does not work well, and the sound differs at times; causes not known yet ([report](../../discussions/40)) |
| BMW F31, 2016 | `NBTevo_D15252I` | 6WA | Android Auto and CarPlay by cable: work with 1.7.2 ([report](../../discussions/23)) |
| BMW 320d F30, 2015 | `NBTevo_E16382A` | 6WA | With 1.7.2, Android Auto and CarPlay with and without a cable: all work. Without a cable over a TP-Link Archer T2U Nano, also by itself after a restart of the car ([report](../../discussions/25)) |
| BMW F30, 2016 | `NBTevo_E16382A` | 6WA | With 1.7.1, CarPlay without a cable, over a TP-Link Archer T2U: works, with two faults. The microphone cut out in calls, 1.7.2 should help. The cluster showed left for a right turn, cause not known yet ([issue](../../issues/14), [issue](../../issues/15)) |
| BMW 340i xDrive F30, 2016 | `NBTevo_E16382A` | 6WA | With 1.8.3, Android Auto without a cable: works, and the faster start works very well ([report](../../discussions/51)). After RADIO the phone's sound comes back once you press play. If Android Auto starts while the radio plays, only the radio is heard. 1.8.4 has a correction, no report yet ([issue](../../issues/58)) |
| BMW F30, 2016 | not said | 6WA, HUD | With 1.8.1, Android Auto without a cable (Galaxy Fold6): works, with directions in the head-up display. CarPlay without a cable (iPhone 13 mini): works, but directions and the song do not show there, cause not known yet ([report](../../discussions/56)) |
| BMW 328i F30 | `NBTevo_E16382A` | 6WA, HUD | With 1.8.2, Android Auto without a cable (Galaxy S24 Ultra), over a USB Wi-Fi adapter: works, but the directions of Google Maps show neither in the cluster nor in the head-up display, cause not known yet ([issue](../../issues/74)) |
| BMW M235i F22, 2016 | `NBTevo_D15252I` | 6WA | With 1.7.3, CarPlay by cable and without, over a TP-Link Archer T2U: works, with CarPlay's own sound, and arrows, distance and speed limits in the cluster. Without a cable it takes 40 to 60 seconds to connect and sometimes hangs at "Waiting for the iPhone" until Restart. Siri from the wheel does not always start, FM can sometimes be heard for some seconds after MODE, and the song does not show in the cluster. Causes not known yet ([report](../../discussions/39)) |
| BMW 235i F22 | `NBTevo_C14484J` | 6WA | With 1.7.4, CarPlay by cable and without: works, no faults found. It works with 1.7.5 too, installed without the files for Wi-Fi adapters. With 1.8 the controller, MENU, MEDIA and NAV work the phone too; TEL was not pressed ([report](../../discussions/41)) |
| BMW M235i F23, 2016 | `NBTevo_E16382A` | not said | CarPlay by cable: works ([report](../../discussions/24)) |
| BMW M235i, 2016 | `NBTevo_E15501A` | 6WA | With 1.7.2, CarPlay without a cable: works, with the phone close to the head unit. By cable it drops and comes back, and CarPlay's own sound did not play; not solved yet ([report](../../discussions/13), [issue](../../issues/19)) |
| BMW 316d F31, 2015 | `NBTevo_E16382A` | 6WA | CarPlay by cable: works ([report](../../discussions/11)) |
| BMW F31, 2016 | `NBTevo_E16382A` | 6WA | Android Auto with and without a cable: works ([report](../../discussions/12)) |
| BMW F31, 2016 | `NBTevo_E16072A` | not said | With 1.7.2, CarPlay without a cable: works, also maps and the buttons. CarPlay's own sound is not as loud as the car's player ([report](../../discussions/62)) |
| BMW 320d xDrive F31, 2016 | `NBTevo_E16382A` | 6WA | With 1.8.1, Android Auto by cable (Galaxy A17) and CarPlay without a cable: work ([report](../../discussions/59)) |
| MINI Cooper S Clubman F54, 2016 | `NBTevo_E17235A` | MINI | CarPlay without a cable: works with 1.7.1 to 1.7.3, 1.7.5 and 1.7.6. Since 1.7.3 Siri's answers are complete too, and calls work well. Since 1.7.5 the iDrive buttons work in CarPlay. With 1.7.6 iDrive is back about 10 seconds after the iPhone's Wi-Fi goes off, and CarPlay returns by itself; before, the picture froze. By cable everything works with 1.7.6 too: buttons, sound and calls. RADIO does the same as TEL, 1.8 should help ([report](../../issues/7)) |
| MINI F56 JCW, 2016 | `NBTevo_E15413A` | 6WA | With 1.7.6, CarPlay by cable and without, over the car's own Wi-Fi antenna: works, also the reversing camera ([report](../../discussions/57)) |
| MINI F56 JCW | `NBTevo_E17235A` | not said | With 1.7.2: works, but the volume is silent up to a quarter of the scale ([report](../../issues/8)) |
| MINI, model not said | `NBTevo_D15182I` | not said | CarPlay works, version not said. The iPhone shows a message about CarPlay Ultra at the first connection, which has to be cancelled, and the volume is silent up to a quarter of the scale ([report](../../discussions/26)) |

[![Add your car](https://img.shields.io/badge/Add%20your%20car-2ea44f?style=for-the-badge)](../../discussions/new?category=car-reports)

<a name="wi-fi-adapters"></a>
## <img src="docs/images/icons/wireless.svg" width="28" align="top" alt=""> Wi-Fi adapters ![new in 1.7](https://img.shields.io/badge/new%20in%201.7-d29922?style=flat-square)

Only for wireless, and only if your car has no Wi-Fi antenna or a weak one. **They work in iDrive 4 cars**: a TP-Link T2U in a BMW 428i ([report](../../discussions/9)), an F30 ([issue](../../issues/14)) and an M235i ([report](../../discussions/39)), a T2U Nano in a 320d ([report](../../discussions/25)), a T3U in an F36 ([report](../../discussions/30)), a T1300U Nano in an F20 ([issue](../../issues/60)), and a T2UB Nano in a car with `NBTevo_D15252I`. More reports are very welcome.

| Adapter | Chip | |
|---|---|---|
| TP-Link Archer T3U | RTL8812BU | **Works in an iDrive 4 car** (F36), with Android Auto |
| TP-Link Archer T2U | RTL8821AU | **Works in three iDrive 4 cars** (428i, F30, M235i), with Android Auto and CarPlay |
| TP-Link Archer T2U Nano | RTL8821AU | **Works in an iDrive 4 car** (320d), with Android Auto and CarPlay. Small |
| TP-Link Archer T2UB Nano, Wi-Fi and Bluetooth in one | RTL8821CU | **Works in an iDrive 4 car** with `NBTevo_D15252I`. It should work with other software too, but nobody has reported on that yet. Support for this adapter is our own work |
| TP-Link TL-WN725N | RTL8188EUS | Works on the original NBT, no report from an iDrive 4 car yet. 2.4 GHz only, so the picture may stutter. Support for this adapter is our own work |
| Many others with Wi-Fi 4 or 5 | Realtek, MediaTek | [The list of chips](INSTALL.md#usb-wi-fi-adapters) |

> [!TIP]
> The chip counts, not the name on the box: the same name is often sold with different chips. Take one with **5 GHz**. One without Bluetooth in it is the safer choice, unless your software is `NBTevo_D15252I`.

Plug it into the car's USB socket, set **Connection** to *Wi-Fi adapter (USB)* and press **Restart**.

<a name="install"></a>
## <img src="docs/images/icons/install.svg" width="28" align="top" alt=""> Install

**You need** a Windows PC, an ENET cable, the root password of the head unit, and SSH open on it.

1. Download the installer from the [Releases](../../releases) page and start it. It is not signed, so Windows warns: *More info*, then *Run anyway*.
2. Park the car, gear in P, ignition on, with a battery charger if you have one. Connect the ENET cable.
3. Wait until the installer has found the head unit's IP address (`169.254.199.99` is the usual one), type the root password and press **Install / Update**.
4. The head unit restarts. The screen goes dark for about a minute.
5. Pair the phone over Bluetooth, open **Multimedia**, choose **Android Auto** or **Apple CarPlay**, then **Open**.

An update works the same way and keeps your settings. **Uninstall** is in the installer too.

No USB Wi-Fi adapter? Since 1.7.5 you can switch off *Install the files for USB Wi-Fi adapters* before you install. That saves about 5 MB.

[![All steps](https://img.shields.io/badge/All%20steps-2ea44f?style=for-the-badge)](INSTALL.md)
[![Install by hand](https://img.shields.io/badge/Install%20by%20hand-5b7083?style=for-the-badge)](INSTALL.md#b-by-hand)

> [!CAUTION]
> Never run `/sbin/shutdown` on a head unit. It can lock it until the car's battery is disconnected.

<a name="usage"></a>
## <img src="docs/images/icons/controller.svg" width="28" align="top" alt=""> Usage

| While the phone is on the screen | |
|---|---|
| Controller: turn, tilt, push | Moves around the phone's screen |
| <kbd>BACK</kbd> | Back inside the phone |
| <kbd>MEDIA</kbd>, <kbd>TEL</kbd>, <kbd>NAV</kbd> | What is playing, the phone app, the navigation app (*) |
| <kbd>MENU</kbd> ![new in 1.7](https://img.shields.io/badge/new%20in%201.7-d29922?style=flat-square) | Once: the phone's start screen. Twice: iDrive's menu (*). You can turn the double press off, see below |
| <kbd>RADIO</kbd> ![new in 1.8](https://img.shields.io/badge/new%20in%201.8-d29922?style=flat-square) | iDrive's radio. <kbd>NAV</kbd> brings the phone's picture back (*) |
| The wheel's roller | The next or the previous song |

(*) With `NBTevo_D15252I`, and since 1.7.4 `NBTevo_E16202A`, `NBTevo_E16382A` and `NBTevo_E17235A`. 1.8 adds `NBTevo_C14484J`, where TEL has not been tried in a car yet. 1.8.3 adds `NBTevo_E15413A`, not in a car yet. On other software these buttons stay iDrive's ([why](#known-limits)).

| I want to ... | Row in the menu |
|---|---|
| open Android Auto or CarPlay with a key 1 to 8 ![new in 1.7.6](https://img.shields.io/badge/new%20in%201.7.6-d29922?style=flat-square) | None: highlight the entry in the Multimedia menu and hold the key until iDrive has stored it |
| use a cable, or no cable | **Connection**, then **Restart** |
| have CarPlay's sound over Bluetooth | **Sound and calls** |
| keep MENU, MEDIA, TEL and NAV for iDrive | **MENU, MEDIA, TEL, NAV** |
| open iDrive's menu with one press of MENU, and keep MEDIA, TEL and NAV for the phone | **Settings** > **MENU double press**: Off ![new in 1.8](https://img.shields.io/badge/new%20in%201.8-d29922?style=flat-square) |
| switch the directions in the cluster off | **Cluster** |
| keep the picture inside a MINI's round frame | **Settings** > **MINI screen**, then **Restart** |
| have no volume bar over the phone's picture | **Settings** > **Volume bar** ![new in 1.7.2](https://img.shields.io/badge/new%20in%201.7.2-d29922?style=flat-square) |
| see no street names from Waze in the cluster | **Settings** > **Waze street names**: Off ![new in 1.8.2](https://img.shields.io/badge/new%20in%201.8.2-d29922?style=flat-square) |
| give the phone no position and speed from the car | **Settings** > **Car position and speed**: Off, then **Restart** ![new in 1.8.2](https://img.shields.io/badge/new%20in%201.8.2-d29922?style=flat-square) |
| have the phone's picture sooner after the car starts (wireless over the car's hotspot, with **Start with the car** on) | **Settings** > **Faster start (test)**: On. [What it does](INSTALL.md#early-start) ![new in 1.8.3](https://img.shields.io/badge/new%20in%201.8.3-d29922?style=flat-square) |
| move around the phone's screen with swipes on the controller's touchpad, if your car has one | **Settings** > **Touchpad (test)**: On. A swipe up or down is a turn, left or right a tilt, a double tap a push ![new in 1.8.4](https://img.shields.io/badge/new%20in%201.8.4-d29922?style=flat-square) |
| keep the phone away | **Stop** |

[![Every row explained](https://img.shields.io/badge/Every%20row%20explained-5b7083?style=for-the-badge)](INSTALL.md#the-menu)

<a name="troubleshooting"></a>
## <img src="docs/images/icons/help.svg" width="28" align="top" alt=""> Troubleshooting

| What happens | What to try |
|---|---|
| **The installer finds no head unit** | Cable, ignition. Is SSH open? If you know the IP address, type it |
| **How do I get back to iDrive?** | <kbd>MENU</kbd> twice, quickly. Since 1.8 once is enough with **Settings** > **MENU double press**: Off. <kbd>BACK</kbd> stays inside the phone. On software where MENU stays iDrive's, press it once |
| **No menu entry after the restart** | Save the logs, then install again |
| **"Save logs" finds no head unit** | SSH may have closed when the head unit restarted. Open it again, without another restart, then save |
| **MEDIA, NAV, TEL or MENU open iDrive's menu** | They work the phone only with the iDrive versions we know, see [Known limits](#known-limits) |
| **No directions in the cluster or head-up display** | The row **Cluster** in the menu entry is Off after a new installation: choose Automatic. If nothing shows on a route, try 6WA, then 6WB |
| **No song in the cluster** | Settings > **Song in cluster**: On. With 1.8.1 it can take about 2 minutes after every start in some cars with a 6WA, and a route has that place while it runs. With 1.8 and older it does not show in some cars with a 6WA, see [Known limits](#known-limits) |
| **The volume is silent up to a quarter of the scale** | Normal with CarPlay's own sound: the car does not go lower, so the music is silent there. You can hide the bar: **Settings** > **Volume bar** |
| **After reversing, the picture stays away** | A car with a manual gearbox, 1.8.1 or older: a fault in our program, Open and Restart do not help. Only a restart of the head unit helps, the way you normally do it: our row *Reboot head unit* refuses after R. 1.8.2 corrects it, seen in an F20 with 1.8.3 |
| **The phone does not connect** | **Restart** in the menu entry. CarPlay without a cable stays at "Waiting for the iPhone": look in the car's Bluetooth settings whether the iPhone is connected there, and connect it by hand. That helped in a MINI ([report](../../discussions/26)). If nothing helps, delete the phone in the car and the car on the phone, and pair again |
| **Wireless stops after a few seconds** | The car may have no Wi-Fi antenna. Use a cable, or try a [Wi-Fi adapter](#wi-fi-adapters) |
| **CarPlay without a cable stands still** | With 1.7.5 and older: switch the iPhone's Wi-Fi on, press **Restart** once and wait 20 seconds. Better: update to 1.7.6 or newer |
| **"This phone is not accepted"** | Connect the phone by cable, save the logs and [tell us](../../issues/new?template=bug-report.yml) |
| **No sound by cable** | Android Auto: connect the phone over Bluetooth too. CarPlay: set **Sound and calls** to Bluetooth, then **Restart** |
| **The head unit's disk is full** | Mostly the navigation's recorded trips. Since 1.7.4 the installer offers to move them, [how](INSTALL.md#a-full-disk). Please ask before you delete anything |

[![All problems](https://img.shields.io/badge/All%20problems-d07f00?style=for-the-badge)](INSTALL.md#if-something-does-not-work)

### Known limits

- Android Auto's sound and calls stay on Bluetooth, by cable too
- **MEDIA, NAV, TEL and MENU as buttons for the phone** work only with the HMI versions we know: `3D1507-490-1508J Build 38`, which is in `NBTevo_D15252I`, and since
  1.7.4 `3D1511-501-1533C Build 45`, which is in `NBTevo_E16202A`, `NBTevo_E16382A` and `NBTevo_E17235A`; the second works in an F34 with `NBTevo_E16382A`, an F36 with `NBTevo_E16202A` and a MINI with `NBTevo_E17235A`. 1.8 adds a third, `3D1503-490-1440H Build 32` in `NBTevo_C14484J`, which works in an F22. 1.8.3 adds `3D1511-501-1533B Build 33` in `NBTevo_E15413A`, not in a car yet. On any other version
  they open iDrive's own menus, also when the row in the menu says *Phone*, and the controller also moves iDrive's menu behind the phone's picture. Nothing is
  changed in an iDrive we do not know. Since 1.7.3 "Save logs" looks up what is needed to add a version, so logs from other cars help
- **RADIO** opens the phone app, as TEL does, with 1.7.6 and older. Seen in a MINI F54 and a 420d F33. 1.8 gives the button back to iDrive's radio, seen in the 420d F33
- **After RADIO the radio keeps playing** when you go back to Android Auto, with 1.8.2 and older. Choose the phone under MEDIA to hear it again. With 1.8.3 pressing play brings the phone's sound back, seen in an F30. Until you press play, directions and Google Assistant are silent too. If Android Auto starts by itself while the radio plays, the radio still goes on, also with 1.8.3. 1.8.4 has a correction, not in a car yet ([issue](../../issues/58))
- **Roundabouts:** when Waze on CarPlay shows only the number of the exit, the arrow in the cluster can point the wrong way with 1.7.6 and older. 1.8 shows the number instead, seen in a 420d F32
- **Song in cluster:** it needs a 6WB cluster, or a 6WA with the newer fields. Some 6WA cars, such as the 420d F36 above, have only the older ones. Since 1.7.3 the song
  shows there too, seen in that car's head-up display by cable. Without a cable it can be missing: the iPhone sends it over Bluetooth, and that link can end when CarPlay starts. Three more cars with a 6WA
  report no song. In a 420d F32 and a 420d F33 the cluster has a third kind of fields, which 1.8.1 knows: in the F33 the song shows since then. Without a cable the F32 missed the song with 1.8.1; 1.8.2 has a correction, no report on that yet. The cause in an M235i F22 is not known yet, so a log from there helps. With "Sound and calls: Bluetooth" BMW's own song display stays
- **Arrival time in the cluster:** with 1.8.1 and older it does not show. 1.8.2 shows it in the on-board computer of an F33, with the remaining distance ([report](../../discussions/43))
- **A route in BMW's navigation and one on the phone:** with 1.8.1 and older the phone's directions can take over the cluster and head-up display while BMW's route still runs. 1.8.2 leaves them to BMW's route until it ends: BMW's route stays in the head-up display of an F36 ([report](../../discussions/70)); what happens when it ends has no report yet
- "Day / night: Automatic" follows the car's lights: on is night, off is day
- **6WA cluster with a head-up display:** in several cars the directions show only in the head-up display, not in the cluster itself. We do not know yet whether the cluster can show them there
- **6WB cluster:** nobody has reported from a car with one yet. The reports are from cars with a 6WA, or from a MINI

<a name="myevo4apps"></a>
## <img src="docs/images/icons/cluster.svg" width="28" align="top" alt=""> More for iDrive 4: myEVO4Apps ![0.3 beta](https://img.shields.io/badge/0.3%20beta-d29922?style=flat-square)

**[myEVO4Apps](https://github.com/cars-done/myEVO4Apps)** is our other project for the NBT Evo with iDrive 4: new entries under *Vehicle information*. Its own installer lets you choose which ones go into the car, and neither project needs the other.

| Entry | What it does |
|---|---|
| **Car Info** | Engine speed, speed, torque, coolant and oil temperature, as dials or bars. Only reads |
| **Exhaust flap** | Open, closed or automatic. **Can change something in the car** |
| **xDrive** | All-wheel or rear-wheel drive. **Can change something in the car** |
| **Engine tuning** | Changes the map of an MHD, BM3 or MGFlasher tune that is already in the car. **Can change something in the car** |
| **Diesel particulate filter** | Soot, temperature, pressure, last burn-off. Only reads |
| **Turbo** | Boost and its target, turbo speed, air mass and air temperatures. For diesels, only reads |
| **Injection** | Rail pressure, injected quantity and the correction for each cylinder. For diesels, only reads |
| **Battery** | Voltage, current and temperature, and the alternator. For diesels, only reads |
| **Gearbox oil** | Its temperature, if the gearbox tells it. For diesels, only reads |
| **Snow and rain** | Snow or rain over iDrive's pages, only for the eyes |

**0.1 and 0.2 beta are car tested, 0.3 beta so far only on a PC.** Please read [its page](https://github.com/cars-done/myEVO4Apps#readme) first: it says which cars it is for and what is not known yet. Testers are welcome. Write about it [over there](https://github.com/cars-done/myEVO4Apps/issues), not here.

<a name="report"></a>
## <img src="docs/images/icons/report.svg" width="28" align="top" alt=""> Report how it works

"It works" helps as much as "it does not". What to try is in [TESTING.md](TESTING.md).

1. If something fails, press **Save logs** in the installer **before you restart the head unit**. SSH has to be open for that. If yours closes with every restart, open it again
   without another restart.
2. Look through the logs and take private things out: names, addresses, the VIN, passwords.
3. Open a report. The form asks for the car, the software and the phone.

[![It works, or not, in my car](https://img.shields.io/badge/It%20works,%20or%20not,%20in%20my%20car-2ea44f?style=for-the-badge)](../../discussions/new?category=car-reports)
[![Something is broken](https://img.shields.io/badge/Something%20is%20broken-cf222e?style=for-the-badge)](../../issues/new?template=bug-report.yml)

<a name="documentation"></a>
## <img src="docs/images/icons/docs.svg" width="28" align="top" alt=""> Documentation

| Using it | |
|---|---|
| [INSTALL.md](INSTALL.md) | Installing, the menu, Wi-Fi adapters, uninstalling, problems, logs |
| [TESTING.md](TESTING.md) | What to try in a car |
| [CHANGELOG.md](CHANGELOG.md) | What changed in each version |

<details>
<summary><b>For developers</b></summary>
<br>

| | |
|---|---|
| [CONTRIBUTING.md](CONTRIBUTING.md) | Where help is needed, how to send a change |
| [BUILDING.md](BUILDING.md) | Build the programs and run the tests |
| [How it works](app/docs/how-it-works.md) | What is known about this head unit |
| [The source](app/README.md) | What is in which folder |
| [The installer](installer/README.md) | How the Windows installer works and is built |

</details>

<a name="thanks"></a>
## <img src="docs/images/icons/thanks.svg" width="28" align="top" alt=""> Thanks

NBT Evo ID4 was developed for iDrive 4 by Kordoff @ [Cars Done](https://cars-done.com): the way to the screen, Bluetooth, the hotspot,
the menu entries, the hold of the controller and the installer were written for this head unit. It also uses open source work by nanaisu
([NBT-AAD](https://github.com/Sq00ky/Supra-iDrive6-Android-Auto), Android Auto) and by JayJay3071, Valentin Radu, ghreyy59, Rainer Tok and the other contributors of
[NBT Android Auto / CarPlay](https://github.com/JayJay3071/nbt-android-auto) (CarPlay and cluster). Thank you!

**Contributors:** [ascapemusic](https://github.com/ascapemusic) corrected the German menu texts ([pull request 49](../../pull/49)) and wrote the faster "Start with the car" ([pull request 55](../../pull/55)) and a correction for Android Auto without a cable ([pull request 73](../../pull/73)). Thank you!

Thank you also to TJ of Mini Tuna for the security review, to vodaaak for reading the code, and to every owner who sent a report or logs.

Please report problems of this project here, not to them.

<a name="licence"></a>
## <img src="docs/images/icons/licence.svg" width="28" align="top" alt=""> Licence

The source is open: read it, change it and share it. Two licences apply:

- **Most files**, so also the Android Auto program and the menu entries: PolyForm Noncommercial License 1.0.0. Free for private and other
  noncommercial use. The original's author does not allow selling it, or bundling it with anything sold.
- **The CarPlay program, the program for USB Wi-Fi adapters, most of the cluster code and the Windows installer**: GNU GPL version 3. The adapters' drivers and firmware
  have licences of their own.

[NOTICE.md](NOTICE.md) says which part has which licence. [THIRD-PARTY-LICENSES.txt](THIRD-PARTY-LICENSES.txt) has the licences of the
libraries.

Required Notice: Copyright (c) 2026 nanaisu - NBT-AAD (https://github.com/Sq00ky/Supra-iDrive6-Android-Auto)

<a name="risk"></a>
## <img src="docs/images/icons/report.svg" width="28" align="top" alt=""> Use at your own risk

This changes files on your head unit. It may stop working, or stop the head unit from working, and nobody here can repair it for
you. Set it up while parked. Do not operate a phone while driving.

BMW, MINI and iDrive are trademarks of BMW AG, Rolls-Royce and its logo belong to their owner, Apple CarPlay and iPhone of Apple
Inc., Android and Android Auto of Google LLC. This project is not affiliated with or endorsed by any of them.

---

<div align="center">

Everything here is free. If it helps you and you would like to support the work, you can give what you want:

[![Donate with PayPal](https://img.shields.io/badge/Donate-PayPal-0070ba?style=for-the-badge&logo=paypal&logoColor=white)](https://paypal.me/carsdone)

NBT Evo ID4 by Kordoff @ [Cars Done](https://cars-done.com)

</div>
