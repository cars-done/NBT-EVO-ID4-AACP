// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Required Notice: Copyright (c) 2026 nanaisu - NBT-AAD (https://github.com/Sq00ky/Supra-iDrive6-Android-Auto)
// Stand-in for the unit's libsac.so (tests/test_id4_bt_run.sh): keeps the state of a hotspot and a Bluetooth service,
// answers the calls id4_bt.cpp makes, and lets a phone ask for the service once it is registered.
// Values and replies of the getters are those of the unit (2026-12-14). FAKE_FAIL=<method>: that call fails.
// FAKE_DEAF=<n>: the phone only asks after the n-th announcement. FAKE_RF=1: the hotspot is in use. FAKE_WPA2=1: the car has a password of its own. FAKE_IGNORE=<method>: says yes, does nothing.
// The phone's request is refused by "Connectivity" FAKE_REJECT_MS (50) later unless it was accepted by then, and the
// phone asks again: FAKE_LATE=<n> refuses the first n at once. BSS_GAP_ServiceConnect is always too late, as on the unit,
// unless FAKE_GAP=1. Accepting needs a service that is a server: type=DevB and an empty uuidCon.
// FAKE_STUCK=1: after a link that ended the phone is refused until the service has been taken back and announced again
// after such a refusal.
// FAKE_SILENT=<method>: no reply to it at all. FAKE_SLOW=<method>: the first reply to it comes FAKE_SLOW_MS late.
// FAKE_SSID: the car's own network name.
// Files beside FAKE_LOG: <log>.dies: the router ends the connection, once; <log>.closed: there is no new one; <log>.refuses: the
// service is not taken.
// FAKE_IPHONE=<way>: an iPhone is connected; calling its iAP2 service works only that way (a: by the phone's number, d: by
// ours, both after a DevA registration, g: BSS_GAP_ServiceConnect, n: never, p: the phone calls us). The link's node is
// FAKE_NODE. As on the unit, only one DevB service fits, and that is Android Auto's unless FAKE_IPHONE=p.
// The car's hands-free (HFPGW) and music (A2DP_SOURCE) links: closed and connected in the forms PhoneCtrl and MediaCtrl use;
// FAKE_SHORT=1: closed only without device and instance; FAKE_BACK=1: closed, they are back at once. FAKE_LOG: where the calls are written. FAKE_STALE=1: the service name is taken.
#include "gcf_client.hpp"
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <time.h>
#include <deque>
#include <map>
#include <string>

static pthread_mutex_t mx = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t cv = PTHREAD_COND_INITIALIZER;
static std::deque<std::string> q;
static bool own = getenv("FAKE_WPA2") != NULL;
static std::map<std::string, std::string> st;
static const char* const kKeys[][2] = { { "SSID", "ssid" }, { "SSIDBroadcast", "broadcast_on" }, { "Channel", "channel" },
                                        { "EncryptionMode", "encryption" }, { "RF", "rf_on" }, { "Keylist", "keylist" } };
static void init() {
    if (!st.empty()) return;
    st["ssid"] = "'Marvell Micro AP'"; st["broadcast_on"] = own ? "0" : "1"; st["channel"] = "6"; st["dhcp"] = "2";
    if (getenv("FAKE_SSID")) st["ssid"] = std::string("'") + getenv("FAKE_SSID") + "'";
    st["encryption"] = own ? "5" : "0"; st["keylist"] = own ? "{ 'car password' }" : ""; st["rf_on"] = getenv("FAKE_RF") ? "1" : "0";
}
static bool reg = getenv("FAKE_STALE") != NULL;

static bool server, waiting;       // announced as a server; a request waits for an answer
static int asked;
static std::string helper;
static void push(const std::string& m) { q.push_back(m); pthread_cond_signal(&cv); }

