// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Required Notice: Copyright (c) 2026 nanaisu - NBT-AAD (https://github.com/Sq00ky/Supra-iDrive6-Android-Auto)
//
// NBT-AAD: Android Auto for the BMW NBT Evo with iDrive 4.
// Official source: https://github.com/Sq00ky/Supra-iDrive6-Android-Auto
//
// This file (and the whole of NBT-AAD) is licensed under the following terms:
//
// # PolyForm Noncommercial License 1.0.0
//
// <https://polyformproject.org/licenses/noncommercial/1.0.0>
//
// ## Acceptance
//
// In order to get any license under these terms, you must agree to them as both strict obligations and conditions to all your licenses.
//
// ## Copyright License
//
// The licensor grants you a copyright license for the software to do everything you might do with the software that would otherwise infringe the licensor's copyright in it for any permitted purpose.  However, you may only distribute the software according to [Distribution License](#distribution-license) and make changes or new works based on the software according to [Changes and New Works License](#changes-and-new-works-license).
//
// ## Distribution License
//
// The licensor grants you an additional copyright license to distribute copies of the software.  Your license to distribute covers distributing the software with changes and new works permitted by [Changes and New Works License](#changes-and-new-works-license).
//
// ## Notices
//
// You must ensure that anyone who gets a copy of any part of the software from you also gets a copy of these terms or the URL for them above, as well as copies of any plain-text lines beginning with `Required Notice:` that the licensor provided with the software.  For example:
//
// > Required Notice: Copyright Yoyodyne, Inc. (http://example.com)
//
// ## Changes and New Works License
//
// The licensor grants you an additional copyright license to make changes and new works based on the software for any permitted purpose.
//
// ## Patent License
//
// The licensor grants you a patent license for the software that covers patent claims the licensor can license, or becomes able to license, that you would infringe by using the software.
//
// ## Noncommercial Purposes
//
// Any noncommercial purpose is a permitted purpose.
//
// ## Personal Uses
//
// Personal use for research, experiment, and testing for the benefit of public knowledge, personal study, private entertainment, hobby projects, amateur pursuits, or religious observance, without any anticipated commercial application, is use for a permitted purpose.
//
// ## Noncommercial Organizations
//
// Use by any charitable organization, educational institution, public research organization, public safety or health organization, environmental protection organization, or government institution is use for a permitted purpose regardless of the source of funding or obligations resulting from the funding.
//
// ## Fair Use
//
// You may have "fair use" rights for the software under the law. These terms do not limit them.
//
// ## No Other Rights
//
// These terms do not allow you to sublicense or transfer any of your licenses to anyone else, or prevent the licensor from granting licenses to anyone else.  These terms do not imply any other licenses.
//
// ## Patent Defense
//
// If you make any written claim that the software infringes or contributes to infringement of any patent, your patent license for the software granted under these terms ends immediately. If your company makes such a claim, your patent license ends immediately for work on behalf of your company.
//
// ## Violations
//
// The first time you are notified in writing that you have violated any of these terms, or done anything with the software not covered by your licenses, your licenses can nonetheless continue if you come into full compliance with these terms, and take practical steps to correct past violations, within 32 days of receiving notice.  Otherwise, all your licenses end immediately.
//
// ## No Liability
//
// ***As far as the law allows, the software comes as is, without any warranty or condition, and the licensor will not be liable to you for any damages arising out of these terms or the use or nature of the software, under any kind of legal claim.***
//
// ## Definitions
//
// The **licensor** is the individual or entity offering these terms, and the **software** is the software the licensor makes available under these terms.
//
// **You** refers to the individual or entity agreeing to these terms.
//
// **Your company** is any legal entity, sole proprietorship, or other kind of organization that you work for, plus all organizations that have control over, are under the control of, or are under common control with that organization.  **Control** means ownership of substantially all the assets of an entity, or the power to direct its management and policies by vote, contract, or otherwise.  Control can be direct or indirect.
//
// **Your licenses** are all the licenses granted to you for the software under these terms.
//
// **Use** means anything you do with the software requiring one of your licenses.

#include "nbt_env.hpp"
#include "car_config.hpp"
#include "video/dce_rules.hpp"
#include "video_manager.hpp"
#include "volume_osd.hpp"
#include "license_text.hpp"
#include "tcp_server.hpp"
#include "usb_accessory.hpp"
#include "session_owner.hpp"
#include "aa_session.hpp"
#include "wireless_setup.hpp"
#include "hotspot.hpp"
#include "aa_back_home.hpp"               // BACK with nothing to go back to
#include "keys_back.hpp"                  // NAV, MEDIA twice: the picture back from iDrive's screens
#include "phone_front.hpp"
#include "aa_step.hpp"
#include "cluster/screen_nav.hpp"
#include "cluster/media_state.hpp"        // the song, for the same
#include "cluster/nav_state_file.hpp"     // directions for --id4-cluster
#include "id4_cluster.hpp"
#include "idrive_places.hpp"               // what the key hold needs to know of another iDrive software (--idrive-places)
#include "log_keep.hpp"                   // the logs, on the disk (--keep-logs)
#include "id4_bt.hpp"                     // Bluetooth service and hotspot (--id4-bt)
#include "carplay_link.hpp"               // CarPlay: nbt-carplay's picture and keys
#include "carplay_sound.hpp"
#include "phone_source.hpp"                // Android Auto's sound in the car
#include "keyframe_ask.hpp"
#include "aa_keys.hpp"
#include "car/ccs_config.hpp"
#include "car/ccs_input.hpp"
#include "car/touch_pad.hpp"
#include "aa_mic.hpp"
#include "car/car_file.hpp"
#include "car/gps.hpp"
#include "car/vehicle.hpp"
#include "car/gear.hpp"
#include "car/quick_keys.hpp"
#include "quick_open.hpp"
#include "car/car_calls.hpp"               // the iPhone's calls in the cluster and in iDrive
#include "car/phone_link.hpp"
#include "car/cameras.hpp"
#include "car/volume_input.hpp"
#include "car/input_activity.hpp"
#include "most/client.hpp"
#include "most/trace.hpp"
#include "crash_handler.hpp"
#include "ram_log.hpp"
#include "neutral_resume.hpp"
#include "screenshot.hpp"

#include <arpa/inet.h>
#include <errno.h>
#include <fcntl.h>
#include <net/if.h>
#include <netinet/in.h>
#include <pthread.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <string>
#include <sys/ioctl.h>
#include <sys/socket.h>
#ifdef __QNX__
#include <sys/sockio.h>
#endif
#include <sys/stat.h>
#include <termios.h>
#include <time.h>
#include <unistd.h>
#include <vector>

static volatile sig_atomic_t g_running = 1;
// Seconds since the head unit started, for the log.
static double upSec() {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (double)ts.tv_sec + (double)ts.tv_nsec / 1e9;
}
static uint32_t upMs() { return (uint32_t)(upSec() * 1000.0); }
static uint32_t monoMs() {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (uint32_t)ts.tv_sec * 1000u + (uint32_t)(ts.tv_nsec / 1000000);
}
static uint32_t monoSecs() {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (uint32_t)ts.tv_sec;
}
static nbt::AASession g_session;
static nbt::AaBackHome g_backHome;           // BACK on an app's first page
static nbt::most::Client g_most;             // the one MOST client, started once its consumers have attached
static nbt::car::CcsInput g_ccs;             // iDrive controller and voice button: a consumer of g_most
static nbt::car::VolumeInput g_carVolume;    // the car's volume for the bar: a consumer of g_most
static nbt::car::TouchPad g_touchPad;          // the controller's touchpad, only with the setting: a consumer of g_most
static nbt::car::InputActivity g_carInput;   // any car control the driver touched: a consumer of g_most
static nbt::car::Cameras g_cameras;          // side view, night vision
static nbt::car::PhoneLink g_phoneLink;          // the iPhone's ticks in the car's Bluetooth settings
static nbt::car::CarCalls g_carCalls;
static nbt::car::CarGear g_carGear;          // the car's gear: a consumer of g_most
static nbt::car::QuickKeys g_quickKeys;      // iDrive's keys 1 to 8: a consumer of g_most
static nbt::car::CarFile g_carFile;          // the same for CarPlay
static bool g_carplayOn = false;             // main thread
static nbt::car::CarGps g_carGps;            // the car's position and heading for the phone: a consumer of g_most
static nbt::car::CarVehicle g_carVehicle;    // its speed, gear and parking brake for the phone: a consumer of g_most
static nbt::most::Trace g_mostTrace;         // NBT_MOST_LOG=1: logs what g_most sees
static volatile sig_atomic_t g_mainWake = 0;   // cuts the main loop's 250 ms sleep short

// ---- Single instance + control port (NBT_CTL=0 disables, NBT_CTL_PORT overrides 52790) -------------------
// The first instance owns UDP 127.0.0.1:52790; a later one finds the port taken, sends "show" to the running daemon and
// exits before touching the screen or Bluetooth. The menu app sends "show" (its Open row), "quick" (its page opened
// with one of the keys 1 to 8), "pdc <n>", "gear <n>" and "daynight <n>".
static volatile sig_atomic_t g_showReq = 0;
static volatile sig_atomic_t g_quickReq = 0;   // the same from one of the keys 1 to 8 ("quick"): not over reverse, park assist or a camera
static volatile sig_atomic_t g_hideReq = 0;   // MENU, a key that is iDrive's, or the BMW icon on CarPlay's home screen
static int g_ctlFd = -1;

// ---- Screen ownership: who should see the display right now ---------------------------------------------
// The picture is shown only while nothing else claims the screen:
//   g_userExit  - the driver left Android Auto (the phone's "exit to car" icon, VideoFocusRequest UNFOCUSED); cleared by
//                 the menu's Open row ("show"), by the phone asking for focus again, or by a new session.
//   g_gear      - the car's gear (car/gear.hpp). Reverse gives iDrive the screen for the camera; leaving reverse brings
//                 the picture back unless the driver had exited.
//   g_idriveGear - the same from the menu app (CDS "driving.gear", message "gear <n>", /dev/shmem/nbt-aad-gear at start).
//                 It counts while g_gear is unknown: the car may be in reverse already when nbt-aad starts, or has a
//                 manual gearbox and is out of reverse.
//   g_pdc       - park distance control / park assist state from the menu app (CDS "sensors.PDCStatus", message
//                 "pdc <n>", /dev/shmem/nbt-aad-pdc at start). While it is active iDrive gets the screen for the parking
//                 view. NBT_PDC_ACTIVE lists the active values (default 1).
//   g_inputToPhone - the controller's events reach the phone only while the picture is up: from a session's first picture on.
static volatile sig_atomic_t g_userExit = 0;
static volatile sig_atomic_t g_carExit = 0;   // left with a car key: only the menu's Open or a new session undoes it
static volatile sig_atomic_t g_inputToPhone = 0;
static volatile uint32_t g_keyDown = 0;       // the button the phone knows as pressed, 0 = none
static volatile int g_gear = -1;
static volatile int g_idriveGear = -1;
static volatile int g_pdc = -1;                    // -1 = unknown (no report yet)
// The phone's focus requests: a short queue, so that a newer one does not overwrite one not read yet.
enum { kFocusQ = 8 };
static int g_focusQ[kFocusQ];
static int g_focusN = 0;
static pthread_mutex_t g_focusMu = PTHREAD_MUTEX_INITIALIZER;
static void pushFocus(int v) {
    pthread_mutex_lock(&g_focusMu);
    if (g_focusN == kFocusQ) memmove(g_focusQ, g_focusQ + 1, (size_t)--g_focusN * sizeof(int));
    g_focusQ[g_focusN++] = v;
    pthread_mutex_unlock(&g_focusMu);
}
static bool popFocus(int* v) {
    pthread_mutex_lock(&g_focusMu);
    const bool any = g_focusN > 0;
    if (any) {
        *v = g_focusQ[0];
        memmove(g_focusQ, g_focusQ + 1, (size_t)--g_focusN * sizeof(int));
    }
    pthread_mutex_unlock(&g_focusMu);
    return any;
}

