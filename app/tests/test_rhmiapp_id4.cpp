// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Host test of iDrive 4's menu row (rhmiapp_id4/nbt_aad4_app.cpp) against a stand-in for BMW's app framework with the
// iDrive 4 layout: bmw::PluginApp's vtable has onError, onInit and onFinalize in slots 19, 20 and 21 of 28, and its
// constructor takes no version arguments. Checks: the app is built and its vtable copied with the three hooks, iDrive's
// onInit reaches the base onInit and registers the entry, the entry sends "show" to nbt-aad's control port, the guard
// files (off, loading -> loading2 -> crashed), and that a framework with another layout gets no app.
#include <arpa/inet.h>
#include <assert.h>
#include <stdlib.h>
#include <netinet/in.h>
#include <stdio.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <unistd.h>
#include <map>
#include <string>

namespace bmw {
class IDispatcher {};
class Bundle {};
class Parcel {
public:
    bool value;
    explicit Parcel(bool v = false) : value(v) {}
    void readBool(bool& v) const { v = value; }
};
class Runnable;
class IPluginApp;
template <typename T>
class BasicString;
template <>
class BasicString<unsigned short> {   // car data text (UTF-16)
public:
    explicit BasicString(const char* s) {
        size_t n = strlen(s);
        m_data = new unsigned short[n + 1];
        for (size_t i = 0; i <= n; ++i) m_data[i] = (unsigned char)s[i];
    }
    ~BasicString() { delete[] m_data; }
    const unsigned short* raw() const { return m_data; }
    unsigned short* m_data;
};
template <typename T>
class BasicString {
public:
    BasicString(const T* s) : m_data(strdup(s)) {}
    BasicString(const BasicString& o) : m_data(strdup(o.m_data)) {}
    ~BasicString() { free(m_data); }
    const T* raw() const { return m_data; }
    T* m_data;
};
struct TextID { unsigned id; explicit TextID(unsigned i) : id(i) {} };
std::string english(unsigned id);   // what iDrive shows for a number, in English
template <typename R, typename A1, typename A2, typename A3, typename A4>
struct Delegate {
    void* object;
    R (*stub)(void* object, A1 a1);
};
typedef Delegate<bool, const Parcel&, void, void, void> ActionDelegate;
typedef Delegate<bool, const BasicString<unsigned short>&, void, void, void> CdsDelegate;
const size_t kPluginAppStorage = 0x400;
int g_baseInit = 0, g_baseFinal = 0, g_baseError = 0, g_deleted = 0;
bool g_shifted = false;   // a framework whose hooks sit one slot further
Delegate<bool, const Parcel&, void, void, void> g_handler;
unsigned g_handlerId = 0;
std::map<unsigned, Delegate<bool, const Parcel&, void, void, void> > g_handlers;
std::string g_status;           // the status line (raDataModel 44)
std::string g_connection;       // the Connection row (raDataModel 49)
std::string g_sound;            // CarPlay's Sound and calls row (raDataModel 51)
std::string g_keys;             // the keys row (raDataModel 50)
std::string g_cluster;          // the Cluster row (raDataModel 48)
std::map<unsigned, std::string> g_texts;   // every one
int g_autostartModel = -1;      // raBoolModel 45
std::map<unsigned, Delegate<bool, const Parcel&, void, void, void> > g_focusOf;
std::string g_runs;             // aa.sh calls, ';'-separated
Delegate<bool, const BasicString<unsigned short>&, void, void, void> g_gearCds;   // driving.gear
std::map<std::string, Delegate<bool, const BasicString<unsigned short>&, void, void, void> > g_lightCds;   // controls.*, navigation.guidanceStatus
Delegate<bool, const Parcel&, void, void, void> g_focus;
unsigned g_focusState = 0, g_focusKind = 0, g_event = 0, g_events = 0, g_postMs = 0;
void* g_posted = 0;
std::string g_cdsProp;
Delegate<bool, const BasicString<unsigned short>&, void, void, void> g_cds;
class PluginApp {
public:
    PluginApp(IDispatcher&, BasicString<char>, const Bundle&, const Bundle&) {}
    virtual ~PluginApp() { ++g_deleted; }
    virtual void start() {}
    virtual void stop() {}
    virtual void activate() {}
    virtual void deactivate() {}
    virtual void init() {}
    virtual void finalize() {}
    virtual void post1() {}
    virtual void post2() {}
    virtual void post3() {}
    virtual void post4() {}
    virtual void getName() {}
    virtual void getResourceFile() {}
    virtual void invokeCommand() {}
    virtual void updateModel() {}
    virtual void handleEvent() {}
    virtual void invokeDataUpdate() {}
    virtual void requestDataValue() {}
    virtual void onError(unsigned, const BasicString<char>&);   // slot 19
    virtual bool onInit();                                      // 20
    virtual void onFinalize();                                  // 21
    virtual void handleMessage() {}
    virtual void invokeCommandWithMap() {}
    virtual void updateModelWithMap() {}
    virtual void handleEventWithMap() {}
    virtual void invokeCDSUpdate() {}
    virtual void invokeVoiceStateChanged() {}
    void addHandler(unsigned id, const Delegate<bool, const Parcel&, void, void, void>& d) {
        g_handlerId = id;
        g_handler = d;
        g_handlers[id] = d;
    }
    void addHandler(unsigned id, unsigned kind, const Delegate<bool, const Parcel&, void, void, void>& d) {
        g_focusState = id;
        g_focusOf[id] = d;
        g_focusKind = kind;
        g_focus = d;
    }
    void triggerEvent(unsigned id) { g_event = id; ++g_events; }
    void updateModel(unsigned id, const TextID& n) {
        const std::string t = english(n.id);
        g_texts[id] = t;
        if (id == 44) g_status = t;
        if (id == 48) g_cluster = t;
        if (id == 49) g_connection = t;
        if (id == 50) g_keys = t;
        if (id == 51) g_sound = t;
    }
    void updateModel(unsigned id, bool v) { if (id == 45) g_autostartModel = v ? 1 : 0; }
    void cdsAddPropertyChangedEventHandler(BasicString<char>& prop, unsigned,
                                           const Delegate<bool, const BasicString<unsigned short>&, void, void, void>& d) {
        if (!strcmp(prop.m_data, "driving.gear")) { g_gearCds = d; return; }
        if (!strncmp(prop.m_data, "controls.", 9) || !strcmp(prop.m_data, "navigation.guidanceStatus")) { g_lightCds[prop.m_data] = d; return; }
        g_cdsProp = prop.m_data;
        g_cds = d;
    }
    void post(Runnable* r, unsigned ms) { g_posted = r; g_postMs = ms; }
    unsigned char pad[0x130];
};
void PluginApp::onError(unsigned, const BasicString<char>&) { ++g_baseError; }
bool PluginApp::onInit() { ++g_baseInit; return true; }
void PluginApp::onFinalize() { ++g_baseFinal; }
}  // namespace bmw