static std::string aa(const char* name) {
    return "EVNT " + helper + " NAME=" + name + " name='P' address='00:11:22:33:44:55' service='AndroidAuto';";
}
static bool cpServer, cpClient, bmwIap = true, hfp = true, a2dp = true;   // the CarPlay service: the phone may call it / registered to call the phone
static void nodeThere() {
    if (const char* tty = getenv("FAKE_PTY")) { if (symlink(tty, getenv("FAKE_NODE")) != 0) perror("FAKE_NODE"); return; }
    if (FILE* f = fopen(getenv("FAKE_NODE"), "w")) fclose(f);
}
static void nap(int ms) { struct timespec t = { ms / 1000, (ms % 1000) * 1000000L }; nanosleep(&t, NULL); }
static void* later(void* arg) {
    std::string* const m = (std::string*)arg;
    nap(atoi(getenv("FAKE_SLOW_MS")));
    pthread_mutex_lock(&mx);
    push(*m);
    pthread_mutex_unlock(&mx);
    delete m;
    return NULL;
}
static int gen = 0;   // announcements so far: a phone thread of an older one ends
static bool stuck, stuckSeen;
static bool deaf;     // the events are forgotten too: nobody hears of a phone that asks
static void* phone(void* arg) {
    const int mine = (int)(long)arg;
    const int late = getenv("FAKE_LATE") ? atoi(getenv("FAKE_LATE")) : 0;
    const int ms = getenv("FAKE_REJECT_MS") ? atoi(getenv("FAKE_REJECT_MS")) : 50;
    for (;;) {
        pthread_mutex_lock(&mx);
        if (!reg || mine != gen) { pthread_mutex_unlock(&mx); return NULL; }
        if (deaf) { pthread_mutex_unlock(&mx); nap(150); continue; }
        const bool atOnce = ++asked <= late || stuck;
        if (stuck) stuckSeen = true;
        waiting = !atOnce && server;
        push(aa("BSS_GAP_SERVICE_REQUEST"));
        pthread_mutex_unlock(&mx);
        if (!atOnce) nap(ms);
        pthread_mutex_lock(&mx);
        const bool taken = !atOnce && server && !waiting;
        waiting = false;
        if (!taken) push(aa("BSS_GAP_SERVICE_REQUEST_ERROR"));
        pthread_mutex_unlock(&mx);
        if (taken) {   // FAKE_AGAIN=<ms>: the link ends and the phone asks again that much later
            if (getenv("FAKE_STUCK") && !stuckSeen) stuck = true;
            if (!getenv("FAKE_AGAIN")) return NULL;
            nap(atoi(getenv("FAKE_AGAIN")));
            continue;
        }
        nap(150);
    }
}

