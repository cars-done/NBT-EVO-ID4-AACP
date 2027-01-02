# Building

The build runs in **Git Bash on Windows**.

## 1. What you need

- **Git for Windows** and **Python 3**
- **QNX SDP 6.5** for Windows in `C:\QNX650` (another place: set `QNX650`), under your own licence. Its ARM compiler and headers are
  enough; the ARM target libraries are not needed
- **Libraries from your own head unit**, see 2
- For CarPlay: the sources of five open libraries, see 3. `nbt-wifi` uses two of them, Mbed TLS and lwIP

## 2. Libraries from your head unit

They belong to BMW, QNX and others, so they are not in this repository. Do not publish them or add them to a commit. Copy these
files into one folder, for example `id4-local/unit-libs` (Git ignores `id4-local`):

| File | Needed for |
|---|---|
| `libc.so.3`, `libsocket.so.3`, `libstdc++.so.6` | everything |
| `libm.so.2`, `libusbdi.so.2` | `nbt-aad`, `nbt-carplay`, `nbt-wifi` |
| `libscreen.so.1`, `libssl.so.2`, `libcrypto.so.2` | `nbt-aad` |
| `libAppFramework.A.so`, `libCoreFramework.A.so` | menu entries |

The programs run on the processor `hu-omap`. SSH ends on the other one, which sees the files under `/net/hu-omap`. The two framework
libraries are in `/opt/hmi/ID4/lib`. For the others look in `/boot/lib`, `/lib`, `/usr/lib` and `/opt/mm/lib`. If a link does not
resolve over `/net`, run the command on that processor: `on -f /net/hu-omap cat FILE`.

## 3. Libraries for CarPlay

Download and unpack the official releases:

| Library | For |
|---|---|
| [Mbed TLS 3.6.7](https://github.com/Mbed-TLS/mbedtls/releases/tag/v3.6.7) | encryption |
| [Monocypher 4.0.2](https://github.com/LoupVaillant/Monocypher/tree/4.0.2) | encryption |
| [lwIP 2.2.1](https://github.com/lwip-tcpip/lwip/tree/STABLE-2_2_1_RELEASE) | the network over the USB cable, and on a USB Wi-Fi adapter |
| [Opus 1.5.2](https://github.com/xiph/opus/tree/v1.5.2) | Siri, directions and calls |
| [FAAD2 2.11.2](https://github.com/FreewareAdvancedAudio/faad2/tree/2.11.2) | music |

From the folder of this file, in this order:

```sh
python app/tools/nosdk/prepare_carplay_deps.py PATH/mbedtls-3.6.7 PATH/monocypher-4.0.2 PATH/lwip-2.2.1 \
    PATH/opus-1.5.2 PATH/faad2-2.11.2 id4-local/carplay-deps
```

This copies the sources and makes two small changes to Mbed TLS (empty names and old time formats in certificates), and switches off
its processor-specific code. In lwIP it corrects a published fault (CVE-2026-147166, since 1.8.1). The other libraries stay as they are. `nbt-carplay` in the releases 1.5 beta to 1.8.4 beta was built from
exactly these versions. If your folder `carplay-deps` is older than 1.8.1, the build stops and says so: run the line above again, or only
`python app/tools/nosdk/prepare_carplay_deps.py --lwip id4-local/carplay-deps`.

## 4. Build

```sh
export CARLIBS="$(cygpath -m "$PWD/id4-local/unit-libs")"
export CPDEPS="$(cygpath -m "$PWD/id4-local/carplay-deps")"
cd app
sh tools/nosdk/build-daemon.sh ../out/daemon       # nbt-aad
sh tools/nosdk/build-carplay.sh ../out/carplay     # nbt-carplay
sh tools/nosdk/build-id4-menu.sh ../out/menu       # NbtAad4 and NbtCarPlay4
sh tools/nosdk/build-wifi.sh ../out/wifi           # nbt-wifi, for USB Wi-Fi adapters
```

`JOBS=8` in front of the last line compiles more files at a time. The adapters' [firmware](app/firmware/README.md) is in the repository.

`out` is ignored by Git. To make the Windows installer and the zip for an installation by hand from it: [installer/README.md](installer/README.md). The programs are covered by the licences in [NOTICE.md](NOTICE.md).

## 5. Tests

They run on Linux, or in WSL on Windows, and need no car. The whole suite:

```sh
bash app/tests/run_all.sh
```

The scripts for iDrive 4 run on their own. `CPDEPS` is the folder from 3:

```sh
bash app/tests/test_id4_aa_sh.sh
bash app/tests/test_id4_menu_sh.sh
bash app/tests/test_id4_bt_run.sh
bash app/tests/test_id4_hotspot_run.sh
CPDEPS="$PWD/id4-local/carplay-deps" bash app/tests/test_carplay_host.sh
```

Needed: `g++`, `make`, Python 3 with `cryptography`, and the OpenSSL 3 libraries. The CarPlay test has nine parts and takes about eight minutes; the parts `wifi` and `stick` are for USB Wi-Fi adapters, with a pretend adapter and phone, and need
root of a network of their own (`unshare -Urn`). Two copies of the whole suite at the same time get in
each other's way: `run_all_alone.sh` gives one its own network and `/tmp`.

The Windows installer has its own tests: `python installer/tests/test_installer.py`.
