# Installing

There are two ways: **A, the Windows installer**, or **B, by hand**, with the zip from the release or with programs you built yourself. Both put
the same files on the head unit.

## Before you start

- **NBT Evo with iDrive 4.** For other head units see the [README](README.md#is-it-for-my-car).
- **Root access over SSH** has to be open on the head unit. This project does not open it for you.
- A laptop and an **ENET cable** (Ethernet to the car's OBD socket).
- Park the car, gear in P, ignition on, with a battery charger if you have one.
- Know who can restore the head unit if something goes wrong. This is a beta.

Nothing of BMW's is changed (one exception, only after your yes: [a full disk](#a-full-disk)). Everything goes into two new folders in iDrive's writable data:
`/var/opt/hmi/data/rw/Plugins/NbtAad4` and `.../NbtCarPlay4`.

**Never run `/sbin/shutdown` on the head unit.** On the original NBT it can lock the unit until the car battery is disconnected.

## A. With the Windows installer

1. Download the installer from the **Releases** page. Its name begins with `NBT-Evo-ID4-Installer-` and ends with the version. Compare its SHA-256 with the one on that page,
   in the folder with the download:

   ```powershell
   Get-FileHash .\NBT-Evo-ID4-Installer-*.exe | Format-List
   ```

2. Start it. It is not signed, so Windows warns you: *More info*, then *Run anyway*.
3. Connect the laptop to the car with the ENET cable.
4. The installer looks for the head unit on the cable and fills in its IP address; `169.254.199.99` is the usual one. That takes a few seconds, or about a minute
   if the head unit has an unusual address. You can also type the address: then it is not changed any more. Type the head unit's root password.
5. Press **Install / Update** and confirm that the car is parked.
6. The installer checks the head unit, copies the files next to the old ones, reads every one back, and only then switches over. After that the
   head unit restarts: the screen goes dark for about a minute.

If it tells you about a **new software version**, your head unit has a software version that nobody has tried yet. You can go on and uninstall later; please
[report](CONTRIBUTING.md#report-how-it-works-in-your-car) how it went.

An update works the same way. Your settings in the car are kept.

**No USB Wi-Fi adapter?** Then, since 1.7.5, you can switch off *Install the files for USB Wi-Fi adapters* before you press Install. It saves about 5 MB on the head unit, and removes these files if
they are there already. The row *Connection* then offers no Wi-Fi adapter. The next update asks whether to leave them out again; to get them back, answer No. If *Connection* says
*Wi-Fi adapter (USB)* in one of the entries, choose another one in the car first.

## B. By hand

For people who are at home on a command line. There are two sources for the files:

- **The zip from the Releases page**, the one whose name ends in `-manual.zip`. Unpack it and follow its `README.txt`: the same steps as here, with the paths
  in the zip.
- **Your own build.** First [build the programs](BUILDING.md); they are then in `out`. The easiest way from there is to run the
  [installer from its source](installer/README.md). Without it, follow the steps below.

Everything runs in **Git Bash**:

**1. Connect.** Log in once and leave this window open. `ADDRESS` is the head unit's IP address:

```sh
ssh -M -N -S /tmp/nbt.sock -o ServerAliveInterval=15 -o HostKeyAlgorithms=+ssh-rsa -m hmac-sha1 root@ADDRESS
```

In a second Git Bash window, in the folder of this file:

```sh
export SOCK=/tmp/nbt.sock HOST=root@ADDRESS
cd app/tools/id4_test
```

**2. Copy.** Android Auto:

```sh
./menu.sh install ../../../out/menu/NbtAad4
./menu.sh install-aa ../../../out/daemon/nbt-aad
```

CarPlay, in addition. It needs Android Auto's folder too, because both share the programs in it:

```sh
./menu.sh install ../../../out/menu/NbtCarPlay4
./menu.sh install-carplay ../../../out/carplay/nbt-carplay
```

Every file is read back and compared.

For a [USB Wi-Fi adapter](#usb-wi-fi-adapters), in addition:

```sh
python ../../firmware/make_pack.py ../../../out/wifi/firmware
./menu.sh install-wifi ../../../out/wifi/nbt-wifi ../../../out/wifi/firmware
```

**3. Restart** the head unit the way you normally do. iDrive reads new menu entries only when it starts.

## First use

1. Pair the phone with the car over Bluetooth, as usual. Android Auto needs this for the cable too: its sound and calls go over Bluetooth.
2. Open **Multimedia** and choose **Android Auto** or **Apple CarPlay**, then **Open**.
3. Without a cable: turn on Wi-Fi on the phone. With a cable: set **Connection** to *Wired (USB)*, press **Restart**, then plug the phone in.
4. On an iPhone, tap *Trust* and *Use CarPlay* when it asks.

## The menu

| Row | What it does |
|---|---|
| Open | Brings the phone to the screen |
| Restart / Stop | Only for this entry; the other one keeps running |
| Start with the car | Starts by itself after iDrive |
| Connection | Wireless, Wired (USB) or [Wi-Fi adapter (USB)](#usb-wi-fi-adapters). Counts from the next Restart of this entry |
| Sound and calls | Apple CarPlay only: over CarPlay itself, or over the car's Bluetooth. Counts from the next Restart, with and without a cable |
| Cluster | Directions in the instrument cluster and head-up display: Off, Automatic, 6WA or 6WB. Off after a new installation, so choose Automatic to see them |
| MENU, MEDIA, TEL, NAV | They work the phone while it is on the screen, or always iDrive. MENU once: the phone's start screen. Twice: iDrive's menu; or iDrive's menu at the first press, see Settings. RADIO always opens iDrive's radio (since 1.8). **Phone counts only with the HMI version in `NBTevo_D15252I`**, and since 1.7.4 also in `NBTevo_E16202A`, `NBTevo_E16382A` and `NBTevo_E17235A` (each of the three has been seen working in a car). 1.8 adds `NBTevo_C14484J`, where MENU, MEDIA and NAV have been seen working. 1.8.3 adds `NBTevo_E15413A`, not in a car yet; on others the buttons stay iDrive's |
| Settings | One page for both entries, see below |
| Reboot head unit | Press twice. Refused while a gear is engaged or a software update runs. Since 1.8.1 this is looked at once more right before the restart, and the menu says so if it did not happen |

**Keys 1 to 8** (since 1.7.6, no report from a car yet): highlight Android Auto or Apple CarPlay in the Multimedia menu and hold a key until iDrive has stored it. With the phone connected the key should go
straight to its picture, otherwise it opens this menu.

**Settings:** day or night look, whether a phone that connects takes the screen, who gets the held voice button, speed limit sign, arrival time and song in the
cluster, the iPhone's calls in the cluster and in iDrive, driver's side, car brand (the icon on CarPlay's home screen), MINI screen (a narrower picture for a MINI's round frame), the volume bar over the phone's picture, the picture size of Android Auto, since 1.8 the double press of MENU (Off: MENU opens iDrive's menu at the first press) and, since 1.8.2, the street names from Waze and whether the phone gets the car's position and speed (Off: also no gear and handbrake). Some count only after Restart.
In the next version also **Touchpad (test)**, off at first, for a controller with a touchpad: with the phone's picture on the screen a swipe up or down is a turn of the controller, left or right a tilt, a double tap a push. Not in a car yet.
The song shows in a 6WB cluster and in a 6WA with the newer fields. In a 6WA with only the older ones it is tried since 1.7.3: in an F36 the head-up display shows it by cable. Without a cable it may be missing there. Since 1.8.1 a third kind of 6WA is known too, seen working in a 420d F33; there the song can take about 2 minutes to appear after every start. 1.8.2 remembers the cluster and needs that time only once.

While it runs, the car's hotspot has settings of its own. Stop gives the car its settings back. If the car's own hotspot name or password has an apostrophe (') in it, they could not be put back, so since 1.8.1 the hotspot is then left alone, see [below](#if-something-does-not-work).

## USB Wi-Fi adapters

For cars whose Wi-Fi antenna is missing or weak: a USB Wi-Fi adapter in the car's USB socket takes the place of the car's hotspot. **It works in six iDrive 4 cars so far.**

1. Pair the phone with the car over Bluetooth, as usual. The Bluetooth stays the car's own.
2. Plug the adapter into the car's USB socket. Every USB socket of the head unit is looked at, also behind a hub (a hub was not tried; it has to give enough power).
3. In **Android Auto** or **Apple CarPlay** set **Connection** to *Wi-Fi adapter (USB)* and press **Restart**. Each entry has its own setting; they can both use the adapter.
4. The status line says *Waiting for the Wi-Fi adapter* until its network is up, about 10 seconds after plugging it in. Then the phone connects as it does over the car's hotspot.

**Which adapters.** The chip counts, not the name on the box, and the same name is often sold with different chips:

| | Chips | Examples |
|---|---|---|
| Work in iDrive 4 cars | RTL8821AU, RTL8812BU | TP-Link Archer T2U, T2U Nano; T3U |
| Tested in a car with `NBTevo_D15252I` | RTL8821CU with Bluetooth | TP-Link Archer T2UB Nano |
| Ran on the original NBT with the same drivers | RTL8188EUS | TP-Link TL-WN725N (2.4 GHz only) |
| Known to the program, not tried | RTL8811AU, RTL8811CU / 8821CU, RTL8812AU, RTL8814AU, RTL8812CU / 8822CU, MT7610U, MT7612U | many others with Wi-Fi 4 or 5 |
| Need firmware files that are not included | Wi-Fi 6 and 7: RTL8851BU, RTL8832 / 8852 AU, BU and CU, MT7921U, MT7925U | [how to add them](app/firmware/README.md) |
| Do not work | Everything else, for example RTL8192 and Broadcom | |

- Take one with **5 GHz**. An adapter with 2.4 GHz only shares its band with Bluetooth, and the picture may stutter.
- **Adapters with Wi-Fi and Bluetooth in one**, such as the TP-Link Archer T2UB Nano: they work in a car with `NBTevo_D15252I`. They should work with other software too, but nobody has reported on that yet. The adapter's
  Bluetooth is not used.
- Some adapters first show themselves as a CD with a Windows driver. The program ejects it, and the adapter comes back as itself.
- One phone at a time is on the adapter's network. The network's name is *NBT Wi-Fi* and four characters; the phones get its password over Bluetooth by themselves.
- If the head unit's data disk has too little room, the installer leaves the adapter's files out (about 5 MB) and says so. The menu row then has only two choices.
- The country for the radio rules is Germany (`DE`). For another one, or another channel, put a file `wifi.conf` in the folder `NbtAad4` on the head unit, with
  lines such as `country=US` and `channel=36` (36, or 1 to 13).

## Uninstall

**With the installer:** press **Uninstall**. The menu entries are gone after the next restart of the head unit.

**By hand:** press **Stop** in both menu entries first, so that the car gets its hotspot settings back. Then:

```sh
ENTRY=carplay ./menu.sh remove
./menu.sh remove-aa
./menu.sh remove
```

The files for USB Wi-Fi adapters go with the last line; alone they go with `./menu.sh remove-wifi`.

`remove-aa` refuses as long as the car's own hotspot settings are not back. In that case do not go on with `remove`: restart the head unit and
try again.

## If something does not work

| What you see | What to do |
|---|---|
| The installer finds no head unit | Cable and ignition. Is SSH open? It is searched only on a wired connection where Windows gave the PC an address 169.254.x.x. On any other network, or if you know the address, type it |
| "The head unit did not accept the password" | The root password is not right |
| The installer asks about "another head unit" | Since 1.8.1 it remembers the head units on which it has installed something or found this project. Another car, a changed head unit, or SSH opened anew: say yes. If none of this is so, say no and look what else is on that cable |
| The installer says "No answer" and asks whether to try it in another way | It tried the network adapter that it names. If the cable to the car goes into that one, say no and check the cable, the ignition and SSH. Say yes only if the laptop reaches the car without this cable, for example with a wireless ENET adapter. The root password then goes out over whatever network leads to that address, so disconnect everything else first, such as a VPN or another Wi-Fi |
| Windows Defender takes the installer for a virus | Two owners have seen that. We think it is a false alarm: the program is new and not signed. Do not switch Defender off. Update it, download the installer again, only from our [Releases page](https://github.com/cars-done/NBT-EVO-ID4-AACP/releases), and compare its SHA-256 with the one given there. If it is another one, do not start the file |
| "Not installed yet" | The recorded trips were moved. Wait until the head unit is back, open SSH again if it is closed, and press Install once more |
| "The head unit's data disk (/fs/sda1) is full", or "No space left on device" | The trips that the navigation records can fill it. The installer offers to move them, see [a full disk](#a-full-disk). Please ask before you delete anything there |
| No menu entry after the restart | Save the logs, then install again: an entry that failed to start switches itself off, and installing gives it a new try. On software nobody has tried, the entries may not appear at all |
| The phone does not connect | Restart in the menu entry. CarPlay without a cable stays at "Waiting for the iPhone": look in the car's Bluetooth settings whether the iPhone is connected there, and connect it by hand. That helped an owner ([report](https://github.com/cars-done/NBT-EVO-ID4-AACP/discussions/26)). If that does not help, delete the phone in the car and the car on the phone, and pair again |
| "Android Auto: this phone is not accepted" | The phone did not show the certificate that Android Auto phones have. Connect it by cable, save the logs and [tell us](https://github.com/cars-done/NBT-EVO-ID4-AACP/issues), please |
| CarPlay without a cable stands still (1.7.5 beta and older) | Look whether the iPhone's Wi-Fi is on. Then press **Restart** once and wait 20 seconds. Pressing it again and again makes it worse |
| By cable nothing starts any more, only "Starting..." and then off again, and *Reboot head unit* does nothing (1.7.6 and older) | It can happen after a try without a cable. Install 1.8 or newer over it, no need to remove anything. Without a PC: set **Connection** to *Wireless*, press **Restart**, wait until it runs, press **Stop**, then set it back to *Wired (USB)* and press **Restart** |
| Wireless over the car's hotspot: the entry switches itself off again right after Open (1.8.1 and newer) | The car's own hotspot name or password may have an apostrophe (') in it. Take it out if iDrive lets you change it, or use a cable or a USB Wi-Fi adapter |
| Android Auto does not connect over the Wi-Fi adapter | Delete the pairing on the phone and in the car, set **Connection** to *Wi-Fi adapter (USB)*, press **Restart**, and only then pair again. That helped an owner ([report](https://github.com/cars-done/NBT-EVO-ID4-AACP/discussions/25)) |
| "Waiting for the Wi-Fi adapter" does not go away | Pull the adapter out, wait 5 seconds and plug it in again. If that does not help, save the logs: `nbt-aad-id4-wifi.log` says whether the adapter is known and what it lacks |
| The iPhone's "Telephone" and "Audio" are off in the car's Bluetooth settings | Normal while CarPlay runs with its own sound. They come back a few seconds after it. Still off with no CarPlay running: tick them there yourself |
| By cable: no sound | Android Auto: the phone also has to be connected by Bluetooth. CarPlay: set "Sound and calls" to Bluetooth, press Restart and connect the iPhone by Bluetooth |
| "Not removed: the car's own hotspot settings could not be put back" | Restart the head unit, then uninstall again |

### A full disk

The navigation records the trips you drive in `/fs/sda1/opt/nav`: `trails.sqlite` and `trips.sqlite`. After years they can fill the disk. They are not the map.

**With the installer** (1.7.4 or newer): press **Install**. If moving these files makes enough room, it asks you. After your yes it copies them to `/mnt/quota/mm/nbt-backup-nav` on the
head unit's hard disk, compares the copies, removes the originals and restarts the head unit. The room is only there after the restart. Then open SSH again if it is closed, and press
**Install** once more. The navigation starts again with empty files. The installer did this in an F36, and it was done by hand in one more car. We heard of no trouble with the navigation there. Uninstall does not put the files back.

**By hand**, over SSH, one step after the other. The line with `/mnt/quota/mm/` in the first answer needs at least 700000 in the column of free space:

```sh
on -f /net/hu-omap df -k
on -f /net/hu-omap mkdir /mnt/quota/mm/nbt-backup-nav
on -f /net/hu-omap cp /fs/sda1/opt/nav/trails.sqlite /fs/sda1/opt/nav/trips.sqlite /mnt/quota/mm/nbt-backup-nav/
on -f /net/hu-omap diff -q /fs/sda1/opt/nav/trails.sqlite /mnt/quota/mm/nbt-backup-nav/trails.sqlite
on -f /net/hu-omap diff -q /fs/sda1/opt/nav/trips.sqlite /mnt/quota/mm/nbt-backup-nav/trips.sqlite
```

Only if both `diff` lines said nothing at all, remove the originals. Then restart the head unit the way you normally do, never with `/sbin/shutdown`:

```sh
on -f /net/hu-omap rm /fs/sda1/opt/nav/trails.sqlite /fs/sda1/opt/nav/trips.sqlite
```

### Save the logs

Best **before you restart the head unit**. **SSH has to be open.** Some programs open it only until the head unit restarts: then open it again, without another restart, and
save the logs after that. The logs of `nbt-aad`, `nbt-carplay` and their helpers are also kept in the folder `NbtAad4/logs`: `now`, and `1` and `2` for
the two starts before. They are plain copies: the programs write no passwords, positions or street names into them, but there can be Bluetooth addresses. A file `logs.off` in `NbtAad4` switches that off.

**With the installer:** press **Save logs**. It takes out passwords, addresses and the VIN as far as it knows them, since 1.8 also the iPhone's name and numbers, street names and song titles, since 1.8.1 also a name you gave the hotspot, and lists what is chosen in the menu. It also looks in iDrive's program file for the places that
MEDIA, NAV, TEL and MENU need. That only reads, takes a few seconds, and writes addresses and checksums into `overview.txt`, nothing of BMW's program.

**By hand:**

```sh
./menu.sh status
./menu.sh log
ENTRY=carplay ./menu.sh log
for f in nbt-aad nbt-aad-id4-cp nbt-aad-id4-bt nbt-aad-id4-wifi; do ssh -S $SOCK -O proxy $HOST "cat /net/hu-omap/dev/shmem/$f.log" </dev/null > $f.log; done
```

<a name="early-start"></a>
### Try the faster "Start with the car" (since 1.8.2)

Only without a cable, over the car's own hotspot. It is off at first, until it has been tried in more cars.

**Since 1.8.3** it is a row in the menu: **Settings** > **Faster start (test)**: On. It counts for both entries, from the next start of the car.

**With 1.8.2** it is a file. SSH has to be open. Connect as in way B, step 1 (also if you used the installer), then in the second window:

```sh
ssh -S $SOCK -O proxy $HOST "echo on > /net/hu-omap/fs/sda1/opt/hmi/data/ID4/Plugins/NbtAad4/start.early" </dev/null
```

To switch it off again:

```sh
ssh -S $SOCK -O proxy $HOST "rm /net/hu-omap/fs/sda1/opt/hmi/data/ID4/Plugins/NbtAad4/start.early" </dev/null
```

Both ways: the first start after that still takes the 20 seconds. Do not press Open or Restart during it.

### Before you post a log

**Look through a log before you post it.** Take out names, addresses and the car's VIN. Never post `ap.bak`, `ap.key`, `start.name`, `*-ap.cfg`, `*-ap.bak`, `*-cp.cfg`, `*-stick.cfg`, `nbt-wifi-ap`,
`wifi.conf` or `wifi.psk`: they hold the password of the hotspot or of the Wi-Fi adapter's network. How to report a problem: [CONTRIBUTING.md](CONTRIBUTING.md).