static const char* const kPdcFile = "/dev/shmem/nbt-aad-pdc";
static const char* const kGearFile = "/dev/shmem/nbt-aad-gear";
// Day / night for the phone's dark or light look, from the menu app (the car's lights or its Settings page): message
// "daynight <n>", and the file at start. 2 = night, 1 = day, 0 = the phone's own.
static volatile int g_dayNight = -1;
static const char* const kDayNightFile = "/dev/shmem/nbt-aad-daynight";
static int dayNightToNight(int v) { return v == 2 ? 1 : (v == 1 ? 0 : -1); }
static void readDayNightFile() {
    FILE* f = fopen(kDayNightFile, "r");
    if (!f) return;
    int v = -1;
    if (fscanf(f, "daynight %d", &v) == 1) {
        g_dayNight = v;
        printf("[Night] initial day/night change-over %d (from %s)\n", v, kDayNightFile);
    }
    fclose(f);
}

// The choices of the Settings page that nbt-aad looks up while it runs: files next to the menu app (aa.sh's
// NBT_CLUSTER_DIR).
static void menuChoice(const char* name, char* w, size_t n) {
    const char* d = getenv("NBT_CLUSTER_DIR");
    w[0] = 0;
    if (!d || !*d) return;
    FILE* f = fopen((std::string(d) + "/" + name).c_str(), "r");
    if (!f) return;
    if (!fgets(w, (int)n, f)) w[0] = 0;
    fclose(f);
    w[strcspn(w, "\r\n ")] = 0;
}
static nbt::PhoneFront g_phoneFront;
static const char* const kFrontSeen = "/dev/shmem/nbt-aad-front-seen";   // there: a phone has connected since the head unit started
static const char* const kOpenAsked = "/dev/shmem/nbt-aad-open-asked";   // the menu's Open with no phone there
static bool phoneToFront() {
    char w[16];
    menuChoice("phone.front", w, sizeof w);
    const bool first = access(kFrontSeen, F_OK) != 0;
    const bool asked = nbt::PhoneFront::askedSince(kOpenAsked, monoMs());
    unlink(kOpenAsked);
    if (first) { const int fd = open(kFrontSeen, O_WRONLY | O_CREAT, 0644); if (fd >= 0) close(fd); }
    const bool front = g_phoneFront.begins(w, first, asked, monoMs());
    if (*w) printf("[Focus] a phone is here, \"Phone to front\" is %s%s: %s\n", w, asked ? ", Open was pressed" : "",
                   front ? "it takes the screen" : "it waits behind iDrive (Open, or NAV, shows it)");
    return front;
}

static void readPdcFile() {
    FILE* f = fopen(kPdcFile, "r");
    if (!f) return;
    int v = -1;
    if (fscanf(f, "pdc %d", &v) == 1) {
        g_pdc = v;
        printf("[Park] initial park-assist state %d (from %s)\n", v, kPdcFile);
    }
    fclose(f);
}

static void readGearFile() {
    char text[32] = "";
    FILE* f = fopen(kGearFile, "r");
    if (f) { if (!fgets(text, sizeof text, f)) text[0] = 0; fclose(f); }
    const int gear = nbt::car::gearFromText(text);
    if (gear >= 0) {
        g_idriveGear = gear;
        printf("[Gear] %s when nbt-aad started, says iDrive\n", nbt::car::gearName(gear));
    } else {
        printf("[Gear] iDrive has not said the gear: a car in reverse already is not noticed before the selector moves\n");
    }
}

// sensors.PDCStatus values (libhmiremoting CCdsPropertyPDCStatus_Function::onStatus @0x2181ac, Ghidra): CAN status
// nibble 0xA_ -> 1, 0x7_ -> 0, 0xFF -> 3 (signal invalid), anything else -> 2. 1 is taken as "park assist on".
// NBT_PDC_ACTIVE (comma list, e.g. "1,2") overrides. Unknown (-1, no report yet) is never active.
static bool pdcActive(int v) {
    if (v < 0) return false;
    static int parsed = 0, n = 0, list[16];
    if (!parsed) {
        parsed = 1;
        const char* e = getenv("NBT_PDC_ACTIVE");
        for (const char* p = e; p && *p && n < 16;) {
            char* end = NULL;
            long x = strtol(p, &end, 0);
            if (end == p) break;
            list[n++] = (int)x;
            p = (*end == ',') ? end + 1 : end;
        }
    }
    if (n) { for (int k = 0; k < n; ++k) if (list[k] == v) return true; return false; }
    return v == 1;
}

static uint16_t ctlPort() {
    const char* p = getenv("NBT_CTL_PORT");
    int v = (p && *p) ? atoi(p) : 52790;
    return (uint16_t)((v > 0 && v < 65536) ? v : 52790);
}

static void* ctlThread(void*) {
    char buf[512];
    while (g_running) {
        struct sockaddr_in from;
        socklen_t flen = sizeof(from);
        ssize_t n = recvfrom(g_ctlFd, buf, sizeof(buf) - 1, 0, (struct sockaddr*)&from, &flen);
        if (n <= 0) { if (n < 0 && errno != EINTR) usleep(200000); continue; }
        buf[n] = 0;
        if (!strncmp(buf, "ping", 4)) {
            const char* pong = "pong";
            sendto(g_ctlFd, pong, 4, 0, (struct sockaddr*)&from, flen);
        }
        else if (!strncmp(buf, "show", 4)) { printf("[Ctl] 'show' (the menu's Open): the picture to the front.\n"); g_showReq = 1; }
        else if (!strncmp(buf, "quick", 5)) { g_quickReq = 1; g_mainWake = 1; }
        else if (!strncmp(buf, "pdc ", 4)) {
            int v = atoi(buf + 4);
            const bool changed = v != g_pdc;
            if (changed) printf("[Park] [%9.3f] park-assist state %d -> %d (from the menu app)\n", upSec(), (int)g_pdc, v);
            g_pdc = v;
            if (changed) g_mainWake = 1;
        }
        else if (!strncmp(buf, "gear ", 5)) {
            const int v = nbt::car::gearFromText(buf);
            if (v >= 0 && v != g_idriveGear) { g_idriveGear = v; g_mainWake = 1; }
        }
        else if (!strncmp(buf, "daynight ", 9)) {
            int v = atoi(buf + 9);
            if (v != g_dayNight) printf("[Night] day / night %d -> %d (from the menu app)\n", (int)g_dayNight, v);
            g_dayNight = v;
        }
        else if (!strncmp(buf, "quit", 4)) { printf("[Ctl] [%9.3f] 'quit' received.\n", upSec()); g_running = 0; }
        else printf("[Ctl] unknown request '%s' ignored.\n", buf);
    }
    return NULL;
}

// Returns false when another instance is running (request forwarded, caller exits).
static bool ctlClaimOrForward() {
    if (nbt::envFlag("NBT_CTL") == 0) { printf("[Ctl] NBT_CTL=0: single-instance control port off.\n"); return true; }
    struct sockaddr_in a;
    memset(&a, 0, sizeof(a));
    a.sin_family = AF_INET;
    a.sin_port = htons(ctlPort());
    a.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    int fd = socket(AF_INET, SOCK_DGRAM, 0);
    if (fd < 0) { printf("[Ctl] socket failed (errno %d): continuing without control port.\n", errno); return true; }
    if (bind(fd, (struct sockaddr*)&a, sizeof(a)) == 0) {
        g_ctlFd = fd;
        pthread_t t;
        if (pthread_create(&t, NULL, &ctlThread, NULL) == 0) pthread_detach(t);
        printf("[Ctl] control port 127.0.0.1:%u (single instance).\n", (unsigned)ctlPort());
        return true;
    }
    int e = errno;
    if (e == EADDRINUSE) {
        const char* req = "show";
        sendto(fd, req, strlen(req), 0, (struct sockaddr*)&a, sizeof(a));
        close(fd);
        printf("[Ctl] nbt-aad is already running: asked it to come to the front. Exiting.\n");
        return false;
    }
    close(fd);
    printf("[Ctl] bind failed (errno %d): continuing without control port.\n", e);
    return true;
}

// ---- Wireless Android Auto (NBT_WIRELESS=0 disables) ---------------------------------
// The phone connects to us over Bluetooth (the serial device --id4-bt makes), we send it the hotspot's name and password
// and our address and port, and the phone then opens the session over Wi-Fi itself.
static uint16_t g_aaPort = 5277;
static volatile int g_btLink = 0;              // wireless thread: the phone's Bluetooth setup link is open
// Seconds to wait for the phone's TCP connect after it closes Bluetooth having accepted the Wi-Fi details: joining
// the hotspot and DHCP take their time. NBT_WIFI_JOIN_WAIT_S=5..90, default 20.
static int wifiJoinWaitS() {
    const char* e = getenv("NBT_WIFI_JOIN_WAIT_S");
    int v = (e && *e) ? atoi(e) : 20;
    return v < 5 ? 5 : v > 90 ? 90 : v;
}

// For the menu app and aa.sh: "<state> <pid> <overlay> <beat> 0 0 <kind>" in /dev/shmem/nbt-aad-state. State = starting | idle |
// connecting | connected; overlay = 0 no picture on the screen, 1 the phone's picture is on it and the controller drives the
// phone, 2 the same while BACK is being held (the menu app must not take iDrive back to its page meanwhile); kind = whose
// session it is, "aa", "carplay" or "-"; beat = goes on once a second while the main loop runs, so that a program that hangs is
// seen (0: not running yet). The two zeros keep the places the readers expect.
static const char* const kUiStateFile = "/dev/shmem/nbt-aad-state";
static const char* sessionKind();
static void writeUiState(const char* state, int overlay, unsigned beat = 0) {
    // One record, written over the previous bytes before the file is shortened: /dev/shmem has no rename(), and O_TRUNC
    // would leave a moment in which a reader finds nothing.
    char rec[80];
    int n = snprintf(rec, sizeof(rec), "%-11.11s %10d %d %05u 0 0 %s\n", state, (int)getpid(), overlay, beat, sessionKind());
    if (n < 0) return;
    int fd = open(kUiStateFile, O_WRONLY | O_CREAT, 0666);
    static bool s_warned = false;
    if (fd < 0) {
        if (!s_warned) { printf("[UiState] cannot write %s: %s\n", kUiStateFile, strerror(errno)); s_warned = true; }
        return;
    }
    fchmod(fd, 0666);   // readable by iDrive whatever our umask is
    ssize_t w = write(fd, rec, (size_t)n);
    if (w == n) ftruncate(fd, n);   // drop a longer old record only after the new line is in place
    else if (!s_warned) { printf("[UiState] short write to %s\n", kUiStateFile); s_warned = true; }
    close(fd);
}
static void onNavStatus(uint16_t id, const uint8_t* body, size_t len, void*) {
    if (*nbt::navfile::file() && body) nbt::navfile::nav_status(id, body, len);
}
static nbt::PhoneSource g_phoneSource;          // the car plays the phone's sound again when the phone starts to play
static void onMediaStatus(uint16_t id, const uint8_t* body, size_t len, void*) {
    nbt::mediafile::message(id, body, len);
    if (id == 0x8001 && body) g_phoneSource.playing(nbt::mediafile::now().state);
}
static volatile bool g_sessionActive = false;   // a session is running (set by connect/end callbacks)
static nbt::SessionOwner g_owner;               // which transport that session came in on (session_owner.hpp)
static const char* sessionKind() {
    const nbt::Transport o = g_owner.get();
    return o == nbt::kTransportNone ? "-" : o == nbt::kTransportCarplay ? "carplay" : "aa";
}
static pthread_mutex_t g_connectMutex = PTHREAD_MUTEX_INITIALIZER;   // serializes the start of a session
static bool wirelessSessionActive() { return g_owner.get() == nbt::kTransportTcp; }
// CarPlay runs, but its iPhone is off the car's Bluetooth (the file is id4_bt.cpp's, only without the cable): an Android phone
// gets its Wi-Fi details as without CarPlay, and takes over once it connects (startSession()).
static bool carplayGivesWay() { return g_owner.get() == nbt::kTransportCarplay && access("/dev/shmem/nbt-carplay-alone", F_OK) == 0; }
static void endCarplay();
static nbt::VideoManager* g_video = NULL;       // for the session callbacks (valid between init and teardown)