// The app looks its three base functions up by name, as on the car (dlsym there).
#define NBT_AAD4_HOST_TEST 1
static unsigned g_synced = 0;   // guard files that were put on the disk at once
#define fsync(fd) (++g_synced, (fd) < 0 ? -1 : 0)
#define NBT_AAD4_HANGS_MS 700
#define NBT_AAD4_RUN_FILES "/tmp/test_rhmiapp_id4.run"
#define NBT_AAD4_CMD_FILE "/tmp/test_rhmiapp_id4.cmd"
#define NBT_AAD4_TRUST_FILE "/tmp/test_rhmiapp_id4.trust"
#define NBT_AAD4_STICK_FILE "/tmp/test_rhmiapp_id4.stick"
#define NBT_AAD4_PDC_FILE "/tmp/test_rhmiapp_id4.pdc"
#define NBT_AAD4_STATE_FILE "/tmp/test_rhmiapp_id4.state"
#define NBT_AAD4_KEYS_FILE "/tmp/test_rhmiapp_id4.keys"
#define NBT_AAD4_NAV_FILE "/tmp/test_rhmiapp_id4.nav"
#define NBT_AAD4_NIGHT_FILE "/tmp/test_rhmiapp_id4.night"
#define NBT_AAD4_GEAR_FILE "/tmp/test_rhmiapp_id4.gear"
#define NBT_AAD4_AUTOMATIC_FILE "/tmp/test_rhmiapp_id4.automatic"
#define NBT_AAD4_ROUTE_FILE "/tmp/test_rhmiapp_id4.route"
#define NBT_AAD4_PRESS_FILE "/tmp/test_rhmiapp_id4.press"
#define NBT_AAD4_OPEN_FILE "/tmp/test_rhmiapp_id4.open"
#define NBT_AAD4_STEP_FILE "/tmp/test_rhmiapp_id4.step"
#include "../rhmiapp_id4/idrive_key_hold.hpp"
static keyhold::Layout g_testLayout;                 // empty: no list of threads, the key hold does not go in
#define NBT_AAD4_KEYHOLD_LAYOUT g_testLayout
#include "../rhmiapp_id4/nbt_aad4_app.cpp"
std::string bmw::english(unsigned id) {   // as make_db.py writes them
    for (size_t i = 0; i < sizeof kTexts / sizeof kTexts[0]; ++i) {
        if (kTexts[i].id != id) continue;
        std::string t = kTexts[i].en;
        size_t at;
        while ((at = t.find("{app}")) != std::string::npos) t.replace(at, 5, kAppName);
        while ((at = t.find("{other}")) != std::string::npos) t.replace(at, 7, kOtherName);
        return t;
    }
    assert(!"a number without a text");
    return "";
}

void nbtAad4TestRun(const char* args) { bmw::g_runs += args; bmw::g_runs += ";"; }
static bool act(unsigned id) {
    bmw::Parcel p;
    return bmw::g_handlers[id].stub(bmw::g_handlers[id].object, p);
}

void* nbtAad4TestSym(const char* name) {
    static void** vt = 0;   // looked up once: the stand-in's destructor counts deletions
    if (!vt) {
        bmw::IDispatcher d;
        bmw::Bundle b;
        bmw::PluginApp probe(d, bmw::BasicString<char>("x"), b, b);
        vt = *reinterpret_cast<void***>(&probe);
    }
    const int shift = bmw::g_shifted ? 1 : 0;
    if (!strcmp(name, "_ZN3bmw9PluginApp7onErrorEjRKNS_11BasicStringIcEE")) return vt[19 + shift];
    if (!strcmp(name, "_ZN3bmw9PluginApp6onInitEv")) return vt[20 + shift];
    if (!strcmp(name, "_ZN3bmw9PluginApp10onFinalizeEv")) return vt[21 + shift];
    if (!strcmp(name, "_ZTVN3bmw8RunnableE")) { static void* rv[5] = {0, 0, 0, 0, 0}; return rv; }
    return 0;
}

static void touch(const char* name) {
    char p[200];
    snprintf(p, sizeof p, "%s/%s", dir(), name);
    FILE* f = fopen(p, "w");
    if (f) fclose(f);
}
static void state(const char* s) {
    FILE* f = fopen(NBT_AAD4_STATE_FILE, "w");
    fputs(s, f);
    fclose(f);
}
static void runPosted() {   // what iDrive's plug-in thread does with a posted Runnable: run() is vtable slot 2
    void** vt = *reinterpret_cast<void***>(bmw::g_posted);
    reinterpret_cast<void (*)(void*)>(vt[2])(bmw::g_posted);
}
static bool focus(bool f, unsigned st = 10) {
    bmw::Parcel p;
    p.value = f;
    return bmw::g_focusOf[st].stub(bmw::g_focusOf[st].object, p);
}
// what aa.sh leaves: ".aa-on" and ".cp-on" (switched on), ".lock" (at work), "-cp.pid"
static void run(const char* what, bool there, const char* word = "12") {
    const std::string p = std::string(NBT_AAD4_RUN_FILES) + what;
    if (!there) { unlink(p.c_str()); return; }
    FILE* f = fopen(p.c_str(), "w");
    fprintf(f, "%s\n", word);
    fclose(f);
}
static bool has(const char* name) { return exists(name); }
static void putText(const char* p, const char* text) { FILE* f = fopen(p, "w"); fputs(text, f); fclose(f); }
__attribute__((unused)) static std::string getText(const char* p) { char b[100] = ""; FILE* f = fopen(p, "r"); if (f) { if (!fgets(b, sizeof b, f)) b[0] = 0; fclose(f); } return b; }
__attribute__((unused)) static void step(const char* text, unsigned ago = 0) { char b[100]; snprintf(b, sizeof b, "%u %s\n", nowMs() - ago, text); putText(NBT_AAD4_STEP_FILE, b); }
static void rm(const char* name) {
    char p[200];
    snprintf(p, sizeof p, "%s/%s", dir(), name);
    unlink(p);
}

#ifndef NBT_ID4_CARPLAY
static bool wired() { return connection() == kWired; }