static bool file(const char* what) { return access((std::string(getenv("FAKE_LOG")) + what).c_str(), F_OK) == 0; }
extern "C" void* sss_open(const char*, int) { return file(".closed") ? NULL : &q; }
extern "C" int sss_close(void*) { return 0; }
extern "C" int sss_write(void*, const char* b, unsigned n) {
    std::string m(b, n), v;
    pthread_mutex_lock(&mx);
    init();
    if (m.compare(0, 5, "CALL ") == 0) {
        const size_t s1 = m.find(' ', 5), s2 = m.find(' ', s1 + 1);
        const std::string tag = m.substr(5, s1 - 5), me = tag.substr(0, tag.find(':')), meth = m.substr(s1 + 1, s2 - s1 - 1);
        std::string par = m.substr(s2 + 1, m.size() - s2 - 2);
        if (FILE* f = fopen(getenv("FAKE_LOG"), "a")) { fprintf(f, "%s %s\n", meth.c_str(), par.c_str()); fclose(f); }
        if (file(".forgets")) {   // as with the ignition switched off: the service and the events are gone
            unlink((std::string(getenv("FAKE_LOG")) + ".forgets").c_str());
            reg = false;
            deaf = true;
            cpServer = cpClient = false;
        }
        if (file(".rfoff")) {     // the hotspot goes off by itself; .reset: and has the car's own settings again
            unlink((std::string(getenv("FAKE_LOG")) + ".rfoff").c_str());
            st["rf_on"] = "0";
            if (file(".reset")) { st["ssid"] = "'Marvell Micro AP'"; st["encryption"] = "0"; st["keylist"] = ""; st["dhcp"] = "2"; }
        }
        if (file(".rfon")) { unlink((std::string(getenv("FAKE_LOG")) + ".rfon").c_str()); st["rf_on"] = "1"; }
        if (meth == "BSS_GAP_RegisterEvents") deaf = false;
        const char* ff = getenv("FAKE_FAIL");
        const bool fail = ff && meth == ff;
        const bool silent = (getenv("FAKE_SILENT") && meth == getenv("FAKE_SILENT")) || (meth == "NWS_IEEE80211_getRF" && file(".mute"));
        std::string r = "result=0", e = "error=BSS_GAP_ERROR_NONE", out;
        if (silent) {}   // not even received
        else if (fail) out = par + " result=5 error=BSS_GAP_ERROR_DEFAULT";
        else if (meth == "NWS_DHCP_getMode") out = par + " mode=" + st["dhcp"] + " " + r;
        else if (meth == "NWS_DHCP_setMode") { nbt::gcfField(par, "mode", st["dhcp"]); out = par + " " + r; }
        else if (meth.compare(0, 14, "NWS_IEEE80211_") == 0) {
            const std::string what = meth.substr(17);
            out = par + " " + r;
            for (size_t i = 0; i < sizeof(kKeys) / sizeof(kKeys[0]); ++i) {
                if (what != kKeys[i][0]) continue;
                const std::string k = kKeys[i][1];
                const bool open = atoi(st["encryption"].c_str()) < 3;
                if (meth[14] == 'g') {
                    if (k == "keylist" && open) out = par + " keylist={  } keyindex=0 result=2036";
                    else out = par + " " + k + "=" + st[k] + " " + r;
                } else if (k == "keylist" && open) out = par + " result=2036";   // as the unit: a password needs WPA first
                else if ((getenv("FAKE_IGNORE") && meth == getenv("FAKE_IGNORE")) || (k == "encryption" && file(".ignores"))) {}
                else nbt::gcfField(par, k, st[k]);
                if (k == "encryption" && meth[14] == 's' && st[k] == "0") st["keylist"] = "";
            }
        }
        else if (getenv("FAKE_IPHONE") && meth == "BSS_GAP_LocalAddressGet") out = "address='02:AB:CD:00:07:64' " + e;
        else if (getenv("FAKE_IPHONE") && meth == "BSS_GAP_LocalNameGet") out = "name='BMW 12345' " + e;
        else if (getenv("FAKE_IPHONE") && meth == "BSS_GAP_DeviceListGet")
            out = "name_list={ 'S22, Ultra', 'iPhone' } address_list={ '02:AB:CD:00:04:10', '02:AB:CD:00:05:A8' } class_of_device_list={ 1, 2 } "
                  "connection_list={ BSS_GAP_CONNECTION_NOT_IN_RANGE, " + std::string(access((std::string(getenv("FAKE_LOG")) + ".away").c_str(), F_OK) == 0 ? "BSS_GAP_CONNECTION_NOT_IN_RANGE" : "BSS_GAP_CONNECTION_SERVICE_CONNECTED") + " } " + e;
        else if (getenv("FAKE_IPHONE") && meth == "BSS_GAP_ServiceListGet")
            out = *getenv("FAKE_IPHONE") == 'a' ? par + " service_list={ 'A2DP_SOURCE', '00000000-DECA-FADE-DECA-DEAFDECACAFE', 'DID' } " + e
                : par + " service_list={ 'MAP_ACCESS_SERVER', 'IAP', 'A2DP_SOURCE', 'HFPGW' } connection_state_list={ BSS_GAP_DISCONNECTED, " +
                  (bmwIap ? "BSS_GAP_CONNECTED" : "BSS_GAP_DISCONNECTED") + (a2dp ? ", BSS_GAP_CONNECTED" : ", BSS_GAP_DISCONNECTED") + (hfp ? ", BSS_GAP_CONNECTED } " : ", BSS_GAP_DISCONNECTED } ") + e;   // as the unit, 2026-12-15
        else if (getenv("FAKE_IPHONE") && (meth == "BSS_GAP_ServiceDisconnect" || meth == "BSS_GAP_ServiceConnect") && par.find("service='IAP'") == std::string::npos) {
            const std::string to = "address='02:AB:CD:00:05:A8' service=";
            const bool open = meth == "BSS_GAP_ServiceConnect", brief = !open && getenv("FAKE_SHORT");
            const bool h = par == (brief ? "" : "device='PhoneCtrl' instance='Bluephone' ") + to + "'HFPGW'";
            const bool m = par == (brief ? "" : "device='MediaCtrl' instance='BlueMedia' ") + to + "'A2DP_SOURCE'";
            const bool back = getenv("FAKE_BACK") != NULL;
            if (h) hfp = open || back;
            if (m) a2dp = open || back;
            out = h || m ? e : "error=BSS_GAP_ERROR_DEFAULT";
        }
        else if (getenv("FAKE_IPHONE") && meth == "BSS_GAP_ServiceDisconnect") {
            const bool yes = bmwIap && par == "device='BtCtrl' instance='IAP1' address='02:AB:CD:00:05:A8' service='IAP'";
            if (yes) bmwIap = false;
            out = yes ? e : "error=BSS_GAP_ERROR_DEFAULT";
        }
        else if (getenv("FAKE_IPHONE") && meth == "BSS_GAP_SppUuidRegister" && par.find("name='CarPlay") == 0) {
            const bool a = par.find("type=DevA") != std::string::npos, iap = par.find("DEAFDECACAFF") != std::string::npos;
            const bool taken = (iap && (cpServer || cpClient || file(".cpkeeps"))) || (!a && *getenv("FAKE_IPHONE") != 'p'), valid = a == (par.find("uuidCon=''") == std::string::npos);
            out = taken || !valid ? "error=BSS_GAP_ERROR_DEFAULT" : e;
            if (iap && out == e) (a ? cpClient : cpServer) = true;
            if (cpServer && *getenv("FAKE_IPHONE") == 'p')
                push("EVNT " + me + " NAME=BSS_GAP_SERVICE_REQUEST name='P' address='02:AB:CD:00:05:A8' service='CarPlayIap2';");
        }
        else if (getenv("FAKE_IPHONE") && meth == "BSS_GAP_SppUuidDeregister" && par.find("name='CarPlayIap2") == 0 && file(".cpkeeps")) out = "error=BSS_GAP_ERROR_DEFAULT";
        else if (getenv("FAKE_IPHONE") && meth == "BSS_GAP_SppUuidDeregister" && par.find("name='CarPlayIap2") == 0) { out = cpServer || cpClient ? e : "error=BSS_GAP_ERROR_DEFAULT"; cpServer = cpClient = false; }
        else if (getenv("FAKE_IPHONE") && meth == "BSS_GAP_ServiceConnect" && par == "device='BtCtrl' instance='IAP1' address='02:AB:CD:00:05:A8' service='IAP'") { bmwIap = true; out = e; }
        else if (getenv("FAKE_IPHONE") && par.find("nbtcp0") != std::string::npos) {
            const char way = *getenv("FAKE_IPHONE");
            const bool out1 = par.find("DEAFDECACAFE") != std::string::npos, in1 = par.find("DEAFDECACAFF") != std::string::npos;
            const bool yes = meth == "BSS_USPP_Connect" && ((way == 'a' && out1 && cpClient) ||
                             (way == 'i' && out1 && cpClient && !bmwIap) || (way == 'p' && in1 && cpServer));
            if (yes) nodeThere();
            out = yes ? "handle=7 error=BSS_USPP_OK" : "error=BSS_USPP_ERROR_DEFAULT";
        }
        else if (meth == "BSS_GAP_SppUuidRegister" && file(".refuses")) out = "error=BSS_GAP_ERROR_DEFAULT";
        else if (meth == "BSS_GAP_SppUuidRegister") { out = reg ? "error=BSS_GAP_ERROR_DEFAULT" : e; reg = true;
            server = par.find("type=DevB") != std::string::npos && par.find("uuidCon=''") != std::string::npos; }
        else if (meth == "BSS_USPP_Connect" || meth == "BSS_GAP_ServiceConnect") {
            const bool gap = meth[4] == 'G', yes = waiting && (!gap || getenv("FAKE_GAP"));
            if (yes) { waiting = false; push(aa("BSS_GAP_SERVICE_REQUEST_COMPLETE")); }
            out = gap ? (yes ? e : "error=BSS_GAP_ERROR_DEFAULT")
                      : std::string("handle=3 error=") + (yes ? "BSS_USPP_OK" : "BSS_USPP_ERROR_DEFAULT");   // libbssservice: error:[BSS_USPP_OK, ...]
        }
        else if (meth == "BSS_GAP_SppUuidDeregister" && file(".keeps")) out = "error=BSS_GAP_ERROR_DEFAULT";
        else if (meth == "BSS_GAP_SppUuidDeregister") { out = reg ? e : "error=BSS_GAP_ERROR_DEFAULT"; reg = false; }
        else out = e;
        static bool slowed = false;
        pthread_t lt;
        if (getenv("FAKE_SLOW") && meth == getenv("FAKE_SLOW") && !slowed &&
            pthread_create(&lt, NULL, later, new std::string("RESP " + tag + " " + meth + " " + out + ";")) == 0) {
            pthread_detach(lt);
            slowed = true;
        } else if (!silent)   // the car never answers that one
            push("RESP " + tag + " " + meth + " " + out + ";");
        static int announced = 0;
        if (meth == "BSS_GAP_SppUuidRegister" && out == e && ++announced >= (getenv("FAKE_DEAF") ? atoi(getenv("FAKE_DEAF")) : 1)) {
            push("EVNT " + me + " NAME=BSS_GAP_SERVICE_REQUEST name='P' address='00:11:22:33:44:55' service='SPP';");
            helper = me;
            pthread_t t;
            ++gen;
            if (stuckSeen) stuck = false;
            if (pthread_create(&t, NULL, phone, (void*)(long)gen) == 0) pthread_detach(t);
        }
    }
    if (FILE* f = fopen((std::string(getenv("FAKE_LOG")) + ".state").c_str(), "w")) {
        for (std::map<std::string, std::string>::iterator i = st.begin(); i != st.end(); ++i)
            fprintf(f, "%s=%s ", i->first.c_str(), i->second.c_str());
        fprintf(f, "service=%d\n", reg ? 1 : 0);
        fclose(f);
    }
    pthread_mutex_unlock(&mx);
    return (int)n;
}
extern "C" int sss_read(void*, char* b, unsigned n, unsigned* len) {
    pthread_mutex_lock(&mx);
    while (q.empty()) {
        struct timespec until;
        clock_gettime(CLOCK_REALTIME, &until);
        until.tv_nsec += 100000000L;
        if (until.tv_nsec >= 1000000000L) { until.tv_nsec -= 1000000000L; ++until.tv_sec; }
        pthread_cond_timedwait(&cv, &mx, &until);
        if (q.empty() && file(".dies")) {
            unlink((std::string(getenv("FAKE_LOG")) + ".dies").c_str());
            pthread_mutex_unlock(&mx);
            return 0;
        }
    }
    std::string m = q.front();
    q.pop_front();
    pthread_mutex_unlock(&mx);
    if (m.size() > n) m.resize(n);
    memcpy(b, m.data(), m.size());
    *len = (unsigned)m.size();
    return (int)m.size();
}