// Prints the Wi-Fi clients the head unit currently knows on the hotspot (ARP table), so a log shows whether the phone
// actually joined the network it was offered.
static void logStations(const char* tag) {
    if (nbt::stickEnabled()) return;   // nbt-wifi's network: its log has them
    const std::string net = nbt::subnetPrefix24(nbt::hotspotIp());
    FILE* p = popen("arp -an", "r");
    if (!p) return;
    char line[256];
    int n = 0;
    while (fgets(line, sizeof(line), p)) {
        if (!net.empty() && strstr(line, net.c_str())) {
            line[strcspn(line, "\r\n")] = 0;
            printf("[Wireless] AP client (%s): %s\n", tag, line);
            ++n;
        }
    }
    pclose(p);
    if (!n) printf("[Wireless] AP clients (%s): none in ARP table (%sx)\n", tag, net.c_str());
}

static nbt::TcpServer* g_tcp = NULL;           // set once the listener runs (the wireless thread re-creates it)
static nbt::UsbAccessory* g_usb = NULL;        // set while Android Auto by cable runs (NBT_USB=1)
static const uint32_t kUsbByeWaitMs = 500;     // at shutdown: how long the phone may take to answer the goodbye

// 1 = the interface has an IPv4 address, 0 = it has none or does not exist (the car's Wi-Fi access point is off).
static int ifaceHasIpv4(const char* ifn) {
    int s = socket(AF_INET, SOCK_DGRAM, 0);
    if (s < 0) return -1;
    struct ifreq ifr;
    memset(&ifr, 0, sizeof(ifr));
    strncpy(ifr.ifr_name, ifn, sizeof(ifr.ifr_name) - 1);
    int up = 0;
    if (ioctl(s, SIOCGIFADDR, &ifr) == 0) {
        const sockaddr_in* sin = reinterpret_cast<const sockaddr_in*>(&ifr.ifr_addr);
        up = (sin->sin_family == AF_INET && sin->sin_addr.s_addr != 0) ? 1 : 0;
    }
    close(s);
    return up;
}

// Ignition off/on while the head unit stays up switches the hotspot off and on again under a daemon that keeps running:
// the phone then takes the Wi-Fi details over Bluetooth but never connects until there is a new listening socket.
static void recoverWifiPath(const char* why) {
    if (nbt::stickEnabled()) return;   // the listener is on loopback: always there
    if (g_tcp) g_tcp->requestRebind(why);
    fflush(stdout);
}

// --id4-bt has seen the hotspot go off and come back, also while a session was running and nobody looked here (id4_bt.cpp, HotspotWatch).
static bool hotspotCameBack() {
    static std::string last;
    std::string s;
    if (!nbt::readWholeFile("/dev/shmem/nbt-aad-id4-hotspot.back", s) || s.empty() || s == last) return false;
    last = s;
    return true;
}

// The hotspot's name and password (NBT_AP_CFG, written by --id4-bt). Without them there is nothing a phone could be told.
static const int kApCfgRecheckSec = 10;

static void* wirelessThread(void*) {
    const char* dev = getenv("NBT_BTSPP_DEV");
    const char* cfg = getenv("NBT_AP_CFG");
    if (!dev || !*dev || !cfg || !*cfg) {
        printf("[Wireless] NBT_BTSPP_DEV and NBT_AP_CFG are not set (aa.sh sets them): no wireless Android Auto\n");
        return NULL;
    }
    const char* ifn = nbt::hotspotIf();
    int apState = -1;           // ifn: -1 unknown, 0 no IP (hotspot off), 1 has an IP
    int apPoll = 0;
    int apCfgState = -1;        // hotspot config: -1 not checked yet, 0 none, 1 present
    uint32_t apCfgChecked = 0;
    int fails = 0;              // handshakes in a row that failed
    hotspotCameBack();          // what was before our start does not count
    while (g_running) {
        // Nothing to do while a session is running; re-arm after it ends.
        if (g_sessionActive && !carplayGivesWay()) { sleep(1); continue; }

        // Watch the hotspot while idle (every ~2 s).
        if ((apPoll++ % 4) == 0 && !nbt::stickEnabled()) {
            int st = ifaceHasIpv4(ifn);
            if (st >= 0 && st != apState) {
                if (st == 0) printf("[Wireless] %s has no IP address: the car's hotspot is off\n", ifn);
                else if (apState == 0) recoverWifiPath("the car's hotspot came back");
                apState = st;
            }
            if (hotspotCameBack()) recoverWifiPath("the car's hotspot was off for a while");
        }

        // No hotspot config: leave the phone's Bluetooth link alone and look again every kApCfgRecheckSec.
        if (apCfgState != 1) {
            uint32_t now = monoSecs();
            if (apCfgState < 0 || now - apCfgChecked >= (uint32_t)kApCfgRecheckSec) {
                apCfgChecked = now;
                nbt::ApInfo ap;
                const int st = nbt::loadHotspotConfig(cfg, ap, true) ? 1 : 0;
                if (st == 0 && apCfgState < 0)
                    printf("[Wireless] no hotspot config (%s): checking again every %d s\n", cfg, kApCfgRecheckSec);
                if (st == 1 && apCfgState == 0) printf("[Wireless] hotspot config found\n");
                apCfgState = st;
            }
            if (apCfgState != 1) { usleep(500000); continue; }
        }

        // The serial device only exists while the phone's Bluetooth link is up: poll for it first and only then read the
        // hotspot config (keeps the log quiet while idle).
        int fd = open(dev, O_RDWR);
        if (fd < 0) {
            static int quiet = 0;
            if ((quiet++ % 30) == 0)
                printf("[Wireless] [%9.3f] waiting for %s (%s)\n", upSec(), dev, strerror(errno));
            usleep(500000);
            continue;
        }
        nbt::ApInfo ap;
        if (!nbt::loadHotspotConfig(cfg, ap)) {
            close(fd);
            apCfgState = 0;
            apCfgChecked = monoSecs();
            continue;
        }
        nbt::fillApNetworkInfo(ifn, ap);
        if (ap.ip.empty()) {
            printf("[Wireless] no IP on %s, retry\n", ifn);
            close(fd);
            sleep(5);
            continue;
        }
        // Make the serial device a completely transparent 8-bit stream (no line editing, no signal
        // characters, no flow control, no CR/NL or parity/break mangling). Log what the driver says.
        struct termios tio;
        if (tcgetattr(fd, &tio) == 0) {
            printf("[Wireless] termios before: iflag=0x%x oflag=0x%x cflag=0x%x lflag=0x%x\n",
                   (unsigned)tio.c_iflag, (unsigned)tio.c_oflag, (unsigned)tio.c_cflag, (unsigned)tio.c_lflag);
            tio.c_iflag = 0;
            tio.c_oflag = 0;
            tio.c_lflag = 0;
            tio.c_cflag &= ~(CSIZE | PARENB);
            tio.c_cflag |= CS8 | CREAD | CLOCAL;
            for (int i = 0; i < NCCS; ++i) tio.c_cc[i] = 0;
            tio.c_cc[VMIN] = 1;
            tio.c_cc[VTIME] = 0;
            int rc = tcsetattr(fd, TCSANOW, &tio);
            struct termios chk;
            if (tcgetattr(fd, &chk) == 0)
                printf("[Wireless] termios set rc=%d now: iflag=0x%x oflag=0x%x cflag=0x%x lflag=0x%x\n", rc,
                       (unsigned)chk.c_iflag, (unsigned)chk.c_oflag, (unsigned)chk.c_cflag, (unsigned)chk.c_lflag);
        } else {
            printf("[Wireless] tcgetattr failed: %s (device left in its default mode!)\n", strerror(errno));
        }
        printf("[Wireless] [%9.3f] opened %s (fd %d), starting handshake\n", upSec(), dev, fd);
        g_btLink = 1;
        nbt::aaStep("Android Auto: phone found");
        // Handshake style: the proactive one (the hotspot's details sent without waiting to be asked) does not depend on
        // reading the phone's WifiInfoRequest; on consecutive failures rotate through the others. NBT_WPP_MODE=0/1/2 pins one.
        static const int kOrder[3] = { 2, 0, 1 };
        int mode = kOrder[fails % 3];
        const char* me = getenv("NBT_WPP_MODE");
        if (me && *me) mode = atoi(me);
        logStations("before handshake");
        bool ok = nbt::runWirelessHandshake(fd, ap, g_aaPort, 10000, mode);
        if (!ok && nbt::lastLinkForeign()) {
            g_btLink = 0;
            close(fd);
            printf("[Wireless] %s is not an Android Auto link\n", dev);
            sleep(5);
            continue;
        }
        if (!ok && nbt::lastJoinFailed()) {
            // The conversation itself worked: the same way again, and at once. The phone asks for the link again by itself.
            g_btLink = 0;
            close(fd);
            fails = 0;
            recoverWifiPath("the phone did not get into the Wi-Fi");
            sleep(1);   // until the device is gone
            continue;
        }
        printf("[Wireless] handshake %s (mode %d)\n", ok ? "done: waiting for the phone to join the Wi-Fi and connect" : "FAILED", mode);
        if (!ok) {
            g_btLink = 0;
            close(fd);
            ++fails;
            sleep(2);
            continue;
        }
        fails = 0;
        nbt::aaStep("Android Auto: the phone joins the Wi-Fi");
        // Keep the Bluetooth link open and serviced (ping replies, repeated requests) for as long as the phone wants it:
        // closing it early makes the phone abort the wireless setup.
        bool everActive = false;
        const uint32_t since = monoSecs();   // each message from the phone ends a wait: the rounds are no seconds
        uint32_t nextLook = 5;
        while (g_running) {
            bool alive = nbt::wppService(fd, 1000, ap, g_aaPort);
            const uint32_t waited = monoSecs() - since;
            if (wirelessSessionActive()) everActive = true;
            if (!alive) {
                printf("[Wireless] [%9.3f] Bluetooth link closed by the phone\n", upSec());
                if (!g_sessionActive && !everActive && !nbt::lastLinkSpokeWpp())
                    printf("[Wireless] the other end never sent an Android Auto reply (no WifiStartResponse)\n");
                break;
            }
            if (!g_sessionActive && waited >= nextLook) { nextLook = waited + 10; logStations("waiting for phone TCP connect"); }
            if (!everActive && waited > 90) { printf("[Wireless] phone did not connect within 90 s\n"); break; }
            if (everActive && !wirelessSessionActive()) { printf("[Wireless] session ended, releasing the Bluetooth link\n"); break; }
        }
        g_btLink = 0;
        close(fd);
        // A phone that joined the Wi-Fi usually drops Bluetooth before its TCP connect arrives: give it some time before
        // the listener is made again.
        const int joinWait = nbt::lastJoinFailed() ? 0 : wifiJoinWaitS();   // it said that it will not come
        for (int w = 0; !everActive && g_running && w < joinWait * 5; ++w) {
            if (wirelessSessionActive()) everActive = true;
            else usleep(200000);
        }
        if (!everActive) {
            printf("[Wireless] phone did not connect within %d s of closing Bluetooth\n", joinWait);
            recoverWifiPath("phone took the Wi-Fi details but did not connect");
        }
    }
    return NULL;
}

static void signalHandler(int sig) {
    (void)sig;       // printf is not async-signal-safe; main() reports the shutdown
    g_running = 0;   // session is stopped from main() (joining a thread in a signal handler can hang)
}

static void finishStartupStop(nbt::VideoManager* video = NULL) {
    if (video) video->stop();
    if (g_ctlFd >= 0) close(g_ctlFd);
    unlink(kUiStateFile);
    printf("[Main] Startup cancelled; startup resources released, daemon stopped.\n");
    fflush(stdout);
    _exit(0);   // the detached control thread must not race static destructors
}

