// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Required Notice: Copyright (c) 2026 nanaisu - NBT-AAD (https://github.com/Sq00ky/Supra-iDrive6-Android-Auto)
// libNbtAad4.so - the "Android Auto" row of iDrive 4's Multimedia menu (NBT Evo, HMI NBTevo_3D1507).
//
// iDrive 4 has no menu entry of its own for Android Auto. HmiMain3D's CAppManager loads plug-in apps from
// <Plugins>/<Name>/<Name>.manifest when iDrive starts, as it loads BMW's SecurityMenu; the manifest names this library,
// the menu description (NbtAad4.xml) and the text and image files. iDrive itself creates the row from the XML. Its page's
// Open row sends "show" to nbt-aad's control port (UDP 127.0.0.1:52790, NBT_CTL_PORT in nbt-aad), which brings Android Auto to
// the front.
//
// The page (hmiState 10, NbtAad4.xml): the app's one top page; the row opens it by itself (hmiAction 5), as in BMW's
// TerminalUIApp. Each of BMW's iDrive 4 apps has exactly one top page; a second one of ours was never shown, neither by
// the row nor by an event (car 2026-12-15). A status line (off / starting / waiting for the phone / connected), Open,
// Restart and Stop Android Auto, and "Start with the car". Open / Restart / Stop run aa.sh from this app's folder
// (menu.sh install-aa puts it and the program there); "Start with the car" is the file <plugin dir>/autostart: then
// aa.sh starts Android Auto 20 s after iDrive (aa.sh later 20). aa.sh's own output: /dev/shmem/nbt-aad4-run.log.
// "Connection: Wireless / Wired / Wi-Fi adapter": the file connection with the word wired or stick; aa.sh reads it at the next start. Each entry
// has its own.
// "Directions in cluster: Off / Automatic / 6WA / 6WB": which instrument cluster the car has (cluster.type, id4_cluster.cpp).
// "Reboot head unit": the first press only asks for a second within 10 s; refused while a gear is engaged (CDS
// driving.gear: R or a driving gear) or a software update runs. Then aa.sh reboot: Android Auto stopped, the car's
// hotspot settings back, and the unit's own OnOffDSICommander ecureset (idrive_reboot.hpp).
//
// Screen hold: the controller always reaches iDrive too. While Android Auto is on screen (overlay field of nbt-aad's
// /dev/shmem/nbt-aad-state, read every 200 ms on iDrive's plug-in thread), iDrive is parked on the app's page
// (focusEvents 200-299), so it does not move through its menus or skip tracks under the picture. The page's rows do nothing
// while Android Auto is on screen: a push meant for the phone must not press Stop or Reboot unseen. When iDrive reports
// that it left the page (BACK) and Android Auto stays, it is parked again.
// <plugin dir>/hold-child (read each time Android Auto comes on screen): an empty sub-page of it instead (hmiState 15,
// focusEvent 55). Untried since a tilt right on such a page, with the event fired 5 times a second, restarted the head
// unit (car 2026-12-15).
//
// In a phone call that is not enough: BMW's call popup and call screen take the controller without the page losing the focus,
// or do not let the page come back, and the knob worked the menu behind the picture (2026-12-20). So since 1.2 beta
// iDrive does not get the knob, its push and tilts and BACK at all while a phone's picture is on screen
// (idrive_key_hold.hpp; the first of the two entries to see a picture does it for both). Parking stays: it is what iDrive
// shows when the phone leaves, and the only thing on an iDrive software the key hold does not know.
// "MENU, MEDIA, TEL, NAV: Phone / iDrive" (1.2 beta, MENU since 1.7; Phone unless chosen otherwise since 1.3, as on the original NBT): with Phone the key hold keeps these too, and nbt-aad sends them to the
// phone (its music, phone and map app) instead of stepping aside. Only while the hold is in: the file kKeysFile says so to
// nbt-aad. Without the hold iDrive would open that screen behind the picture. iDrive's: the file <NbtAad4's dir>/keys-idrive.
// MENU opens the phone's own start screen, also from iDrive's screens; the second of two quick presses goes to iDrive and
// opens its main menu while nbt-aad takes the picture away.
// With Phone, NAV or MEDIA twice on iDrive's own screens brings the picture back (nbt-aad, keys_back.hpp). While its file
// NBT_AAD4_NAV_FILE is there, NAV and MENU are kept from iDrive there too.
// <NbtAad4's dir>/no-key-hold: without it. <NbtAad4's dir>/keyhold-crashed: iDrive went down twice within 20 s of putting it in;
// off until that file is deleted.
//
// Park assist: iDrive's car data property sensors.PDCStatus is
// watched with cdsAddPropertyChangedEventHandler; each change goes to nbt-aad as "pdc <n>" and into
// /dev/shmem/nbt-aad-pdc (read when nbt-aad starts). nbt-aad steps aside while it is 1 (the PDC button or reverse) and
// comes back when it ends; before this, only reverse moved Android Auto on iDrive 4 (car 2026-12-15).
//
// The app framework of iDrive 4 is libAppFramework.A.so of 2015. Read from the unit's own libraries (2026-12-15):
//   pluginAppInfo (libSecurityMenu.so, 20 bytes) = { u16 1, u16 0, name, vendor, create, destroy }
//   create(IDispatcher&, const char* name, const Bundle& params, const Bundle& config) -> IPluginApp*
//   bmw::PluginApp(IDispatcher&, BasicString<char>, const Bundle&, const Bundle&)   (no version arguments)
//   bmw::PluginApp's primary vtable: 28 slots; onError 19, onInit 20, onFinalize 21
//   its constructor writes up to +0x130; BasicString<char> is one pointer; Delegate = { object, stub(object, parcel) }
// The app is a bmw::PluginApp built by the framework's own constructor, given a copy of its vtable with onInit, onError
// and onFinalize replaced (what a subclass would do; there are no BMW headers). Before that, the three slots are
// checked against the framework's own functions: on another iDrive software there is no app rather than a wrong call
// inside iDrive.
//
// CarPlay has a menu entry of its own (folder NbtCarPlay4, libNbtCarPlay4.so): this file built with -DNBT_ID4_CARPLAY.
// Its page has the same rows. What belongs to the car (cluster type, reboot) does the same from both.
// Each entry switches only its own side on and off (aa.sh: start / stop, cp-start / cp-stop), and parks
// iDrive on its page only for its own phone (the last word of nbt-aad's state: aa or carplay). The programs are in
// NbtAad4's folder for both.
//
// Guards, so that iDrive can never be kept from starting by this app:
//   - <plugin dir>/off: no app at all.
//   - <plugin dir>/loading is written before the app is built and removed once iDrive has run its onInit. Found at the
//     next load, iDrive or the power went in between: one more try, with <plugin dir>/loading2 there as well. When that
//     one does not get through either, loading becomes <plugin dir>/crashed and the app stays off until it is deleted.
// Log: /dev/shmem/nbt-aad4-app.log (RAM, at most 64 KiB).
#include <dlfcn.h>
#include <errno.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <signal.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>
#include <arpa/inet.h>
#include <new>

#include "idrive_reboot.hpp"             // the reboot row's two presses and guards
#include "idrive_key_hold.hpp"           // the controller kept from iDrive's menu under a phone's picture
#include "../src/car/manual_gear.hpp"    // a manual gearbox says only R and 0
#include "../src/quick_open.hpp"         // the page opened with one of the keys 1 to 8

#ifndef NBT_AAD4_HOST_TEST   // the host test brings a stand-in framework of its own
namespace bmw {
class IDispatcher;
class Bundle;
class Parcel {
public:
    void readBool(bool& value) const;   // _ZNK3bmw6Parcel8readBoolERb
};
class Runnable;
class IPluginApp;
template <typename T>
class BasicString {
public:
    BasicString(const T* s);                // _ZN3bmw11BasicStringIcEC1EPKc
    BasicString(const BasicString& other);  // _ZN3bmw11BasicStringIcEC1ERKS1_
    ~BasicString();                         // _ZN3bmw11BasicStringIcED1Ev
    const T* raw() const { return m_data; }   // the data pointer is its only member
private:
    T* m_data;
};
class TextID {                   // a text of the menu's own files, in iDrive's language
public:
    explicit TextID(unsigned id);       // _ZN3bmw6TextIDC1Ej: two words, the number and its kind
private:
    unsigned m_storage[4];
};
template <typename R, typename A1, typename A2, typename A3, typename A4>
struct Delegate {
    void* object;
    R (*stub)(void* object, A1 a1);
};
typedef Delegate<bool, const Parcel&, void, void, void> ActionDelegate;
typedef Delegate<bool, const BasicString<unsigned short>&, void, void, void> CdsDelegate;
const size_t kPluginAppStorage = 0x400;   // the constructor writes up to +0x130
class PluginApp {
public:
    PluginApp(IDispatcher& dispatcher, BasicString<char> name, const Bundle& params, const Bundle& config);
    void addHandler(unsigned actionId, const ActionDelegate& handler);
    void addHandler(unsigned id, unsigned kind, const ActionDelegate& handler);   // kind 1: FOCUS of a state
    void triggerEvent(unsigned eventId);                                        // fires an <events> entry
    void updateModel(unsigned modelId, const TextID& text);                     // textIdModel (rows and status line)
    void updateModel(unsigned modelId, bool value);                             // raBoolModel (a checkbox)
    void post(Runnable* runnable, unsigned delayMs);    // runnable->run() on iDrive's plug-in thread after delayMs
    // Car data; the value arrives as UTF-16 text (JSON). Same call and signature in iDrive 4's libAppFramework.
    void cdsAddPropertyChangedEventHandler(BasicString<char>& property, unsigned id, const CdsDelegate& handler);
private:
    unsigned char m_storage[kPluginAppStorage];
};
}  // namespace bmw
#endif

