// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Required Notice: Copyright (c) 2026 nanaisu - NBT-AAD (https://github.com/Sq00ky/Supra-iDrive6-Android-Auto)
// Wireless Android Auto start on iDrive 4 - see id4_bt.hpp.
#include "id4_bt.hpp"

#include "gcf_client.hpp"
#include "hotspot.hpp"
#include "log_privacy.hpp"
#include "ram_log.hpp"
#include "spp_rereg.hpp"

#include <ctype.h>
#include <dirent.h>
#include <fcntl.h>
#include <pthread.h>
#include <sched.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <time.h>
#include <unistd.h>
#include <algorithm>

namespace nbt {

// ---------------------------------------------------------------- pure parts
std::string id4Mask(const std::string& msg) {
    static const char* const kKeys[] = { "Passphrase=", "passphrase=", "keylist=", "Key=", "pin=" };
    std::string out = msg;
    for (size_t k = 0; k < sizeof(kKeys) / sizeof(kKeys[0]); ++k) {
        size_t at = 0;
        while ((at = out.find(kKeys[k], at)) != std::string::npos) {
            const size_t v = at + strlen(kKeys[k]);
            size_t e = v;
            if (e < out.size() && (out[e] == '\'' || out[e] == '{')) {
                const char close = out[e] == '{' ? '}' : '\'';
                e = out.find(close, e + 1);
                e = e == std::string::npos ? out.size() : e + 1;
            } else {
                while (e < out.size() && out[e] != ' ' && out[e] != ',' && out[e] != ';') ++e;
            }
            out.replace(v, e - v, "(hidden)");
            at = v;
        }
    }
    return out;
}

bool id4ParseEvent(const std::string& msg, Id4Event& ev) {
    ev = Id4Event();
    if (msg.compare(0, 5, "EVNT ") != 0) return false;
    std::string v;
    if (!gcfField(msg, "NAME", v)) return false;
    ev.name = gcfUnquote(v);
    if (gcfField(msg, "address", v)) ev.address = gcfUnquote(v);
    if (gcfField(msg, "service", v)) ev.service = gcfUnquote(v);
    return !ev.name.empty();
}

std::string id4ApText(const Id4Ap& ap) {
    char b[96];
    snprintf(b, sizeof(b), "broadcast=%d\nchannel=%d\nencryption=%d\ndhcp=%d\n", ap.broadcast, ap.channel, ap.encryption, ap.dhcp);
    return "ssid=" + ap.ssid + "\nkeylist=" + ap.keylist + "\n" + b;
}

bool id4ApFromText(const std::string& text, Id4Ap& ap) {
    ap = Id4Ap();
    for (size_t a = 0, e; a < text.size() && (e = text.find('\n', a)) != std::string::npos; a = e + 1) {
        const std::string l = text.substr(a, e - a);
        const size_t q = l.find('=');
        if (q == std::string::npos) return false;
        const std::string k = l.substr(0, q), v = l.substr(q + 1);
        if (k == "ssid") ap.ssid = v;
        else if (k == "keylist") ap.keylist = v;
        else if (k == "broadcast") ap.broadcast = atoi(v.c_str());
        else if (k == "channel") ap.channel = atoi(v.c_str());
        else if (k == "encryption") ap.encryption = atoi(v.c_str());
        else if (k == "dhcp") ap.dhcp = atoi(v.c_str());
    }
    return !ap.ssid.empty() && ap.broadcast >= 0 && ap.channel >= 0 && ap.encryption >= 0 && ap.dhcp >= 0 &&
           (ap.encryption == 0 || !ap.keylist.empty());
}

int id4Int(const std::string& reply, const char* key) {
    std::string v;
    return gcfResult(reply) == 0 && gcfField(reply, key, v) && !v.empty() && v[0] >= '0' && v[0] <= '9' ? atoi(v.c_str()) : -1;
}

// libbssservice describes BSS_USPP_Connect's answer as "error:[BSS_USPP_OK, ...]" and BSS_USPP_Reject's as
// "result:[...]", so the success word can come in either field.
bool id4BtOk(const std::string& reply) {
    static const char* const kFields[] = {"error", "result"};
    for (int i = 0; i < 2; ++i) {
        std::string e;
        if (gcfField(reply, kFields[i], e)) return e == "BSS_USPP_OK" || e == "BSS_SPP_OK" || e == "BSS_GAP_ERROR_NONE";
    }
    return false;
}

std::string id4ApName(const std::string& localNameReply, const std::string& vinTail) {
    std::string v, t;
    if (gcfField(localNameReply, "name", v)) {
        v = gcfUnquote(v);
        const size_t sp = v.rfind(' ');
        if (sp != std::string::npos && v.size() - sp - 1 == 5) t = v.substr(sp + 1);
    }
    for (int round = 0; round < 2; ++round) {
        bool ok = t.size() == 5;
        for (size_t i = 0; ok && i < t.size(); ++i) ok = isdigit((unsigned char)t[i]) || (t[i] >= 'A' && t[i] <= 'Z');
        if (ok) return "Direct-BMW " + t;
        t = vinTail.size() >= 5 ? vinTail.substr(vinTail.size() - 5) : "";
    }
    return "";
}

std::string id4NewApKey(const unsigned char* raw, size_t n) {
    static const char kChars[] = "abcdefghijkmnpqrstuvwxyzABCDEFGHJKLMNPQRSTUVWXYZ23456789";
    std::string p;
    for (size_t i = 0; n && i < 16; ++i) p.push_back(kChars[raw[i % n] % (sizeof(kChars) - 1)]);
    return p;
}

bool id4ApKeyOk(const std::string& key) {
    if (key.size() < 16 || key.size() > 63) return false;
    for (size_t i = 0; i < key.size(); ++i) if (!isalnum((unsigned char)key[i])) return false;
    return true;
}

std::vector<std::string> id4List(const std::string& reply, const char* key) {
    std::vector<std::string> out;
    size_t p = reply.find(std::string(key) + "={");
    if (p == std::string::npos) return out;
    p += strlen(key) + 2;
    std::string item;
    bool quoted = false, any = false;
    for (; p < reply.size(); ++p) {
        const char c = reply[p];
        if (c == '\'') { quoted = !quoted; any = true; continue; }
        if (!quoted && (c == ',' || c == '}')) {
            if (any) out.push_back(item);
            item.clear();
            any = false;
            if (c == '}') break;
            continue;
        }
        if (!quoted && c == ' ') continue;
        item += c;
        any = true;
    }
    return out;
}

std::vector<std::string> id4Connected(const std::string& reply) {
    const std::vector<std::string> a = id4List(reply, "address_list"), c = id4List(reply, "connection_list");
    std::vector<std::string> out;
    for (size_t i = 0; i < a.size() && i < c.size(); ++i)
        if (c[i] == "BSS_GAP_CONNECTION_SERVICE_CONNECTED") out.push_back(a[i]);
    return out;
}

static const char kIphoneIap[] = "00000000-DECA-FADE-DECA-DEAFDECACAFE";    // an iPhone's iAP2 service
bool id4IsIphone(const std::string& reply) {
    const std::vector<std::string> s = id4List(reply, "service_list");
    for (size_t i = 0; i < s.size(); ++i) if (s[i] == "IAP" || strcasecmp(s[i].c_str(), kIphoneIap) == 0) return true;
    return false;
}

bool id4IapTaken(const std::string& reply) {
    const std::vector<std::string> s = id4List(reply, "service_list"), c = id4List(reply, "connection_state_list");
    for (size_t i = 0; i < s.size() && i < c.size(); ++i) if (s[i] == "IAP") return c[i] == "BSS_GAP_CONNECTED";
    return false;
}

std::vector<std::string> id4PhoneSound(const std::string& reply) {
    const std::vector<std::string> s = id4List(reply, "service_list"), c = id4List(reply, "connection_state_list");
    std::vector<std::string> on;
    for (size_t i = 0; i < s.size() && i < c.size(); ++i)
        if ((s[i].compare(0, 3, "HFP") == 0 || s[i].compare(0, 3, "HSP") == 0 || s[i].compare(0, 4, "A2DP") == 0) && c[i] == "BSS_GAP_CONNECTED")
            on.push_back(s[i]);
    return on;
}

std::string id4ApCfgText(const std::string& ssid, const std::string& pass) {
    return "[WiFi]\nSSID=" + ssid + "\nPassphrase=" + pass + "\nSecurityType=WPA2\n";
}

std::string id4StickCfgText(const std::string& ap) {
    const std::string t = "\n" + ap;
    std::string v[3];
    static const char* const kKeys[] = { "\nssid=", "\nkey=", "\nbssid=" };
    for (int i = 0; i < 3; ++i) {
        const size_t a = t.find(kKeys[i]);
        if (a == std::string::npos) return "";
        const size_t s = a + strlen(kKeys[i]);
        v[i] = t.substr(s, t.find('\n', s) - s);
    }
    std::string mac;
    for (size_t i = 0; i < v[2].size(); ++i) if (isxdigit((unsigned char)v[2][i])) mac += (char)toupper((unsigned char)v[2][i]);
    if (v[0].empty() || v[1].size() < 8 || mac.size() != 12) return "";
    return id4ApCfgText(v[0], v[1]) + "BSSID=" + mac + "\n";
}

// ---------------------------------------------------------------- the process
#ifndef NBT_ID4_RAM
#define NBT_ID4_RAM "/dev/shmem"   // the host test has its own folder
#endif

namespace {

const char kService[] = "AndroidAuto";
const char kUuid[] = "4DE17A00-52CB-11E6-BDF4-0800200C9A66";
const char kIf[] = "uap0";
const char kApCfg[] = NBT_ID4_RAM "/nbt-aad-id4-ap.cfg";   // for the daemon; also means "ready"
// The car's own settings (Id4Ap). NBT_ID4_AP_BAK moves the copy out of RAM: started with the car (rhmiapp_id4's
// autostart), a power-off mid-run would otherwise lose it; the next run then puts the settings back first.
const char* backupPath() {
    const char* e = getenv("NBT_ID4_AP_BAK");
    return e && *e ? e : NBT_ID4_RAM "/nbt-aad-id4-ap.bak";
}
#define kBackup backupPath()

// A USB Wi-Fi stick's network (nbt-wifi) in place of the hotspot: nbt-wifi's file is there while it is up, the last line is
// "end". Android Auto gets the hotspot's form of it.
const char kStickAp[] = NBT_ID4_RAM "/nbt-wifi-ap";
const char kStickCfg[] = NBT_ID4_RAM "/nbt-aad-id4-stick.cfg";
bool stickUp();

volatile sig_atomic_t g_stop = 0;
void onStop(int) { g_stop = 1; }

double up() {
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return t.tv_sec + t.tv_nsec / 1e9;
}

// New file, readable by root only from the start. lasting: on the disk for certain, whole or not at all, when this returns.
bool writePrivate(const char* path, const std::string& text, bool lasting = false) {
    const std::string to = lasting ? std::string(path) + ".new" : std::string(path);
    unlink(to.c_str());
    int fd = ::open(to.c_str(), O_WRONLY | O_CREAT | O_EXCL, 0600);
    if (fd < 0) return false;
    bool ok = write(fd, text.data(), text.size()) == (ssize_t)text.size();
    if (lasting && ok) fsync(fd);
    close(fd);
    if (lasting && ok && rename(to.c_str(), path) != 0) {   // /dev/shmem has no rename(), and nothing to lose either
        unlink(to.c_str());
        return writePrivate(path, text);
    }
    if (lasting && ok) sync();   // the new name too
    if (!ok) unlink(to.c_str());
    return ok;
}

std::string ask(GcfClient& g, const char* method, const std::string& params, int sec) {
    std::string r = g.call(method, params, sec);
    printf("[Id4Bt] [%9.3f] %s: %s\n", up(), method, r.empty() ? "no reply" : logName(id4Mask(r)).c_str());
    return r;
}

std::string num(int n) {
    char b[16];
    snprintf(b, sizeof(b), "%d", n);
    return b;
}

// NWS calls: every one names the interface.
std::string nws(GcfClient& g, const std::string& what, const std::string& params = "", int sec = 10) {
    return ask(g, ("NWS_" + what).c_str(), params + (params.empty() ? "" : " ") + "interface='" + kIf + "'", sec);
}
bool set(GcfClient& g, const std::string& what, const std::string& params, int sec = 15) {
    return gcfResult(nws(g, what, params, sec)) == 0;
}

void probe(GcfClient& g) {
    static const char* const kGet[] = { "SSID", "SSIDBroadcast", "Channel", "OperationMode", "CountryCode", "RF", "TxPower",
                                        "EncryptionMode", "AuthenticationMode", "Keylist", "MACFilter", "IntraBSSRelay",
                                        "ClientList" };
    ask(g, "NWS_IEEE80211_getMountedDriver", "ifNumber=0", 10);
    for (size_t i = 0; i < sizeof(kGet) / sizeof(kGet[0]); ++i) nws(g, std::string("IEEE80211_get") + kGet[i]);
    nws(g, "DHCP_getMode");
    ask(g, "BSS_GAP_LocalNameGet", "", 10);
    ask(g, "BSS_GAP_SupportedServicesGet", "", 10);   // services the car answers for, and which of them are enabled
    // What each known phone offers, from the car's own list.
    const std::string devs = ask(g, "BSS_GAP_DeviceListGet", "", 10);
    for (size_t i = 0; i + 17 <= devs.size(); ++i) {
        size_t n = 0;
        while (n < 17 && (n % 3 == 2 ? devs[i + n] == ':' : isxdigit((unsigned char)devs[i + n]) != 0)) ++n;
        if (n != 17) continue;
        ask(g, "BSS_GAP_ServiceListGet", "address='" + devs.substr(i, 17) + "'", 10);
        i += 16;
    }
}

// The radio goes off first, so that the car's own name and security never go on the air.
bool restoreHotspot(GcfClient& g) {
    std::string text;
    if (!readWholeFile(kBackup, text)) { printf("[Id4Bt] no copy of the car's hotspot settings: nothing to put back\n"); return true; }
    Id4Ap was;
    const std::string off = nws(g, "IEEE80211_setRF", "rf_on=0", 20);
    if (off.empty()) { printf("[Id4Bt] the car does not answer: its hotspot settings are not back\n"); return false; }
    bool ok = gcfResult(off) == 0;
    if (!id4ApFromText(text, was)) {
        // Cut off in the middle of writing it (until 1.7.6), so before the first change. Kept, it would stop every later start.
        printf("[Id4Bt] the copy of the car's hotspot settings is damaged: %s\n", ok ? "the hotspot is off, the copy is dropped" : "and the hotspot could NOT be switched off");
        if (ok) unlink(kBackup);
        return ok;
    }
    ok = set(g, "DHCP_setMode", "mode=" + num(was.dhcp)) && ok;
    ok = set(g, "IEEE80211_setEncryptionMode", "encryption=" + num(was.encryption)) && ok;
    if (was.encryption != 0) ok = set(g, "IEEE80211_setKeylist", "keyindex=0 keylist=" + was.keylist) && ok;
    ok = set(g, "IEEE80211_setSSID", "ssid=" + was.ssid) && ok;
    ok = set(g, "IEEE80211_setSSIDBroadcast", "broadcast_on=" + num(was.broadcast)) && ok;
    if (id4Int(nws(g, "IEEE80211_getChannel"), "channel") != was.channel)
        ok = set(g, "IEEE80211_setChannel", "channel=" + num(was.channel)) && ok;
    printf("[Id4Bt] the car's own hotspot settings %s\n", ok ? "are back" : "could NOT all be put back (a restart of the unit may)");
    if (ok) unlink(kBackup);
    return ok;
}

// The car checks a password against the security in force, so that comes first.
bool setOurs(GcfClient& g, const std::string& ssid, const std::string& pass, int channel) {
    return set(g, "IEEE80211_setSSID", "ssid='" + ssid + "'") &&
           set(g, "IEEE80211_setSSIDBroadcast", "broadcast_on=1") &&
           (channel <= 0 || set(g, "IEEE80211_setChannel", "channel=" + num(channel))) &&
           set(g, "IEEE80211_setEncryptionMode", "encryption=" + num(NBT_ID4_WPA2)) &&
           set(g, "IEEE80211_setKeylist", "keyindex=0 keylist={ '" + pass + "' }");
}
// Read back before anything is on the air: never an open network.
bool hasOurs(GcfClient& g, const std::string& ssid, const std::string& pass) {
    std::string v, k;
    const std::string n = nws(g, "IEEE80211_getSSID"), keys = nws(g, "IEEE80211_getKeylist");
    return gcfField(n, "ssid", v) && gcfUnquote(v) == ssid && gcfField(keys, "keylist", k) && k.find("'" + pass + "'") != std::string::npos &&
           id4Int(nws(g, "IEEE80211_getEncryptionMode"), "encryption") == NBT_ID4_WPA2;
}

bool startHotspot(GcfClient& g, int channel) {
    if (access(kBackup, F_OK) == 0) {
        printf("[Id4Bt] an earlier run did not put the hotspot back: doing that first\n");
        if (!restoreHotspot(g)) return false;
    }
    // Everything is read and understood before the first change.
    const int rf = id4Int(nws(g, "IEEE80211_getRF"), "rf_on");
    if (rf != 0) {
        printf("[Id4Bt] the car's hotspot is %s: nothing changed\n", rf > 0 ? "in use" : "not answering");
        return false;
    }
    Id4Ap was, check;
    bool whole = true;   // a text cut off at its own ' would be put back wrong
    const std::string name = nws(g, "IEEE80211_getSSID");
    if (gcfResult(name) == 0 && gcfField(name, "ssid", was.ssid)) whole = gcfWhole(name, "ssid");
    was.broadcast = id4Int(nws(g, "IEEE80211_getSSIDBroadcast"), "broadcast_on");
    was.channel = id4Int(nws(g, "IEEE80211_getChannel"), "channel");
    was.encryption = id4Int(nws(g, "IEEE80211_getEncryptionMode"), "encryption");
    was.dhcp = id4Int(nws(g, "DHCP_getMode"), "mode");
    if (was.encryption > 0) {
        const std::string keys = nws(g, "IEEE80211_getKeylist");
        if (gcfField(keys, "keylist", was.keylist)) whole = gcfWhole(keys, "keylist") && whole;
        if (gcfResult(keys) != 0) was.keylist.clear();
    }
    if (!whole) {
        printf("[Id4Bt] the car's own hotspot has a name or password with an apostrophe, which could not be put back: nothing changed\n");
        return false;
    }
    if (!id4ApFromText(id4ApText(was), check)) {
        printf("[Id4Bt] the car's hotspot answers are not what this build expects: nothing changed\n");
        return false;
    }

    unsigned char raw[18];
    int fd = ::open("/dev/urandom", O_RDONLY);
    const ssize_t got = fd >= 0 ? read(fd, raw, sizeof(raw)) : -1;
    if (fd >= 0) close(fd);
    if (got != (ssize_t)sizeof(raw)) { printf("[Id4Bt] no random numbers for a password\n"); return false; }
    // One random password per installation (NBT_ID4_AP_KEY, readable by root only): the name stays the same, so a phone
    // that kept the network would otherwise try an old password. Without the file: a new one each start.
    std::string pass;
    const char* keyFile = getenv("NBT_ID4_AP_KEY");
    if (keyFile && *keyFile && readWholeFile(keyFile, pass)) while (!pass.empty() && pass[pass.size() - 1] == '\n') pass.erase(pass.size() - 1);
    if (!id4ApKeyOk(pass)) {
        pass = id4NewApKey(raw, 16);
        if (keyFile && *keyFile && !writePrivate(keyFile, pass + "\n")) printf("[Id4Bt] cannot keep the hotspot password: a new one each start\n");
    }
    std::string tail;
    vinTail(tail);
    std::string ssid = id4ApName(ask(g, "BSS_GAP_LocalNameGet", "", 10), tail);
    if (ssid.empty()) {
        char b[32];
        snprintf(b, sizeof(b), "NBT-AA-%02X%02X", raw[16], raw[17]);
        ssid = b;
    }

    if (!writePrivate(kBackup, id4ApText(was), true)) {
        printf("[Id4Bt] cannot keep a copy of the car's settings: nothing changed\n");
        return false;
    }
    if (!setOurs(g, ssid, pass, channel)) return false;
    if (!hasOurs(g, ssid, pass)) {
        printf("[Id4Bt] the hotspot did not take our name, password or WPA2: not switched on\n");
        return false;
    }
    if (was.dhcp != 0 && !set(g, "DHCP_setMode", "mode=0")) return false;
    if (g_stop || !set(g, "IEEE80211_setRF", "rf_on=1", 30)) return false;
    if (id4Int(nws(g, "IEEE80211_getRF"), "rf_on") != 1) { printf("[Id4Bt] the hotspot did not go on\n"); return false; }
    if (!writePrivate(kApCfg, id4ApCfgText(ssid, pass))) { printf("[Id4Bt] cannot write %s\n", kApCfg); return false; }
    printf("[Id4Bt] hotspot '%s' is on (%s)\n", logName(ssid).c_str(), kIf);
    return true;
}

std::string cfgLine(const std::string& text, const char* key);

bool g_stickCfg = false;   // `run`: this process writes nbt-aad's file

bool stickUp() {
    static std::string last;
    std::string text, cfg;
    if (readWholeFile(kStickAp, text) && text.size() > 4 && text.compare(text.size() - 5, 5, "\nend\n") == 0) cfg = id4StickCfgText(text);
    if (cfg == last) return !cfg.empty();
    last = cfg;
    if (cfg.empty()) {
        if (g_stickCfg) unlink(kStickCfg);
        printf("[Id4Bt] [%9.3f] the USB Wi-Fi stick's network is gone\n", up());
        return false;
    }
    if (g_stickCfg && !writePrivate(kStickCfg, cfg)) { printf("[Id4Bt] cannot write %s\n", kStickCfg); last.clear(); return false; }
    printf("[Id4Bt] [%9.3f] the USB Wi-Fi stick's network '%s' is up, channel %s\n", up(), logName(cfgLine(text, "ssid")).c_str(), cfgLine(text, "channel").c_str());
    return true;
}
bool envOn(const char* name) { const char* e = getenv(name); return e && *e == '1'; }

int sessionUp();

// The hotspot can go off under us: in a 328i F30 after 10 to 20 minutes, why is not known, and the car does it with the ignition.
// Nobody noticed, and only Restart helped. So the car is asked every 10 s (NBT_HOTSPOT_CHECK_S, 0: never). Off twice in a row, and with
// a phone on the car's Bluetooth, which is not so in a car that is being switched off: it is switched on again. Three times at most
// until it has stayed on for 5 minutes, for a driver who does not want it, or a car that cannot. Afterwards nbt-aad needs a new
// listening socket, and nbt-carplay a new start: kBack tells them, with another text each time (main.cpp, aa.sh watch_daemon).
#ifndef NBT_HOTSPOT_STAY_S
#define NBT_HOTSPOT_STAY_S 300
#endif
const char kBack[] = NBT_ID4_RAM "/nbt-aad-id4-hotspot.back";
class HotspotWatch {
public:
    explicit HotspotWatch(int channel) : channel_(channel), every_(10), off_(0), tries_(0), looks_(0), since_(up()), pending_(0), said_(false), other_(false) {
        const char* e = getenv("NBT_HOTSPOT_CHECK_S");
        if (e && *e) every_ = atoi(e);
        next_ = up() + every_;
        unlink(kBack);
    }
    ~HotspotWatch() { unlink(kBack); }
    void pass(GcfClient& g) {
        if (every_ <= 0 || up() < next_) return;
        next_ = up() + every_;
        const int rf = id4Int(quiet(g, "getRF"), "rf_on");
        if (rf < 0) return;   // no answer: nothing is known
        if (rf) on(g); else gone(g);
    }

private:
    static std::string quiet(GcfClient& g, const char* what) {   // not in the log: every 10 s
        return g.call(std::string("NWS_IEEE80211_") + what, std::string("interface='") + kIf + "'", 2);
    }
    void tell() {
        char b[32];
        snprintf(b, sizeof(b), "%.3f\n", up());
        pending_ = 0;
        if (!writePrivate(kBack, b)) printf("[Id4Bt] cannot write %s\n", kBack);
    }
    void on(GcfClient& g) {
        if (off_) {
            printf("[Id4Bt] [%9.3f] the car's hotspot is on again, not by us\n", up());
            off_ = 0;
            since_ = pending_ = up();
        }
        said_ = false;
        // a CarPlay session that still counts as up has lived through it, or ends soon
        if (pending_ > 0 && sessionUp() != 1) tell();
        else if (pending_ > 0 && up() >= pending_ + 60) pending_ = 0;
        if (tries_ && up() >= since_ + NBT_HOTSPOT_STAY_S) tries_ = 0;
        if (++looks_ % 6 != 0 || other_) return;
        std::string cfg, v;
        if (!readWholeFile(kApCfg, cfg) || !gcfField(quiet(g, "getSSID"), "ssid", v) || gcfUnquote(v) == cfgLine(cfg, "SSID")) return;
        other_ = true;
        printf("[Id4Bt] [%9.3f] the car's hotspot is on, but has another name: '%s'\n", up(), logName(gcfUnquote(v)).c_str());
    }
    void gone(GcfClient& g) {
        if (++off_ == 1) { printf("[Id4Bt] [%9.3f] the car's hotspot has gone off, %.0f s after it went on\n", up(), up() - since_); return; }
        const char* why = tries_ >= 3 ? "it went off three times in a row" : NULL;
        if (!why && id4Connected(g.call("BSS_GAP_DeviceListGet", "", 5)).empty()) why = "no phone is on the car's Bluetooth";
        if (why) {
            if (!said_) printf("[Id4Bt] [%9.3f] the hotspot stays off: %s\n", up(), why);
            said_ = true;
            return;
        }
        said_ = false;
        ++tries_;
        const bool ok = again(g);
        printf("[Id4Bt] [%9.3f] the hotspot %s, try %d\n", up(), ok ? "is on again" : "could NOT be switched on again", tries_);
        next_ = up() + every_;
        if (!ok) return;
        off_ = 0;
        since_ = up();
        tell();
    }
    bool again(GcfClient& g) {
        std::string cfg;
        if (!readWholeFile(kApCfg, cfg)) return false;
        const std::string ssid = cfgLine(cfg, "SSID"), pass = cfgLine(cfg, "Passphrase");
        if (ssid.empty() || !id4ApKeyOk(pass)) return false;
        if (!hasOurs(g, ssid, pass)) {
            printf("[Id4Bt] the car has dropped our name, password or WPA2: set once more\n");
            if (!setOurs(g, ssid, pass, channel_) || !hasOurs(g, ssid, pass)) return false;
        }
        if (id4Int(nws(g, "DHCP_getMode"), "mode") != 0 && !set(g, "DHCP_setMode", "mode=0")) return false;
        return !g_stop && set(g, "IEEE80211_setRF", "rf_on=1", 30) && id4Int(nws(g, "IEEE80211_getRF"), "rf_on") == 1;
    }
    int channel_, every_, off_, tries_, looks_;
    double since_, pending_, next_;   // on since; when it came back by itself and nobody has been told yet
    bool said_, other_;
};

bool announce(GcfClient& g);

bool registerService(GcfClient& g) {
    static const char* const kEvents[] = { "BSS_GAP_SERVICE_REQUEST", "BSS_GAP_SERVICE_REQUEST_COMPLETE",
                                           "BSS_GAP_SERVICE_REQUEST_ERROR" };
    // One call per name: a name the car does not know must not cost us the others.
    bool request = false;   // without the request there is nothing to accept
    for (size_t i = 0; i < sizeof(kEvents) / sizeof(kEvents[0]); ++i)
        if (id4BtOk(ask(g, "BSS_GAP_RegisterEvents", std::string("event_list={ '") + kEvents[i] + "' }", 10)) && i == 0) request = true;
    return request;
}

// Android Auto and CarPlay are switched on and off separately (aa.sh), the hotspot is for both: Android Auto is only
// announced while this file is there. No name given: always. The word "stick" in it: over a USB Wi-Fi stick, so only while
// its network is there.
bool aaWanted() {
    const char* f = getenv("NBT_ID4_AA_FLAG");
    std::string s;
    if (!f || !*f) return true;
    if (access(f, F_OK) != 0) return false;
    return !readWholeFile(f, s) || s.compare(0, 5, "stick") != 0 || stickUp();
}

// The car's router has ended our connection: made anew, after 5 s each at first, later once a minute. True: it is there again,
// and what was registered has to be registered again. The hotspot and a phone's session on it do not need it meanwhile.
bool connectionBack(GcfClient& g) {
    static double next = 0;
    static int tries = 0;
    if (up() < next) return false;
    next = up() + (++tries < 6 ? 5 : 60);
    std::string why;
    const bool ok = g.reopen(why);
    printf("[Id4Bt] [%9.3f] the car's connection service had closed the connection: %s\n", up(), ok ? "connected again" : why.c_str());
    return ok;
}

std::string serviceRecord() { return std::string("name='") + kService + "' uuidReg='" + kUuid + "' uuidCon='' type=DevB"; }

bool withdraw(GcfClient& g) { return id4BtOk(ask(g, "BSS_GAP_SppUuidDeregister", std::string("name='") + kService + "'", 20)); }

bool announce(GcfClient& g) {
    // DevB: the car opens an RFCOMM server the phone connects to, and uuidCon has to be empty. DevA only publishes the
    // record and expects the car to call the phone (libbssservice's SPPDRV_Uspp_Init): the phone then finds the service,
    // says it is connecting, and reaches nothing (seen in the car, 2026-12-14).
    const std::string p = serviceRecord();
    if (id4BtOk(ask(g, "BSS_GAP_SppUuidRegister", p, 20))) return true;
    // Left over from a run that was killed: take it away and try once more.
    withdraw(g);
    return id4BtOk(ask(g, "BSS_GAP_SppUuidRegister", p, 20));
}

// Says yes to the phone. Connectivity hears the same event and says no to every service it does not know, 2 to 3 ms
// later (its handler: calls, music, browsing and input devices only). Once accepted, its refusal finds nothing waiting
// and does nothing; the other way round ours does nothing and the phone asks again some 5 s later. So the answer goes
// out before anything else, and straight to the serial service: BSS_GAP_ServiceConnect goes there over two more
// programs' queues (BtCtrl) and always came too late (4 tries in the car, 2026-12-14). Who accepted makes no difference
// to the Bluetooth service: it closes the phone's request when the link is up, not when BSS_GAP_ServiceConnect is done.
std::string acceptLink(GcfClient& g, const Id4Event& ev, bool direct) {
    if (direct)
        return g.call("BSS_USPP_Connect", "instance='" NBT_ID4_INSTANCE "' address='" + ev.address + "' uuid='" + kUuid + "'", 5);
    return g.call("BSS_GAP_ServiceConnect", "device='BtCtrl' instance='" NBT_ID4_INSTANCE "' address='" + ev.address +
                                                "' service='" + ev.service + "'", 5);
}

// What came in while a slow answer was on its way is old: the car has refused those requests by now, and the phone
// asks again by itself. Answering them one after another, each as slowly, would only fall further behind.
int dropStale(GcfClient& g) {
    int n = 0;
    std::string m;
    Id4Event e;
    while (g.event(m, 0))   // only what was kept during the call
        if (id4ParseEvent(m, e) && e.name == "BSS_GAP_SERVICE_REQUEST" && e.service == kService) ++n;
    return n;
}

// The answer has to be quick (acceptLink). This process sleeps unless the car sends something.
void hurry() {
#ifdef __QNX__
    struct sched_param sp;
    int pol = 0;
    const char* e = getenv("NBT_ID4_PRIO");
    const int want = e && *e ? atoi(e) : 30;
    if (want < 1 || want > 60 || pthread_getschedparam(pthread_self(), &pol, &sp) != 0) return;
    const int was = sp.sched_priority;
    sp.sched_priority = want;
    const int r = pthread_setschedparam(pthread_self(), pol, &sp);
    printf("[Id4Bt] priority %d -> %d: %s\n", was, want, r == 0 ? "ok" : strerror(r));
#endif
}

// Names in /dev. If the link turns up under another name than /dev/<instance>, the log says which.
std::string devNames() {
    std::string r = " ";
    if (DIR* d = opendir("/dev")) {
        while (struct dirent* e = readdir(d)) r += std::string(e->d_name) + " ";
        closedir(d);
    }
    return r;
}
std::string newNames(const std::string& before, const std::string& now) {
    std::string r;
    for (size_t a = 1, b; (b = now.find(' ', a)) != std::string::npos; a = b + 1) {
        const std::string n = now.substr(a, b - a);
        if (!n.empty() && before.find(" " + n + " ") == std::string::npos) r += (r.empty() ? "" : ", ") + n;
    }
    return r.empty() ? "none" : r;
}

// An answer of the car for the log, without the phone's address.
std::string answerText(const std::string& reply, const std::string& address) {
    std::string r = id4Mask(reply);
    for (size_t at; !address.empty() && (at = r.find(address)) != std::string::npos;) r.replace(at, address.size(), "(phone)");
    return r.empty() ? "no reply" : r;
}

void dropLink(GcfClient& g, std::string& linked, std::string& handle) {
    if (!linked.empty() && !handle.empty()) g.call("BSS_USPP_Disconnect", "handle=" + handle, 10);
    else if (!linked.empty()) g.call("BSS_GAP_ServiceDisconnect", "address='" + linked + "' service='" + kService + "'", 10);
    linked.clear();
    handle.clear();
}

// The service taken back and announced again. A car that refuses is asked again in 10 s: the hotspot stays on, a phone may be using it.
// A car that does not take it back either still has it, or has forgotten it: with the ignition switched off while the head unit
// stayed on (NBTevo_D15252I, 2027-01-01) every SppUuidDeregister failed from then on, and no phone found us until Restart. So it is
// announced all the same: a car that still has it refuses, and nothing has changed. True: it had forgotten it.
bool anew(GcfClient& g, bool& registered, bool& events, double& retry) {
    if (!withdraw(g)) {
        if (!id4BtOk(ask(g, "BSS_GAP_SppUuidRegister", serviceRecord(), 20))) return false;
        printf("[Id4Bt] [%9.3f] the car had forgotten the service: announced again\n", up());
        events = registerService(g);        // perhaps forgotten too; without them nobody says yes to the phone
        if (!events) retry = up() + 10;
        return true;
    }
    registered = announce(g);
    if (registered) return false;
    retry = up() + 10;
    printf("[Id4Bt] [%9.3f] the car refused the service: again in 10 s\n", up());
    return false;
}

int run(GcfClient& g, int channel) {
    const std::string devBefore = devNames();
    bool nodeSeen = false;
    std::string linked;   // address of the phone whose link we accepted
    std::string handle;   // and the serial service's number for it, when accepted there
    const char* how = getenv("NBT_ID4_ACCEPT");   // gap: only the long way
    const bool gapOnly = how && !strcmp(how, "gap");
    int tries = 0;
    bool registered = false;
    // NBT_ID4_HOTSPOT=0: both phones use a USB Wi-Fi stick or a cable; the car's hotspot is left alone then
    const char* hs = getenv("NBT_ID4_HOTSPOT");
    const bool hotspot = !hs || *hs != '0';
    bool ok = hotspot ? startHotspot(g, channel) : access(kBackup, F_OK) != 0 || restoreHotspot(g);
    g_stickCfg = true;
    unlink(kStickCfg);
    if (ok && !g_stop) ok = registerService(g);
    if (ok && !g_stop && aaWanted()) ok = registered = announce(g);
    if (registered) printf("[Id4Bt] ready: Android Auto is announced over Bluetooth, waiting for the phone\n");
    else if (ok) printf("[Id4Bt] ready: %s\n", hotspot ? "the hotspot is on, Android Auto is off" : "Android Auto is announced when the USB Wi-Fi stick's network is up");
    // A phone that is connected for calls and music does not look for new services by itself: it opens the link only
    // when the service is announced while it is connected (spp_rereg.hpp).
    // So: announced again every few seconds until the phone asks.
    const int base = sppReregBaseSec(), hold = sppReregHoldSec();
    int round = 0;
    double next = up() + base, grace = 0;   // grace: the link's node needs a moment to appear
    double retry = 0;                       // the next try to announce it after it was switched on or refused
    double offAgain = 0;                    // the next try to take it back after Android Auto was switched off
    // After a link that ended, a car (NBTevo_E16382A, 2026-12-30) refused the same phone five times, for 31 s. Why is not
    // known. So the ended link is closed on our side too, and the first refusal after it makes the service new, once:
    // more often would only take it away under a phone that asks every 5 s.
    bool afterLink = false;                 // no refusal since the last link ended
    double renew = 0;                       // when to do that, 0: not
    std::string lateFor;                    // a phone whose link was accepted without an answer so far
    const char* lateCall = "BSS_USPP_Connect";
    bool events = true;                     // the car tells us of a phone that asks (false: after a lost connection, not yet)
    HotspotWatch watch(channel);
    while (ok && !g_stop) {
        ramlog::startAgain();
        if (hotspot && !g.dead()) watch.pass(g);
        std::string m;
        const bool got = g.event(m, 0.5);
        if (g.dead()) {
            if (connectionBack(g)) { registered = events = false; retry = 0; lateFor.clear(); }
            continue;
        }
        if (!events && up() >= retry && !(events = registerService(g))) { retry = up() + 10; continue; }
        if (registered && !aaWanted()) {
            if (up() < offAgain) continue;
            dropLink(g, linked, handle);
            lateFor.clear();
            // a car that has forgotten it refuses this too (see anew()): then it is announced once, to be taken back
            registered = !withdraw(g) && !(id4BtOk(ask(g, "BSS_GAP_SppUuidRegister", serviceRecord(), 20)) && withdraw(g));
            printf("[Id4Bt] [%9.3f] Android Auto switched off: %s\n", up(), registered ? "the car did NOT take the service back" : "not announced any more");
            if (registered) next = offAgain = up() + 10;
            continue;
        }
        offAgain = 0;
        if (!registered && aaWanted() && up() >= retry) {
            registered = announce(g);
            printf("[Id4Bt] [%9.3f] Android Auto switched on: %s\n", up(), registered ? "announced" : "the car refused it, again in 10 s");
            retry = up() + 10;
            nodeSeen = afterLink = false;
            renew = 0;
            round = 0;
            next = up() + base;
            continue;
        }
        // The car's yes came after our wait for it: the link is there all the same. Not known here, the service would be
        // taken away under the phone, and the link never closed.
        std::string lateReply;
        if (!lateFor.empty() && linked.empty() && g.late(lateCall, lateReply)) {
            const bool yes = id4BtOk(lateReply);
            printf("[Id4Bt] [%9.3f] the car's late answer: %s\n", up(), answerText(lateReply, lateFor).c_str());
            if (yes) {
                linked = lateFor;
                grace = up() + 10;
                handle.clear();
                if (!strcmp(lateCall, "BSS_USPP_Connect")) gcfField(lateReply, "handle", handle);
                tries = 0;
                afterLink = false;
                renew = 0;
                lateFor.clear();
            }
        }
        // The link, checked on every pass: with a busy car a quiet half second may never come.
        if (!linked.empty()) {
            if (access("/dev/" NBT_ID4_INSTANCE, F_OK) == 0) nodeSeen = true;
            else if (up() >= grace) {
                if (nodeSeen) printf("[Id4Bt] [%9.3f] the phone's link has ended\n", up());
                else printf("[Id4Bt] [%9.3f] accepted, but /dev/%s never appeared; new in /dev since the start: %s\n", up(),
                            NBT_ID4_INSTANCE, newNames(devBefore, devNames()).c_str());
                if (!handle.empty())
                    printf("[Id4Bt] [%9.3f] closed on our side too: %s\n", up(),
                           answerText(g.call("BSS_USPP_Disconnect", "handle=" + handle, 2), linked).c_str());
                nodeSeen = false;
                linked.clear();
                handle.clear();
                afterLink = true;
                round = 0;
                next = up() + base;   // not sooner: a phone that is just joining the Wi-Fi has closed this link too
            }
        }
        // Also checked on every pass, for the same reason.
        if (renew > 0 && up() >= renew) {
            renew = 0;
            if (registered && base > 0 && linked.empty()) {
                printf("[Id4Bt] [%9.3f] refused after a link that ended: the service is announced anew\n", up());
                if (anew(g, registered, events, retry)) round = 0;
                next = up() + sppReregIntervalSec(++round, base);
            }
        }
        if (!got) {
            if (!linked.empty()) continue;
            if (registered && base > 0 && up() >= next) {
                // refused while a phone is on it: then it is still announced, and stays so. Forgotten by the car: the fast rounds again
                if (anew(g, registered, events, retry)) round = 0;
                next = up() + sppReregIntervalSec(++round, base);
            }
            continue;
        }
        Id4Event ev;
        if (!id4ParseEvent(m, ev)) continue;
        const double seen = up();
        std::string r;
        bool direct = false;
        const bool asks = registered && ev.name == "BSS_GAP_SERVICE_REQUEST" && ev.service == kService && !ev.address.empty();
        if (asks) {
            direct = !gapOnly && tries % 4 != 3;   // after three refusals the long way once, in case this car differs
            ++tries;
            r = acceptLink(g, ev, direct);         // before the log: see there
        }
        const double answered = up();
        const int stale = answered - seen > 0.2 ? dropStale(g) : 0;
        printf("[Id4Bt] [%9.3f] %s service='%s'\n", seen, ev.name.c_str(), ev.service.c_str());
        if (ev.service != kService) {
            // calls or music have just connected: a fresh start for the fast rounds, once that has settled
            if (ev.name == "BSS_GAP_SERVICE_REQUEST_COMPLETE" && linked.empty()) { round = 0; next = up() + base; }
            continue;
        }
        next = up() + hold;   // it sees the service and tries again by itself: do not take it away
        if (!asks) continue;
        std::string e = "no reply";
        if (!gcfField(r, "result", e)) gcfField(r, "error", e);
        if (id4BtOk(r)) {
            linked = ev.address;
            grace = up() + 10;
            handle.clear();
            if (direct) gcfField(r, "handle", handle);
            tries = 0;
            afterLink = false;
            renew = 0;
            lateFor.clear();
            for (std::string old; g.late(lateCall, old);) {}   // of the tries before this one
        } else if (afterLink) {
            afterLink = false;
            renew = up() + (r.empty() ? 10 : 1);   // no answer yet: it may still come
        }
        if (r.empty()) {
            lateFor = ev.address;
            lateCall = direct ? "BSS_USPP_Connect" : "BSS_GAP_ServiceConnect";
        }
        printf("[Id4Bt] [%9.3f] accepting the phone's link (%s, %.1f ms): %s; /dev/%s %s\n", answered,
               direct ? "direct" : "gap", (answered - seen) * 1000, e.c_str(), NBT_ID4_INSTANCE,
               access("/dev/" NBT_ID4_INSTANCE, F_OK) == 0 ? "is there" : "is not there");
        if (linked.empty()) printf("[Id4Bt] the car's whole answer: %s\n", answerText(r, ev.address).c_str());
        if (stale) printf("[Id4Bt] %d older request(s) from the phone left unanswered: refused by the car by now\n", stale);
    }
    if (g.dead()) { std::string why; g.reopen(why); }   // the car's settings have to go back
    if (registered) {
        dropLink(g, linked, handle);
        if (!withdraw(g)) ok = false;
    }
    unlink(kApCfg);
    unlink(kStickCfg);
    if (access(kBackup, F_OK) == 0 && !restoreHotspot(g)) ok = false;
    printf("[Id4Bt] ended %s\n", ok ? "cleanly" : "with errors, see above");
    return ok ? 0 : 1;
}

// ---- wireless CarPlay ------------------------------------------------------------------------------------------------
// The iPhone has an iAP2 service of its own (kIphoneIap), and an accessory that does wireless CarPlay shows two: iAP2 for
// the phone to call, and CarPlay's, which only has to be there. Which side calls first differs between the published
// projects. iDrive 4's Bluetooth takes only ONE service that phones can call (DevB; a second one is refused, whatever its
// name or UUID: tried on the unit 2026-12-15), and that is Android Auto's. Services of the other kind (DevA: published,
// and the car calls) fit next to it, so CarPlay's two are of that kind and a connected iPhone is called.
// The car lists the iPhone's iAP2 service as 'IAP', and BMW's music program (io-fs-media, /dev/IAP1) takes it as soon as the
// phone is there. A phone has one such link: calling is refused until BMW's is closed, and works right after (iPhone 17 Pro
// Max, 2026-12-15). While we have it, iDrive cannot play the iPhone either: no music, no directions voice (calls are not
// touched). CarPlay needs the link only to start, then it goes on over the hotspot; so once the session is up the link is
// closed and BMW gets it back, and the sound is the car's Bluetooth audio, as with Android Auto (seen the same day: the
// link ended by itself, CarPlay stayed, the music came). Gone with it: what the iPhone says over this link (song, route).
// NBT_ID4_CP_SERVER=1 (a test, with Android Auto off): the kind the iPhone can call, without CarPlay's own mark.
const char kCpService[] = "CarPlayIap2";
const char kCpUuid[] = "00000000-DECA-FADE-DECA-DEAFDECACAFF";
const char kCpMark[] = "CarPlayMark";
const char kCpMarkUuid[] = "EC884348-CD41-40A2-9727-575D50BF1FD3";
const char kCpCfg[] = NBT_ID4_RAM "/nbt-aad-id4-cp.cfg";   // for nbt-carplay; holds the hotspot's password
#ifndef NBT_ID4_DEV
#define NBT_ID4_DEV "/dev"   // the host test has its own folder
#endif
#define CP_NODE NBT_ID4_DEV "/" NBT_ID4_CARPLAY_INSTANCE

std::string cfgLine(const std::string& text, const char* key) {   // also stickUp()'s
    const std::string k = std::string("\n") + key + "=";
    const std::string t = "\n" + text;
    const size_t a = t.find(k);
    if (a == std::string::npos) return "";
    const size_t v = a + k.size(), e = t.find('\n', v);
    return t.substr(v, e == std::string::npos ? std::string::npos : e - v);
}

bool registerOne(GcfClient& g, const char* name, const std::string& rest) {
    const std::string p = std::string("name='") + name + "' " + rest;
    if (id4BtOk(ask(g, "BSS_GAP_SppUuidRegister", p, 20))) return true;
    ask(g, "BSS_GAP_SppUuidDeregister", std::string("name='") + name + "'", 20);   // left over from a killed run
    return id4BtOk(ask(g, "BSS_GAP_SppUuidRegister", p, 20));
}

bool cpServer() { const char* s = getenv("NBT_ID4_CP_SERVER"); return s && *s == '1'; }
std::string cpRecord() {
    return std::string("uuidReg='") + kCpUuid + "' uuidCon='" + (cpServer() ? "' type=DevB" : std::string(kIphoneIap) + "' type=DevA");
}
bool registerCarplay(GcfClient& g, bool served = false) {   // served: the service is announced already, only the mark is missing
    const bool server = cpServer();
    if (!served) served = registerOne(g, kCpService, cpRecord());
    // nothing is ever called for the mark: the second number only has to be there
    const bool marked = !server && registerOne(g, kCpMark, std::string("uuidReg='") + kCpMarkUuid +
                                                               "' uuidCon='EC884348-CD41-40A2-9727-575D50BF1FD4' type=DevA");
    printf("[Id4Cp] %s: iAP2 service %s, CarPlay mark %s\n", served ? "ready" : "NOT ready", served ? "announced" : "REFUSED by the car",
           marked ? "announced" : server ? "left out" : "REFUSED by the car");
    return served;
}

// The car may have forgotten these two as well (see anew()): then it does not take back what it does not have, takes it
// anew, and the events are asked for again. What is still there is taken back and announced again; what it neither takes back nor anew is
// still there too, and stays. True: it is announced.
bool renewCarplay(GcfClient& g, const char* why, bool served) {
    const bool there = id4BtOk(ask(g, "BSS_GAP_SppUuidDeregister", std::string("name='") + kCpService + "'", 20));
    if (g_stop) return served;
    if (!there && !id4BtOk(ask(g, "BSS_GAP_SppUuidRegister", std::string("name='") + kCpService + "' " + cpRecord(), 20))) {
        printf("[Id4Cp] [%9.3f] %s: the car takes CarPlay's service neither back nor anew, it stays as it is\n", up(), why);
        return served;
    }
    printf("[Id4Cp] [%9.3f] %s: CarPlay is announced anew%s\n", up(), why, there ? "" : " (the car had forgotten it)");
    if (!there) registerService(g);
    return registerCarplay(g, !there);
}

// `services` = the car's list for this phone, fresh. Called at once after BMW's link is closed, before BMW takes it again.
std::string callPhone(GcfClient& g, const std::string& address, const std::string& services) {
    if (id4IapTaken(services)) {
        const bool freed = id4BtOk(ask(g, "BSS_GAP_ServiceDisconnect", "device='BtCtrl' instance='IAP1' address='" + address + "' service='IAP'", 10));
        printf("[Id4Cp] [%9.3f] BMW's music program holds the iPhone's link: %s\n", up(), freed ? "closed" : "could NOT be closed");
    }
    return ask(g, "BSS_USPP_Connect", "instance='" NBT_ID4_CARPLAY_INSTANCE "' address='" + address + "' uuid='" + kIphoneIap + "'", 25);
}

// nbt-aad's record: "connected ... <kind>" while a phone's session is up. 0 none, 1 CarPlay, 2 Android Auto.
int sessionUp() {
    std::string s;
    if (!readWholeFile(NBT_ID4_RAM "/nbt-aad-state", s) || s.compare(0, 10, "connected ") != 0) return 0;
    while (!s.empty() && (s[s.size() - 1] == '\n' || s[s.size() - 1] == ' ')) s.erase(s.size() - 1);
    return s.size() > 8 && s.compare(s.size() - 8, 8, " carplay") == 0 ? 1 : 2;
}
// The link goes back to BMW as soon as the session is up (with 8 s the sound came late). Should a session
// end within kTooSoonS of that, the next ones keep the link for kHoldS first, which worked on the car.
const double kHoldS = 8, kTooSoonS = 20;
// How often the car's sound links to the iPhone are looked at while CarPlay has the sound.
const double kLookS = 0.2;

// CarPlay with its own sound and calls (nbt-carplay --sound; its flag file is there from the session's start to its end). The
// car's hands-free and music links to the same iPhone would take the calls and the microphone, so they are closed while such
// a session runs, again whenever they come back, and asked for again after it. The iPhone ends its iAP2 link too
// as soon as both are closed; nbt-carplay goes on with it inside the session (carplay/cp_iap2_air.c).
const char kRelink[] = NBT_ID4_RAM "/nbt-carplay-relink";   // nbt-carplay asks for a new link
const char kSoundFlag[] = NBT_ID4_RAM "/nbt-carplay-sound";
const char kTelFile[] = NBT_ID4_RAM "/nbt-carplay-tel-phone";
// For nbt-aad, which unticks this iPhone in the car's Bluetooth settings meanwhile, so that the links stay away
// (car/phone_link.hpp): its address, then "tel" while our iAP2 link over Bluetooth is alive (it needs "Audio"), else "both".
// The closing here goes on: until the ticks are off, and in a car that does not take them off.
const char kBtPhone[] = NBT_ID4_RAM "/nbt-carplay-bt-phone";
const char kTicksOff[] = NBT_ID4_RAM "/nbt-aad-phone-off";      // nbt-aad's answer: "tel" or "both" is off now
bool ticksOff(bool both) {
    std::string s;
    return readWholeFile(kTicksOff, s) && (!both || s.compare(0, 4, "both") == 0);
}
class PhoneSound {
public:
    PhoneSound() : next_(0), over_(0), tries_(0), closed_(0), told_(false), timesFrom_(0) {}
    ~PhoneSound() { file(false); tell(""); }
    bool off() const { return !off_.empty(); }
    // data: our iAP2 link over Bluetooth is alive
    void pass(GcfClient& g, bool wanted, const std::string& phone, bool data) {
        tell(!wanted || phone.empty() ? std::string() : phone + (data ? " tel\n" : " both\n"));
        if (wanted) {
            over_ = 0;
            tries_ = 0;
            if (phone.empty() || up() < next_) return;
            phone_ = phone;
            const std::string list = g.call("BSS_GAP_ServiceListGet", "address='" + phone_ + "'", 10);
            const std::vector<std::string> on = id4PhoneSound(list);
            bool tel = false;
            bool all = true;
            for (size_t i = 0; i < on.size(); ++i) { all = close(g, on[i]) && all; tel = tel || on[i][0] == 'H'; }
            if (!tel && (id4BtOk(list) || ticksOff(true))) file(true);   // no list of an iPhone that is off the car's Bluetooth
            // The links come back within one or two seconds, all the time. An iPhone that has the music link for some seconds moves
            // its music there, and Siri goes to the hands-free link much sooner: CarPlay's sound stops (MINI F54, 2026-12; until
            // 1.7.1 a link could be there for 3 seconds before it was seen). So a link that is back is closed at once.
            next_ = up() + (all ? kLookS : 0.5);
            times(false);
            return;
        }
        times(true);
        if (off_.empty()) { file(false); return; }
        if (over_ == 0) { over_ = up(); next_ = up() + 4; }   // another session may follow at once
        if (ticksOff(false) && up() < over_ + kTicksS) { next_ = up() + 4; return; }   // nbt-aad gives them back and connects them
        if (up() < next_) return;
        next_ = up() + 8;
        const std::vector<std::string> on = id4PhoneSound(g.call("BSS_GAP_ServiceListGet", "address='" + phone_ + "'", 10));
        for (size_t i = 0; i < off_.size();) {
            if (std::find(on.begin(), on.end(), off_[i]) == on.end()) { ++i; continue; }
            printf("[Id4Cp] [%9.3f] the car has the iPhone's %s again\n", up(), off_[i].c_str());
            off_.erase(off_.begin() + i);
        }
        if (off_.empty()) return;
        if (++tries_ > 3) {
            printf("[Id4Cp] [%9.3f] the car did not get all of the iPhone's sound back: the iPhone connects it by itself, or the driver\n", up());
            off_.clear();
            return;
        }
        reopen(g);
    }
    void reopen(GcfClient& g) {
        file(false);
        for (size_t i = 0; i < off_.size(); ++i) ask(g, "BSS_GAP_ServiceConnect", args(off_[i], true), 8);
    }

private:
    enum { kTicksS = 40 };
    void tell(const std::string& text) {
        if (text == said_) return;
        said_ = text;
        if (text.empty()) unlink(kBtPhone);
        else if (!writePrivate(kBtPhone, text)) said_.clear();
    }
    // The iPhone's address, there while the car's telephone link to it is off for CarPlay: nbt-aad then shows it as connected in
    // iDrive (car/phone_show.hpp), if the driver wants that.
    void file(bool on) {
        if (on == told_) return;
        told_ = on;
        if (!on) unlink(kTelFile);
        else if (!writePrivate(kTelFile, phone_ + "\n")) told_ = false;
    }
    // the forms of BMW's own programs: hands-free belongs to PhoneCtrl, music to MediaCtrl; second try without them
    std::string args(const std::string& service, bool full) const {
        const bool music = service.compare(0, 4, "A2DP") == 0;
        return (full ? std::string(music ? "device='MediaCtrl' instance='BlueMedia' " : "device='PhoneCtrl' instance='Bluephone' ") : std::string()) +
               "address='" + phone_ + "' service='" + service + "'";
    }
    bool close(GcfClient& g, const std::string& service) {
        const bool tell = ++closed_ <= 20;   // then only a count: this goes on for a whole drive, and the log is in RAM
        bool ok = disconnect(g, args(service, true), tell);
        const bool first = ok;
        if (!ok) ok = disconnect(g, args(service, false), tell);
        if (!tell) {
            char t[24];
            snprintf(t, sizeof t, " %.1f%c%s", up(), service[0], ok ? "" : "!");
            if (times_.empty()) timesFrom_ = up();
            times_ += t;
        }
        if (tell)
            printf("[Id4Cp] [%9.3f] CarPlay has sound and calls: the car's %s link to the iPhone %s%s\n", up(), service.c_str(),
                   ok ? "closed" : "could NOT be closed", ok && !first ? " (short form)" : "");
        if (std::find(off_.begin(), off_.end(), service) == off_.end()) off_.push_back(service);
        return ok;
    }
    // after the first 20: one line a minute with the times (H hands-free, A music, ! not closed), to compare with nbt-carplay's log
    void times(bool now) {
        if (times_.empty() || (!now && up() < timesFrom_ + 60)) return;
        printf("[Id4Cp] [%9.3f] the car's links to the iPhone came back, %d so far, closed at%s\n", up(), closed_, times_.c_str());
        times_.clear();
    }
    static bool disconnect(GcfClient& g, const std::string& params, bool tell) {
        return id4BtOk(tell ? ask(g, "BSS_GAP_ServiceDisconnect", params, 8) : g.call("BSS_GAP_ServiceDisconnect", params, 8));
    }
    std::string phone_;
    std::vector<std::string> off_;
    double next_, over_;
    int tries_, closed_;
    bool told_;
    std::string times_, said_;
    double timesFrom_;
};

// The iPhone of the running CarPlay session has left the car's Bluetooth (its owner switched it off, or walks away): the file
// says so to nbt-aad, which then lets an Android phone that connects take over (since 1.7, as the NBT's 2.3). No iPhone at
// all may be connected, in two answers in a row at least; an answer that is missing or an error counts for nothing.
// With CarPlay's own sound our link is the only one left: should the iPhone close that by itself, it looks the same. Once
// nbt-aad has taken the iPhone off the car's Bluetooth for CarPlay, nothing can be told from this, and the file is not there.
const char kAwayFlag[] = NBT_ID4_RAM "/nbt-carplay-alone";
class IphoneAway {
public:
    IphoneAway() : next_(0), since_(0), told_(false) { unlink(kAwayFlag); }
    ~IphoneAway() { unlink(kAwayFlag); }
    void pass(GcfClient& g, bool session, bool met) {   // met: this program has had an iPhone on Bluetooth
        if (!session || !met || ticksOff(true)) { since_ = 0; tell(false); return; }
        if (up() < next_) return;
        next_ = up() + 3;
        const std::string devs = g.call("BSS_GAP_DeviceListGet", "", 10);
        if (!id4BtOk(devs)) return;
        const std::vector<std::string> on = id4Connected(devs);
        bool there = false;
        for (size_t i = 0; i < on.size() && !there; ++i)
            there = on[i] == last_ || id4IsIphone(g.call("BSS_GAP_ServiceListGet", "address='" + on[i] + "'", 10));
        if (there) { since_ = 0; tell(false); }
        else if (since_ == 0) since_ = up();
        else if (up() >= since_ + 2.5) tell(true);
    }
    void known(const std::string& address) { last_ = address; }
private:
    void tell(bool away) {
        if (away == told_) return;
        told_ = away;
        if (!away) { unlink(kAwayFlag); return; }
        const int fd = open(kAwayFlag, O_WRONLY | O_CREAT, 0600);
        if (fd >= 0) close(fd);
        printf("[Id4Cp] [%9.3f] the iPhone is off the car's Bluetooth: an Android phone may take over from CarPlay\n", up());
    }
    std::string last_;
    double next_, since_;
    bool told_;
};

int runCarplay(GcfClient& g) {
    std::string ap;
    const bool stick = envOn("NBT_ID4_CP_STICK");   // over a USB Wi-Fi stick: nbt-carplay has its network from nbt-wifi
    while (!stick && !g_stop && !readWholeFile(kApCfg, ap)) usleep(500000);   // `run` writes it when the hotspot is on
    if (g_stop) return 0;
    const int channel = stick ? 0 : id4Int(nws(g, "IEEE80211_getChannel"), "channel");
    const std::string addr = ask(g, "BSS_GAP_LocalAddressGet", "", 10), nm = ask(g, "BSS_GAP_LocalNameGet", "", 10);
    std::string bt, name;
    gcfField(addr, "address", bt);
    gcfField(nm, "name", name);
    const std::string cfg = (stick ? std::string() : "ssid=" + cfgLine(ap, "SSID") + "\nkey=" + cfgLine(ap, "Passphrase") + "\nchannel=" +
                            num(channel) + "\n") + "bt=" + gcfUnquote(bt) + "\nname=" + gcfUnquote(name) + "\n";
    if ((!stick && channel <= 0) || !writePrivate(kCpCfg, cfg)) {
        printf("[Id4Cp] cannot write %s (channel %d)\n", kCpCfg, channel);
        return 1;
    }
    registerService(g);
    bool served = registerCarplay(g);
    double again = up() + 10;

    std::string handle, phone, lastList;
    bool noneSaid = false;
    bool linked = false, seen = false;
    int refused = 0, restarts = 0;           // calls that did not work, and starts of CarPlay, since the last one that did
    double next = up() + 4, grace = 0, since = 0, handedAt = 0, hold = 0;
    int bmwTries = 0;
    PhoneSound sound;
    IphoneAway away;
    bool looks = false;                      // CarPlay's own sound: the car's links are looked at more often
    while (!g_stop) {
        ramlog::startAgain();
        std::string m;
        const bool got = g.event(m, looks ? kLookS : 0.5);
        if (g.dead()) {
            if (connectionBack(g)) { registerService(g); served = registerCarplay(g); again = up() + 10; }
            continue;
        }
        const int session = sessionUp();
        const bool own = session == 1 && access(kSoundFlag, F_OK) == 0;   // CarPlay's own sound
        if (own && phone.empty()) {   // we were started in the middle of a session
            const std::vector<std::string> on = id4Connected(g.call("BSS_GAP_DeviceListGet", "", 10));
            for (size_t i = 0; i < on.size() && phone.empty(); ++i)
                if (id4IsIphone(g.call("BSS_GAP_ServiceListGet", "address='" + on[i] + "'", 10))) phone = on[i];
        }
        looks = own;
        sound.pass(g, own, phone, linked);
        away.known(phone);
        away.pass(g, session == 1, !phone.empty());
        if (session == 1) { if (since == 0) since = up(); restarts = 0; }
        else {
            if (since > 0 && handedAt > 0 && hold == 0 && up() < handedAt + kTooSoonS) {
                hold = kHoldS;
                printf("[Id4Cp] [%9.3f] CarPlay ended right after the link was closed: kept for %.0f s from now on\n", up(), hold);
            }
            since = handedAt = 0;
            bmwTries = 0;
        }
        if (linked && !own && since > 0 && up() >= since + hold) {
            bool ok = id4BtOk(g.call("BSS_USPP_Disconnect", "handle=" + (handle.empty() ? std::string("0") : handle), 10));
            if (!ok) ok = id4BtOk(ask(g, "BSS_GAP_ServiceDisconnect", "device='BtCtrl' instance='" NBT_ID4_CARPLAY_INSTANCE
                                                                      "' address='" + phone + "' service='IAP'", 10));
            printf("[Id4Cp] [%9.3f] CarPlay runs over the hotspot: the iPhone's link %s\n", up(), ok ? "closed, for BMW's music program" : "could NOT be closed");
            linked = seen = false;
            handle.clear();
            handedAt = up();
            bmwTries = 6;
        }
        if (bmwTries > 0) {   // asked for at once, and once per pass until BMW's program has it
            if (id4IapTaken(g.call("BSS_GAP_ServiceListGet", "address='" + phone + "'", 10))) {
                printf("[Id4Cp] [%9.3f] BMW's music link is back, %.1f s after ours was closed\n", up(), up() - handedAt);
                bmwTries = 0;
            } else {
                ask(g, "BSS_GAP_ServiceConnect", "device='BtCtrl' instance='IAP1' address='" + phone + "' service='IAP'", 10);
                if (--bmwTries == 0) printf("[Id4Cp] [%9.3f] BMW's music link did not come back when asked for\n", up());
            }
        }
        if (session && next < up() + 10) next = up() + 10;   // a phone is in use: nobody is called, and not at once after it
        if (linked && session != 1 && access(kRelink, F_OK) == 0) {   // the start did not work, or the iPhone left the network: from the start
            unlink(kRelink);
            const bool ok = id4BtOk(ask(g, "BSS_USPP_Disconnect", "handle=" + (handle.empty() ? std::string("0") : handle), 10));
            printf("[Id4Cp] [%9.3f] CarPlay starts again: the iPhone's link %s\n", up(), ok ? "closed" : "could NOT be closed");
            linked = seen = false;
            handle.clear();
            if (++restarts % 2 == 0) { served = renewCarplay(g, "it did not start twice", served); again = up() + 10; }
            next = up() + 3;
        }
        if (linked) {
            if (access(CP_NODE, F_OK) == 0) seen = true;
            else if (seen || up() >= grace) {
                printf("[Id4Cp] [%9.3f] %s\n", up(), seen ? "the iPhone's link has ended" : "connected, but " CP_NODE " never appeared");
                linked = seen = false;
                handle.clear();
                next = up() + 10;   // the CarPlay session goes on over the hotspot; not called again at once
            }
        }
        if (!served && up() >= again) { served = registerCarplay(g); again = up() + 10; }
        Id4Event ev;
        if (got && id4ParseEvent(m, ev)) {
            if (ev.name == "BSS_GAP_SERVICE_REQUEST" && ev.service == kCpService && !ev.address.empty()) {
                const double t = up();
                unlink(kRelink);
                const std::string r = g.call("BSS_USPP_Connect", "instance='" NBT_ID4_CARPLAY_INSTANCE "' address='" + ev.address +
                                                                     "' uuid='" + kCpUuid + "'", 5);
                printf("[Id4Cp] [%9.3f] the iPhone calls: accepted in %.1f ms: %s\n", up(), (up() - t) * 1000,
                       r.empty() ? "no reply" : r.c_str());
                if (id4BtOk(r)) { linked = true; seen = false; grace = up() + 10; phone = ev.address; handle.clear(); gcfField(r, "handle", handle); }
            } else {
                printf("[Id4Cp] [%9.3f] %s service='%s'\n", up(), ev.name.c_str(), ev.service.c_str());
                if (ev.name == "BSS_GAP_SERVICE_REQUEST_COMPLETE" && !linked) { refused = 0; next = up() + 4; }   // a phone just came
            }
            continue;
        }
        if (linked || up() < next || (stick && !stickUp())) continue;   // no network yet: nobody is called
        next = up() + (refused < 4 ? 5 : 30);
        const std::string devs = g.call("BSS_GAP_DeviceListGet", "", 10);
        const std::vector<std::string> on = id4Connected(devs);
        bool none = true;
        for (size_t i = 0; i < on.size() && !linked && !g_stop; ++i) {
            const std::string list = g.call("BSS_GAP_ServiceListGet", "address='" + on[i] + "'", 10);
            if (!id4IsIphone(list)) continue;
            none = false;
            if (list != lastList) { lastList = list; printf("[Id4Cp] an iPhone is connected: %s\n", list.c_str()); }
            unlink(kRelink);
            const std::string r = callPhone(g, on[i], list);
            if (id4BtOk(r)) {
                linked = true; seen = false; grace = up() + 10; phone = on[i]; refused = 0;
                handle.clear();
                gcfField(r, "handle", handle);
                printf("[Id4Cp] [%9.3f] the iPhone took our call; " CP_NODE " %s\n", up(), access(CP_NODE, F_OK) == 0 ? "is there" : "is not there yet");
            } else {
                ++refused;
                printf("[Id4Cp] [%9.3f] calling the iPhone did not work, try %d\n", up(), refused);
                if (refused == 2 || refused % 4 == 0) { served = renewCarplay(g, "the calls do not work", served); again = up() + 10; }
            }
        }
        if (none && !noneSaid && !g_stop)
            printf("[Id4Cp] [%9.3f] no iPhone is connected to the car's Bluetooth (%u other device(s)): nobody to call\n", up(), (unsigned)on.size());
        noneSaid = none;
    }
    if (linked && !handle.empty()) g.call("BSS_USPP_Disconnect", "handle=" + handle, 10);
    if (sound.off()) sound.reopen(g);
    ask(g, "BSS_GAP_SppUuidDeregister", std::string("name='") + kCpService + "'", 20);
    ask(g, "BSS_GAP_SppUuidDeregister", std::string("name='") + kCpMark + "'", 20);
    unlink(kCpCfg);
    printf("[Id4Cp] ended\n");
    return 0;
}

// CarPlay by cable with its own sound (since 1.7): no hotspot, no service, nobody is called. Only the car's hands-free and
// music links to that iPhone are closed for the time, as above. nbt-carplay asked the iPhone for its Bluetooth address
// (cp_lockdown.c); without an answer it can only be told if one iPhone alone is connected.
std::string cablePhone(GcfClient& g) {
    std::string own;
    readWholeFile(NBT_ID4_RAM "/nbt-carplay-phone", own);
    while (!own.empty() && (own[own.size() - 1] == '\n' || own[own.size() - 1] == ' ')) own.erase(own.size() - 1);
    const std::vector<std::string> on = id4Connected(g.call("BSS_GAP_DeviceListGet", "", 10));
    if (!own.empty()) return std::find(on.begin(), on.end(), own) == on.end() ? "" : own;
    std::string only;
    int n = 0;
    for (size_t i = 0; i < on.size(); ++i)
        if (id4IsIphone(g.call("BSS_GAP_ServiceListGet", "address='" + on[i] + "'", 10))) { only = on[i]; ++n; }
    if (n > 1) printf("[Id4Cp] [%9.3f] %d iPhones are connected and the one on the cable did not say who it is: their links stay\n", up(), n);
    return n == 1 ? only : "";
}
int runSound(GcfClient& g) {
    PhoneSound sound;
    std::string phone;
    double next = 0;
    bool looks = false;
    printf("[Id4Cp] CarPlay by cable with its own sound: ready\n");
    while (!g_stop) {
        ramlog::startAgain();
        usleep(looks ? (useconds_t)(kLookS * 1e6) : 500000);
        for (std::string m; g.event(m, 0.001); ) {}   // nothing here is for us, but unread it would pile up, and hide a lost connection
        if (g.dead() && !connectionBack(g)) continue;
        const bool session = sessionUp() == 1, own = session && access(kSoundFlag, F_OK) == 0;
        if (!session) { phone.clear(); next = 0; }
        else if (own && phone.empty() && up() >= next) {   // it may connect to the car's Bluetooth later
            phone = cablePhone(g);
            next = up() + 5;
        }
        looks = own;
        sound.pass(g, own, phone, false);   // iAP2 goes over the cable
    }
    if (sound.off()) sound.reopen(g);
    printf("[Id4Cp] ended\n");
    return 0;
}

} // namespace

int runId4BtCommand(int argc, char** argv) {
    setvbuf(stdout, NULL, _IOLBF, 0);
    const std::string what = argc > 2 ? argv[2] : "";
    if (what != "probe" && what != "run" && what != "restore" && what != "carplay" && what != "sound" &&
        !(what == "ask" && argc > 3)) {
        printf("--id4-bt probe | run | restore | carplay | sound | ask METHOD [PARAMETERS] [METHOD PARAMETERS ...]\n");
        return 2;
    }
    signal(SIGTERM, onStop);
    signal(SIGINT, onStop);
    signal(SIGHUP, SIG_IGN);
    signal(SIGPIPE, SIG_IGN);
    if (what == "run" || what == "carplay") hurry();   // before the reply reader starts: it inherits this
    GcfClient g;
    std::string why;
    if (!g.open(what == "carplay" || what == "sound" ? "nbtcp_id4" : "nbtaad_id4", why)) {
        printf("[Id4Bt] cannot talk to the car's connection services: %s\n", why.c_str());
        fflush(stdout);
        _exit(1);
    }
    int rc = 0;
    if (what == "probe") probe(g);
    else if (what == "ask")   // for looking into things on the car: single questions, the answers with passwords hidden
        for (int i = 3; i < argc && !g_stop; i += 2) ask(g, argv[i], i + 1 < argc ? argv[i + 1] : "", 20);
    else if (what == "carplay") rc = runCarplay(g);
    else if (what == "sound") rc = runSound(g);
    else if (what == "restore") rc = restoreHotspot(g) ? 0 : 1;
    else {
        const char* c = getenv("NBT_ID4_CHANNEL");
        rc = run(g, c ? atoi(c) : 0);
    }
    fflush(stdout);
    _exit(rc);   // the reply reader is blocked in sss_read
}

} // namespace nbt