static void onVideoFrame(uint32_t, std::vector<uint8_t>& frame_data, size_t data_offset,
                         size_t nal_len, uint64_t pts, void* user_data) {
    // [VideoRate]: the phone's pictures counted before the queue, one average every five seconds.
    struct VideoRateProbe {
        uint64_t frames;
        struct timespec window_start;
        bool started;
        VideoRateProbe() : frames(0), started(false) {}
    };
    static VideoRateProbe probe;
    struct timespec now;
    clock_gettime(CLOCK_MONOTONIC, &now);
    ++probe.frames;
    if (!probe.started) {
        probe.window_start = now;
        probe.started = true;
    } else {
        const double elapsed = (now.tv_sec - probe.window_start.tv_sec) +
                               (now.tv_nsec - probe.window_start.tv_nsec) / 1000000000.0;
        if (elapsed >= 5.0) {
            printf("[VideoRate] phone frames=%llu in %.2f s (%.1f fps)\n", (unsigned long long)probe.frames, elapsed,
                   probe.frames / elapsed);
            probe.frames = 0;
            probe.window_start = now;
        }
    }
    nbt::VideoManager* video = reinterpret_cast<nbt::VideoManager*>(user_data);
    if (!g_session.external()) g_backHome.frame(&frame_data[data_offset], nal_len);
    if (video) video->postVideoFrame(frame_data, data_offset, nal_len, pts);
}

static void onCodecConfig(const uint8_t* config_data, size_t config_len, void* user_data) {
    nbt::VideoManager* video = reinterpret_cast<nbt::VideoManager*>(user_data);
    if (video) {
        video->postCodecConfig(config_data, config_len);
    }
}

static nbt::ScreenNav g_screenNav;       // Waze's arrows and speed limit for the cluster
static bool screenPicture(uint8_t* y, uint8_t* uv, int w, int h, void*) { return g_video && g_video->copyPicture(y, uv, w, h); }
static double g_sessionStartS = 0;   // upSec() of the last session's start
static int g_shortSessions = 0;      // sessions in a row that ended within kShortSessionS of connecting
static const double kShortSessionS = 15.0;
static const double kGoodSessionS = 60.0;    // by cable: the phone may end it and begin the next one as often as it likes

static void onSessionEnded(void* user_data) {
    nbt::UsbAccessory* usb = g_usb;
    const nbt::AASession::Outcome outcome = g_session.outcome();
    if (usb && g_owner.get() == nbt::kTransportUsb) {
        // both, for a long one that ended with a phone standing still: it needs its USB reset, however many tries came before
        if (outcome != nbt::AASession::kNoAnswer && g_sessionStartS > 0 && upSec() - g_sessionStartS >= kGoodSessionS) usb->noteSessionGood();
        if (outcome != nbt::AASession::kEstablished) usb->noteSessionFailed(outcome == nbt::AASession::kStale);
    }
    g_screenNav.stop();
    g_sessionActive = false;
    nbt::aaStep("");
    g_owner.set(nbt::kTransportNone);
    nbt::TcpServer* server = reinterpret_cast<nbt::TcpServer*>(user_data);
    double now = upSec(), dur = g_sessionStartS > 0 ? now - g_sessionStartS : -1;
    printf("[Main] [%9.3f] Android Auto session ended after %.1f s. Resuming auto-connector probing...\n", now, dur);
    if (dur >= 0 && dur < kShortSessionS) ++g_shortSessions; else g_shortSessions = 0;
    if (g_shortSessions == 3 || (g_shortSessions > 3 && g_shortSessions % 10 == 0))
        printf("[Main] the phone ended %d sessions in a row within %.0f s of connecting (see the ByeByeRequest / "
               "'No data' lines above): Android Auto on the phone keeps giving up; its logcat (CAR.SERVICE) says why\n",
               g_shortSessions, kShortSessionS);
    if (server) {
        server->notifySessionEnded();
    }
    // Runs on the session thread (AASession::start() waits for it): drop stale frames and the
    // cached SPS/PPS. The overlay itself is handled by the main loop.
    if (g_video) g_video->endSession();
    nbt::navfile::ended();
    nbt::mediafile::ended();
    g_phoneSource.ended();
}

// UsbAccessory: no new USB session (and no accessory switch) while a phone is already connected, and a USB bridge
// whose session is over (owner no longer USB) is ended.
static nbt::Transport sessionOwner(void*) { return g_owner.get(); }

// The one way a session starts, for both transports (the TCP accept / connector threads and the USB watch thread
// may call it at the same time): mayStart() decides whether `t` may take the session from its current owner.
static void startSession(int client_fd, nbt::TcpServer* server, nbt::Transport t) {
    if (t == nbt::kTransportTcp && !nbt::usbEnabled() && carplayGivesWay() &&
        nbt::wppSpokeWithin(180000)) {   // before the lock: CarPlay's end takes it too. Only a phone that has just asked for the Wi-Fi over Bluetooth
        printf("[CarPlay] [%9.3f] an Android phone has connected and the iPhone is off the car's Bluetooth: Android Auto takes over\n", upSec());
        endCarplay();
    }
    pthread_mutex_lock(&g_connectMutex);
    nbt::Transport cur = g_owner.get();
    // By cable a phone that knows the hotspot cannot take the session.
    if (t == nbt::kTransportTcp && nbt::usbEnabled()) {
        printf("[Main] [%9.3f] refusing the wireless connection on fd %d: Connection is set to the cable\n", upSec(), client_fd);
        close(client_fd);
        if (server) server->notifySessionEnded();
        pthread_mutex_unlock(&g_connectMutex);
        return;
    }
    if (!nbt::mayStart(cur, t)) {
        printf("[Main] [%9.3f] %s Android Auto session running: refusing the %s connection on fd %d\n", upSec(),
               nbt::transportName(cur), nbt::transportName(t), client_fd);
        close(client_fd);
        // The server counts a phone from the moment it answers it: without this it would refuse every later one.
        if (server && cur != nbt::kTransportTcp) server->notifySessionEnded();
        pthread_mutex_unlock(&g_connectMutex);
        return;
    }
    // End the session this one replaces (a wireless phone that reconnected before we noticed it left) before
    // starting: its onSessionEnded() runs now, so it cannot clear the new session's flags afterwards.
    g_session.stop();
    g_owner.set(t);
    g_sessionStartS = upSec();
    printf("[Main] [%9.3f] Android Auto client connected over %s on fd %d. Initializing aasdk session...\n",
           g_sessionStartS, nbt::transportName(t), client_fd);
    g_sessionActive = true;
    nbt::aaStep("Android Auto: connecting");
    if (server) server->markSessionActive();
    if (g_video) g_video->prepareForSession();   // decoder ready before frames
    g_session.setCable(t == nbt::kTransportUsb);
    if (g_video) g_screenNav.start(&screenPicture, NULL, nbt::kPanelWidth, nbt::kPanelHeight, true);   // Waze's speed limit
    if (!g_session.start(client_fd)) {
        g_screenNav.stop();
        // start() closed the fd; make sure the server does not wait for a session that never began
        g_owner.set(nbt::kTransportNone);
        g_sessionActive = false;
        if (server) server->notifySessionEnded();
        pthread_mutex_unlock(&g_connectMutex);
        return;
    }
    pthread_mutex_unlock(&g_connectMutex);
}

static void onClientConnected(int client_fd, void* user_data) {
    startSession(client_fd, reinterpret_cast<nbt::TcpServer*>(user_data), nbt::kTransportTcp);
}

// ---- CarPlay (carplay_link.hpp, NBT_CARPLAY=1): an iPhone's session in place of an Android Auto one --------------------
static nbt::CarplayLink g_carplay;
static void endCarplay() { g_carplay.giveWay(); }
static nbt::CarplaySound g_carSound;     // the car plays CarPlay's own sound (nbt-carplay --sound)
static void carplaySoundWanted(bool on, void*) { g_carSound.want(on); g_mainWake = 1; }
static void carplaySoundTold(nbt::CarplaySound::Answer a, void*) { g_carplay.soundAnswer(a); }
static bool onCarplayUp(void*) {
    pthread_mutex_lock(&g_connectMutex);
    const nbt::Transport cur = g_owner.get();
    if (!g_video || !nbt::mayStart(cur, nbt::kTransportCarplay)) {
        static double s_said = 0;
        if (upSec() - s_said > 30) {
            s_said = upSec();
            printf("[CarPlay] [%9.3f] an iPhone waits: %s Android Auto is running\n", upSec(), nbt::transportName(cur));
        }
        pthread_mutex_unlock(&g_connectMutex);
        return false;
    }
    g_owner.set(nbt::kTransportCarplay);
    g_sessionStartS = upSec();
    printf("[CarPlay] [%9.3f] an iPhone's CarPlay session is here\n", g_sessionStartS);
    g_sessionActive = true;
    g_video->setStreamHeight(nbt::kPanelHeight);
    g_video->prepareForSession();
    g_session.setExternal(&g_carplay);   // from here on the main loop shows it
    g_screenNav.start(&screenPicture, NULL, nbt::kPanelWidth, nbt::kPanelHeight);
    g_mainWake = 1;
    pthread_mutex_unlock(&g_connectMutex);
    return true;
}
static void onCarplayDown(void*) {
    g_screenNav.stop();
    pthread_mutex_lock(&g_connectMutex);
    g_session.setExternal(NULL);
    g_sessionActive = false;
    printf("[CarPlay] [%9.3f] the CarPlay session ended after %.1f s\n", upSec(), upSec() - g_sessionStartS);
    if (g_video) { g_video->endSession(); g_video->setStreamHeight(0); }
    g_owner.set(nbt::kTransportNone);
    g_mainWake = 1;
    pthread_mutex_unlock(&g_connectMutex);
}
static void onCarplayConfig(const uint8_t* data, size_t n, void*) {
    static std::vector<uint8_t> s_last;   // it comes with every key frame: only a new one goes to the decoder's queue
    static double s_session = 0;
    if (s_session == g_sessionStartS && s_last.size() == n && memcmp(&s_last[0], data, n) == 0) return;
    if (!g_video->postCodecConfig(data, n)) return;   // no decoder right now: again with the next key frame
    s_session = g_sessionStartS;
    s_last.assign(data, data + n);
}
static void onCarplayPicture(std::vector<uint8_t>& data, size_t n, void*) {
    static uint32_t s_index = 0;
    onVideoFrame(s_index++, data, 0, n, 0, g_video);
}
static void onCarplayLeave(void*) {   // the BMW icon on CarPlay's home screen
    g_hideReq = 1;
    g_mainWake = 1;
}

static void onUsbConnected(int client_fd, void* user_data) {
    startSession(client_fd, reinterpret_cast<nbt::TcpServer*>(user_data), nbt::kTransportUsb);
}

// ---- The volume bar (volume_osd.hpp; NBT_VOL_OSD=0: none) ---------------------------------------------------------------
static nbt::VolumeOsd g_volumeOsd;
static bool g_volOsdOn = false;
// The bar's surface joins the picture's layer once LayerManager made it. Only VideoManager writes that order, and only from
// this thread, so a hide can never race it.
static void syncVolOsdSurface(nbt::VideoManager& vm) {
    const int want = g_volOsdOn && g_volumeOsd.surfaceReady() ? nbt::VolumeOsd::kSurfaceId : 0;
    if (want == vm.overlaySurface()) return;
    vm.setOverlaySurface(want);
    const bool now = vm.applyOverlayOrder();
    printf("[VolOsd] surface %d put on top of the picture%s\n", nbt::VolumeOsd::kSurfaceId,
           now ? "" : " (picture hidden: applied when it is shown)");
}
// The level as the car applied it, on the DSI callback thread.
static void onCarVolume(const nbt::car::CarVolume& v, void*) {
    const int pct = nbt::car::VolumeLevel::percent(v.level, v.max);
    g_volumeOsd.setCarplay(g_owner.get() == nbt::kTransportCarplay);   // the bar names what is on the screen
    char off[8];
    menuChoice("volume-bar.off", off, sizeof off);   // the menu's Settings page, "Volume bar"
    if (!*off) g_volumeOsd.setLevel(pct);
    // CarPlay's own sound: the car stops at MIN (25), nbt-carplay fades the music out above it. MIN 0 is the radio's volume.
    if (v.min > 0 && g_carSound.ours()) g_carplay.level(v.level, v.min);
    printf("[Volume] %d%%\n", pct);
}

