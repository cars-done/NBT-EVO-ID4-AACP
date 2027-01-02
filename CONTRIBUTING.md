# Contributing

Thank you for wanting to help. Every car, phone and pair of hands makes this project better. Please write in English.

## Report how it works in your car

No programming needed, and "it works" is as useful as "it does not". Go through [TESTING.md](TESTING.md) and open a [**Car report**](../../discussions/new?category=car-reports) under Discussions:

- the car, its head unit software (for example `NBTevo_D15252I`) and the cluster (6WA or 6WB)
- the phone and its version, with or without a cable
- what worked, and for what did not: the step, and what happened instead
- the logs, saved **before** the head unit was restarted ([how](INSTALL.md#save-the-logs))

**Take private things out of a log first:** names, addresses, the VIN and hotspot passwords.

If something is broken, use the form **Bug report**.

## Where help is needed

| What | Why |
|---|---|
| Other iDrive 4 software versions | The ones that work are in the [README](README.md#is-it-for-my-car). A report about any other one helps |
| MEDIA, TEL, NAV and MENU as buttons for the phone | They need places in iDrive's program that differ from version to version. Still missing: `NBTevo_D15182I`, `NBTevo_E15351B` and `NBTevo_E15501A`. `NBTevo_E15413A` comes with 1.8.3 and needs a test in a car. "Save logs" from such a car shows what is needed; it goes into `app/rhmiapp_id4/idrive_key_hold.hpp` |
| What is new in 1.8.4 beta, 1.8.3 beta, 1.8.2 beta, 1.8.1 beta and 1.8 beta | 1.8.4 runs in two cars, and CarPlay's directions show in one of them; its new functions have no report yet: the touchpad, the echo in CarPlay calls and the radio when Android Auto starts need a test in a car, T1 to T9. 1.8.3 runs in four cars: the faster start, play after RADIO, and CarPlay after R with a manual gearbox have been seen there; its other new functions have no report yet. 1.8.2 runs in three cars: in an F36 BMW's own route now stays in the head-up display, and in an F33 the connection by cable stays while iDrive has the screen, and the arrival time shows, and in an F21 CarPlay by cable works; its other points have no report yet. 1.8.1 runs in ten cars, and in one of them the song now shows in the cluster; its other points have no report yet. 1.8 runs in cars, and its roundabouts and smaller speed limit sign have been seen there, RADIO works again in another one, and the iDrive buttons work in an F22 with `NBTevo_C14484J`; its other new functions have no report yet. The steps are in [TESTING.md](TESTING.md), Q1 to Q13, J1 to J12 and L1 to L9 |
| 6WB instrument cluster | Nobody has reported from one yet |
| The song in a 6WA cluster | It is still missing in some cars. Two causes are known: a third kind of 6WA (known since 1.8.1), and CarPlay without a cable, where the song does not arrive over Bluetooth (1.8.2 has a correction). If it is missing in yours, play a song for 3 minutes without a route, then "Save logs" |
| iPhone calls in the cluster | Nobody has reported on them yet |
| The menu's languages | The German texts have been corrected by an owner. Nobody who speaks the others has told us about them yet. They are one table: `app/rhmiapp_id4/menu_texts.py`. Correct a text there and run the file once |

[How it works](app/docs/how-it-works.md) marks everything that is still **(open)**.

## Send a change

1. For anything bigger than a small fix, open an issue first, so that two people do not do the same work.
2. Fork the repository and make a branch.
3. Make the change. One topic for each pull request.
4. Run the tests ([BUILDING.md](BUILDING.md), part 5). Add one if you can: most parts have a test that needs no car. A change to the Windows installer has tests of its own, in the same place.
5. Open the pull request. Say what you changed, why, and **how it was tested**. "Built and tested on a PC, not in a car" is fine, as long as it says so.

**Style**

- Write like the code around it. The compiler is old: C++ is `gnu++0x`, C is C99.
- Shell scripts that run on the car are plain `sh` with LF line ends. Many usual commands are missing there.
- Comments and texts in plain English. Say why, not only what.
- This project is for iDrive 4 only. Code for other iDrive versions belongs in [NBT-AAD](https://github.com/Sq00ky/Supra-iDrive6-Android-Auto).

## Rules for work on a car

These keep other people's cars safe. A change that breaks one of them will not be taken.

- Parked, gear in P, with a battery charger. Never test while driving; on a drive the passenger does it.
- Try new things from memory (`/dev/shmem`) before they go on the disk: a restart then removes them.
- Do not change files of BMW's, the firewall or the coding.
- The reversing camera and the parking sensors always come first.
- Never use `/sbin/shutdown` on the head unit.
- Settings of the car that a program changes are saved first and put back.

## Never commit

- Libraries, programs or other files from a head unit, or from the QNX development kit
- Passwords, SSH keys, hotspot settings, recordings of network traffic
- Logs or pictures that show a VIN, names, numbers or places

`id4-local/` and `out/` are ignored by Git, for exactly these files.

## Licence of your contribution

Your change to a file is under that file's licence ([NOTICE.md](NOTICE.md) says which):

- **CarPlay and cluster files under the GPL:** GPL-3.0-only, with the additional permissions in [GPL-PERMISSIONS.md](GPL-PERMISSIONS.md) for combining it with NBT-AAD and the head unit's libraries
- **The installer:** GPL-3.0-only
- **Everything else:** PolyForm Noncommercial License 1.0.0

New files begin with an `SPDX-License-Identifier` line. By sending a change you confirm that you wrote it, or may pass it on under that licence. If you
took code from another project, say which one and name its licence.