int main() {
    run(".aa-on", false); run(".cp-on", false); run(".lock", false); run("-cp.pid", false);
    rm("off"); rm("loading"); rm("crashed"); rm("day.night"); rm("phone.front"); rm("voice-button.car");
    unlink(NBT_AAD4_STEP_FILE); unlink(NBT_AAD4_OPEN_FILE); putText(NBT_AAD4_NIGHT_FILE, "daynight 0\n");
    bmw::IDispatcher disp;
    bmw::Bundle b;
    const int u = socket(AF_INET, SOCK_DGRAM, 0);
    struct sockaddr_in a;
    memset(&a, 0, sizeof a);
    a.sin_family = AF_INET;
    a.sin_port = htons(52790);
    a.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    assert(bind(u, (struct sockaddr*)&a, sizeof a) == 0);
    struct timeval tv = {2, 0};
    setsockopt(u, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof tv);

    // built, hooks in place, the guard set until onInit
    bmw::IPluginApp* app = pluginAppInfo.create(disp, "NbtAad4", b, b);
    assert(app && has("loading"));
    void** vt = *reinterpret_cast<void***>(app);
    assert(vt == g_vtbl + 2 && vt[19] == (void*)&appOnError && vt[20] == (void*)&appOnInit && vt[21] == (void*)&appOnFinalize);
    assert(pluginAppInfo.create(disp, "NbtAad4", b, b) == 0);   // one app only... and a second create is no crash
    // iDrive calls onInit through the vtable
    bmw::PluginApp* pa = reinterpret_cast<bmw::PluginApp*>(app);
    const bool inited = pa->onInit();
    assert(inited && bmw::g_baseInit == 1 && bmw::g_handlers.size() == 27 && bmw::g_lightCds.size() == 3 && !has("loading") && !has("crashed"));
    // park assist: sensors.PDCStatus watched; a change goes to nbt-aad and into the file nbt-aad reads at its start
    assert(bmw::g_cdsProp == "sensors.PDCStatus");
    {
        char pb[32] = {0};
        bmw::BasicString<unsigned short> on("{\"PDCStatus\":1}");
        assert(bmw::g_cds.stub(bmw::g_cds.object, on));
        assert(recv(u, pb, sizeof pb - 1, 0) == 5 && !strcmp(pb, "pdc 1"));
        FILE* pf = fopen("/tmp/test_rhmiapp_id4.pdc", "r");
        int v = -1;
        assert(pf && fscanf(pf, "pdc %d", &v) == 1 && v == 1);
        fclose(pf);
        bmw::g_cds.stub(bmw::g_cds.object, on);   // the same value again: nothing sent
        bmw::BasicString<unsigned short> off("{\"PDCStatus\":0}");
        bmw::g_cds.stub(bmw::g_cds.object, off);
        memset(pb, 0, sizeof pb);
        assert(recv(u, pb, sizeof pb - 1, 0) == 5 && !strcmp(pb, "pdc 0"));
    }
    // the gear, for a car in reverse already when nbt-aad starts: driving.gear goes the same way; a value that says nothing does not
    {
        struct G { static void is(const char* t) { bmw::BasicString<unsigned short> v(t); assert(bmw::g_gearCds.stub(bmw::g_gearCds.object, v)); }
                   static bool told(int fd, const char* want) { char b[32] = {0}; return recv(fd, b, sizeof b - 1, MSG_DONTWAIT) > 0 && !strcmp(b, want) && getText(NBT_AAD4_GEAR_FILE) == want; }
                   static bool quiet(int fd) { char b[32]; return recv(fd, b, sizeof b, MSG_DONTWAIT) < 0; } };
        unlink(NBT_AAD4_GEAR_FILE); unlink(NBT_AAD4_AUTOMATIC_FILE);
        G::is("{\"gear\":0}"); assert(G::quiet(u) && access(NBT_AAD4_GEAR_FILE, F_OK) != 0);
        G::is("{\"gear\":2}"); assert(G::told(u, "gear 2  \n"));
        G::is("{\"gear\":2}"); assert(G::quiet(u));
        assert(g_gear == 2);
        for (int i = 0; i < 2; ++i) {             // a manual gearbox: only 2 and 0. Out of reverse, for nbt-aad and for the reboot row
            G::is("{\"gear\":0}"); assert(G::told(u, "gear 0  \n") && g_gear == -1);
            G::is("{\"gear\":2}"); assert(G::told(u, "gear 2  \n") && g_gear == 2);
        }
        fclose(fopen(NBT_AAD4_AUTOMATIC_FILE, "w"));   // the other entry has heard the P that this one missed: no manual gearbox
        G::is("{\"gear\":0}"); assert(G::quiet(u) && getText(NBT_AAD4_GEAR_FILE) == "gear 2  \n" && g_gear == 2);
        unlink(NBT_AAD4_AUTOMATIC_FILE);
        G::is("{\"gear\":10}"); assert(G::told(u, "gear 10 \n") && access(NBT_AAD4_AUTOMATIC_FILE, F_OK) == 0);
        G::is("{\"gear\":2}"); assert(G::told(u, "gear 2  \n"));       // an automatic: 0 in R says nothing
        G::is("{\"gear\":0}"); assert(G::quiet(u) && getText(NBT_AAD4_GEAR_FILE) == "gear 2  \n" && g_gear == 2);
        G::is("{\"gear\":3}"); assert(G::told(u, "gear 3  \n"));
    }
    // iDrive's own route: only 1 is a route; what is not known is none. With iDrive's pid, always the same length
    {
        struct R { static bool is(const char* t, int want) {
                       bmw::BasicString<unsigned short> v(t);
                       assert(bmw::g_lightCds["navigation.guidanceStatus"].stub(bmw::g_lightCds["navigation.guidanceStatus"].object, v));
                       char w[40]; snprintf(w, sizeof w, "route %d %-10d\n", want, (int)getpid());
                       return getText(NBT_AAD4_ROUTE_FILE) == w; } };
        unlink(NBT_AAD4_ROUTE_FILE);
        assert(R::is("{\"guidanceStatus\":0}", 0) && R::is("{\"guidanceStatus\":1}", 1) && R::is("{\"guidanceStatus\":1}", 1) && R::is("{\"guidanceStatus\":2}", 0) &&
               R::is("{\"guidanceStatus\": 1 }", 1) && R::is("{\"guidanceStatus\":-1}", 0) && R::is("{\"guidanceStatus\":12}", 0) && R::is("", 0));
        unlink(NBT_AAD4_ROUTE_FILE);
    }
    assert(bmw::g_focusOf.size() == 3 && bmw::g_focusOf.count(17) && bmw::g_focusOf.count(10) && bmw::g_focusKind == 1 && bmw::g_posted && bmw::g_postMs == 2000);
    // the page opens (iDrive does that itself): status line and checkbox up to date
    unlink(NBT_AAD4_STATE_FILE);
    rm("aa.sh"); rm("nbt-aad-id4"); rm("autostart"); rm("hold-child");
    focus(true);
    assert(bmw::g_events == 0 && bmw::g_status == "Not installed in this folder" && bmw::g_autostartModel == 0);
    // Open with nothing installed: nothing run
    assert(act(32) && bmw::g_runs.empty());
    touch("aa.sh"); touch("nbt-aad-id4");
    runPosted();
    assert(bmw::g_status == "Android Auto is off");
    // Open with Android Auto off: aa.sh start bt (once, while it starts)
    assert(act(32) && bmw::g_runs == "start bt;" && bmw::g_status == "Starting...");
    assert(access(NBT_AAD4_OPEN_FILE, F_OK) == 0); unlink(NBT_AAD4_OPEN_FILE);   // the phone that comes now goes to the front
    assert(act(32) && bmw::g_runs == "start bt;");
    // Start with the car: the file and the checkbox
    assert(act(37) && has("autostart") && bmw::g_autostartModel == 1);
    assert(act(37) && !has("autostart") && bmw::g_autostartModel == 0);
    // wireless unless chosen otherwise
    rm("connection"); focus(true);
    assert(bmw::g_connection == "Connection: Wireless");
    assert(act(30) && wired() && bmw::g_connection == "Connection: Wired (USB)");
    assert(act(30) && !has("connection") && bmw::g_connection == "Connection: Wireless");
    // with nbt-wifi installed there is a third way: the USB Wi-Fi adapter
    touch("nbt-wifi");
    assert(act(30) && wired() && act(30) && has("connection") && !wired() && connection() == kAdapter);
    assert(bmw::g_connection == "Connection: Wi-Fi adapter (USB)");
    focus(true); assert(bmw::g_connection == "Connection: Wi-Fi adapter (USB)");
    assert(act(30) && !has("connection") && bmw::g_connection == "Connection: Wireless");
    rm("nbt-wifi");
    // the instrument cluster: off until chosen, then 6WA, 6WB, off
    rm("cluster.type"); focus(true);
    assert(bmw::g_cluster == "Directions in cluster: Off");
    assert(act(31) && !strcmp(clusterType(), "auto") && bmw::g_cluster == "Directions in cluster: Automatic");
    assert(act(31) && !strcmp(clusterType(), "6wa") && bmw::g_cluster == "Directions in cluster: 6WA");
    assert(act(31) && !strcmp(clusterType(), "6wb") && bmw::g_cluster == "Directions in cluster: 6WB");
    assert(act(31) && !has("cluster.type") && bmw::g_cluster == "Directions in cluster: Off");
    // MEDIA, TEL, NAV: the phone's until chosen otherwise, but only while the key hold is in
    rm("keys-idrive"); focus(true);
    assert(!g_keyholdAsked && keysToPhone() && bmw::g_keys == "MENU, MEDIA, TEL, NAV: Phone");
    g_keyholdAsked = true; focus(true); assert(bmw::g_keys == "MENU, MEDIA, TEL, NAV: iDrive");   // an iDrive it does not know
    assert(act(33) && !has("keys-idrive") && bmw::g_status == "Not possible with this iDrive software"); g_noteUntilMs = 0;
    g_keyholdAsked = false; touch("no-key-hold"); focus(true); assert(bmw::g_keys == "MENU, MEDIA, TEL, NAV: iDrive"); rm("no-key-hold");
    focus(true);
    keysTick(true); assert(!keyhold::g_toPhone && access(NBT_AAD4_KEYS_FILE, F_OK) != 0);
    keyhold::g_count = 1; keysTick(true); assert(keyhold::g_toPhone && access(NBT_AAD4_KEYS_FILE, F_OK) == 0);
    unlink(NBT_AAD4_KEYS_FILE); keysTick(false); assert(access(NBT_AAD4_KEYS_FILE, F_OK) == 0);   // the other entry went
    keyhold::g_count = 0; keysTick(false); assert(!keyhold::g_toPhone && access(NBT_AAD4_KEYS_FILE, F_OK) != 0);
    assert(act(33) && has("keys-idrive") && bmw::g_keys == "MENU, MEDIA, TEL, NAV: iDrive");
    keyhold::g_count = 1; keysTick(true); assert(!keyhold::g_toPhone && access(NBT_AAD4_KEYS_FILE, F_OK) != 0); keyhold::g_count = 0;
    assert(act(33) && !has("keys-idrive") && bmw::g_keys == "MENU, MEDIA, TEL, NAV: Phone");
    // the other entry's library holds the keys: this entry's row still counts
    g_keyholdAsked = g_keyholdOther = true; focus(true); assert(bmw::g_keys == "MENU, MEDIA, TEL, NAV: Phone");
    assert(act(33) && has("keys-idrive") && bmw::g_keys == "MENU, MEDIA, TEL, NAV: iDrive" && act(33) && !has("keys-idrive")); g_keyholdAsked = g_keyholdOther = false;
    // NAV on iDrive's screens: kept from iDrive only while nbt-aad says it brings a connected phone back
    { const unsigned seen = keyhold::g_count; keyhold::g_count = 1; g_keyholdAsked = true; keysTick(true);
      unlink(NBT_AAD4_NAV_FILE); keyholdTick(false, true); assert(!keyhold::holdingNav());
      fclose(fopen(NBT_AAD4_NAV_FILE, "w")); keyholdTick(false, true); assert(keyhold::holdingNav() && !keyhold::holding());
      keyholdTick(false, false); assert(!keyhold::holdingNav());
      keyholdTick(true, true); assert(!keyhold::holdingNav() && keyhold::holding()); keyholdTick(false, true); assert(keyhold::holdingNav());
      touch("keys-idrive"); for (int i = 0; i < 5; ++i) keyholdTick(false, true); assert(!keyhold::holdingNav()); rm("keys-idrive");   // the row, pressed meanwhile
      unlink(NBT_AAD4_NAV_FILE); keyhold::g_count = seen; keyholdTick(false, false); keysTick(true); g_keyholdAsked = false; }
    // the restart guard left it out: said only with "Start with the car" on
    run(".guard", true, "blocked"); g_run = kRunNone; runPosted(); assert(bmw::g_status != "Not started: 3 quick restarts in a row");
    touch("autostart"); runPosted(); assert(bmw::g_status == "Not started: 3 quick restarts in a row");
    run(".guard", true, "lifted"); runPosted(); assert(bmw::g_status == "Android Auto is off"); rm("autostart"); run(".guard", false);
    bmw::g_events = 0;
    // About: opened on the next poll, each of its events ten times
    { const unsigned n = bmw::g_events;
      assert(act(39) && bmw::g_events == n);
      runPosted(); assert(bmw::g_events == n + 1 && bmw::g_event == 300);
      runPosted(); assert(bmw::g_events == n + 1);
      for (int i = 0; i < 10; ++i) { act(39); runPosted(); }
      assert(bmw::g_event == 301); bmw::g_events = 0; }
    // Settings: opened like About; its rows are files, shown again when the page opens
    act(101); runPosted(); assert(bmw::g_event == 310);
    for (int i = 0; i < 10; ++i) { act(101); runPosted(); }
    assert(bmw::g_event == 311); bmw::g_events = 0;
    rm("speed-limit.off"); rm("driver.right"); rm("car.brand"); rm("picture.size"); focus(true, 17);
    assert(bmw::g_texts[112] == "Speed limit in cluster: On" && bmw::g_texts[113] == "Driver's side: Left" && bmw::g_texts[114] == "Car brand: BMW" && bmw::g_texts[115] == "Picture size: Normal");
    assert(act(102) && has("speed-limit.off") && bmw::g_texts[112] == "Speed limit in cluster: Off" && act(102) && !has("speed-limit.off"));
    assert(act(103) && has("driver.right") && bmw::g_texts[113] == "Driver's side: Right" && act(103) && !has("driver.right"));
    { char w[16];
      act(104); progWord("car.brand", w, sizeof w); assert(!strcmp(w, "mini") && bmw::g_texts[114] == "Car brand: MINI");
      act(104); progWord("car.brand", w, sizeof w); assert(!strcmp(w, "rr") && bmw::g_texts[114] == "Car brand: Rolls-Royce");
      act(104); assert(!has("car.brand") && bmw::g_texts[114] == "Car brand: BMW");
      act(105); progWord("picture.size", w, sizeof w); assert(!strcmp(w, "large") && bmw::g_texts[115] == "Picture size: Large");
      act(105); progWord("picture.size", w, sizeof w); assert(!strcmp(w, "smallest") && bmw::g_texts[115] == "Picture size: Smallest");
      act(105); progWord("picture.size", w, sizeof w); assert(!strcmp(w, "small") && bmw::g_texts[115] == "Picture size: Small");
      act(105); progWord("picture.size", w, sizeof w); assert(!strcmp(w, "medium") && bmw::g_texts[115] == "Picture size: Medium");
      act(105); assert(!has("picture.size") && bmw::g_texts[115] == "Picture size: Normal"); }
    // Phone to front, the held voice button
    assert(bmw::g_texts[117] == "Phone to front: Always" && bmw::g_texts[118] == "Voice button held: Phone");
    { char w[16];
      act(107); progWord("phone.front", w, sizeof w); assert(!strcmp(w, "start") && bmw::g_texts[117] == "Phone to front: At start");
      act(107); progWord("phone.front", w, sizeof w); assert(!strcmp(w, "never") && bmw::g_texts[117] == "Phone to front: Never");
      act(107); assert(!has("phone.front") && bmw::g_texts[117] == "Phone to front: Always"); }
    assert(act(108) && has("voice-button.car") && bmw::g_texts[118] == "Voice button held: Car" && act(108) && !has("voice-button.car"));
    assert(bmw::g_texts[119] == "Arrival time: On" && act(109) && has("cluster.noeta") && bmw::g_texts[119] == "Arrival time: Off" && act(109) && !has("cluster.noeta") && bmw::g_texts[119] == "Arrival time: On");
    assert(bmw::g_texts[131] == "Song in cluster: Off" && act(130) && has("song-info.on") && bmw::g_texts[131] == "Song in cluster: On" && act(130) && !has("song-info.on") && bmw::g_texts[131] == "Song in cluster: Off");
    assert(bmw::g_texts[134] == "CarPlay calls in car: Off" && act(133) && has("carplay-calls.on") && bmw::g_texts[134] == "CarPlay calls in car: On" && act(133) && !has("carplay-calls.on"));
    assert(bmw::g_texts[137] == "MINI screen: Off" && act(136) && has("mini-screen.on") && bmw::g_texts[137] == "MINI screen: On" && act(136) && !has("mini-screen.on") && bmw::g_texts[137] == "MINI screen: Off");
    assert(bmw::g_texts[140] == "Volume bar: On" && act(139) && has("volume-bar.off") && bmw::g_texts[140] == "Volume bar: Off" && act(139) && !has("volume-bar.off") && bmw::g_texts[140] == "Volume bar: On");
    { const unsigned seen = keyhold::g_count; keyhold::g_count = 1; keysTick(true); assert(keyhold::g_menuTwice && keyhold::g_toPhone);   // and the key hold at once
      assert(bmw::g_texts[143] == "MENU double press: On" && act(142) && has("menu-twice.off") && bmw::g_texts[143] == "MENU double press: Off" && !keyhold::g_menuTwice && keyhold::g_toPhone);
      assert(act(142) && !has("menu-twice.off") && bmw::g_texts[143] == "MENU double press: On" && keyhold::g_menuTwice); keyhold::g_count = seen; keysTick(true); }
    assert(bmw::g_texts[146] == "Car position and speed: On" && act(145) && has("car-position.off") && bmw::g_texts[146] == "Car position and speed: Off" && act(145) && !has("car-position.off") && bmw::g_texts[146] == "Car position and speed: On");
    assert(bmw::g_texts[149] == "Waze street names: On" && act(148) && has("waze-names.off") && bmw::g_texts[149] == "Waze street names: Off" && act(148) && !has("waze-names.off") && bmw::g_texts[149] == "Waze street names: On");
    assert(bmw::g_texts[152] == "Faster start (test): Off" && act(151) && has("start.early") && bmw::g_texts[152] == "Faster start (test): On" && act(151) && !has("start.early") && bmw::g_texts[152] == "Faster start (test): Off");
    { char full[200]; progPath(full, sizeof full, "day.night"); unlink(full); assert(symlink("/dev/full", full) == 0);   // no room on the disk
      progPut("day.night", "night"); assert(!has("day.night") && access(full, F_OK) != 0); }
    assert(bmw::g_texts[155] == "Touchpad (test): Off" && act(154) && has("touchpad.on") && bmw::g_texts[155] == "Touchpad (test): On" && act(154) && !has("touchpad.on") && bmw::g_texts[155] == "Touchpad (test): Off");
    // Day / night: by the car's lights once they have said something, else the phone's own; both choices at once
    {
        struct H { static void light(const char* prop, const char* t) { bmw::BasicString<unsigned short> v(t); bmw::g_lightCds[prop].stub(bmw::g_lightCds[prop].object, v); }
                   static bool told(int fd, const char* want) { char b[32] = {0}; return recv(fd, b, sizeof b - 1, MSG_DONTWAIT) > 0 && !strcmp(b, want) && getText(NBT_AAD4_NIGHT_FILE) == want; }
                   static bool quiet(int fd) { char b[32]; return recv(fd, b, sizeof b, MSG_DONTWAIT) < 0; } };
        nightTick(); assert(bmw::g_texts[116] == "Day / night: Automatic" && H::quiet(u) && getText(NBT_AAD4_NIGHT_FILE) == "daynight 0\n");
        H::light("controls.headlights", "{\"headlights\":\"x\"}"); H::light("controls.lights", "{\"lights\":1}"); nightTick(); assert(H::quiet(u));
        H::light("controls.headlights", "{\"headlights\":1}"); nightTick(); assert(H::told(u, "daynight 2\n"));
        H::light("controls.headlights", "{\"headlights\":0}"); nightTick(); assert(H::quiet(u));   // not at once
        g_lightsMs = nowMs() - kLightsMs - 1; nightTick(); assert(H::told(u, "daynight 1\n"));
        H::light("controls.headlights", "{\"headlights\":2}"); H::light("controls.headlights", "{\"headlights\":0}"); nightTick(); assert(H::quiet(u));
        act(106); assert(bmw::g_texts[116] == "Day / night: Day" && H::quiet(u));                  // it is day already
        act(106); assert(bmw::g_texts[116] == "Day / night: Night" && H::told(u, "daynight 2\n"));
        act(106); assert(!has("day.night") && bmw::g_texts[116] == "Day / night: Automatic" && H::told(u, "daynight 1\n"));
        putText(NBT_AAD4_NIGHT_FILE, "daynight 2\n"); g_lights = g_lightsTaken = 1; nightTick(); assert(H::quiet(u));   // the other entry said it
    }
    state("connected 12 1 0 0 0 aa\n"); act(106); act(107); act(108); act(109); act(142); act(145); act(148); act(151); act(154); assert(!has("touchpad.on") && !has("start.early") && !has("car-position.off") && !has("waze-names.off") && !has("menu-twice.off") && !has("cluster.noeta") && !has("day.night") && !has("phone.front") && !has("voice-button.car"));
    state("connected 12 1 0 0 0 aa\n"); act(101); act(102); act(103); act(104); act(105);   // pushes meant for the phone
    assert(!g_settingsAsked && !has("speed-limit.off") && !has("driver.right") && !has("car.brand") && !has("picture.size"));
    // only CarPlay is on (its nbt-aad runs): Android Auto's entry says off, and Open starts it
    state("connected 12 1 0 0 0 carplay\n"); run(".cp-on", true);
    g_run = kRunNone; bmw::g_runs.clear(); focus(false); usleep(1100 * 1000);
    runPosted();
    assert(bmw::g_status == "Android Auto is off" && bmw::g_events == 0);        // and it does not park iDrive for an iPhone
    state("connected 12 0 0 0 0 carplay\n");
    assert(act(32) && bmw::g_runs == "start bt;");
    run(".aa-on", true); runPosted();
    assert(bmw::g_status == "Waiting: Apple CarPlay is in use");
    assert(act(32) && bmw::g_status == "Apple CarPlay is in use: stop it first" && bmw::g_runs == "start bt;");
    g_noteUntilMs = 0; run(".cp-on", false); focus(true);
    // by cable: asks for the phone; the row alone changes nothing that runs
    state("idle 12 0 0\n"); run(".aa-on", true, "usb"); runPosted();
    assert(bmw::g_status == "Plug in the phone");
    run(".aa-on", true, "bt"); runPosted();
    assert(bmw::g_status == "Waiting for the phone");
    assert(act(30) && bmw::g_status == "Press Restart Android Auto to switch");
    g_noteUntilMs = 0; runPosted(); assert(bmw::g_status == "Waiting for the phone");
    assert(act(30)); g_noteUntilMs = 0;
    // running, no phone yet: Open sends "show", iDrive stays on its menu
    state("connecting 12 0 0\n");
    runPosted();
    assert(bmw::g_status == "The phone is connecting...");
    step("Android Auto: securing the connection"); runPosted(); assert(bmw::g_status == "Android Auto: securing the connection");
    step("Android Auto: securing the connection", 61000); runPosted(); assert(bmw::g_status == "The phone is connecting...");   // it stands still
    step(""); runPosted(); assert(bmw::g_status == "The phone is connecting...");
    assert(act(32));
    char buf[16] = {0};
    assert(recv(u, buf, sizeof buf - 1, 0) == 4 && !strcmp(buf, "show") && bmw::g_events == 0);
    // connected, iDrive on the page already: Open needs no event (each is good for 11 uses only)
    state("connected 12 0 0\n");
    runPosted();
    assert(bmw::g_status == "Phone connected");
    assert(act(32));
    memset(buf, 0, sizeof buf);
    assert(recv(u, buf, sizeof buf - 1, 0) == 4 && bmw::g_events == 0);
    state("connected 12 1 0\n");
    runPosted();
    assert(bmw::g_events == 0 && bmw::g_postMs == 200);
    // Android Auto comes on screen while iDrive is elsewhere: parked
    state("connected 12 0 0\n");
    runPosted();
    focus(false);
    usleep(1100 * 1000);
    state("connected 12 1 0\n");
    runPosted();
    assert(bmw::g_events == 1 && bmw::g_event == 200);
    focus(true);
    // parked: left alone, however long Android Auto stays up
    usleep(1100 * 1000);
    state("connected 12 3 0\n");
    runPosted();
    runPosted();
    assert(bmw::g_events == 1);
    // a push in Android Auto reaches the page under it too: none of its rows does anything
    struct timeval quick = {0, 300000};
    setsockopt(u, SOL_SOCKET, SO_RCVTIMEO, &quick, sizeof quick);
    bmw::g_runs.clear();
    assert(act(32) && act(34) && act(36) && act(37) && act(38) && act(38) && act(39) && act(31) && !has("cluster.type") && act(30) && !has("connection") && act(33) && !has("keys-idrive"));
    runPosted();
    assert(bmw::g_events == 1);
    assert(bmw::g_runs.empty() && !has("autostart") && bmw::g_autostartModel == 0 && bmw::g_status == "Phone connected");
    assert(recv(u, buf, sizeof buf - 1, 0) < 0);
    // BACK took iDrive off the page, Android Auto stays: parked again, not at once, nothing sent to nbt-aad
    focus(false);
    runPosted();
    assert(bmw::g_events == 1);
    usleep(500 * 1000);
    // BACK held (overlay 2): left alone, nbt-aad's hold timer decides
    state("connected 12 2 0\n");
    runPosted();
    assert(bmw::g_events == 1);
    state("connected 12 1 0\n");
    runPosted();
    assert(bmw::g_events == 2 && bmw::g_event == 200);
    runPosted();
    assert(bmw::g_events == 2);        // not taken yet: tried again after a second, not on every poll
    usleep(1300 * 1000);   // a second, and room for a busy PC
    runPosted();
    assert(bmw::g_events == 3);
    focus(true);
    // stepped aside and back by itself (reverse over): parked again; with hold-child now on the sub-page, no restart
    state("connected 12 0 0\n");
    runPosted();
    focus(false);
    touch("hold-child");
    state("connected 12 1 0\n");
    runPosted();
    assert(bmw::g_events == 4 && bmw::g_event == 55);
    focus(true, 15);
    usleep(1100 * 1000);
    runPosted();
    assert(bmw::g_events == 4);
    rm("hold-child");
    // test command: the app's own events only
    FILE* cf = fopen(NBT_AAD4_CMD_FILE, "w"); fputs("event 54\n", cf); fclose(cf);
    runPosted();
    assert(bmw::g_events == 5 && bmw::g_event == 54 && access(NBT_AAD4_CMD_FILE, F_OK) != 0);
    cf = fopen(NBT_AAD4_CMD_FILE, "w"); fputs("event 99\n", cf); fclose(cf);
    runPosted();
    assert(bmw::g_events == 5);
    state("connected 12 0 0\n");
    runPosted();
    // parking: each event ten times, then the next; a refused one (error 2) is not tried again; none after the last
    focus(false, 15);
    g_child = false;
    g_parkUsed = 0;
    for (unsigned i = 0; i < 25; ++i) { hold("test"); assert(bmw::g_event == 200 + i / 10); }
    reinterpret_cast<bmw::PluginApp*>(app)->onError(2, bmw::BasicString<char>(""));
    hold("test");
    assert(bmw::g_event == 203);
    g_parkUsed = 999;
    hold("test");
    assert(bmw::g_event == 299);
    { const unsigned n = bmw::g_events; hold("test"); assert(bmw::g_events == n); }
    g_parkUsed = 0;
    // iDrive never reports the page: after five tries only every 10 s
    { state("connected 12 1 0\n"); runPosted();
      const unsigned n = bmw::g_events;
      usleep(1100 * 1000); runPosted(); assert(g_missed >= 5 && bmw::g_events == n);
      focus(true); assert(g_missed == 0); focus(false);
      state("connected 12 0 0\n"); runPosted(); }
    // one of the keys 1 to 8 opened the page: the phone's picture ("quick" to nbt-aad); the controller did: the page
    {
        struct Q { static bool sent(int fd) { char b[32] = {0}; bool q = false; while (recv(fd, b, sizeof b - 1, MSG_DONTWAIT) > 0) { q |= !strcmp(b, "quick"); memset(b, 0, sizeof b); } return q; }
                   static bool open(int fd, int key, unsigned ago) { focus(false); nbt::notePress(NBT_AAD4_PRESS_FILE, key, nowMs() - ago); focus(true); return sent(fd); } };
        state("connected 12 0 0 0 0 aa\n"); g_quick = nbt::QuickOpen(); Q::sent(u);
        assert(Q::open(u, 3, 150));
        focus(false); focus(true); assert(!Q::sent(u));                               // the same press opens it once
        g_quick = nbt::QuickOpen(); assert(!Q::open(u, 0, 150) && !Q::open(u, 3, 5000));
        focus(false); focus(true); nbt::notePress(NBT_AAD4_PRESS_FILE, 2, nowMs()); assert(!Q::sent(u)); runPosted(); assert(Q::sent(u));   // heard after the page opened
        state("idle 12 0 0 0 0 -\n"); g_quick = nbt::QuickOpen(); assert(!Q::open(u, 3, 150));                // no phone: the page
        state("connected 12 0 0 0 0 carplay\n"); g_quick = nbt::QuickOpen(); assert(!Q::open(u, 3, 150));     // the other entry's phone
        state("connected 12 1 0 0 0 aa\n"); g_quick = nbt::QuickOpen(); assert(!Q::open(u, 3, 150));          // its picture is there already
        unlink(NBT_AAD4_PRESS_FILE); state("connected 12 0 0 0 0 aa\n"); runPosted();
        g_quick = nbt::QuickOpen(); focus(false); focus(true); assert(!Q::sent(u));                           // nbt-aad has never said anything
    }
    // Restart and Stop run aa.sh
    bmw::g_runs.clear();
    assert(act(34) && bmw::g_runs == "restart;");
    assert(bmw::g_status == "Starting...");
    for (int i = 0; i < 20; ++i) assert(act(34));                                 // pressed again and again: one restart
    run(".lock", true); usleep(1600 * 1000);
    assert(act(34) && bmw::g_runs == "restart;" && bmw::g_status == "Starting...");   // aa.sh is at work
    run(".lock", false);
    assert(act(34) && bmw::g_runs == "restart;restart;");                         // it is done: once more
    bmw::g_runs = "restart;";
    assert(act(36) && bmw::g_runs == "restart;stop;" && bmw::g_status == "Stopping...");
    run(".aa-on", false); run(".lock", true); usleep(1600 * 1000); runPosted();
    assert(bmw::g_status == "Stopping...");                                       // while aa.sh is at work
    run(".lock", false); runPosted();
    assert(bmw::g_status == "Phone connected");                                   // it is still there: not "off"
    bmw::g_runs.clear();
    assert(act(36) && bmw::g_runs == "stop;");                                    // and Stop can be pressed again
    state("idle 12 0 0 0 0 -\n"); usleep(1600 * 1000); runPosted();
    assert(bmw::g_status == "Android Auto is off");                               // nbt-aad may go on, for CarPlay
    // a start that has ended without nbt-aad: Open tries again at once, not only after 100 s. While it works, it does not
    state("idle 12 0 0 0 0 -\n"); usleep(1100 * 1000); unlink(NBT_AAD4_STATE_FILE);
    g_run = kRunNone; bmw::g_runs.clear();
    assert(act(32) && act(32) && bmw::g_runs == "start bt;" && bmw::g_status == "Starting...");
    run(".lock", true); usleep(1600 * 1000);
    assert(act(32) && bmw::g_runs == "start bt;" && bmw::g_status == "Starting...");
    run(".lock", false); runPosted(); assert(bmw::g_status == "Android Auto is off");
    assert(act(32) && bmw::g_runs == "start bt;start bt;");
    // the start with the car waits without the lock, with a file of its own
    bmw::g_runs.clear(); runScript("later 20", kRunStart); usleep(1600 * 1000); run(".aa-later", true); runPosted();
    assert(bmw::g_status == "Starting..." && act(32) && bmw::g_runs == "later 20;");
    run(".aa-later", false); assert(act(32) && bmw::g_runs == "later 20;start bt;");
    // pressed half the clock's round ago (25 days and more): long over
    { const RunKind kinds[] = { kRunStart, kRunStop, kRunReboot };
      for (int i = 0; i < 3; ++i) {
          bmw::g_runs.clear(); run(".lock", true); g_run = kinds[i]; g_runMs = (nowMs() - 0x80000000u - 60000u) | 1u; runPosted();
          assert(bmw::g_status == "Android Auto is off");
          run(".lock", false); assert(act(32) && bmw::g_runs == "start bt;");
      }
      g_run = kRunNone; }
    // Reboot: refused in a driving gear; at rest the first press asks again, the second runs aa.sh reboot
    {
        bmw::BasicString<unsigned short> drive("{\"gear\":5}"), park("{\"gear\":3}");
        assert(bmw::g_gearCds.stub && bmw::g_gearCds.stub(bmw::g_gearCds.object, drive));
        bmw::g_runs.clear();
        assert(act(38) && bmw::g_runs.empty() && bmw::g_status == "No reboot: put the car in P first");
        assert(act(38) && bmw::g_runs.empty());
        const char* const nothing[] = { "{\"gear\":0}", "{\"gear\":15}", "{\"gear\":-1}" };   // a value that says nothing, while driving: still refused
        for (int i = 0; i < 3; ++i) {
            bmw::BasicString<unsigned short> v(nothing[i]);
            bmw::g_gearCds.stub(bmw::g_gearCds.object, v);
            assert(act(38) && bmw::g_runs.empty() && bmw::g_status == "No reboot: put the car in P first" && act(38) && bmw::g_runs.empty());
        }
        bmw::g_gearCds.stub(bmw::g_gearCds.object, park);
        assert(act(38) && bmw::g_runs.empty() && bmw::g_status == "Press Reboot again to restart the head unit");
        runPosted();
        assert(bmw::g_status == "Press Reboot again to restart the head unit");   // stays while it waits
        run(".no-reboot", true, "gear");   // from an earlier one, not of this entry
        assert(act(38) && bmw::g_runs == "reboot;" && bmw::g_status == "Restarting the head unit...");
        assert(act(38) && bmw::g_runs == "reboot;");   // pressed again meanwhile: nothing more
        // aa.sh found a reason against it later on: said, and the row works again
        const char* const why[][2] = { { "gear", "No reboot: put the car in P first" }, { "failed", "No reboot now: try again later" } };
        for (int i = 0; i < 2; ++i) {
            FILE* f = fopen(NBT_AAD4_RUN_FILES ".no-reboot", "w"); assert(f); fprintf(f, "%s\n", why[i][0]); fclose(f);
            refreshStatus(true); runPosted();
            assert(bmw::g_status == why[i][1] && access(NBT_AAD4_RUN_FILES ".no-reboot", F_OK) != 0);
            bmw::g_runs.clear();
            assert(act(38) && act(38) && bmw::g_runs == "reboot;");
        }
    }
    // nbt-aad's beat goes on while it runs. Standing still, it hangs: no phone and no picture any more, so the controller is iDrive's
    {
        char b[80];
        for (int i = 1; i <= 10; ++i) {
            snprintf(b, sizeof b, "connected 12 1 %05d 0 0 aa\n", i); state(b);
            const DaemonState d = readDaemonState();
            assert(d.connected && d.overlay == 1);
            usleep(150 * 1000);
        }
        usleep(700 * 1000);
        assert(!readDaemonState().connected && readDaemonState().overlay == 0);
        state("connected 12 1 00011 0 0 aa\n"); assert(readDaemonState().connected);
        state("connected 12 1 0 0 0 aa\n"); readDaemonState(); usleep(900 * 1000); assert(readDaemonState().connected);   // one that does not count
    }
    // start with the car: at iDrive start, aa.sh later 20, when Android Auto is not running yet
    unlink(NBT_AAD4_STATE_FILE);
    touch("autostart");
    bmw::g_runs.clear();
    assert(pa->onInit() && bmw::g_runs == "later 20;");
    rm("autostart");
    rm("aa.sh"); rm("nbt-aad-id4");
    pa->onError(7, bmw::BasicString<char>("e"));
    pa->onFinalize();
    assert(bmw::g_baseError == 2 && bmw::g_baseFinal == 1);
    pluginAppInfo.destroy(app);
    assert(bmw::g_deleted >= 1 && g_app == 0);

    // off: no app
    touch("off");
    assert(pluginAppInfo.create(disp, "NbtAad4", b, b) == 0);
    rm("off");
    // iDrive or the power went after a load (loading left behind): one more try, counted on the disk before it. A good start clears it
    for (int i = 0; i < 2; ++i) {
        touch("loading"); g_synced = 0;
        app = pluginAppInfo.create(disp, "NbtAad4", b, b);
        assert(app && has("loading") && has("loading2") && !has("crashed") && g_synced == 1);
        assert(reinterpret_cast<bmw::PluginApp*>(app)->onInit() && !has("loading") && !has("loading2"));
        reinterpret_cast<bmw::PluginApp*>(app)->onFinalize();
        pluginAppInfo.destroy(app);
    }
    // twice in a row: crashed, and off until that is deleted
    g_synced = 0; pluginAppInfo.destroy(pluginAppInfo.create(disp, "NbtAad4", b, b)); assert(has("loading") && !has("loading2") && g_synced == 1);
    pluginAppInfo.destroy(pluginAppInfo.create(disp, "NbtAad4", b, b)); assert(has("loading") && has("loading2"));
    assert(pluginAppInfo.create(disp, "NbtAad4", b, b) == 0 && has("crashed") && !has("loading") && !has("loading2"));
    assert(pluginAppInfo.create(disp, "NbtAad4", b, b) == 0);
    rm("crashed");
    // a count left alone, from an installer that took only the other file away: no strike
    touch("loading2"); pluginAppInfo.destroy(pluginAppInfo.create(disp, "NbtAad4", b, b)); assert(has("loading") && !has("loading2")); rm("loading");
    // key hold: iDrive ended while it was on trial. Once: tried again; twice: off for both entries
    rm("keyhold-crashed"); rm("../NbtAad4/keyhold-crashed"); rm("keyhold-try2"); touch("keyhold-try");
    pluginAppInfo.destroy(pluginAppInfo.create(disp, "NbtAad4", b, b));
    assert(!has("keyhold-try") && has("keyhold-try2") && !keyholdOff());
    rm("loading"); touch("keyhold-try");
    pluginAppInfo.destroy(pluginAppInfo.create(disp, "NbtAad4", b, b));
    assert(!has("keyhold-try") && !has("keyhold-try2") && keyholdOff());
    rm("loading"); rm("keyhold-crashed"); rm("../NbtAad4/keyhold-crashed");
    assert(!keyholdOff());
    // another layout of bmw::PluginApp: no app, nothing left behind
    bmw::g_shifted = true;
    const int deleted = bmw::g_deleted;
    assert(pluginAppInfo.create(disp, "NbtAad4", b, b) == 0 && bmw::g_deleted == deleted + 1 && !has("loading"));
    bmw::g_shifted = false;
    // and after that a good one is built again
    app = pluginAppInfo.create(disp, "NbtAad4", b, b);
    assert(app);
    pluginAppInfo.destroy(app);
    rm("loading");
    close(u);
    printf("test_rhmiapp_id4 OK\n");
    return 0;
}
#else
// CarPlay's entry: the same app, for its own side only (test_rhmiapp_cp4.cpp).
int main() {
    run(".aa-on", false); run(".cp-on", false); run(".lock", false); run("-cp.pid", false);
    rm("off"); rm("loading"); rm("crashed"); rm("autostart"); rm("hold-child"); rm("connection");
    char cmd[400];
    snprintf(cmd, sizeof cmd, "mkdir -p '%s/../NbtAad4' && rm -f '%s'/../NbtAad4/*", dir(), dir());
    assert(system(cmd) == 0);
    unlink(NBT_AAD4_STATE_FILE);
    bmw::IDispatcher disp;
    bmw::Bundle b;
    assert(!strcmp(pluginAppInfo.name, "NbtCarPlay4"));
    bmw::IPluginApp* app = pluginAppInfo.create(disp, "NbtCarPlay4", b, b);
    assert(app);
    bmw::PluginApp* pa = reinterpret_cast<bmw::PluginApp*>(app);
    assert(pa->onInit() && bmw::g_handlers.size() == 27 && bmw::g_lightCds.size() == 3 && !bmw::g_handlers.count(105));   // the same rows as Android Auto's; no picture size
    focus(true);
    assert(bmw::g_status == "Not installed in this folder");
    touch("../NbtAad4/aa.sh"); touch("../NbtAad4/nbt-aad-id4"); runPosted();
    assert(bmw::g_status == "Not installed in this folder" && act(32) && bmw::g_runs.empty());
    touch("../NbtAad4/nbt-carplay"); runPosted();
    assert(bmw::g_status == "Apple CarPlay is off");
    // the car's own rows: the cluster type is Android Auto's file, the cable is its own, reboot asks for a second press
    assert(bmw::g_connection == "Connection: Wireless" && bmw::g_cluster == "Directions in cluster: Off");
    assert(act(31) && has("../NbtAad4/cluster.type") && !has("cluster.type") && bmw::g_cluster == "Directions in cluster: Automatic");
    rm("../NbtAad4/driver.right"); rm("../NbtAad4/car.brand"); focus(true, 17);
    assert(act(103) && has("../NbtAad4/driver.right") && !has("driver.right") && act(103) && act(104) && has("../NbtAad4/car.brand") && act(104) && act(104) && !has("../NbtAad4/car.brand"));
    assert(!bmw::g_texts.count(115));
    rm("sound-bluetooth"); assert(bmw::g_sound == "Sound and calls: CarPlay");
    assert(act(35) && has("sound-bluetooth") && !has("../NbtAad4/sound-bluetooth") && bmw::g_sound == "Sound and calls: Bluetooth");
    assert(act(35) && !has("sound-bluetooth") && bmw::g_sound == "Sound and calls: CarPlay");
    assert(act(30) && has("connection") && !has("../NbtAad4/connection") && bmw::g_connection == "Connection: Wired (USB)" && bmw::g_status == "Apple CarPlay is off");
    assert(bmw::g_sound == "Sound and calls: CarPlay" && act(35) && has("sound-bluetooth") && bmw::g_sound == "Sound and calls: Bluetooth" && act(35) && !has("sound-bluetooth"));   // by cable too
    assert(act(30) && !has("connection") && bmw::g_connection == "Connection: Wireless");
    g_gear = 3;
    assert(act(38) && bmw::g_status == "Press Reboot again to restart the head unit" && bmw::g_runs.empty());
    assert(act(38) && bmw::g_runs == "reboot;");
    bmw::g_runs.clear(); g_run = kRunNone; g_runMs = 0; g_noteUntilMs = 0; runPosted();
    assert(bmw::g_status == "Apple CarPlay is off");
    // Android Auto running does not make CarPlay run
    state("connected 12 0 0 0 0 aa\n"); run(".aa-on", true); runPosted();
    assert(bmw::g_status == "Apple CarPlay is off");
    assert(act(32) && bmw::g_runs == "cp-start;" && bmw::g_status == "Starting...");
    run(".cp-on", true); run("-cp.pid", true); runPosted();
    assert(bmw::g_status == "Waiting: Android Auto is in use");
    bmw::g_events = 0; focus(false); usleep(1100 * 1000);
    state("connected 12 1 0 0 0 aa\n"); runPosted();
    assert(bmw::g_events == 0);                                   // an Android phone on screen: the other entry's business
    state("idle 12 0 0 0 0 -\n"); runPosted();
    assert(bmw::g_status == "Waiting for the iPhone");
    assert(act(30) && bmw::g_status == "Press Restart Apple CarPlay to switch");
    unlink(NBT_AAD4_TRUST_FILE); g_noteUntilMs = 0; run(".cp-on", true, "usb"); runPosted();
    assert(bmw::g_status == "Plug in the iPhone");
    fclose(fopen(NBT_AAD4_TRUST_FILE, "w")); runPosted();
    assert(bmw::g_status == "Tap Trust on the iPhone");
    // over the USB Wi-Fi adapter: first the adapter's network, then the iPhone
    unlink(NBT_AAD4_TRUST_FILE); g_noteUntilMs = 0; run(".cp-on", true, "stick"); runPosted();
    assert(bmw::g_status == "Waiting for the Wi-Fi adapter");
    fclose(fopen(NBT_AAD4_STICK_FILE, "w")); runPosted();
    assert(bmw::g_status == "Waiting for the iPhone");
    unlink(NBT_AAD4_STICK_FILE);
    run(".cp-on", true, "bt"); assert(act(30) && !has("connection")); g_noteUntilMs = 0;
    state("connected 12 1 0 0 0 carplay\n"); runPosted();
    assert(bmw::g_status == "iPhone connected" && bmw::g_events == 1 && bmw::g_event == 200);   // parked on CarPlay's page
    bmw::g_runs.clear();
    assert(act(36) && act(34) && bmw::g_runs.empty());             // a push meant for the iPhone
    state("connected 12 0 0 0 0 carplay\n");
    {   // a key 1 to 8 for this entry: the iPhone's picture
        const int s = socket(AF_INET, SOCK_DGRAM, 0);
        struct sockaddr_in to;
        memset(&to, 0, sizeof to);
        to.sin_family = AF_INET; to.sin_port = htons(52790); to.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
        assert(bind(s, (struct sockaddr*)&to, sizeof to) == 0);
        char m[32] = {0};
        focus(false); nbt::notePress(NBT_AAD4_PRESS_FILE, 8, nowMs() - 100); focus(true);
        assert(recv(s, m, sizeof m - 1, MSG_DONTWAIT) == 5 && !strcmp(m, "quick"));
        close(s); unlink(NBT_AAD4_PRESS_FILE);
    }
    g_run = kRunNone;   // the start above is over
    assert(act(34) && bmw::g_runs == "cp-restart;" && act(36) && bmw::g_runs == "cp-restart;cp-stop;");
    run(".cp-on", false); run("-cp.pid", false); usleep(1600 * 1000); runPosted();
    assert(bmw::g_status == "iPhone connected");                  // still there: not "off", and Stop works again
    bmw::g_runs.clear();
    assert(act(36) && bmw::g_runs == "cp-stop;");
    state("idle 12 0 0 0 0 -\n"); usleep(1600 * 1000); runPosted();
    assert(bmw::g_status == "Apple CarPlay is off");
    touch("autostart"); bmw::g_runs.clear();
    assert(pa->onInit() && bmw::g_runs == "cp-later 20;");
    rm("autostart");
    pluginAppInfo.destroy(app);
    printf("test_rhmiapp_cp4 OK\n");
    return 0;
}
#endif