#ifdef NBT_AAD4_HOST_TEST
void* nbtAad4TestSym(const char* name);
void nbtAad4TestRun(const char* args);   // what would be spawned: "aa.sh <args>"
#else
#include <spawn.h>
extern char** environ;
#endif
#ifdef NBT_ID4_CARPLAY
#define NBT_ID4_NAME "NbtCarPlay4"
#define NBT_ID4_RAM_NAME "nbt-cp4"
#else
#define NBT_ID4_NAME "NbtAad4"
#define NBT_ID4_RAM_NAME "nbt-aad4"
#endif
#ifndef NBT_AAD4_RUN_FILES
#define NBT_AAD4_RUN_FILES "/dev/shmem/nbt-aad-id4"      // aa.sh's: .aa-on, .cp-on (switched on), .lock, -cp.pid
#endif
#ifndef NBT_AAD4_TRUST_FILE
#define NBT_AAD4_TRUST_FILE "/dev/shmem/nbt-carplay-trust"   // there while the iPhone asks "Trust This Computer?"
#endif
#ifndef NBT_AAD4_PDC_FILE
#define NBT_AAD4_PDC_FILE "/dev/shmem/nbt-aad-pdc"       // "pdc <n>": nbt-aad reads it when it starts
#endif
#ifndef NBT_AAD4_GEAR_FILE
#define NBT_AAD4_GEAR_FILE "/dev/shmem/nbt-aad-gear"     // "gear <n>": the same
#endif
#ifndef NBT_AAD4_AUTOMATIC_FILE
#define NBT_AAD4_AUTOMATIC_FILE "/dev/shmem/nbt-aad-automatic"   // there once the car has said N, P or a forward gear
#endif
#ifndef NBT_AAD4_ROUTE_FILE
#define NBT_AAD4_ROUTE_FILE "/dev/shmem/nbt-aad-bmwroute"   // "route <1|0> <iDrive's pid>": iDrive's own route runs; id4_cluster.cpp reads it
#endif
#ifndef NBT_AAD4_NIGHT_FILE
#define NBT_AAD4_NIGHT_FILE "/dev/shmem/nbt-aad-daynight"   // "daynight <n>": 2 night, 1 day, 0 the phone's own; nbt-aad and nbt-carplay read it
#endif
#ifndef NBT_AAD4_OPEN_FILE
#define NBT_AAD4_OPEN_FILE "/dev/shmem/nbt-aad-open-asked"   // Open was pressed with no phone there: the next one comes to the front (phone_front.hpp)
#endif
#ifndef NBT_AAD4_STICK_FILE   // there while the network on the USB Wi-Fi adapter is up (nbt-wifi)
#define NBT_AAD4_STICK_FILE "/dev/shmem/nbt-wifi-ap"
#endif
#ifndef NBT_AAD4_STEP_FILE   // what the connection is doing, "<ms> <text>" (cp_util.c, main.cpp)
#define NBT_AAD4_STEP_FILE (kCarplay ? "/dev/shmem/nbt-carplay-step" : "/dev/shmem/nbt-aad-step")
#endif
#ifndef NBT_AAD4_CMD_FILE
#define NBT_AAD4_CMD_FILE "/dev/shmem/" NBT_ID4_RAM_NAME "-cmd"      // "event 54" | "event 55": one test command (menu.sh cmd)
#endif
#ifndef NBT_AAD4_KEYHOLD_LAYOUT
#define NBT_AAD4_KEYHOLD_LAYOUT keyhold::kLayouts
#endif
#ifndef NBT_AAD4_NAV_FILE
#define NBT_AAD4_NAV_FILE "/dev/shmem/nbt-aad-nav-shows"   // there: NAV brings the phone's picture back (main.cpp)
#endif
#ifndef NBT_AAD4_KEYS_FILE
#define NBT_AAD4_KEYS_FILE "/dev/shmem/nbt-aad-keys-phone"   // there: MEDIA, TEL and NAV are the phone's (main.cpp)
#endif
#ifndef NBT_AAD4_PRESS_FILE
#define NBT_AAD4_PRESS_FILE "/dev/shmem/nbt-aad-last-press"   // "<key> <ms>": the last press of a key 1 to 8, or 0: the controller (main.cpp)
#endif
#ifndef NBT_AAD4_STATE_FILE
#define NBT_AAD4_STATE_FILE "/dev/shmem/nbt-aad-state"   // nbt-aad: "<idle|connecting|connected> <pid> <overlay> <beat> ..."
#endif