// Optional: a key pressed twice quickly brings the picture back (NBT_SHOW_KEY = one of MENU BACK OPTIONS COM MEDIA
// NAV MAP; default none: the menu's Open row does that). Set in main().
static const char* g_showKey = NULL;
static nbt::DoublePress g_showPress;
// The last press of a key 1 to 8 or of the controller, for the menu entry (quick_open.hpp). Both on the DSI callback thread.
static const char* const kLastPress = "/dev/shmem/nbt-aad-last-press";
static void onQuickKey(int key, bool, void*) { nbt::notePress(kLastPress, key, monoMs()); }   // the release too: iDrive may wait for it
static void onCarInput(const char* what, void*) {
    if (what && !strcmp(what, "PUSH")) nbt::notePress(kLastPress, 0, monoMs());
    if (g_showKey && what && !strcmp(what, g_showKey) && g_showPress.press(monoMs(), 800)) {
        printf("[Input] %s pressed twice: back to Android Auto\n", what);
        g_showReq = 1;
        g_mainWake = 1;
    }
    static uint32_t s_logged = 0;
    if (monoMs() - s_logged > 2000u) { s_logged = monoMs(); printf("[Input] driver input: %s\n", what); }
}

// The phone was told the car has the screen (video focus off) when iDrive took it (PDC, reverse, MENU or another key). Its
// first frame after focus on again is a keyframe, so the way back needs no off/on cycle; the idle-wait asks below then start
// late, as a fallback only.
static bool g_focusParked = false;
static uint32_t g_idrWaitMs = 0;   // decoder rebuilt on the way back: waiting for the phone's keyframe since
static unsigned g_idrAsks = 0;
// A dropped video frame: ask the phone for a keyframe (keyframe_ask.hpp). On unless NBT_DROP_IDR=0.
static nbt::KeyframeAsk g_keyframeAsk;   // main loop only

// Session thread: the phone answered its own VideoFocusRequest ("exit" icon = native, or back to projection).
static void onVideoFocusRequest(bool projected, uint32_t reason, void*) {
    printf("[Focus] phone requests %s (reason %u)\n", projected ? "PROJECTION" : "NATIVE UI (exit to iDrive)", reason);
    pushFocus(projected ? 1 : 2);
}

// ---- BACK held -> minimize Android Auto ---------------------------------------------------------------------
// Holding the iDrive BACK key for NBT_BACK_HOLD_MS (default 2500, 0 = off: BACK goes straight to the phone) gives
// iDrive the screen, like the phone's exit-to-car icon; the menu's Open row brings it back. To tell a hold from a press,
// BACK is not forwarded on key-down: a release before the hold time sends down+up to the phone (Android acts on BACK at
// key-up anyway); a completed hold is swallowed.
static volatile uint32_t g_backDownMs = 0;
static volatile sig_atomic_t g_backState = 0;   // 0 idle, 1 held (not yet sent), 2 hold fired
static uint32_t backHoldMs() {
    static int v = -1;
    if (v < 0) {
        const char* e = getenv("NBT_BACK_HOLD_MS");
        v = (e && *e) ? atoi(e) : 2500;
        if (v < 0) v = 0;
    }
    return (uint32_t)v;
}

// ---- The controller's hard keys while the phone's picture is on the screen -----------------------------------------------
// MENU, OPTIONS and COM (RADIO) leave the picture and iDrive opens what they say: iDrive sees every key too, and under the
// picture the controller would drive its screen. MEDIA, NAV and MAP (TEL) do the same, unless the file kKeysPhone is there: then
// the menu app keeps them from iDrive (its "keys" row says Phone, idrive_key_hold.hpp) and they go to the phone.
static const char* const kKeysPhone = "/dev/shmem/nbt-aad-keys-phone";
static bool keyIsIdrives(const nbt::car::CcsEvent& ev) {
    if (ev.keycode == nbt::AAK_HOME) return true;             // MENU
    return nbt::keyOpensIdrive(ev.what, access(kKeysPhone, F_OK) == 0);
}
// MENU once is the phone's and twice iDrive's, unless Settings' "MENU double press" is Off: then it is iDrive's at once.
static bool menuIsPhones() {
    if (access(kKeysPhone, F_OK) != 0) return false;
    char off[8];
    menuChoice("menu-twice.off", off, sizeof off);
    return !*off;
}
// NAV and MEDIA twice on iDrive's screens (keys_back.hpp). The main loop decides when they bring the picture back; the file
// tells the menu app, which then keeps NAV from iDrive so that its map does not open behind the picture.
static const char* const kKeysBackFile = "/dev/shmem/nbt-aad-nav-shows";
static volatile sig_atomic_t g_keysBackMay = 0;
static nbt::KeysBack g_keysBack;               // the DSI callback thread's
static nbt::HomeLater g_homeLater;             // MENU's start screen, once the picture is back
static void keysBackMay(bool may) {
    static int s_said = -1;                    // at the start too: a killed run's file goes
    if (s_said == (may ? 1 : 0)) return;
    s_said = may ? 1 : 0;
    g_keysBackMay = s_said;
    if (!may) { unlink(kKeysBackFile); return; }
    const int fd = open(kKeysBackFile, O_WRONLY | O_CREAT | O_TRUNC, 0644);
    if (fd >= 0) close(fd);
}
// BACK that changes nothing on an Android phone: its home screen (aa_back_home.hpp).
static void backHomePoll(bool act) {
    unsigned changed = 0;
    const int r = g_backHome.poll(monoMs(), &changed);
    if (!r) return;
    const bool ask = r == 2 && act && g_inputToPhone && !g_session.external();
    printf("[Knob] BACK: the picture %s (%u)%s\n", r == 1 ? "changed" : "stayed", changed, ask ? ": Android Auto's home screen" : "");
    if (!ask) return;
    g_session.postKeyEvent(nbt::AAK_HOME, true);
    g_session.postKeyEvent(nbt::AAK_HOME, false);
}
static void phoneHome(const char* why) {       // the phone's own start screen: Android Auto's and CarPlay's HOME
    printf("[Knob] MENU: the phone's start screen%s\n", why);
    g_session.postKeyEvent(nbt::AAK_HOME, true);
    g_session.postKeyEvent(nbt::AAK_HOME, false);
}

// The car's gear (DSI callback thread): in reverse the picture makes room for the camera. -1: iDrive's word counts again.
static void onCarGear(int gear, void*) {
    if (gear == g_gear) return;
    g_gear = gear;
    g_mainWake = 1;
}

// What the car says about itself, for the phone's navigation (DSI callback thread). g_carFile is for nbt-carplay, which looks at the
// same settings by itself: its Restart alone has to be enough after "Car position and speed" was changed.
static void onCarLocation(const nbt::LocationFix& fix, void*) { if (nbt::carGpsEnabled()) g_session.postCarLocation(fix); g_carFile.fix(fix); }
static void onCarSatellites(const nbt::SatelliteStatus& status, void*) { if (nbt::carGpsEnabled()) g_session.postCarSatellites(status); }
static void onCarCompass(int32_t bearing_e6, void*) { if (nbt::carGpsEnabled()) g_session.postCarCompass(bearing_e6); }
static void onCarSpeed(const nbt::CarSpeedSample& speed, void*) { if (nbt::carSpeedEnabled()) g_session.postCarSpeed(speed); g_carFile.speed(speed); }
static void onPhoneGear(int aaGear, void*) { if (nbt::carSpeedEnabled()) g_session.postCarGear(aaGear); g_carFile.gear(aaGear); }
static void onParkingBrake(bool on, void*) { if (nbt::carSpeedEnabled()) g_session.postCarParkingBrake(on); }

// The wheel's roller and phone button while the iPhone's calls are in the cluster (DSI callback thread), and its Accept / Hang up.
static bool onWheelCalls(int fkt, uint8_t v, uint32_t now, void*) { return g_carCalls.wheel(fkt, v, now); }
static void carCallKey(void*) {
    if (!g_session.external()) return;
    g_session.postKeyEvent(nbt::AAK_HEADSETHOOK, true);
    g_session.postKeyEvent(nbt::AAK_HEADSETHOOK, false);
}
static void carCallsService() {
    static uint32_t s_ms = 0;
    static bool s_on = false;
    if (!s_ms || monoMs() - s_ms >= 1000u) {           // the Settings row "CarPlay calls in car"
        char w[8];
        menuChoice("carplay-calls.on", w, sizeof w);
        s_ms = monoMs() | 1u;
        s_on = *w != 0;
    }
    const bool own = g_session.external() != NULL && access("/dev/shmem/nbt-carplay-sound", F_OK) == 0;   // CarPlay with its own sound
    static const bool s_ticks = nbt::envFlag("NBT_PHONE_TICKS") != 0;
    g_phoneLink.service(monoMs(), own && s_ticks);
    g_carCalls.service(monoMs(), s_on, own);
}

// A swipe or a double tap on the controller's touchpad (DSI callback thread or main's): what the knob would have said.
static void onPadStep(const nbt::car::PadStep& p, void* user) {
    nbt::AASession* s = static_cast<nbt::AASession*>(user);
    if (!g_inputToPhone) return;
    g_backHome.other();
    if (p.turn) s->postRelativeEvent(nbt::AAK_ROTARY_CONTROLLER, p.turn);
    if (p.key) { s->postKeyEvent(p.key, true); s->postKeyEvent(p.key, false); }
}
static void touchPadService() {
    static uint32_t s_ms = 0;
    static bool s_on = false;
    if (!s_ms || monoMs() - s_ms >= 1000u) {           // the Settings row "Touchpad (test)"
        char w[8];
        menuChoice("touchpad.on", w, sizeof w);
        s_ms = monoMs() | 1u;
        s_on = *w != 0;
    }
    g_touchPad.service(monoMs(), s_on && g_inputToPhone && g_session.isEstablished());
}

// The controller and the wheel's buttons (DSI callback thread).
static void onKnobEvent(const nbt::car::CcsEvent& ev, void* user) {
    nbt::AASession* s = static_cast<nbt::AASession*>(user);
    g_touchPad.hand(monoMs());                         // the hand on the knob touches the pad too
    const bool back_hold = (ev.kind == 1 && ev.keycode == nbt::AAK_BACK && backHoldMs() > 0);
    if (back_hold && !ev.down) {
        int st = g_backState;
        g_backState = 0;
        if (st == 0) return;   // the press went to iDrive (it owned the screen): no hold timer ran, nothing to report
        if (ev.cancel) {       // the MOST link went away with BACK held: not a short press, so the phone gets nothing
            printf("[Knob] BACK hold cancelled: MOST link lost\n");
            return;
        }
        printf("[Knob] BACK released after %u ms (%s)\n", (unsigned)(monoMs() - g_backDownMs),
               st == 2 ? "hold already fired" : g_inputToPhone ? "short press -> phone" : "short press, iDrive owns the screen");
        if (st == 1 && g_inputToPhone) {        // short press: deliver it now
            s->postKeyEvent(ev.keycode, true);
            s->postKeyEvent(ev.keycode, false);
            if (!g_session.external()) g_backHome.back(monoMs());
        }
        return;                                   // st == 2: the hold already minimized AA, swallow the release
    }
    // The wheel's phone button, on any screen: nbt-carplay answers or ends a call that goes over CarPlay, and leaves every
    // other press alone (cp_input.c). iDrive gets the button too; with CarPlay's own calls its phone link is closed.
    if (ev.what && !strcmp(ev.what, "WHEEL_PHONE")) {
        if (ev.down && g_session.external()) {
            s->postKeyEvent(ev.keycode, true);
            s->postKeyEvent(ev.keycode, false);
        }
        return;
    }
    // The car plays CarPlay's own sound: the wheel's songs are the iPhone's, on any screen. With the sound over Bluetooth the
    // car does this itself.
    if (ev.what && (!strcmp(ev.what, "WHEEL_SONG") || !strcmp(ev.what, "MFL_NEXT") || !strcmp(ev.what, "MFL_PREV") ||
                    !strcmp(ev.what, "MFL_PLAYPAUSE"))) {
        if (ev.down && g_carSound.built()) {
            printf("[Wheel] %s -> CarPlay key %u\n", ev.what, ev.keycode);
            s->postKeyEvent(ev.keycode, true);
            s->postKeyEvent(ev.keycode, false);
        }
        return;
    }
    if (ev.what && !strcmp(ev.what, "PTT")) {     // steering-wheel voice button long press (NBT_PTT_ASSISTANT), any screen
        static bool s_carVoice = false;           // "Voice button held: Car": the car's own voice control alone
        if (ev.down) { char w[8]; menuChoice("voice-button.car", w, sizeof w); s_carVoice = *w != 0; }
        if (s_carVoice) { if (ev.down) printf("[PTT] held: the car's own voice control (Settings)\n"); return; }
        printf("[PTT] Assistant key %s -> phone\n", ev.down ? "down" : "up");
        s->postKeyEvent(ev.keycode, ev.down != 0);
        return;
    }
    if (ev.kind == 1) {
        const bool menu = ev.what && !strcmp(ev.what, "MENU");
        const nbt::KeysBack::Do k = menu ? g_keysBack.menu(ev.down != 0, monoMs(), g_inputToPhone != 0, g_keysBackMay != 0, ev.down && menuIsPhones())
                                         : g_keysBack.key(ev.what, ev.down != 0, monoMs(), g_inputToPhone != 0, g_keysBackMay != 0);
        if (ev.down && k != nbt::KeysBack::kSwallow) g_homeLater.drop();   // another key since: MENU's is over
        if (k == nbt::KeysBack::kHome) {
            g_backHome.other();
            phoneHome("");
        } else if (k == nbt::KeysBack::kShowHome) {
            printf("[Knob] MENU on iDrive's screen: the phone's picture to the front, then its start screen\n");
            g_homeLater.ask(monoMs());
            g_showReq = 1;
            g_mainWake = 1;
        } else if (k == nbt::KeysBack::kLeave) {
            printf("[Knob] MENU twice: iDrive's main menu\n");
            g_showReq = 0;                        // the first press' own, not served yet
            g_hideReq = 1;
            g_mainWake = 1;
        }
        if (k == nbt::KeysBack::kShow) {
            printf("[Knob] %s on iDrive's screen: the phone's picture to the front\n", ev.what);
            g_showReq = 1;
            g_mainWake = 1;
        }
        if (k != nbt::KeysBack::kPass) return;
    }
    if (!g_inputToPhone) {   // the controller drives iDrive while it owns the screen
        if (ev.kind == 1 && !ev.down && g_keyDown && ev.keycode == g_keyDown) {   // held while the picture left: the phone still has it pressed
            g_keyDown = 0;
            s->postKeyEvent(ev.keycode, false);
        }
        return;
    }
    if (ev.kind == 2 || ev.down) g_backHome.other();
    if (ev.kind == 1 && keyIsIdrives(ev)) {
        if (ev.down) {
            printf("[Knob] %s: iDrive's: minimizing Android Auto\n", ev.what ? ev.what : "MENU");
            g_hideReq = 1;
        }
        return;                                   // never reaches the phone
    }
    if (back_hold && ev.down) {
        if (g_backState == 0) {                   // ignore auto-repeat downs: they must not restart the timer
            g_backDownMs = monoMs();
            g_backState = 1;
            printf("[Knob] BACK down: hold timer started (%u ms)\n", backHoldMs());
        }
        return;
    }
    if (ev.kind == 2) s->postRelativeEvent(ev.keycode, ev.delta);
    else {
        g_keyDown = ev.down ? ev.keycode : 0;
        s->postKeyEvent(ev.keycode, ev.down != 0);
    }
}

#define NBT_AAD_BUILD "v1.9.132"

// The version, to be found in the file without starting it: keep the prefix exact.
extern "C" __attribute__((used)) const char kNbtAadVersionTag[] = "NBT-AAD-VERSION=" NBT_AAD_BUILD;

// ---- log destination ------------------------------------------------------------------------------------------
// aa.sh sends stdout to /dev/null: then it goes to the RAM log /dev/shmem/nbt-aad.log (fresh per run, at most 5 MB,
// ram_log.hpp; NBT_RAM_LOG=0: none). From a shell it stays on the terminal or the user's redirect. NBT_LOG_FILE=<path>
// appends to a file instead, written out every 2 s.
static bool g_logFile = false;
static bool g_ramLog = false;      // stdout is the RAM log now

static bool stdoutIsNull() {
    struct stat a, b;
    if (fstat(1, &a) != 0 || stat("/dev/null", &b) != 0) return false;
    return a.st_dev == b.st_dev && a.st_ino == b.st_ino;
}

static void stdoutToRam() {
    if (nbt::envFlag("NBT_RAM_LOG") == 0) return;
    fflush(stdout);
    if (!freopen(nbt::ramlog::kDaemonPath, "w", stdout)) { if (!freopen("/dev/null", "a", stdout)) return; }
    else g_ramLog = true;
    setvbuf(stdout, NULL, _IOLBF, 0);
    dup2(fileno(stdout), 2);
}

// Main loop, every tick: stop the RAM log before it can reach 5 MB.
static void checkRamLogCap() {
    if (!g_ramLog) return;
    struct stat st;
    if (fstat(fileno(stdout), &st) != 0 || !nbt::ramlog::daemonMustStop((long)st.st_size)) return;
    fputs(nbt::ramlog::kFullLine, stdout);
    fflush(stdout);
    g_ramLog = false;
    if (!freopen("/dev/null", "a", stdout)) return;
    setvbuf(stdout, NULL, _IOLBF, 0);
    dup2(fileno(stdout), 2);
}