namespace {

// The folder this library was loaded from (rw or ro Plugins/NbtAad4), for the guard files.
const char* dir() {
    static char d[160] = "";
    if (!d[0]) {
        Dl_info info;
        memset(&info, 0, sizeof info);
        const char* f = dladdr(reinterpret_cast<void*>(&dir), &info) && info.dli_fname ? info.dli_fname : "";
        snprintf(d, sizeof d, "%s", f);
        char* slash = strrchr(d, '/');
        if (slash) *slash = 0;
        else snprintf(d, sizeof d, "/var/opt/hmi/data/rw/Plugins/" NBT_ID4_NAME);
    }
    return d;
}
#ifdef NBT_ID4_CARPLAY
const bool kCarplay = true;
const char kAppName[] = "Apple CarPlay", kOtherName[] = "Android Auto";
const char kOnFile[] = NBT_AAD4_RUN_FILES ".cp-on", kLaterFile[] = NBT_AAD4_RUN_FILES ".cp-later";
const char kProgDir[] = "/../NbtAad4";
const char kCmdStart[] = "cp-start", kCmdRestart[] = "cp-restart", kCmdStop[] = "cp-stop", kCmdLater[] = "cp-later 20";
#else
const bool kCarplay = false;
const char kAppName[] = "Android Auto", kOtherName[] = "Apple CarPlay";
const char kOnFile[] = NBT_AAD4_RUN_FILES ".aa-on", kLaterFile[] = NBT_AAD4_RUN_FILES ".aa-later";
const char kProgDir[] = "";
const char kCmdStart[] = "start bt", kCmdRestart[] = "restart", kCmdStop[] = "stop", kCmdLater[] = "later 20";
#endif
const char kLog[] = "/dev/shmem/" NBT_ID4_RAM_NAME "-app.log";
enum { kSlotOnError = 19, kSlotOnInit = 20, kSlotOnFinalize = 21, kVtblSlots = 28 };
const unsigned kPageState = 10;     // <hmiState id="10">: the app's page (the row opens it, hmiAction 5)
const unsigned kEvPage = 54;        // <focusEvent id="54" target="10"/>: test command only
const unsigned kEvPark = 200, kEvParkN = 100;   // <focusEvent id="200".."299" target="10"/>: parking, see parkEvent()
const unsigned kEvUses = 10;        // of each of them
const unsigned kEvAbout = 300, kEvAboutN = 10;  // <focusEvent id="300".."309" target="16"/>: the About page
const unsigned kChildState = 15;    // <hmiState id="15" parentId="10">: an empty sub-page (<plugin dir>/hold-child)
const unsigned kEvChild = 55;       // <focusEvent id="55" target="15"/>
const unsigned kActOpen = 32, kActRestart = 34, kActStop = 36, kActAutostart = 37, kActReboot = 38;   // its rows
const unsigned kActConnection = 30; // <raAction id="30"/>: the Connection row
const unsigned kConnectionModel = 49;   // <textIdModel id="49">: its text
const unsigned kActSound = 35;      // <raAction id="35"/>: the Sound and calls row, in CarPlay's page only (make_db.py)
const unsigned kSoundModel = 51;    // <textIdModel id="51">: its text
const unsigned kActCluster = 31;    // <raAction id="31"/>: the Cluster row
const unsigned kClusterModel = 48;  // <textIdModel id="48">: its text
const unsigned kActKeys = 33;       // <raAction id="33"/>: the keys row
const unsigned kKeysModel = 50;     // <textIdModel id="50">: its text
const unsigned kActAbout = 39;      // <raAction id="39"/>: the About row
const unsigned kEvSettings = 310, kEvSettingsN = 10;   // <focusEvent id="310".."319" target="17"/>: the Settings page
const unsigned kSettingsState = 17; // <hmiState id="17" parentId="10">
const unsigned kActSettings = 101, kActLimit = 102, kActSide = 103, kActBrand = 104, kActSize = 105;   // its row on the page, its own rows
const unsigned kLimitModel = 112, kSideModel = 113, kBrandModel = 114, kSizeModel = 115;    // their texts; 105 / 115 in Android Auto's page only
// Settings, since 1.5 (one choice for both entries, taken at once)
const unsigned kActNight = 106, kActFront = 107, kActVoice = 108, kActEta = 109, kActSong = 130, kActCalls = 133, kActMini = 136, kActBar = 139, kActTwice = 142, kActCarPos = 145, kActWaze = 148, kActEarly = 151, kActPad = 154;       // Arrival time and song: since 1.7
const unsigned kNightModel = 116, kFrontModel = 117, kVoiceModel = 118, kEtaModel = 119, kSongModel = 131, kCallsModel = 134, kMiniModel = 137, kBarModel = 140, kTwiceModel = 143, kCarPosModel = 146, kWazeModel = 149, kEarlyModel = 152, kPadModel = 155;
const unsigned kStatusModel = 44;   // <textIdModel id="44">: the status line
const unsigned kAutostartModel = 45;   // <raBoolModel id="45">: "Start with the car"
const char kRunLog[] = "/dev/shmem/" NBT_ID4_RAM_NAME "-run.log";   // aa.sh's own output
const unsigned kHandlerFocus = 1;   // addHandler(state, kind 1): the state's FOCUS (Parcel bool)
const unsigned kPollMs = 200;      // also how often iDrive is put back on the page while Android Auto is on screen
const int kOverlayBackHeld = 2;     // nbt-aad: BACK is being held (its own hold timer decides, not this app)

uint32_t nowMs() {
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (uint32_t)(t.tv_sec * 1000u + t.tv_nsec / 1000000);
}

void alog(const char* fmt, ...) {
    struct stat st;
    if (stat(kLog, &st) == 0 && st.st_size > 64 * 1024) unlink(kLog);
    const int fd = open(kLog, O_WRONLY | O_CREAT | O_APPEND, 0644);
    if (fd < 0) return;
    char line[400];
    const int n0 = snprintf(line, sizeof line, "[%ld] ", (long)time(NULL));
    va_list ap;
    va_start(ap, fmt);
    int n = vsnprintf(line + n0, sizeof line - n0 - 1, fmt, ap);
    va_end(ap);
    n = n < 0 ? n0 : (n0 + n > (int)sizeof line - 2 ? (int)sizeof line - 2 : n0 + n);
    line[n++] = '\n';
    (void)!write(fd, line, n);
    close(fd);
}

}  // namespace
namespace keyhold { namespace { uint32_t ms() { return nowMs(); } } }
namespace {

void path(char* out, size_t cap, const char* name) { snprintf(out, cap, "%s/%s", dir(), name); }
bool exists(const char* name) {
    char p[160];
    path(p, sizeof p, name);
    return access(p, F_OK) == 0;
}

// The programs' folder: this one, or for CarPlay's entry the one next to it.
void progPath(char* out, size_t cap, const char* name) { snprintf(out, cap, "%s%s/%s", dir(), kProgDir, name); }
bool haveProg(const char* name) {
    char p[200];
    progPath(p, sizeof p, name);
    return access(p, F_OK) == 0;
}

bool sendToDaemon(const char* what) {
    const int fd = socket(AF_INET, SOCK_DGRAM, 0);
    if (fd < 0) return false;
    struct sockaddr_in a;
    memset(&a, 0, sizeof a);
    a.sin_family = AF_INET;
    a.sin_port = htons(52790);
    a.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    const bool ok = sendto(fd, what, strlen(what), 0, (struct sockaddr*)&a, sizeof a) == (ssize_t)strlen(what);
    close(fd);
    return ok;
}

void* sym(const char* name) {
#ifdef NBT_AAD4_HOST_TEST
    return nbtAad4TestSym(name);
#else
    return dlsym(RTLD_DEFAULT, name);
#endif
}

// nbt-aad's state: connected (a session is up), overlay (not 0 while its picture is on screen), and whose session it is:
// mine = this entry's kind of phone.
struct DaemonState { bool connected; int overlay; bool mine; };
#ifndef NBT_AAD4_HANGS_MS
#define NBT_AAD4_HANGS_MS 8000
#endif
const int32_t kHangsMs = NBT_AAD4_HANGS_MS;   // its beat comes once a second; making a new decoder can hold it up for a second or two
DaemonState readDaemonState() {
    DaemonState d = {false, 0, false};
    FILE* f = fopen(NBT_AAD4_STATE_FILE, "r");
    if (!f) return d;
    char st[16] = "";
    int pid = 0, ov = 0;
    unsigned beat = 0;           // goes on once a second; 0: an nbt-aad that does not count (until 1.7.6)
    char kind[16] = "";
    if (fscanf(f, "%15s %d %d %u %*u %*u %15s", st, &pid, &ov, &beat, kind) >= 1) {
        d.connected = !strcmp(st, "connected");
        d.overlay = ov;
        d.mine = d.connected && !strcmp(kind, "carplay") == kCarplay;
    }
    fclose(f);
#ifndef NBT_AAD4_HOST_TEST
    // A crashed nbt-aad leaves its file behind: not on screen, or the page's rows would stay ignored.
    if (pid <= 0 || (kill(pid, 0) != 0 && errno != EPERM)) { d.connected = false; d.overlay = 0; }
#endif
    // One that hangs is there but counts no more: the controller goes back to iDrive. aa.sh ends it some seconds later.
    static unsigned s_beat = 0;
    static uint32_t s_beatMs = 0;
    static bool s_hangs = false;
    if (beat != s_beat || !s_beatMs) { s_beat = beat; s_beatMs = nowMs() | 1u; }
    const bool hangs = beat != 0 && (int32_t)(nowMs() - s_beatMs) >= kHangsMs;
    if (hangs != s_hangs) alog("nbt-aad (pid %d) %s", pid, hangs ? "does not go on: the controller is iDrive's" : "goes on");
    s_hangs = hangs;
    if (hangs) { d.connected = false; d.overlay = 0; }
    return d;
}

void* g_vtbl[2 + kVtblSlots];   // [offset to top, typeinfo, 28 slots] copied from bmw::PluginApp's vtable
void* g_base[2 + kVtblSlots];   // the original, for the base functions and the destructor
bmw::PluginApp* g_app = NULL;

typedef bool (*OnInitFn)(void*);
typedef void (*OnErrorFn)(void*, unsigned, const void*);
typedef void (*OnFinalizeFn)(void*);
typedef void (*DtorFn)(void*);

// ---- screen hold ----
int g_overlay = 0;          // overlay field at the last look
bool g_onPage = false;      // iDrive's focus, as it reports it: on the page,
bool g_onChild = false;     // on the empty sub-page
bool g_child = false;       // park on the sub-page (<plugin dir>/hold-child), else on the page
uint32_t g_holdMs = 0;
uint32_t g_entryMs = 0;     // when Open parked iDrive (the overlay it asked for follows)
uint32_t g_leftMs = 0;      // when iDrive reported it left the parking page
unsigned g_again = 0;       // parked again (logged every 10th)

bool parked() { return g_child ? g_onChild : g_onPage; }

// iDrive 4 carries out each focusEvent 11 times, then refuses it (error 2, "FocusEvent counter > 10", CFocusEvent::perform
// in HmiMain3D) until its next start; only its own SecurityMenu is exempt. Every use counts, also one that changes
// nothing. With one event, parking ended after a few PDC round trips and the knob skipped tracks on iDrive's music screen
// again (car 2026-12-15). The count is kept per event: hence a hundred of them, the next one after ten uses.
unsigned g_parkUsed = 0;
unsigned g_missed = 0;      // in a row without iDrive reporting the page

unsigned parkEvent() {
    if (g_parkUsed >= kEvParkN * kEvUses) return 0;
    const unsigned ev = kEvPark + g_parkUsed / kEvUses;
    if (++g_parkUsed == kEvParkN * kEvUses) alog("hold: that was the last parking event until iDrive's next start");
    return ev;
}
void parkRefused() { g_parkUsed = (g_parkUsed + kEvUses - 1) / kEvUses * kEvUses; }   // on with the next event

void hold(const char* why, bool quiet = false) {
    if (!g_app || parked()) return;
    g_holdMs = nowMs() | 1u;
    const unsigned ev = g_child ? kEvChild : parkEvent();
    if (!ev) return;
    ++g_missed;
    g_app->triggerEvent(ev);
    if (!quiet) alog("hold: event %u -> %s (%s)", ev, g_child ? "empty sub-page 15" : "page 10", why);
}

// ---- key hold ----
const uint32_t kKeyholdTrialMs = 20000;
uint32_t g_keyholdMs = 0;        // when it was put in, until the trial is over
bool g_keyholdAsked = false;     // one try for each start of iDrive
bool g_keyholdOther = false;     // the other entry's library has put it in: it holds the keys for both

// For the guards only. On the disk before it goes on: if iDrive takes the head unit down with it, the next start has to find the file.
bool putFile(const char* name) {
    char p[160];
    path(p, sizeof p, name);
    const int fd = open(p, O_WRONLY | O_CREAT | O_TRUNC, 0644);
    if (fd < 0) return false;
    fsync(fd);
    close(fd);
    return true;
}
void dropFile(const char* name) {
    char p[160];
    path(p, sizeof p, name);
    unlink(p);
}

// At the start: a trial file still there means that iDrive ended during the trial. Once can be the ignition, twice is us.
void keyholdAtStart() {
    if (exists("keyhold-try")) {
        dropFile("keyhold-try");
        if (exists("keyhold-try2")) {
            dropFile("keyhold-try2");
            char p[200];
            progPath(p, sizeof p, "keyhold-crashed");   // one for both entries
            const int fd = open(p, O_WRONLY | O_CREAT | O_TRUNC, 0644);
            if (fd >= 0) close(fd);
        } else putFile("keyhold-try2");
    }
}
bool keyholdOff() {
    char p[200];
    const char* const names[] = {"no-key-hold", "keyhold-crashed"};
    for (unsigned i = 0; i < 2; ++i) {
        progPath(p, sizeof p, names[i]);
        if (access(p, F_OK) == 0) { alog("key hold: off (%s)", names[i]); return true; }
    }
    return false;
}

// The keys row: MEDIA, TEL and NAV go to the phone, unless the driver chose iDrive.
bool keysToPhone() {
    char p[200];
    progPath(p, sizeof p, "keys-idrive");   // one for both entries
    return access(p, F_OK) != 0;
}
// Settings, "MENU double press": Off = MENU is iDrive's at the first press, MEDIA, TEL and NAV stay as they are.
bool menuTwice() {
    char p[200];
    progPath(p, sizeof p, "menu-twice.off");   // main.cpp reads the same file
    return access(p, F_OK) != 0;
}
// They cannot be: the key hold is off, or this iDrive software is not the one it knows.
bool keysImpossible() {
    char p[200];
    progPath(p, sizeof p, "no-key-hold");
    if (access(p, F_OK) == 0) return true;
    progPath(p, sizeof p, "keyhold-crashed");
    return access(p, F_OK) == 0 || (g_keyholdAsked && !keyhold::g_count && !g_keyholdOther);
}
// Told to nbt-aad while it is true here. Each entry's library has a key hold of its own; what one takes away when it is
// unloaded, the other puts back at its next poll.
void keysTick(bool read) {
    static bool said = false;
    if (read) { keyhold::g_toPhone = keyhold::g_count && keysToPhone(); keyhold::g_menuTwice = menuTwice(); }
    if (!keyhold::g_count) keyhold::g_toPhone = false;
    const bool on = keyhold::g_toPhone;
    if (on && access(NBT_AAD4_KEYS_FILE, F_OK) != 0) {
        const int fd = open(NBT_AAD4_KEYS_FILE, O_WRONLY | O_CREAT | O_TRUNC, 0644);
        if (fd >= 0) close(fd);
    } else if (!on && said) unlink(NBT_AAD4_KEYS_FILE);
    said = on;
}

// Every poll; onScreen: any phone's picture, not only this entry's.
void keyholdTick(bool onScreen, bool connected) {
    if (g_keyholdMs && (int32_t)(nowMs() - g_keyholdMs) >= (int32_t)kKeyholdTrialMs) {
        g_keyholdMs = 0;
        dropFile("keyhold-try");
        dropFile("keyhold-try2");
    }
    if (onScreen && !g_keyholdAsked) {
        g_keyholdAsked = true;
        if (keyholdOff()) return;
        putFile("keyhold-try");
        const char* why = keyhold::install(NBT_AAD4_KEYHOLD_LAYOUT);
        if (*why) { g_keyholdOther = strstr(why, "other entry") != NULL; dropFile("keyhold-try"); alog("key hold: not in: %s", why); }
        else { g_keyholdMs = nowMs() | 1u; alog("key hold: in, %u queues of iDrive's, %s", keyhold::g_count, keyhold::g_layout->name); }
    }
    static bool was = false;
    static unsigned polls = 0;
    keysTick((onScreen && !was) || (keyhold::g_count && ++polls % 5 == 0));   // each second: the row may be pressed in the other entry
    static unsigned dropped = 0;
    if (keyhold::g_count && was && !onScreen && keyhold::g_dropped != dropped) {
        alog("key hold: %u kept from iDrive", keyhold::g_dropped - dropped);
        dropped = keyhold::g_dropped;
    }
    was = onScreen;
    keyhold::holdUntil(onScreen);
    keyhold::holdNavUntil(!onScreen && connected && keyhold::g_toPhone && access(NBT_AAD4_NAV_FILE, F_OK) == 0);
}

// ---- keys 1 to 8 ----
// The page opened with one of them, and this entry's phone is connected: its picture, as with Open. Without a phone, or with
// the other entry's, the page stays. nbt-aad decides about reverse, park assist and the cameras.
nbt::QuickOpen g_quick;

void quickTick() {
    int key = 0;
    uint32_t ms = 0;
    if (!nbt::lastPress(NBT_AAD4_PRESS_FILE, &key, &ms)) return;
    key = g_quick.by(key, ms, nowMs());
    if (!key) return;
    const DaemonState d = readDaemonState();
    if (d.overlay) return;                         // parked here under the phone's picture
    const bool ok = d.mine && sendToDaemon("quick");
    alog("page 10 was opened with key %d: %s", key, ok ? "the phone's picture asked for" : d.connected && !d.mine ? "the other phone is in use, the page stays" : "no phone, the page stays");
}
// For the log: the last press before the page opened. "none" with a key used: this car does not tell us its keys.
void sayOpened() {
    int key = 0;
    uint32_t ms = 0;
    const int32_t ago = nbt::lastPress(NBT_AAD4_PRESS_FILE, &key, &ms) ? (int32_t)(nowMs() - ms) : -1;
    if (ago < 0 || ago > 10000) alog("page 10: opened (no press in the last 10 s)");
    else if (key) alog("page 10: opened (key %d, %d ms before)", key, (int)ago);
    else alog("page 10: opened (controller, %d ms before)", (int)ago);
}

void refreshStatus(bool force);
unsigned textId(const char* en);
void showAutostart();
void showCluster();
void showConnection();
void showSound();
void showKeys();
void showSettings();
void nightTick();

// One test command from the PC; only this app's own two events.
void testCommand() {
    FILE* f = fopen(NBT_AAD4_CMD_FILE, "r");
    if (!f) return;
    unsigned ev = 0;
    const int n = fscanf(f, "event %u", &ev);
    fclose(f);
    unlink(NBT_AAD4_CMD_FILE);
    if (!g_app || n != 1 || (ev != kEvPage && ev != kEvChild)) { alog("test command unknown"); return; }
    alog("test command: event %u", ev);
    g_app->triggerEvent(ev);
}

// About: its row only asks for the page (an hmiAction would open it under Android Auto too), the next poll opens it.
bool g_aboutAsked = false;
unsigned g_aboutUsed = 0;
bool g_settingsAsked = false;    // the Settings page, the same way
unsigned g_settingsUsed = 0;

void pollTick() {
    testCommand();
    if (g_aboutAsked) {
        g_aboutAsked = false;
        if (g_app && g_aboutUsed < kEvAboutN * kEvUses) g_app->triggerEvent(kEvAbout + g_aboutUsed++ / kEvUses);
    }
    if (g_settingsAsked) {
        g_settingsAsked = false;
        if (g_app && g_settingsUsed < kEvSettingsN * kEvUses) g_app->triggerEvent(kEvSettings + g_settingsUsed++ / kEvUses);
    }
    refreshStatus(false);
    static unsigned s_polls = 0;
    if (++s_polls % 5 == 0) nightTick();   // once a second
    quickTick();
    DaemonState d = readDaemonState();
    keyholdTick(d.overlay != 0, d.connected);
    if (!d.mine) d.overlay = 0;            // the other entry parks iDrive for its own phone
    const int prev = g_overlay;
    g_overlay = d.overlay;
    if (!d.overlay || d.overlay == kOverlayBackHeld) return;   // BACK held: nbt-aad's hold timer decides
    if (!prev) {
        g_child = exists("hold-child");
        g_leftMs = 0;
        if (!g_entryMs || (int32_t)(nowMs() - g_entryMs) >= 1000) hold("the phone came on screen");   // not right after Open
    } else if (!parked() && (int32_t)(nowMs() - g_holdMs) >= (g_missed < 5 ? 1000 : 10000) &&
               (!g_leftMs || (int32_t)(nowMs() - g_leftMs) >= 400)) {
        hold("not parked while the phone is on screen: again", ++g_again % 10 != 1);
    }
}

bool onFocus(bool child, const bmw::Parcel& p) {
    bool f = false;
    p.readBool(f);
    (child ? g_onChild : g_onPage) = f;
    if (f && !child) sayOpened();
    else alog("%s: %s", child ? "empty sub-page 15" : "page 10", f ? "opened" : "left");
    if (!f && child == g_child) g_leftMs = nowMs() | 1u;
    if (f && child == g_child) g_missed = 0;
    if (f && !child) { refreshStatus(true); showAutostart(); showConnection(); showSound(); showCluster(); showKeys(); g_quick.opened(nowMs()); quickTick(); }
    else if (!child) g_quick.left();
    return true;
}
bool onPageFocus(void*, const bmw::Parcel& p) { return onFocus(false, p); }
bool onChildFocus(void*, const bmw::Parcel& p) { return onFocus(true, p); }
bool onSettingsFocus(void*, const bmw::Parcel& p) {
    bool f = false;
    p.readBool(f);
    if (f) showSettings();
    return true;
}

// A push in Android Auto reaches the parked page as well: its rows do nothing then.
bool underAndroidAuto(const char* row) {
    if (!readDaemonState().overlay) return false;
    alog("%s: ignored, a phone is on screen", row);
    return true;
}

struct PollRunnable { void** vptr; };
PollRunnable g_poll;
void* g_pollVtbl[5];        // bmw::Runnable's: [offset to top, typeinfo, ~D1, ~D0, run]
void runNoop(void*) {}
void pollRun(void*) {
    if (!g_app) return;     // destroyed: no repost
    pollTick();
    g_app->post(reinterpret_cast<bmw::Runnable*>(&g_poll), kPollMs);
}

void startPolling(bmw::PluginApp* app) {
    void** base = reinterpret_cast<void**>(sym("_ZTVN3bmw8RunnableE"));
    if (base) memcpy(g_pollVtbl, base, sizeof g_pollVtbl);
    g_pollVtbl[2] = reinterpret_cast<void*>(&runNoop);
    g_pollVtbl[3] = reinterpret_cast<void*>(&runNoop);
    g_pollVtbl[4] = reinterpret_cast<void*>(&pollRun);
    g_poll.vptr = g_pollVtbl + 2;
    app->post(reinterpret_cast<bmw::Runnable*>(&g_poll), 2000);
}

// ---- park assist ----
const char kPdcProperty[] = "sensors.PDCStatus";
int g_lastPdc = -1000;

int pdcValue(const bmw::BasicString<unsigned short>& value, char* text, size_t cap) {
    size_t n = 0;
    const unsigned short* p = value.raw();
    while (p && p[n] && n < cap - 1) { text[n] = p[n] < 0x80 ? (char)p[n] : '?'; ++n; }
    text[n] = 0;
    for (size_t i = 0; i < n; ++i)
        if (text[i] >= '0' && text[i] <= '9') return atoi(text + i);   // {"PDCStatus":<n>}
    return -1;
}

bool onPdcChanged(void*, const bmw::BasicString<unsigned short>& value) {
    char text[160];
    const int pdc = pdcValue(value, text, sizeof text);
    if (pdc == g_lastPdc) return true;
    g_lastPdc = pdc;
    FILE* f = fopen(NBT_AAD4_PDC_FILE, "w");
    if (f) { fprintf(f, "pdc %d\n", pdc); fclose(f); }
    char msg[32];
    snprintf(msg, sizeof msg, "pdc %d", pdc);
    const bool ok = sendToDaemon(msg);
    alog("CDS %s = '%s' -> '%s' to nbt-aad %s", kPdcProperty, text, msg, ok ? "sent" : "NOT sent");
    return true;
}

void watchPdc(bmw::PluginApp* app) {
    bmw::BasicString<char> prop(kPdcProperty);
    bmw::CdsDelegate d;
    d.object = app;
    d.stub = &onPdcChanged;
    app->cdsAddPropertyChangedEventHandler(prop, 0, d);
}

// ---- day / night ----
// "Day / night: Automatic / Day / Night": the file day.night, "day" or "night"; none = by the car's lights,
// CDS controls.headlights as on the NBT (0 = lights off, day; 1 = on: seen in an F36, 2026-12). Each value is logged, and
// until one that can be read has come the phone keeps its own light or dark (0). A change of the lights counts once it has
// lasted 3 s. ponytail: the ignition may take the lights with it, and the phone then turns light while the driver gets out;
// the NBT waits for its key signal there, which name iDrive 4 has for it is not known. controls.lights is only logged. Both entries work this out the same way; what is new goes to nbt-aad and into the file.
const uint32_t kLightsMs = 3000;
int g_lights = -1;           // the car's last word: 0 off, 1 on, -1 none that can be read
uint32_t g_lightsMs = 0;     // when it came
int g_lightsTaken = -1;      // what counts
int g_nightSaid = -1;        // as it stands in the file

void cdsText(const bmw::BasicString<unsigned short>& value, char* text, size_t cap) {
    size_t n = 0;
    const unsigned short* p = value.raw();
    while (p && p[n] && n < cap - 1) { text[n] = p[n] < 0x80 ? (char)p[n] : '?'; ++n; }
    text[n] = 0;
}
bool onHeadlights(void*, const bmw::BasicString<unsigned short>& value) {
    char text[160];
    cdsText(value, text, sizeof text);
    const char* c = strchr(text, ':');   // {"headlights":<n>}
    c = c ? c + 1 : text;
    while (*c == ' ' || *c == '"') ++c;
    const int on = *c >= '0' && *c <= '9' ? atoi(c) != 0 : -1;
    static char last[160] = "";
    if (strcmp(text, last)) { alog("CDS controls.headlights = '%s' -> %d", text, on); snprintf(last, sizeof last, "%s", text); }
    if (on >= 0 && on != g_lights) { g_lights = on; g_lightsMs = nowMs(); }
    return true;
}
bool onLights(void*, const bmw::BasicString<unsigned short>& value) {
    char text[160];
    static char last[160] = "";
    cdsText(value, text, sizeof text);
    if (strcmp(text, last)) { alog("CDS controls.lights = '%s' (only logged)", text); snprintf(last, sizeof last, "%s", text); }
    return true;
}
// iDrive's own route: 1 = its guidance runs. Between two turns it draws nothing in the cluster for minutes, so the cluster
// program cannot see the route there and took the display for the phone's (discussion 53). Other values are logged only.
bool onGuidance(void*, const bmw::BasicString<unsigned short>& value) {
    char text[160];
    static char last[160] = "";
    cdsText(value, text, sizeof text);
    if (!strcmp(text, last)) return true;
    snprintf(last, sizeof last, "%s", text);
    const char* c = strchr(text, ':');   // {"guidanceStatus":<n>}
    c = c ? c + 1 : text;
    while (*c == ' ' || *c == '"') ++c;
    const int v = *c >= '0' && *c <= '9' ? atoi(c) : -1;
    alog("CDS navigation.guidanceStatus = '%s' -> %s", text, v == 1 ? "iDrive's route runs" : v == 0 ? "no route" : "not known, taken as no route");
    char msg[40];                        // the same length each time, as both entries write it: written over, never empty
    const int n = snprintf(msg, sizeof msg, "route %d %-10d\n", v == 1 ? 1 : 0, (int)getpid());
    const int fd = open(NBT_AAD4_ROUTE_FILE, O_WRONLY | O_CREAT, 0644);
    if (fd >= 0) { (void)!write(fd, msg, (size_t)n); close(fd); }
    return true;
}
void progWord(const char* name, char* w, size_t n);
int nightWanted() {   // 2 night, 1 day, 0 the phone's own
    char w[16];
    progWord("day.night", w, sizeof w);
    if (!strcmp(w, "night")) return 2;
    if (!strcmp(w, "day")) return 1;
    return g_lightsTaken < 0 ? 0 : g_lightsTaken ? 2 : 1;
}
void nightTick() {
    if (g_lights >= 0 && g_lights != g_lightsTaken && (g_lightsTaken < 0 || (int32_t)(nowMs() - g_lightsMs) >= (int32_t)kLightsMs))
        g_lightsTaken = g_lights;
    const int v = nightWanted();
    if (v == g_nightSaid) return;
    g_nightSaid = v;
    char now[16], old[16] = "";
    snprintf(now, sizeof now, "daynight %d\n", v);
    FILE* f = fopen(NBT_AAD4_NIGHT_FILE, "r");
    if (f) { if (!fgets(old, sizeof old, f)) old[0] = 0; fclose(f); }
    if (!strcmp(old, now)) return;       // the other entry was first
    const int fd = open(NBT_AAD4_NIGHT_FILE, O_WRONLY | O_CREAT, 0644);   // the same length each time: written over
    if (fd >= 0) { (void)!write(fd, now, strlen(now)); close(fd); }
    sendToDaemon(now);
    alog("day / night: %s", v == 2 ? "night" : v == 1 ? "day" : "the phone's own");
}
void watchCds(bmw::PluginApp* app, const char* name, unsigned id, bool (*fn)(void*, const bmw::BasicString<unsigned short>&)) {
    bmw::BasicString<char> prop(name);
    bmw::CdsDelegate d;
    d.object = app;
    d.stub = fn;
    app->cdsAddPropertyChangedEventHandler(prop, id, d);
}

// ---- the page ----
bool daemonAlive() {
    FILE* f = fopen(NBT_AAD4_STATE_FILE, "r");
    if (!f) return false;
    int pid = 0;
    char st[16];
    const bool ok = fscanf(f, "%15s %d", st, &pid) == 2;
    fclose(f);
#ifdef NBT_AAD4_HOST_TEST
    return ok && pid > 0;
#else
    return ok && pid > 0 && (kill(pid, 0) == 0 || errno == EPERM);
#endif
}

bool haveScript() { return haveProg("aa.sh") && haveProg("nbt-aad-id4") && (!kCarplay || haveProg("nbt-carplay")); }

bool changing() { return access(NBT_AAD4_RUN_FILES ".lock", F_OK) == 0; }   // aa.sh is at work

// This entry's side runs: switched on, nbt-aad is there, and for CarPlay its own program too.
bool serviceAlive() {
    if (access(kOnFile, F_OK) != 0 || !daemonAlive()) return false;
    if (!kCarplay) return true;
    FILE* f = fopen(NBT_AAD4_RUN_FILES "-cp.pid", "r");
    int pid = 0;
    if (!f) return false;
    const bool ok = fscanf(f, "%d", &pid) == 1 && pid > 0;
    fclose(f);
#ifdef NBT_AAD4_HOST_TEST
    return ok;
#else
    return ok && (kill(pid, 0) == 0 || errno == EPERM);
#endif
}

enum RunKind { kRunNone, kRunStart, kRunStop, kRunReboot };
RunKind g_run = kRunNone;   // what aa.sh was last asked to do
uint32_t g_runMs = 0;
const char* g_runArgs = "";   // ... in its words

// aa.sh <args> from this app's folder, not waited for (it takes up to ~90 s).
bool runScript(const char* args, RunKind kind) {
    if (!haveProg("aa.sh") || (kind != kRunReboot && !haveScript())) {
        alog("%s: the programs are not in %s%s (menu.sh install-aa, install-carplay)", args, dir(), kProgDir);
        return false;
    }
    g_run = kind;
    g_runArgs = args;
    g_runMs = (nowMs() - 1) | 1u;   // not 0, and never ahead of the clock
#ifdef NBT_AAD4_HOST_TEST
    nbtAad4TestRun(args);
    alog("run: aa.sh %s", args);
    return true;
#else
    char script[200], a1[24] = "", a2[24] = "";
    progPath(script, sizeof script, "aa.sh");
    sscanf(args, "%23s %23s", a1, a2);
    char* argv[] = { const_cast<char*>("/bin/sh"), script, a1, a2[0] ? a2 : NULL, NULL };
    const int in = open("/dev/null", O_RDONLY);
    const int out = open(kRunLog, O_WRONLY | O_CREAT | O_APPEND, 0644);
    int fdmap[3] = { in, out >= 0 ? out : in, out >= 0 ? out : in };
    struct inheritance inh;
    memset(&inh, 0, sizeof inh);
    inh.flags = SPAWN_SETGROUP | SPAWN_SETSIGDEF;
    inh.pgroup = SPAWN_NEWPGROUP;   // not in iDrive's process group
    sigfillset(&inh.sigdefault);
    const pid_t pid = spawn("/bin/sh", 3, fdmap, &inh, argv, environ);
    if (in >= 0) close(in);
    if (out >= 0) close(out);
    alog("run: aa.sh %s -> pid %d%s", args, (int)pid, pid < 0 ? " (spawn failed)" : "");
    return pid >= 0;
#endif
}

// aa.sh is still at work on that. It takes its lock within a second and holds it to the end; "Start with the car" waits before that,
// with a file of its own.
bool atWork() {
    if (!g_runMs) return false;
    const uint32_t ms = nowMs() - g_runMs;
    return ms < 1500 || (ms < 100000 && (changing() || (strstr(g_runArgs, "later") && access(kLaterFile, F_OK) == 0)));
}

char g_note[64] = "";        // a passing message on the status line (the reboot row's answers)
uint32_t g_noteUntilMs = 0;
void note(const char* text, unsigned ms) {
    snprintf(g_note, sizeof g_note, "%s", text);
    g_noteUntilMs = (nowMs() + ms) | 1u;
}

// What it runs for (the Connection row may already say something else for the next start): "usb" the cable, "stick" the USB
// Wi-Fi adapter.
bool runsFor(const char* word) {
    char w[8] = "";
    FILE* f = fopen(kOnFile, "r");
    if (f) { if (fscanf(f, "%7s", w) != 1) w[0] = 0; fclose(f); }
    return !strcmp(w, word);
}
bool runsWired() { return runsFor("usb"); }
bool adapterMissing() { return runsFor("stick") && access(NBT_AAD4_STICK_FILE, F_OK) != 0; }

// "Start with the car" was left out in this start of the head unit (aa.sh's restart guard): until the next press of Open.
bool startGuardBlocked() {
    char w[12] = "";
    FILE* f = exists("autostart") ? fopen(NBT_AAD4_RUN_FILES ".guard", "r") : NULL;
    if (f) { if (fscanf(f, "%11s", w) != 1) w[0] = 0; fclose(f); }
    return !strcmp(w, "blocked");
}

// What the connection is doing: "<ms> <text>", written while it moves on. Nothing once it stands still for 60 s: the page's
// own words are truer then.
bool stepText(char* out, size_t cap) {
    char b[96] = "";
    FILE* f = fopen(NBT_AAD4_STEP_FILE, "r");
    if (!f) return false;
    if (!fgets(b, sizeof b, f)) b[0] = 0;
    fclose(f);
    char* text = NULL;
    const uint32_t at = (uint32_t)strtoul(b, &text, 10);
    if (text == b || *text != ' ' || (uint32_t)(nowMs() - at) > 60000u) return false;
    ++text;
    text[strcspn(text, "\r\n")] = 0;
    if (!textId(text)) return false;   // also an empty one
    snprintf(out, cap, "%s", text);
    return true;
}

// A row's or the status line's text, by its English words: iDrive shows it in the driver's language (menu_texts.py).
struct MenuText { unsigned id; const char* en; };
const MenuText kTexts[] = {
#include "menu_texts.h"
};
unsigned textId(const char* en) {
    for (size_t i = 0; i < sizeof kTexts / sizeof kTexts[0]; ++i)
        if (!strcmp(kTexts[i].en, en)) return kTexts[i].id;
    return 0;
}
void setText(unsigned model, const char* en) {
    const unsigned id = textId(en);
    if (!id) alog("no text number for '%s'", en);
    else if (g_app) g_app->updateModel(model, bmw::TextID(id));
}

// The script looks at the gear and at a running update once more right before the restart, which may be a minute after the press.
const char kWhy[] = NBT_AAD4_RUN_FILES ".no-reboot";
void rebootRefused() {
    if (g_run != kRunReboot) return;
    char w[16] = "";
    FILE* f = fopen(kWhy, "r");
    if (!f) return;
    if (fscanf(f, "%15s", w) != 1) w[0] = 0;
    fclose(f);
    if (!w[0]) return;   // being written
    unlink(kWhy);
    g_run = kRunNone;
    note(!strcmp(w, "gear") ? "No reboot: put the car in P first" : "No reboot now: try again later", 15000);
    alog("reboot: aa.sh refused: %s", w);
}

bool stillStarting();
void refreshStatus(bool force) {
    rebootRefused();
    static char last[64] = "";
    char now[64];
    if (g_noteUntilMs && (int32_t)(nowMs() - g_noteUntilMs) < 0) snprintf(now, sizeof now, "%s", g_note);
    else {
    g_noteUntilMs = 0;
    const DaemonState d = readDaemonState();
    const bool alive = serviceAlive() || (d.connected && d.mine);   // never "off" with its phone connected
    if (g_run == kRunStop && atWork()) snprintf(now, sizeof now, "Stopping...");
    else if (alive && d.connected && !d.mine) snprintf(now, sizeof now, "Waiting: {other} is in use");
    else if (stillStarting() && strstr(g_runArgs, "restart")) { if (!stepText(now, sizeof now)) snprintf(now, sizeof now, "Starting..."); }
    else if (alive && !(kCarplay && d.connected) && access(NBT_AAD4_TRUST_FILE, F_OK) != 0 && stepText(now, sizeof now)) {}
    else if (alive && !d.connected && adapterMissing()) snprintf(now, sizeof now, "Waiting for the Wi-Fi adapter");
    else if (alive && kCarplay) snprintf(now, sizeof now, "%s", d.connected ? "iPhone connected" :
                 !runsWired() ? "Waiting for the iPhone" :
                 access(NBT_AAD4_TRUST_FILE, F_OK) == 0 ? "Tap Trust on the iPhone" : "Plug in the iPhone");
    else if (alive) {
        FILE* f = fopen(NBT_AAD4_STATE_FILE, "r");
        char st[16] = "";
        if (f) { if (fscanf(f, "%15s", st) != 1) st[0] = 0; fclose(f); }
        snprintf(now, sizeof now, "%s", d.connected ? "Phone connected" :
                 !strcmp(st, "connecting") ? "The phone is connecting..." :
                 runsWired() ? "Plug in the phone" : "Waiting for the phone");
    } else if (g_run == kRunStart && atWork()) snprintf(now, sizeof now, "Starting...");
    else if (!haveScript()) snprintf(now, sizeof now, "Not installed in this folder");
    else if (startGuardBlocked()) snprintf(now, sizeof now, "Not started: 3 quick restarts in a row");
    else snprintf(now, sizeof now, "{app} is off");
    }
    if (!force && !strcmp(now, last)) return;
    snprintf(last, sizeof last, "%s", now);
    setText(kStatusModel, now);
}

void showAutostart() {
    if (g_app) g_app->updateModel(kAutostartModel, exists("autostart"));
}

void openAsked() {
    // when, in ms since the start: the car may set its clock meanwhile
    char t[16];
    const int n = snprintf(t, sizeof t, "%u\n", (unsigned)nowMs());
    const int fd = open(NBT_AAD4_OPEN_FILE, O_WRONLY | O_CREAT | O_TRUNC, 0644);
    if (fd < 0) return;
    if (write(fd, t, n) != n) alog("open: not written");
    close(fd);
}

bool onOpen(void*, const bmw::Parcel&) {
    if (underAndroidAuto("open")) return true;
    if (!serviceAlive()) {
        const bool starting = g_run == kRunStart && atWork();
        alog("open: %s is not running: %s", kAppName, starting ? "already starting" : "starting it");
        if (!starting) runScript(kCmdStart, kRunStart);
        openAsked();
        refreshStatus(true);
        return true;
    }
    const DaemonState d = readDaemonState();
    if (d.connected && !d.mine) {
        note("{other} is in use: stop it first", 10000);
        refreshStatus(true);
        return true;
    }
    if (!d.connected) openAsked();
    const bool ok = sendToDaemon("show");
    alog("open: 'show' to nbt-aad %s (%s)", ok ? "sent" : "NOT sent", d.connected ? "connected" : "no phone yet");
    if (d.connected) { hold("open selected"); g_entryMs = nowMs() | 1u; }   // no phone: iDrive stays, nothing to show yet
    return true;
}

// A start or restart that the driver asked for here is still at work ("later" is the start with the car).
bool stillStarting() { return g_run == kRunStart && !strstr(g_runArgs, "later") && atWork(); }

bool onRestart(void*, const bmw::Parcel&) {
    if (underAndroidAuto("restart")) return true;
    // Every press used to start one more aa.sh: 26 in 54 s, one after the other, and the head unit stood still (MINI, 2026-12-30)
    if (stillStarting()) {
        alog("restart: still at work, not started again");
        refreshStatus(true);
        return true;
    }
    alog("restart selected");
    runScript(kCmdRestart, kRunStart);
    refreshStatus(true);
    return true;
}

bool onStop(void*, const bmw::Parcel&) {
    if (underAndroidAuto("stop")) return true;
    alog("stop selected");
    const DaemonState d = readDaemonState();
    if (access(kOnFile, F_OK) == 0 || (d.connected && d.mine) || g_run == kRunStart) runScript(kCmdStop, kRunStop);
    refreshStatus(true);
    return true;
}

// The Cluster row: Off -> Automatic -> 6WA -> 6WB -> Off, kept as <plugin dir>/cluster.type (first word; no file = off) as in the NBT
// project. nbt-aad's cluster process (id4_cluster.cpp) reads it every 2 s. Off: nothing is sent to the cluster.
const char* clusterType() {
    char p[200], w[16] = "";
    progPath(p, sizeof p, "cluster.type");   // one for both entries
    FILE* f = fopen(p, "r");
    if (f) { if (fscanf(f, "%15s", w) != 1) w[0] = 0; fclose(f); }
    return !strcmp(w, "auto") ? "auto" : !strcmp(w, "6wa") ? "6wa" : !strcmp(w, "6wb") ? "6wb" : "";
}
void putWord(const char* p, const char* word) {   // "": the file goes
    if (!*word) { unlink(p); return; }
    FILE* f = fopen(p, "w");
    if (!f) return;
    const bool written = fprintf(f, "%s\n", word) > 0;
    if (fclose(f) != 0 || !written) { unlink(p); alog("%s: not written, taken away", p); }   // a full disk: an empty file would count as chosen
}
void showCluster() {
    const char* t = clusterType();
    setText(kClusterModel, !*t ? "Directions in cluster: Off" :
                                  *t == 'a' ? "Directions in cluster: Automatic" : t[2] == 'a' ? "Directions in cluster: 6WA" : "Directions in cluster: 6WB");
}
bool onCluster(void*, const bmw::Parcel&) {
    if (underAndroidAuto("cluster")) return true;
    const char* t = clusterType();
    const char* next = !*t ? "auto" : *t == 'a' ? "6wa" : t[2] == 'a' ? "6wb" : "";
    char p[200];
    progPath(p, sizeof p, "cluster.type");
    putWord(p, next);
    alog("cluster: %s", *clusterType() ? clusterType() : "off");
    showCluster();
    return true;
}
void showKeys() {
    setText(kKeysModel, keysToPhone() && !keysImpossible() ? "MENU, MEDIA, TEL, NAV: Phone" : "MENU, MEDIA, TEL, NAV: iDrive");
}
bool onKeys(void*, const bmw::Parcel&) {
    if (underAndroidAuto("keys")) return true;
    char p[200];
    progPath(p, sizeof p, "keys-idrive");
    if (keysImpossible()) unlink(p);   // the row says iDrive: a press asks for the phone
    else if (!keysToPhone()) unlink(p);
    else { const int fd = open(p, O_WRONLY | O_CREAT | O_TRUNC, 0644); if (fd >= 0) close(fd); }
    alog("keys: %s", keysToPhone() ? "the phone's" : "iDrive's");
    if (keysImpossible()) note("Not possible with this iDrive software", 10000);
    showKeys();
    refreshStatus(true);
    return true;
}
// ---- the Settings page ----
// One choice for both entries, as files in <NbtAad4's dir>: speed-limit.off (id4_cluster.cpp reads it all the time),
// driver.right, car.brand (mini, rr; none: BMW), picture.size (smallest, small, medium, large; none: normal) and mini-screen.on
// (40 px black left and right, for a MINI's round frame). aa.sh and nbt-carplay read those four when they start: each phone's own Restart brings them. Since 1.5 also, taken at once: day.night
// (day, night; none: by the car's lights, nightTick()), phone.front (start, never; none: always; phone_front.hpp) and
// voice-button.car (a held voice button is not sent to the phone; main.cpp). Since 1.7 cluster.noeta, as the NBT's: no arrival
// time and distance in the on-board computer (id4_cluster.cpp looks every 2 s). volume-bar.off: our bar is not drawn over the
// phone's picture; nbt-aad (main.cpp) looks at each turn of the volume knob. menu-twice.off (1.8): MENU opens iDrive's menu at
// once; nbt-aad looks at each press, the key hold each second. waze-names.off: no street name off Waze's card (screen_nav.cpp
// looks each second). car-position.off: the phone gets no position and speed from the car (aa.sh, at each phone's own Restart).
// start.early: "Start with the car" over the car's hotspot begins as soon as the car is ready (aa.sh, car_wait, at the next start).
// touchpad.on: swipes on the controller's touchpad are the knob for the phone (car/touch_pad.hpp; nbt-aad looks each second).
bool progHas(const char* name) { char p[200]; progPath(p, sizeof p, name); return access(p, F_OK) == 0; }
void progWord(const char* name, char* w, size_t n) {
    char p[200];
    progPath(p, sizeof p, name);
    FILE* f = fopen(p, "r");
    w[0] = 0;
    if (f) { if (!fgets(w, (int)n, f)) w[0] = 0; fclose(f); }
    w[strcspn(w, "\r\n ")] = 0;
}
void progPut(const char* name, const char* word) {   // "": the file goes
    char p[200];
    progPath(p, sizeof p, name);
    putWord(p, word);
}
void showSettings() {
    if (!g_app) return;
    char w[16];
    setText(kLimitModel, progHas("speed-limit.off") ? "Speed limit in cluster: Off" : "Speed limit in cluster: On");
    setText(kSideModel, progHas("driver.right") ? "Driver's side: Right" : "Driver's side: Left");
    progWord("car.brand", w, sizeof w);
    setText(kBrandModel, !strcmp(w, "mini") ? "Car brand: MINI" : !strcmp(w, "rr") ? "Car brand: Rolls-Royce" : "Car brand: BMW");
    progWord("picture.size", w, sizeof w);
    if (!kCarplay) setText(kSizeModel, !strcmp(w, "smallest") ? "Picture size: Smallest" : !strcmp(w, "small") ? "Picture size: Small" :
                                      !strcmp(w, "medium") ? "Picture size: Medium" : !strcmp(w, "large") ? "Picture size: Large" : "Picture size: Normal");
    progWord("day.night", w, sizeof w);
    setText(kNightModel, !strcmp(w, "day") ? "Day / night: Day" : !strcmp(w, "night") ? "Day / night: Night" : "Day / night: Automatic");
    progWord("phone.front", w, sizeof w);
    setText(kFrontModel, !strcmp(w, "start") ? "Phone to front: At start" : !strcmp(w, "never") ? "Phone to front: Never" : "Phone to front: Always");
    setText(kVoiceModel, progHas("voice-button.car") ? "Voice button held: Car" : "Voice button held: Phone");
    setText(kEtaModel, progHas("cluster.noeta") ? "Arrival time: Off" : "Arrival time: On");
    setText(kSongModel, progHas("song-info.on") ? "Song in cluster: On" : "Song in cluster: Off");
    setText(kCallsModel, progHas("carplay-calls.on") ? "CarPlay calls in car: On" : "CarPlay calls in car: Off");
    setText(kMiniModel, progHas("mini-screen.on") ? "MINI screen: On" : "MINI screen: Off");
    setText(kBarModel, progHas("volume-bar.off") ? "Volume bar: Off" : "Volume bar: On");
    setText(kTwiceModel, menuTwice() ? "MENU double press: On" : "MENU double press: Off");
    setText(kCarPosModel, progHas("car-position.off") ? "Car position and speed: Off" : "Car position and speed: On");
    setText(kWazeModel, progHas("waze-names.off") ? "Waze street names: Off" : "Waze street names: On");
    setText(kEarlyModel, progHas("start.early") ? "Faster start (test): On" : "Faster start (test): Off");
    setText(kPadModel, progHas("touchpad.on") ? "Touchpad (test): On" : "Touchpad (test): Off");
}
bool onSettings(void*, const bmw::Parcel&) {
    if (!underAndroidAuto("settings")) g_settingsAsked = true;
    return true;
}
bool setTo(const char* file, const char* word) {
    progPut(file, word);
    alog("settings: %s %s", file, *word ? word : "away");
    showSettings();
    return true;
}
bool onLimit(void*, const bmw::Parcel&) { return underAndroidAuto("speed limit") || setTo("speed-limit.off", progHas("speed-limit.off") ? "" : "off"); }
bool onSide(void*, const bmw::Parcel&) { return underAndroidAuto("driver's side") || setTo("driver.right", progHas("driver.right") ? "" : "right"); }
bool onBrand(void*, const bmw::Parcel&) {
    if (underAndroidAuto("car brand")) return true;
    char w[16];
    progWord("car.brand", w, sizeof w);
    return setTo("car.brand", !strcmp(w, "mini") ? "rr" : !strcmp(w, "rr") ? "" : "mini");
}
bool onSize(void*, const bmw::Parcel&) {
    if (underAndroidAuto("picture size")) return true;
    char w[16];
    progWord("picture.size", w, sizeof w);
    // Normal -> Large -> Smallest -> Small -> Medium -> Normal
    return setTo("picture.size", !strcmp(w, "large") ? "smallest" : !strcmp(w, "smallest") ? "small" : !strcmp(w, "small") ? "medium" : !strcmp(w, "medium") ? "" : "large");
}
bool onNight(void*, const bmw::Parcel&) {
    if (underAndroidAuto("day / night")) return true;
    char w[16];
    progWord("day.night", w, sizeof w);
    setTo("day.night", !strcmp(w, "day") ? "night" : !strcmp(w, "night") ? "" : "day");
    nightTick();
    return true;
}
bool onFront(void*, const bmw::Parcel&) {
    if (underAndroidAuto("phone to front")) return true;
    char w[16];
    progWord("phone.front", w, sizeof w);
    return setTo("phone.front", !strcmp(w, "start") ? "never" : !strcmp(w, "never") ? "" : "start");
}
bool onVoice(void*, const bmw::Parcel&) { return underAndroidAuto("voice button") || setTo("voice-button.car", progHas("voice-button.car") ? "" : "car"); }
bool onEta(void*, const bmw::Parcel&) { return underAndroidAuto("arrival time") || setTo("cluster.noeta", progHas("cluster.noeta") ? "" : "off"); }
bool onSong(void*, const bmw::Parcel&) { return underAndroidAuto("song in cluster") || setTo("song-info.on", progHas("song-info.on") ? "" : "on"); }
// The iPhone's recent calls and its call in the cluster, the iPhone shown as connected (src/car/car_calls.hpp); CarPlay's next Restart
bool onCalls(void*, const bmw::Parcel&) { return underAndroidAuto("carplay calls") || setTo("carplay-calls.on", progHas("carplay-calls.on") ? "" : "on"); }
bool onMini(void*, const bmw::Parcel&) { return underAndroidAuto("MINI screen") || setTo("mini-screen.on", progHas("mini-screen.on") ? "" : "on"); }
bool onBar(void*, const bmw::Parcel&) { return underAndroidAuto("volume bar") || setTo("volume-bar.off", progHas("volume-bar.off") ? "" : "off"); }
bool onCarPos(void*, const bmw::Parcel&) { return underAndroidAuto("car position") || setTo("car-position.off", progHas("car-position.off") ? "" : "off"); }
bool onWaze(void*, const bmw::Parcel&) { return underAndroidAuto("Waze names") || setTo("waze-names.off", progHas("waze-names.off") ? "" : "off"); }
bool onEarly(void*, const bmw::Parcel&) { return underAndroidAuto("faster start") || setTo("start.early", progHas("start.early") ? "" : "on"); }
bool onPad(void*, const bmw::Parcel&) { return underAndroidAuto("touchpad") || setTo("touchpad.on", progHas("touchpad.on") ? "" : "on"); }
bool onTwice(void*, const bmw::Parcel&) {
    if (underAndroidAuto("MENU double press")) return true;
    setTo("menu-twice.off", menuTwice() ? "off" : "");
    keysTick(true);
    return true;
}
// Connection: Wireless (Bluetooth + the car's hotspot), Wired (USB cable) or Wi-Fi adapter (Bluetooth + a USB Wi-Fi stick, for
// cars without a Wi-Fi antenna; only with its program installed). Taken by aa.sh at the next start.
enum { kWireless, kWired, kAdapter };
int connection() {
    char p[160], w[16] = "";
    path(p, sizeof p, "connection");
    FILE* f = fopen(p, "r");
    if (f) { if (fscanf(f, "%15s", w) != 1) w[0] = 0; fclose(f); }
    return !strcmp(w, "wired") ? kWired : !strcmp(w, "stick") ? kAdapter : kWireless;
}
void showConnection() {
    setText(kConnectionModel, connection() == kWired ? "Connection: Wired (USB)" :
            connection() == kAdapter ? "Connection: Wi-Fi adapter (USB)" : "Connection: Wireless");
}
// Sound and calls (CarPlay): over CarPlay itself, or over the car's Bluetooth as with Android Auto (the file sound-bluetooth;
// aa.sh reads it at the next start). The same by cable since 1.7.
void showSound() {
    if (g_app && kCarplay) setText(kSoundModel,
        exists("sound-bluetooth") ? "Sound and calls: Bluetooth" : "Sound and calls: CarPlay");
}
bool onSound(void*, const bmw::Parcel&) {
    if (underAndroidAuto("sound")) return true;
    char p[160];
    path(p, sizeof p, "sound-bluetooth");
    putWord(p, exists("sound-bluetooth") ? "" : "bluetooth");
    alog("sound and calls: %s", exists("sound-bluetooth") ? "Bluetooth" : "CarPlay");
    if (serviceAlive()) note("Press Restart {app} to switch", 10000);
    showSound();
    refreshStatus(true);
    return true;
}
bool onConnection(void*, const bmw::Parcel&) {
    if (underAndroidAuto("connection")) return true;
    char p[160];
    path(p, sizeof p, "connection");
    const int was = connection();
    const char* word = was == kWireless ? "wired" : was == kWired && progHas("nbt-wifi") ? "stick" : "";
    putWord(p, word);
    alog("connection: %s", connection() == kWired ? "wired" : connection() == kAdapter ? "USB Wi-Fi adapter" : "wireless");
    showConnection();
    if (serviceAlive()) note("Press Restart {app} to switch", 10000);
    refreshStatus(true);
    return true;
}
bool onAutostart(void*, const bmw::Parcel&) {
    if (underAndroidAuto("start with the car")) { showAutostart(); return true; }   // the box back as it was
    char p[160];
    path(p, sizeof p, "autostart");
    putWord(p, exists("autostart") ? "" : "nbt-aad");
    alog("start with the car: %s", exists("autostart") ? "on" : "off");
    showAutostart();
    return true;
}

// ---- reboot row ----
int g_gear = -1;              // CDS driving.gear, the last one that says something (-1: nothing heard yet)
long g_rebootArmedS = 0;      // when the first press was, monotonic: the car sets the wall clock

bool onGearChanged(void*, const bmw::BasicString<unsigned short>& value) {
    char text[160];
    int gear = pdcValue(value, text, sizeof text);   // {"gear":<n>}: the first number
    if (strchr(text, '-')) gear = -1;                // -1 is none, and not 1, which is neutral
    static int s_said = -1;
    if (gear == s_said) return true;
    s_said = gear;
    alog("CDS driving.gear = '%s' -> %d", text, gear);
    static nbt::car::ManualGear s_manual;
    // The first P after the engine start often reaches only one of the two entries (logs of two cars): a file for both
    if (nbt::car::ManualGear::automatic(gear)) {
        const int mark = open(NBT_AAD4_AUTOMATIC_FILE, O_WRONLY | O_CREAT, 0644);
        if (mark >= 0) close(mark);
    }
    // A manual gearbox out of reverse: nbt-aad has to hear it, and R is over for the reboot row
    const bool out = s_manual.out(gear) && access(NBT_AAD4_AUTOMATIC_FILE, F_OK) != 0;
    if (gear <= 0 && !out) return true;       // says nothing: the one before stays, for the reboot row too
    if (gear <= nbt::idrivereboot::kGearDriveLast) g_gear = out ? -1 : gear;
    // The car tells nbt-aad a gear only when the selector moves; iDrive says it at once. For a car in reverse already
    // when nbt-aad starts: the camera. The same length each time, as both entries write it: written over, never empty
    char msg[32];
    const int n = snprintf(msg, sizeof msg, "gear %-3d\n", gear);
    const int fd = open(NBT_AAD4_GEAR_FILE, O_WRONLY | O_CREAT, 0644);
    if (fd >= 0) { (void)!write(fd, msg, (size_t)n); close(fd); }
    sendToDaemon(msg);
    return true;
}

bool onAbout(void*, const bmw::Parcel&) {
    if (underAndroidAuto("about")) return true;
    g_aboutAsked = true;
    return true;
}

bool onReboot(void*, const bmw::Parcel&) {
    if (underAndroidAuto("reboot")) return true;
    nbt::idrivereboot::Press p;
    p.armed = g_rebootArmedS != 0;
    p.armedAtS = g_rebootArmedS;
    p.nowS = (long)(nowMs() / 1000u) + 1;
    p.gear = g_gear;
    p.updateActive = false;   // aa.sh checks for a running software update itself
    p.busy = g_run == kRunReboot && g_runMs && nowMs() - g_runMs < 120000u;
    switch (nbt::idrivereboot::decide(p)) {
    case nbt::idrivereboot::kArm:
        g_rebootArmedS = p.nowS;
        note("Press Reboot again to restart the head unit", 10000);
        alog("reboot: armed (gear %d)", g_gear);
        break;
    case nbt::idrivereboot::kExecute:
        g_rebootArmedS = 0;
        unlink(kWhy);   // an old answer, from the installer's restart or the other entry's, is not for this press
        if (runScript("reboot", kRunReboot)) note("Restarting the head unit...", 120000);
        else note("Not installed in this folder", 10000);
        alog("reboot: confirmed (gear %d)", g_gear);
        break;
    case nbt::idrivereboot::kRefuseMoving:
        g_rebootArmedS = 0;
        note("No reboot: put the car in P first", 10000);
        alog("reboot: refused, gear %d", g_gear);
        break;
    default:
        note("Restarting the head unit...", 10000);
        alog("reboot: already under way");
        break;
    }
    refreshStatus(true);
    return true;
}

void addFocus(void* self, unsigned state, bool (*fn)(void*, const bmw::Parcel&)) {
    bmw::ActionDelegate d;
    d.object = self;
    d.stub = fn;
    static_cast<bmw::PluginApp*>(self)->addHandler(state, kHandlerFocus, d);
}

void addAction(void* self, unsigned id, bool (*fn)(void*, const bmw::Parcel&)) {
    bmw::ActionDelegate d;
    d.object = self;
    d.stub = fn;
    static_cast<bmw::PluginApp*>(self)->addHandler(id, d);
}

bool appOnInit(void* self) {
    addAction(self, kActOpen, &onOpen);
    addAction(self, kActRestart, &onRestart);
    addAction(self, kActStop, &onStop);
    addAction(self, kActAutostart, &onAutostart);
    addAction(self, kActAbout, &onAbout);
    addAction(self, kActReboot, &onReboot);
    addAction(self, kActCluster, &onCluster);
    addAction(self, kActConnection, &onConnection);
    if (kCarplay) addAction(self, kActSound, &onSound);
    addAction(self, kActKeys, &onKeys);
    addAction(self, kActSettings, &onSettings);
    addAction(self, kActLimit, &onLimit);
    addAction(self, kActSide, &onSide);
    addAction(self, kActBrand, &onBrand);
    if (!kCarplay) addAction(self, kActSize, &onSize);
    addAction(self, kActNight, &onNight);
    addAction(self, kActFront, &onFront);
    addAction(self, kActVoice, &onVoice);
    addAction(self, kActEta, &onEta);
    addAction(self, kActSong, &onSong);
    addAction(self, kActCalls, &onCalls);
    addAction(self, kActMini, &onMini);
    addAction(self, kActBar, &onBar);
    addAction(self, kActTwice, &onTwice);
    addAction(self, kActCarPos, &onCarPos);
    addAction(self, kActWaze, &onWaze);
    addAction(self, kActEarly, &onEarly);
    addAction(self, kActPad, &onPad);
    g_child = exists("hold-child");
    g_onPage = g_onChild = false;
    addFocus(self, kPageState, &onPageFocus);
    addFocus(self, kChildState, &onChildFocus);
    addFocus(self, kSettingsState, &onSettingsFocus);
    const bool ok = reinterpret_cast<OnInitFn>(g_base[2 + kSlotOnInit])(self);
    unlink(NBT_AAD4_KEYS_FILE);   // left behind by an iDrive that went down
    dropFile("loading2");   // iDrive got this far with the app: the guard is not needed any more
    dropFile("loading");
    startPolling(static_cast<bmw::PluginApp*>(self));
    watchPdc(static_cast<bmw::PluginApp*>(self));
    {   // for the reboot row and the reversing camera
        bmw::BasicString<char> prop("driving.gear");
        bmw::CdsDelegate d;
        d.object = self;
        d.stub = &onGearChanged;
        static_cast<bmw::PluginApp*>(self)->cdsAddPropertyChangedEventHandler(prop, 1, d);
    }
    watchCds(static_cast<bmw::PluginApp*>(self), "controls.headlights", 2, &onHeadlights);
    watchCds(static_cast<bmw::PluginApp*>(self), "controls.lights", 3, &onLights);
    watchCds(static_cast<bmw::PluginApp*>(self), "navigation.guidanceStatus", 4, &onGuidance);
    alog("onInit: handlers registered (park: %s), polling %s, watching %s, base onInit -> %d",
         g_child ? "empty sub-page 15, hold-child is there" : "page 10", NBT_AAD4_STATE_FILE, kPdcProperty, ok ? 1 : 0);
    refreshStatus(true);
    showAutostart();
    showConnection();
    showSound();
    showCluster();
    showKeys();
    showSettings();
    if (exists("autostart") && !serviceAlive()) {
        alog("start with the car is on: %s in 20 s", kAppName);
        runScript(kCmdLater, kRunStart);
    }
    return ok;
}

void appOnError(void* self, unsigned code, const void* text) {
    // text is a bmw::BasicString<char>: its one member is the char pointer. Logged when it changes, else counted
    // (the screen hold's events gave one every 200 ms on the car, 2026-12-15).
    static char last[120] = "";
    static unsigned lastCode = 0, repeats = 0;
    const char* t = text ? *reinterpret_cast<const char* const*>(text) : NULL;
    char now[120];
    snprintf(now, sizeof now, "%s", t ? t : "");
    if (code == 2 && !g_child && g_holdMs && (int32_t)(nowMs() - g_holdMs) < 500) parkRefused();
    if (code == lastCode && !strcmp(now, last)) {
        if (++repeats % 100 == 0) alog("onError %u '%s' (%u times)", code, now, repeats + 1);
    } else {
        if (repeats) alog("onError %u '%s' repeated %u times", lastCode, last, repeats);
        alog("onError %u '%s' (last iDrive event %u ms ago)", code, now, g_holdMs ? (unsigned)(nowMs() - g_holdMs) : 0u);
        snprintf(last, sizeof last, "%s", now);
        lastCode = code;
        repeats = 0;
    }
    reinterpret_cast<OnErrorFn>(g_base[2 + kSlotOnError])(self, code, text);
}

void appOnFinalize(void* self) {
    alog("onFinalize");
    reinterpret_cast<OnFinalizeFn>(g_base[2 + kSlotOnFinalize])(self);
}

bool slotIs(void** vt, int slot, const char* name) {
    void* f = ::sym(name);
    return f && vt[slot] == f;
}

bmw::IPluginApp* createApp(bmw::IDispatcher& dispatcher, const char* name, const bmw::Bundle& params,
                           const bmw::Bundle& config) {
    alog("create(%s), HMI pid %d, from %s", name ? name : "(null)", (int)getpid(), dir());
    if (g_app) { alog("already created"); return NULL; }   // first: its own guard file is still there until onInit
    if (exists("off")) { alog("off: not created"); return NULL; }
    if (exists("crashed")) { alog("crashed: off until that file is deleted"); return NULL; }
    if (exists("loading")) {
        if (exists("loading2")) {
            char p[160], q[160];
            path(p, sizeof p, "loading");
            path(q, sizeof q, "crashed");
            rename(p, q);
            dropFile("loading2");
            alog("iDrive went down after the last two loads: off until %s is deleted", q);
            return NULL;
        }
        // Once can be a power cut. What cannot be counted is not tried again.
        if (!putFile("loading2")) { alog("iDrive went down after the last load, and that cannot be written down: not created"); return NULL; }
        alog("iDrive or the power went after the last load: one more try");
    } else {
        dropFile("loading2");
        putFile("loading");
    }
    keyholdAtStart();
    void* mem = ::operator new(bmw::kPluginAppStorage, std::nothrow);
    if (!mem) return NULL;
    memset(mem, 0, bmw::kPluginAppStorage);
    bmw::PluginApp* app = new (mem) bmw::PluginApp(dispatcher, bmw::BasicString<char>(name ? name : NBT_ID4_NAME), params,
                                                   config);
    void** vt = *reinterpret_cast<void***>(app);
    if (!slotIs(vt, kSlotOnError, "_ZN3bmw9PluginApp7onErrorEjRKNS_11BasicStringIcEE") ||
        !slotIs(vt, kSlotOnInit, "_ZN3bmw9PluginApp6onInitEv") ||
        !slotIs(vt, kSlotOnFinalize, "_ZN3bmw9PluginApp10onFinalizeEv")) {
        alog("bmw::PluginApp's onError / onInit / onFinalize are not where this app expects them (vtable %p, another "
             "iDrive software?): not created", (void*)vt);
        reinterpret_cast<DtorFn>(vt[1])(app);   // the framework's deleting destructor
        dropFile("loading2");
        dropFile("loading");
        return NULL;
    }
    memcpy(g_base, vt - 2, sizeof g_base);
    memcpy(g_vtbl, vt - 2, sizeof g_vtbl);
    g_vtbl[2 + kSlotOnError] = reinterpret_cast<void*>(&appOnError);
    g_vtbl[2 + kSlotOnInit] = reinterpret_cast<void*>(&appOnInit);
    g_vtbl[2 + kSlotOnFinalize] = reinterpret_cast<void*>(&appOnFinalize);
    *reinterpret_cast<void***>(app) = g_vtbl + 2;
    g_app = app;
    alog("created: app %p (PluginApp vtable %p)", (void*)app, (void*)vt);
    return reinterpret_cast<bmw::IPluginApp*>(app);
}

void destroyApp(bmw::IPluginApp* app) {
    alog("destroy(%p)", (void*)app);
    keyhold::remove();   // this library may be unloaded next
    keysTick(true);
    if (g_keyholdMs) { g_keyholdMs = 0; dropFile("keyhold-try"); dropFile("keyhold-try2"); }   // an ordered end is no crash
    if (!app) return;
    if (reinterpret_cast<void*>(app) == g_app) g_app = NULL;
    reinterpret_cast<DtorFn>(g_base[2 + 1])(app);   // deleting destructor; ::operator new above, as it expects
}

}  // namespace

// What ManagedPluginApp::init looks up with dlsym. Layout as BMW's libSecurityMenu.so on iDrive 4.
extern "C" {
struct NbtPluginAppInfo4 {
    uint16_t versionMajor;
    uint16_t versionMinor;
    const char* name;
    const char* vendor;
    bmw::IPluginApp* (*create)(bmw::IDispatcher&, const char*, const bmw::Bundle&, const bmw::Bundle&);
    void (*destroy)(bmw::IPluginApp*);
};
__attribute__((visibility("default"))) NbtPluginAppInfo4 pluginAppInfo = {1, 0, NBT_ID4_NAME, "NBT-AAD", &createApp,
                                                                          &destroyApp};
}