int main(int argc, char* argv[]) {
    // The Bluetooth service and the hotspot, and the cluster, are processes of their own (aa.sh starts them).
    if (argc > 1 && !strcmp(argv[1], "--id4-bt")) return nbt::runId4BtCommand(argc, argv);
    if (argc > 1 && !strcmp(argv[1], "--id4-cluster")) return nbt::runId4ClusterCommand(argc, argv);
    if (argc > 1 && !strcmp(argv[1], "--keep-logs")) return nbt::logkeep::run(argc, argv);
    if (argc > 1 && !strcmp(argv[1], "--idrive-places")) return nbt::idriveplaces::run(argc, argv);
    if (argc > 1 && !strcmp(argv[1], "--screenshot")) return nbt::runScreenshotCommand(argc, argv);
    if (argc > 1 && (!strcmp(argv[1], "--license") || !strcmp(argv[1], "--licence"))) {
        nbt::printNbtAadLicense();
        return 0;
    }
    const char* log_file = getenv("NBT_LOG_FILE");
    if (log_file && *log_file) g_logFile = (freopen(log_file, "a", stdout) != NULL);
    else if (stdoutIsNull()) stdoutToRam();
    nbt::installProcessGuards();   // first: line-buffered log, SIGPIPE ignored, fatal-signal report (setvbuf must precede any output)
    if (g_logFile) printf("---- nbt-aad log appended to %s (fsync every 2 s) ----\n", log_file);
    printf("====================================================\n");
    printf("  NBT Evo ID4: Android Auto and Apple CarPlay       \n");
    printf("  BMW NBT Evo with iDrive 4 (QNX Neutrino, ARMv7LE) \n");
    printf("  Build: " NBT_AAD_BUILD " (%s %s)\n", __DATE__, __TIME__);
    char version[96];
    nbt::huVersion(version, sizeof(version));
    printf("  Head unit software: %s\n", version);
    if (g_ramLog) printf("  Log: RAM %s (fresh per run, 5 MB cap; NBT_RAM_LOG=0 = off)\n", nbt::ramlog::kDaemonPath);
    nbt::printNbtAadBannerNotice();
    printf("====================================================\n");

    if (!ctlClaimOrForward()) return 0;   // a daemon is already running

    signal(SIGINT,  signalHandler);
    signal(SIGTERM, signalHandler);
    // Identify this instance before any potentially blocking startup. "starting" is not a ready/idle daemon.
    writeUiState("starting", 0);

    // Our child processes (LayerManagerControl, arp, ifconfig) would load the graphics stack iDrive preloads into its own,
    // which they do not use.
    unsetenv("LD_PRELOAD");

    printf("[Car] logo %s, picture %dx%d on the %dx%d screen\n", nbt::carMakeName(nbt::carMake()), nbt::kCanvasWidth,
           nbt::kCanvasHeight, nbt::kPanelWidth, nbt::kPanelHeight);

    // 1. The picture: decoder and window
    nbt::VideoManager video;
    const bool haveVideo = video.init(nbt::kPanelWidth, nbt::kPanelHeight);
    if (!haveVideo) printf("[Main] Warning: no video decoder on this unit.\n");
    if (!g_running) finishStartupStop(&video);
    g_video = &video;

    const bool drop_idr = nbt::envFlag("NBT_DROP_IDR") != 0;
    if (!drop_idr) printf("[Main] NBT_DROP_IDR=0: no keyframe request after a dropped video frame\n");

    // 2. The listener for the phone (NBT_AA_PORT, default 5277)
    {
        const char* ep = getenv("NBT_AA_PORT");
        if (ep && *ep) g_aaPort = (uint16_t)atoi(ep);
    }
    nbt::TcpServer tcp_server(g_aaPort);
    tcp_server.setConnectionCallback(&onClientConnected, &tcp_server);
    g_session.setDisconnectCallback(&onSessionEnded, &tcp_server);
    g_session.setVideoFrameCallback(&onVideoFrame, &video);
    g_session.setCodecConfigCallback(&onCodecConfig, &video);
    g_session.setVideoFocusCallback(&onVideoFocusRequest, NULL);
    g_session.setNavStatusCallback(&onNavStatus, NULL);
    g_session.setMediaStatusCallback(&onMediaStatus, NULL);
    nbt::mic::start(g_session);
    if (!tcp_server.start()) {
        printf("[Main] Fatal: Failed to start TCP server on port %u\n", (unsigned)g_aaPort);
        return 1;
    }
    g_tcp = &tcp_server;

    // 3. Android Auto by cable (NBT_USB=1). Same user data as the TCP server, so its "session active" state also covers a
    // USB phone; startSession() picks the owner.
    nbt::UsbAccessory usb(&onUsbConnected, &tcp_server, &sessionOwner, NULL);
    if (nbt::usbEnabled()) {
        printf("[Main] Android Auto by cable: on, through %s\n", nbt::usbDirectEnabled() ? "io-usb" : "/dev/oap* (NBT_USB_DIRECT=0)");
        if (usb.start()) g_usb = &usb;
        else printf("[Main] Android Auto by cable failed to start.\n");
    }

    // 4. CarPlay
    if (nbt::envFlag("NBT_CARPLAY") == 1 && haveVideo) {
        const nbt::CarplayLink::Callbacks cb = { &onCarplayUp, &onCarplayDown, &onCarplayConfig, &onCarplayPicture,
                                                 &onCarplayLeave, NULL };
        if (g_most.requireConsumer("CarPlay sound", g_carSound.attach(g_most, "/dev/shmem/nbt-aad-carsound", &carplaySoundTold, NULL, &g_mainWake)))
            g_carplay.setSound(&carplaySoundWanted, NULL);
        if (g_most.requireConsumer("CarPlay calls", g_carCalls.attach(g_most, "/dev/shmem/nbt-carplay-", "/dev/shmem/nbt-aad-phone-shown",
                                                                      &carCallKey, NULL, &g_mainWake)))
            g_ccs.wheelTake(&onWheelCalls, NULL);
        const char* disk = getenv("NBT_CLUSTER_DIR");
        g_most.requireConsumer("iPhone's Bluetooth", g_phoneLink.attach(g_most, disk && *disk ? disk : "/dev/shmem",
                                                                        "/dev/shmem/nbt-carplay-bt-phone", "/dev/shmem/nbt-aad-phone-off"));
        g_carplay.start((uint16_t)NBT_CARPLAY_PORT, cb);
        g_carplayOn = true;
    }

    // 5. The car's own messages: controller, wheel, volume, gear. Only listened to, iDrive keeps receiving them all.
    g_ccs.wheelSongs(nbt::envFlag("NBT_WHEEL_SONGS") != 0);   // songs and the phone button, used only with CarPlay's own sound
    if (!g_most.requireConsumer("knob", g_ccs.attach(g_most, nbt::car::readCcsConfig(), &onKnobEvent, &g_session)))
        printf("[Main] iDrive knob input failed to start.\n");
    if (!g_most.requireConsumer("touchpad", g_touchPad.attach(g_most, &onPadStep, &g_session)))
        printf("[Main] the controller's touchpad failed to start.\n");
    if (!g_most.requireConsumer("driver input", g_carInput.attach(g_most, nbt::car::readCcsConfig(), &onCarInput, NULL)))
        printf("[Main] driver input tracking failed to register.\n");
    if (!g_most.requireConsumer("volume", g_carVolume.attach(g_most, &onCarVolume, NULL)))
        printf("[Main] car volume input failed to start.\n");
    if (!g_most.requireConsumer("phone's sound", g_phoneSource.attach(g_most, nbt::envFlag("NBT_PLAY_SOURCE") != 0)))
        printf("[Sound] the car's sound source is not followed\n");
    if (!g_most.requireConsumer("gear", g_carGear.attach(g_most, &onCarGear, NULL)))
        printf("[Main] car gear failed to start.\n");
    if (!g_most.requireConsumer("keys 1 to 8", g_quickKeys.attach(g_most, &onQuickKey, NULL)))
        printf("[Main] keys 1 to 8 failed to start.\n");
    if (nbt::envFlag("NBT_CAMERA_ACTION") == 0) printf("[Camera] NBT_CAMERA_ACTION=0: the picture stays over the side cameras and night vision\n");
    else if (!g_most.requireConsumer("cameras", g_cameras.attach(g_most, &g_mainWake)))
        printf("[Main] side cameras and night vision: failed to start.\n");
    if (!nbt::carGpsEnabled()) printf("[Main] the car's GPS is not given to the phone (NBT_CAR_GPS=0).\n");
    if ((nbt::carGpsEnabled() || g_carplayOn) && !g_most.requireConsumer("GPS", g_carGps.attach(g_most, nbt::car::readGpsAccuracyOverrideE3(), &onCarLocation,
                                                           &onCarSatellites, &onCarCompass, NULL)))
        printf("[Main] car GPS failed to start.\n");
    if (!nbt::carSpeedEnabled()) printf("[Main] the car's speed is not given to the phone (NBT_CAR_SPEED=0).\n");
    if (nbt::carSpeedEnabled() || g_carplayOn) {
        nbt::car::CarVehicleCallbacks vehicle;
        vehicle.speed = &onCarSpeed;
        vehicle.gear = &onPhoneGear;
        vehicle.parkingBrake = &onParkingBrake;
        if (!g_most.requireConsumer("speed", g_carVehicle.attach(g_most, vehicle)))
            printf("[Main] car speed failed to start.\n");
    }
    if (nbt::envFlag("NBT_MOST_LOG") == 1 && !g_mostTrace.attach(g_most))
        printf("[Main] NBT_MOST_LOG: could not attach to the MOST client.\n");
    g_most.setRawLog(getenv("NBT_KNOB_RAW") != NULL);
    if (!g_most.start("NBTAAD_MOST"))
        printf("[Main] MOST unavailable: continuing Android Auto without MOST features.\n");

    if (nbt::wirelessEnabled() && !nbt::usbEnabled()) {
        pthread_t wt;
        if (pthread_create(&wt, NULL, &wirelessThread, NULL) == 0) {
            pthread_detach(wt);
            printf("[Main] Wireless bring-up thread started (port %u)\n", (unsigned)g_aaPort);
        }
    } else {
        printf("[Main] Wireless off (%s).\n", nbt::usbEnabled() ? "by cable" : "NBT_WIRELESS=0: looking for the phone on the hotspot");
    }

    printf("[Main] Daemon running. Press Ctrl+C to terminate.\n");

    // Main loop. The picture follows the session: up while a phone session is running, down (iDrive visible) otherwise. This
    // is the only place that calls setVisible() while the daemon runs, so two transitions cannot interleave, stop() cannot
    // race them, and a session that dies right after it started cannot leave the picture on top of iDrive.
    const bool gear_action = nbt::envFlag("NBT_GEAR_ACTION") != 0;    // default on; NBT_GEAR_ACTION=0 ignores the gear
    const bool pdc_action = nbt::envFlag("NBT_PDC_ACTION") != 0;      // default on; NBT_PDC_ACTION=0 ignores park assist
    const int gear_reverse = nbt::car::kGearReverse;
    readPdcFile();
    readGearFile();
    readDayNightFile();
    bool was_park = false;
    bool was_camera = false;    // side view or night vision, the same way
    int camera_dismissed = 0;   // those that were open when the driver chose the phone's picture
    bool park_dismissed = false;   // the menu's Open chosen while park assist is active: the phone until it ends
    // Reverse -> neutral: NBT_NEUTRAL_RESUME_S=<s> (default 5, 0 = off) puts the picture up once more after that many seconds, in
    // case iDrive's camera page came over it. Never over the parking view: with a manual gearbox park assist stays on in
    // neutral, and the driver may still be parking (issue 38). The picture is back when park assist ends, or with Open.
    const uint32_t neutral_resume_ms = (uint32_t)nbt::envRange("NBT_NEUTRAL_RESUME_S", 5, 0, 3600) * 1000u;
    nbt::NeutralResume neutral_resume;
    bool neutral_wait_logged = false;
    bool overlay_on = false;              // video.init() leaves the window hidden
    bool was_active = false, was_running = false;
    bool was_external = false;            // the session was CarPlay's
    bool picture_seen = false;            // this session's picture has been on screen
    bool was_reverse = false;
    bool force_show = false;
    int reassert_ticks = -1;     // >= 0: ticks since the picture came back (Open, park assist, reverse)
    int active_ticks = 0;
    unsigned log_sync_ticks = 0;
    const char* ui_state = "";
    const char* ui_kind = "";
    int ui_overlay = -1;
    int night_posted = -1;
    uint32_t most_health_ms = monoMs();
    bool gear_ok = true, was_gear_ok = true;
    printf("[Gear] %s\n", gear_action ? "the picture steps aside while the car reports reverse"
                                       : "NBT_GEAR_ACTION=0: the picture COVERS THE REVERSING CAMERA. Only for tests in a parked car");
    {
        static char key[16];
        const char* k = getenv("NBT_SHOW_KEY");
        snprintf(key, sizeof key, "%s", k && *k ? k : "off");
        if (nbt::car::CcsDecoder::slotByName(key) >= 0) {
            g_showKey = key;
            printf("[Input] press %s twice quickly to bring Android Auto back (NBT_SHOW_KEY, off = none)\n", key);
        }
    }
    if (nbt::envFlag("NBT_VOL_OSD") != 0 && haveVideo) g_volOsdOn = g_volumeOsd.start(nbt::kPanelWidth, nbt::kPanelHeight);
    else printf("[VolOsd] off: the car's volume is decoded but nothing is drawn\n");
    while (g_running) {
        // 250 ms tick, cut short on a wake
        for (uint32_t t0 = monoMs(); monoMs() - t0 < (g_carCalls.busy() || g_touchPad.waiting() ? 40u : 250u) && !g_mainWake && g_running;) {
            const bool pending = video.showPending();   // on screen with the first picture
            usleep(pending ? 10000 : 25000);
            if (pending) {
                video.service();
                if (!picture_seen && video.onScreen()) g_mainWake = 1;   // the controller goes over with it
            }
        }
        g_mainWake = 0;
        if (monoMs() - most_health_ms >= 60000u) {
            most_health_ms = monoMs();
            g_most.logHealth();
        }
        g_carplay.service();
        if (g_carplayOn) g_carFile.service();
        g_carSound.service(monoMs());
        g_phoneSource.service(monoMs());
        touchPadService();
        if (g_carplayOn) carCallsService();
        const bool running = g_session.isActive();
        const bool external = g_session.external() != NULL;   // before act: one that ends in between must not look like a new one
        bool act = g_session.isEstablished();   // a connection alone, before its handshake, changes nothing on the screen
        if (act && was_active && external != was_external) {   // the other phone's session began before this loop saw the first one's end
            g_phoneFront.ended(!g_userExit, monoMs());   // also while a camera or the parking view has the screen
            video.setVisible(false);
            g_volumeOsd.setShown(false);
            overlay_on = false;
            was_active = false;
        }
        was_external = external;
        if (!was_active) { g_focusParked = false; picture_seen = false; g_keyDown = 0; }   // the next phone knows nothing of it
        backHomePoll(act);
        {
            const int n = dayNightToNight(g_dayNight);   // -1: no choice, keep what the phone has
            if (n >= 0 && n != night_posted) {
                printf("[Night] %s: Android Auto %s\n", n ? "night" : "day", n ? "dark theme" : "light theme");
                g_session.postNightMode(n != 0);
                night_posted = n;
            }
        }
        {
            const char* st = act ? "connected" : ((g_btLink || g_sessionActive) ? "connecting" : "idle");
            const int ov = g_inputToPhone ? (g_backState == 1 ? 2 : 1) : 0;
            const char* kind = sessionKind();   // from one kind of phone to the other within one pass
            static unsigned s_beat = 0;
            static uint32_t s_beatMs = 0;
            const bool beat = !s_beat || monoMs() - s_beatMs >= 1000u;
            if (beat) { s_beatMs = monoMs(); s_beat = s_beat % 99999u + 1; }
            if (beat || strcmp(kind, ui_kind) != 0 || strcmp(st, ui_state) != 0 || ov != ui_overlay) {
                writeUiState(st, ov, s_beat);
                if (strcmp(st, ui_state) != 0) printf("[UiState] %s\n", st);
                ui_state = st;
                ui_kind = kind;
                ui_overlay = ov;
            }
        }
        checkRamLogCap();
        if (g_logFile && (++log_sync_ticks % 8) == 0) { fflush(stdout); fsync(fileno(stdout)); }
        if (act && !was_active) g_userExit = g_carExit = phoneToFront() ? 0 : 1;   // a new session: Android Auto, unless the driver chose otherwise
        else if (!act && was_active) g_phoneFront.ended(!g_userExit, monoMs());
        if (g_backState == 1 && (uint32_t)(monoMs() - g_backDownMs) >= backHoldMs()) {
            g_backState = 2;
            g_userExit = 1;
            g_carExit = 1;
            printf("[Focus] BACK held %u ms: minimizing Android Auto, iDrive gets the screen\n", backHoldMs());
        }
        int ff = 0;
        if (popFocus(&ff)) {
            if (ff == 1 && g_carExit) {
                printf("[Focus] phone asked for the screen after the driver left with a car key: ignored (the menu's Open shows it)\n");
            } else {
                g_userExit = (ff == 2) ? 1 : 0;
                printf("[Focus] %s\n", ff == 2 ? "driver exited Android Auto: iDrive gets the screen" : "phone took the screen back");
            }
        }
        if (g_hideReq) {
            g_hideReq = 0;
            g_userExit = 1;
            g_carExit = 1;
            printf("[Focus] the driver left the phone's picture: iDrive gets the screen\n");
        }
        if (g_quickReq) {
            g_quickReq = 0;
            const char* const why = !act ? "no phone session" : was_reverse ? "reverse" : was_park ? "park assist" : was_camera ? "a camera" : "";
            printf("[Keys 1-8] our page was opened with a key: %s%s\n", *why ? "the picture stays away: " : "the phone's picture", why);
            if (!*why) g_showReq = 1;
        }
        if (g_showReq) {
            g_showReq = 0;
            g_userExit = 0;
            g_carExit = 0;
            if (act) g_session.postVideoFocus(true);     // phone resumes projecting (it may have paused while native)
            printf("[Focus] Open: back to the phone's picture%s\n", act ? "" : " (no phone session yet)");
            force_show = true;                           // re-assert even if we think it is up (iDrive may have reordered layers)
            if (was_park) { park_dismissed = true; printf("[Park] Android Auto chosen during park assist: kept until it ends\n"); }
            if (was_camera) { camera_dismissed = g_cameras.open(); printf("[Camera] the phone's picture chosen: kept until the camera closes\n"); }
        }
        const int gear = nbt::car::gearKnown(g_gear, g_idriveGear);
        bool reverse = gear_action && gear == gear_reverse;
        if (reverse != was_reverse) {
            printf("[Gear] %s\n", reverse ? "REVERSE: picture down for the camera" : "out of reverse: restoring");
            was_reverse = reverse;
        }
        bool park_raw = pdc_action && pdcActive(g_pdc);
        bool neutral_due = neutral_resume.update(gear_action ? gear : -1, gear_reverse, nbt::car::kGearNeutral, upMs(),
                                                 neutral_resume_ms);
        if (neutral_resume.waiting() && !neutral_wait_logged) {
            neutral_wait_logged = true;
            printf("[Gear] [%9.3f] reverse -> neutral: Android Auto back in %u s if it stays in neutral\n", upSec(),
                   neutral_resume_ms / 1000u);
        } else if (!neutral_resume.waiting()) {
            neutral_wait_logged = false;
        }
        const nbt::NeutralDue due = nbt::neutralDue(neutral_due, g_userExit, park_raw, park_dismissed);
        if (due != nbt::kNeutralNothing) {
            if (due == nbt::kNeutralDriverLeft) {
                printf("[Gear] [%9.3f] %u s in neutral after reverse: Android Auto stays minimized (driver exited it)\n",
                       upSec(), neutral_resume_ms / 1000u);
            } else if (due == nbt::kNeutralParkingView) {
                printf("[Gear] [%9.3f] %u s in neutral after reverse: park assist is on, its view stays\n", upSec(), neutral_resume_ms / 1000u);
            } else {
                printf("[Gear] [%9.3f] %u s in neutral after reverse: back to Android Auto\n", upSec(),
                       neutral_resume_ms / 1000u);
                force_show = true;                       // re-assert even if we think it is up (HMI may have raised the camera)
                if (act && !overlay_on) g_session.postVideoFocus(true);   // phone resumes projecting if it paused
            }
        }
        if (!park_raw) park_dismissed = false;
        bool park = park_raw && !park_dismissed;
        if (park != was_park) {
            printf("[Park] %s\n", park ? "PARK ASSIST active: iDrive gets the screen for the parking view"
                                        : "park assist off: restoring");
            was_park = park;
        }
        const int camera_open = g_cameras.open();
        camera_dismissed &= camera_open;
        const bool camera = (camera_open & ~camera_dismissed) != 0;
        if (camera != was_camera) {
            printf("[Camera] %s\n", camera ? "iDrive gets the screen for the camera" : "restoring the phone's picture");
            was_camera = camera;
        }
        syncVolOsdSurface(video);
        video.service();            // the picture's own surface: shown once LayerManager has made it
        // Decoder made again on the way back: frames are held until the phone's keyframe. When none comes: cycle the video
        // focus (off, on again 500 ms later), twice; after 6 s pass frames on rather than stay black.
        if (g_idrWaitMs) {
            uint32_t w = monoMs() - g_idrWaitMs;
            if (!video.waitingForKeyframe()) {
                printf("[Main] picture back after the decoder rebuild (%u ms)\n", w);
                if ((g_idrAsks & 1) && overlay_on) g_session.postVideoFocus(true);   // it came between our "off" and "on"
                g_idrWaitMs = 0;
                g_focusParked = false;
            } else if (!act || w >= 6000u) {
                video.releaseKeyframeWait();
                g_idrWaitMs = 0;
                g_focusParked = false;
            } else if (g_idrAsks < 4 && w >= (g_focusParked ? 1500u : 200u) + 2000u * (g_idrAsks / 2) + 500u * (g_idrAsks & 1)) {
                // The decoder is always new on the way back, so a keyframe is always needed.
                bool focus = (g_idrAsks & 1) != 0;
                if (!focus) printf("[Main] no keyframe %u ms after the decoder rebuild: asking the phone again (video focus off/on)\n", w);
                g_session.postVideoFocus(focus);
                ++g_idrAsks;
            }
        }
        if (g_most.state() != nbt::most::kUp) g_gear = -1;   // a shift could be missed: wait for the next report
        gear_ok = nbt::dceGearAllows(gear_action, nbt::car::gearKnown(g_gear, g_idriveGear), gear_reverse, g_most.state() == nbt::most::kUp);
        if (act && !gear_ok && !reverse && (was_gear_ok || !was_active))
            printf("[Gear] no MOST connection: Android Auto waits (reverse would go unseen)\n");
        was_gear_ok = gear_ok;
        const bool want = act && !g_userExit && !reverse && !park && !camera && gear_ok;
        // No window may exist while somebody else has the screen: BMW's camera needs its video pipeline.
        const bool blocked = (act && g_userExit) || reverse || park || camera || !gear_ok;
        if (!blocked) video.setScreenBlocked(false);
        if (want && video.decoderParked()) {
            printf("[Main] back from iDrive: making the decoder again\n");
            g_idrWaitMs = monoMs() | 1u;
            g_idrAsks = 0;
            if (nbt::envFlag("NBT_FOCUS_FIRST") != 0) {
                // the phone first, its pictures are kept while the decoder is built (~0.6 s saved)
                video.holdFramesForRebuild();
                g_session.postVideoFocus(true);
                video.prepareForSession();
            } else {
                video.prepareForSession();
                g_session.postVideoFocus(true);
            }
        }
        // A video frame was lost (queue full, or the decoder did not take it): everything up to the phone's next keyframe
        // decodes against the missing one. Ask for a keyframe the way the decoder rebuild above does (video focus off,
        // on again 500 ms later): at most once in 10 s, not in a session's first 5 s, not while iDrive has the screen.
        {
            const bool settled = act && overlay_on && !g_idrWaitMs && upSec() - g_sessionStartS >= 5.0;
            const nbt::KeyframeAsk::Action ka =
                g_keyframeAsk.step(monoMs(), drop_idr && video.keyframeWanted(), want && settled, want, act);
            if (ka == nbt::KeyframeAsk::kFocusOff) {
                printf("[Main] [%9.3f] a video frame was dropped: asking the phone for a keyframe (video focus off/on)\n",
                       upSec());
                video.clearKeyframeWanted();
                g_session.postVideoFocus(false);
            } else if (ka == nbt::KeyframeAsk::kFocusOn) {
                g_session.postVideoFocus(true);
            }
        }
        if (act && !picture_seen && video.onScreen()) {
            picture_seen = true;
            g_mainWake = 1;        // the menu hears of it at once: it parks iDrive,
            reassert_ticks = 0;    // which can bring iDrive's own surface over the picture
        }
        // Not before the first picture (a phone that waits for its owner sends none), and not without a decoder: iDrive is on
        // the screen then, and nothing else could be operated.
        g_inputToPhone = want && picture_seen && !video.gaveUp() ? 1 : 0;
        if (g_homeLater.due(monoMs(), g_inputToPhone != 0)) phoneHome(" (its picture is back)");
        keysBackMay(act && !want && g_userExit && !reverse && !park && !camera && access(kKeysPhone, F_OK) == 0);
        if (want) g_carplay.shown(true);
        if (want != overlay_on || (force_show && want)) {
            // The bar's surface leaves with the picture (the hide order holds neither). setShown: no bar drawn while iDrive
            // has the screen.
            video.setVisible(want);
            g_volumeOsd.setShown(want);
            overlay_on = want;
            reassert_ticks = want ? 0 : -1;
        }
        if (!want) g_carplay.shown(false);   // the picture goes first: the camera waits for it, the iPhone does not
        if (blocked) {
            video.setScreenBlocked(true);
            if (act && !g_focusParked) {   // the phone pauses its picture; on the way back it starts with a keyframe
                g_session.postVideoFocus(false);
                g_focusParked = true;
                printf("[Main] iDrive has the screen: phone told (video focus off), it starts with a full picture on return\n");
            }
        }
        else if (was_running && !running) video.parkDecoder();   // no phone: nothing holds the pipeline
        force_show = false;
        // Coming back mid-session (Open, end of park assist / reverse), iDrive can raise its own surface over ours on the
        // state change that follows. Re-assert ~2 s and ~5 s later, the same thing the session start does.
        if (reassert_ticks >= 0) {
            ++reassert_ticks;
            if (!want || !overlay_on) reassert_ticks = -1;
            else if (reassert_ticks == 2 || reassert_ticks == 4 || reassert_ticks == 8 || reassert_ticks == 20) {
                printf("[Main] Re-asserting the picture (%d ms after it came back).\n", reassert_ticks * 250);
                video.setVisible(true);
                if (reassert_ticks == 20) reassert_ticks = -1;
            }
        }
        if (act) {
            if (!was_active) {
                // iDrive may have rearranged its layers since the daemon started: the picture back on top for the session.
                active_ticks = 0;
                if (want) {
                    printf("[Main] Session active: re-asserting the picture.\n");
                    video.setVisible(true);
                    overlay_on = true;
                }
            }
            ++active_ticks;
            if (active_ticks == 20 && want) {   // ~5 s in: again, in case iDrive reacted to the new source
                printf("[Main] Re-asserting the picture (5 s into the session).\n");
                video.setVisible(true);
            } else if (active_ticks == 20 && blocked) {   // once more: the session says yes to a phone that asks for the screen itself when it starts
                g_session.postVideoFocus(false);
            }
        } else {
            active_ticks = 0;
        }
        was_active = act;
        was_running = running;
    }

    // Every step is timed: aa.sh kills us when this takes too long, so the slow step has to show in the log.
    const double t0 = upSec();
    printf("[Main] [%9.3f] Shutdown requested, stopping subsystems...\n", t0);
    video.setVisible(false);   // give iDrive back first: any of the stop() calls below may block
    g_carSound.release();      // and the car's own sound
    g_phoneSource.stop();      // the car need not tell us its sources any more
    g_carCalls.stop();         // the cluster's list closed, iDrive has the truth about its phone
    g_phoneLink.stop();        // the iPhone's ticks in the car's Bluetooth settings are given back
    keysBackMay(false);
    g_volumeOsd.setShown(false);
    printf("[Main] [+%.2f s] picture hidden\n", upSec() - t0);
    tcp_server.stop();         // no more onClientConnected -> no session can start behind our back
    printf("[Main] [+%.2f s] listener stopped\n", upSec() - t0);
    // Before usb.stop(), which takes the link away. A phone on the cable that isn't told keeps streaming into the void and
    // ignores the next daemon's session. Wireless phones just reconnect, so they are not told to quit.
    if (g_owner.get() == nbt::kTransportUsb) {
        const bool answered = g_session.byeAndWait(kUsbByeWaitMs);
        printf("[Main] [+%.2f s] USB session: %s\n", upSec() - t0,
               answered ? "ended by the phone" : "no answer to the ByeByeRequest");
    }
    g_usb = NULL;
    usb.stop();                // no new USB session either; ends the USB bridge (and with it a USB session)
    printf("[Main] [+%.2f s] USB accessory stopped\n", upSec() - t0);
    g_session.stop();
    nbt::mic::stop();
    printf("[Main] [+%.2f s] session stopped\n", upSec() - t0);
    g_video = NULL;
    video.stop();
    printf("[Main] [+%.2f s] video stopped\n", upSec() - t0);

    if (g_ctlFd >= 0) close(g_ctlFd);
    unlink(kUiStateFile);
    g_carFile.remove();
    printf("[Main] [%9.3f] nbt-aad shutdown complete (%.2f s).\n", upSec(), upSec() - t0);
    fflush(stdout);
    // Leave without running static destructors: detached threads (DSI sender loops, wireless bring-up) may still be
    // running, and tearing globals down under them would crash.
    _exit(0);
}
