// SPDX-License-Identifier: GPL-3.0-only
// Turn-by-turn in the instrument cluster on iDrive 4 (`nbt-aad --id4-cluster`, started and stopped by aa.sh): the cluster
// code of the NBT Android Auto / CarPlay project (nbt_cluster.cpp, as of 2026-12-20), on this program's MOST client.
// What differs from there, also where the text below says otherwise: off until the menu's "Cluster" row says Automatic,
// 6WA or 6WB (cluster.type next to the menu app; no file = off, nothing is sent); all its files are next to the menu app
// (inDir), the directions in /dev/shmem/nbt-aad-nav.state (cluster/nav_state_file.hpp); no picture test
// tools, and no route started on the car's own navigation ("hudWake"): on a car where only the windscreen HUD shows
// guidance, its fields exist once a route ran in iDrive since the car woke up.
//
// nbt_cluster - Android Auto turn-by-turn in the 6WB instrument cluster (version 2, 2026-11-08).
//
// The cluster draws the navigation graphics itself: the NBT remote-controls a graphics terminal in it over MOST
// (device 0x0101, 0x0102 in a Mini: findKombi; FBlock 0x82 "HUDTerminal", inst 00; see docs/CLUSTER-HUDTERMINAL.md in github.com/JayJay3071/nbt-android-auto). Car-verified commands
// (OpType 6 StartResultAck, tx 4, payload = instance u16 + parameters):
//   204 [inst][0|1]                  visibility (0x17 = whole guidance area)
//   210 [inst][01 ISO-8859-15 text 00]  text: 0x1A street (top line, right-aligned, ~15 chars), 0x1B distance (big,
//                                    ~5 chars), 0x1C unit (small, ~3 chars)
//   21D [inst][item][03 filled | 02 line][n][n x (x i16, y i16)]   polygon / polyline (0x1F: junction-view plane, in
//                                    perspective, about 233 x 206, visible from y ~70 down)
//   21B [inst][colour 0..19]         colour of the following items
//   220 [inst]                       remove all items
//   227 [0x35][i32 value][i8 2]      distance bar
// Display logic: bottom = the CURRENT step (AA step 0) as the big arrow, its distance as the
// bar (full from 1 km on, empty at the maneuver; no number). Top line = the FOLLOWING step (AA step 1): its street in
// 0x1A (the phone sends no distance for it, so 0x1B/0x1C stay empty).
// The iDrive navigation has priority: a HUDTerminal result that matches none of our own recent commands means the NBT
// draws a route itself; then nothing is sent until 20 s after its last activity.
// Reads /fs/ram3/nbt-aa-native/nav.state (written by the AA session from the phone's navigation status).
//
// Older clusters (6WA) and some head-up displays (upstream PR 96, JayJay3071/nbt-android-auto): the same terminal 82/00,
// but the NBT's "old IC" layout (its controller class CIcHudComm_TF1_3; fields 1 frame, 2 street, 3 distance, 4 unit, 5/6
// picture). Differences, car-verified by the PR's author 2026-12-04 on an F45 (NBT 2020, terminal 82/00 shown in the
// head-up display), also on an F49 and F52:
//   transmission type 0 instead of 4; text 210 [inst][00][UTF-16BE][00 00]; ImageGetSize C04 [inst] (2 bytes, the
//   3-byte form gets ErrorAck 05) -> [inst][w u16][h u16]; field visibility with 204; palette 4 = white (2 = red);
//   filled polygons with line width 0; no lane strip, distance bar or bitmaps. The picture field there is 126 x 77; the
//   arrows below are fitted into the size the cluster reports.
// The same 6WA has its guidance in other fields on some cars (a BMW without a head-up display, 2026-12-16: with the fields
// above nothing showed, texts to 2, 3 and 4 were refused with error 06 01; with these arrow, distance, unit and street
// show in the cluster): the fields of the M cluster's HUD layout, frame 1, street 0C, distance 10, unit 0D, bar 13,
// pictures 04/05. Such a car answers ImageGetSize of field 15 with 286 x 150
// (this car; also an F11 and an F15, valinet/nbt-aacp discussions 55 and 56), which use6wa() asks. Known from those two
// cars: distance, unit and bar show only while the groups 09 0A 0B 0F 11 13 14 are visible too, only filled polygons
// show, and the arrow belongs into x 48..124, y 37..107. Both kinds: field 1 gates everything, the pictures are a double
// buffer (draw into the hidden one, 20E [shown][hidden], empty the other).
// Which cluster the car has is the driver's choice (iDrive "Cluster: 6WB / 6WA"): cluster.type in the
// package, "6wa" or none (= 6WB, everything as before: the 6WB cluster, the HUD mirror, the M cluster's HUD layout). It
// is read every 2 s and the layout switched without a restart. "6wa hud" and "6wa ic" take one of the 6WA's
// two field sets without asking the cluster, for a car whose answer is missing or misleading (the idea: valinet/nbt-aacp
// PR 10 and bfb9dd0b, a fixed layout for the colour head-up display of an F11 / F15). Older versions read only the first
// word and stay on "6wa". --layout auto|6wa|6wb|6wa-hud|6wa-ic forces one and ignores the file.
// Automatic without the file; "6wb" in it is the driver's 6WB. The 6WB cluster and the M
// cluster's HUD are looked for first, exactly as before (autoLayout, resolveLayout); only when neither answers is the
// cluster asked as a 6WA (the idea of asking: valinet/nbt-aacp cluster_detect.hpp, its answers from six cars). What was
// found is kept in cluster.auto, for the next cold start (the fields come late) and for the iDrive button's text.
// usage: nbt_cluster [--seconds N] [--layout auto|6wa|6wb|6wa-hud|6wa-ic]      Needs LD_LIBRARY_PATH=/opt/sys/lib:/lib:/usr/lib (DSI library).
#include "most/client.hpp"
#include "id4_cluster.hpp"
#include "cluster/cluster_arrows.hpp"
#include "cluster/sign_fade.hpp"
#include "log_privacy.hpp"
#include "ram_log.hpp"
#include "nbt_env.hpp"
#include <errno.h>
#include <ctype.h>
#include <math.h>
#include <pthread.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>
#include <string>
#include <vector>

namespace {
volatile sig_atomic_t g_stop = 0;
void onSignal(int) { g_stop = 1; }
long long nowMs() { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return (long long)t.tv_sec * 1000 + t.tv_nsec / 1000000; }

// The cluster's address is its place in the MOST ring: 0101 in every BMW seen, 0102 in a Mini (car 2026-12-20; its 0101
// is another device and answers every command with the error 01, "no such function block"). Looked for by findKombi().
volatile uint16_t g_kombi = 0x0101;
volatile bool g_kombiSure = false;
volatile uint16_t g_kombiAsk = 0; volatile int g_kombiAnswer = 0;   // 1 = the terminal is there, 2 = it is not, 3 = no device
const uint8_t kFb = 0x82;
// Drawing handles. The cluster hands them out per boot (car 2026-11-25: iDrive's HUD picture was 06/07 in one boot, 04/05
// in the next), so they are set at start by resolveLayout(): the 6WB cluster's own set below when it answers there,
// else the HUD layout (M cluster: what is drawn here shows in the windscreen HUD only). 0 = not used.
unsigned kIconA = 0x18, kIconB = 0x19;               // RoadIcon bitmap areas, 305 x 44 (the top line)
unsigned kLanes = 0x23, kLanesAlt = 0x24;           // flat strip at the bottom, 283 x 40: lane row
unsigned kArea = 0x17, kStreet = 0x1a, kDist = 0x1b, kUnit = 0x1c, kDraw = 0x1f, kOther = 0x20, kBar = 0x35;
bool g_hud = false;                                  // HUD layout: arrows scaled into the HUD picture
volatile int g_hudW = 0, g_hudH = 0;                 // HUD picture area size (ImageGetSize), 0 = unknown
unsigned g_hudFront = 0, g_hudBack = 0;              // HUD double buffer, presented by SwitchVisibility (0x20E)
// 6WA ("old IC") layout, see the top: fields 2..6, tx 0, UTF-16 text, filled arrows in white 4, scaled into field 5
bool g_6wa = false;
const uint8_t k6waWhite = 0x04;
bool g_6waHud = false;                               // 6WA with its guidance in the HUD's fields (0C 0D 10 13, see the top)
bool g_6waSure = false;                              // the cluster said which of the two it is; else asked again
const unsigned k6waGroups[] = { 0x09, 0x0A, 0x0B, 0x0F, 0x11, 0x13, 0x14 };   // must be visible for distance, unit, bar
struct Box { double x0, y0, x1, y1; };
const Box k6waBox = { 48, 37, 124, 107 };            // where BMW's own 6WA arrows are (F10 / F31 / F15, size answers 0 x 0)
bool g_boxMeasured = false;                          // the cluster said how big that picture is
Box g_box = k6waBox;                                 // 6WA: the arrow is fitted into this part of the picture
// files next to the menu app (NBT_CLUSTER_DIR, set by aa.sh)
std::string inDir(const char* name) {
    const char* d = getenv("NBT_CLUSTER_DIR");
    return std::string(d && *d ? d : "/dev/shmem") + "/" + name;
}
std::string inRam(const char* name) {
    const char* d = getenv("NBT_CLUSTER_RAM");      // test
    return std::string(d && *d ? d : "/dev/shmem") + "/" + name;
}
const int kNear = 1000;                              // metres: the maneuver arrow only from here on
const uint8_t kColour = 0x02;                        // white in the palette test
const uint8_t kLaneGrey = 0x0e;                      // grey in the palette test (lanes not to take)
const uint8_t kLaneLine = 0x03;                      // lane outlines
const uint8_t kLine = 0x06;                          // outline width (219): 0x16 was far too thick (car 2026-11-08)
const uint8_t kThinLine = 0x03;                      // an exit number inside a roundabout (not seen in a car yet)
const uint8_t kHudLine = 0x04;                        // HUD arrow outline (car 2026-11-28: 0x0a was too bold)

nbt::most::Client g_most;
volatile bool g_lost = false;                        // something of ours may not have reached the cluster: drawn again once it is back

// ---- own commands vs. the iDrive navigation's ----------------------------------------------------------------------
struct Pending { uint16_t fkt; uint8_t inst0, inst1; long long t; bool used; };
Pending g_pend[128];
unsigned g_pendNext = 0;
pthread_mutex_t g_mx = PTHREAD_MUTEX_INITIALIZER;
volatile long long g_bmwUntil = 0;
volatile long long g_bmwDrew = 0;            // the last picture that iDrive's navigation drew or showed, also a single one
volatile unsigned g_bmwResults = 0;
pthread_mutex_t g_clockMx = PTHREAD_MUTEX_INITIALIZER;
int g_carMin = -1;                                   // the car's clock in minutes of the day, and when that minute began (sendEta)
long long g_carMinAt = 0;

bool g_probe = false;                                // --bmp: log every HUDTerminal answer
uint8_t g_terminal = 0;                              // --terminal: HUDTerminal instance (00 cluster; 02 the HUD?)
// F15 with 6WB cluster and head-up display (car 2026-12-03): iDrive sets up the same handles (17..25, 26..2E, 35, 36) on
// HUDTerminal 82/00 (the cluster) and 82/02 (the windscreen HUD, fed through the cluster). With the 6WB layout every
// command also goes to 82/02. Off: $P/hud-mirror-off. 0xFF = no mirror.
uint8_t g_mirror = 0xFF;
// picture area sizes (ImageGetSize of kDraw) on the main terminal and on the mirror: the mirror's polygons (21D) are
// scaled from the one into the other (car 2026-12-03: the HUD arrow was scaled wrong). 0 = unknown, then 1:1.
volatile int g_mainW = 0, g_mainH = 0, g_mirW = 0, g_mirH = 0;
// the mirror's copy of a polygon command: [handle][item][type][count] then x,y pairs (16 bit), scaled and centred
std::vector<uint8_t> mirrorScaled(uint16_t fkt, const std::vector<uint8_t>& data) {
    if (fkt != 0x21D || data.size() < 6 || g_mainW <= 0 || g_mainH <= 0 || g_mirW <= 0 || g_mirH <= 0 ||
        (g_mainW == g_mirW && g_mainH == g_mirH))
        return data;
    const unsigned h = (unsigned)((data[0] << 8) | data[1]);
    if (h != kDraw && h != kOther) return data;    // only the arrow's picture area was measured
    double s = (double)g_mirW / g_mainW; const double sy = (double)g_mirH / g_mainH; if (sy < s) s = sy;
    std::vector<uint8_t> out(data);
    const size_t n = data[5];
    for (size_t i = 0; i < n && 6 + 4 * i + 3 < out.size(); ++i) {
        const size_t o = 6 + 4 * i;
        const int x = (int16_t)((data[o] << 8) | data[o + 1]), y = (int16_t)((data[o + 2] << 8) | data[o + 3]);
        int nx = (int)(g_mirW / 2.0 + (x - g_mainW / 2.0) * s + 0.5), ny = (int)(g_mirH / 2.0 + (y - g_mainH / 2.0) * s + 0.5);
        out[o] = (uint8_t)((nx >> 8) & 0xff); out[o + 1] = (uint8_t)(nx & 0xff);
        out[o + 2] = (uint8_t)((ny >> 8) & 0xff); out[o + 3] = (uint8_t)(ny & 0xff);
    }
    return out;
}
void put16(std::vector<uint8_t>& b, int v) { b.push_back((uint8_t)((v >> 8) & 0xff)); b.push_back((uint8_t)(v & 0xff)); }
void send(uint16_t fkt, const std::vector<uint8_t>& data, int tx = -1) {
    if (fkt != 0xC04 && data.size() >= 2 && data[0] == 0 && data[1] == 0) return;   // handle 0: not in this layout
    nbt::most::Msg m;
    // HUDTerminal: transmission type 4 (6WB) / 0 (6WA), TXControl 0 (as the NBT sets it)
    m.txType = tx < 0 ? (g_6wa ? 0u : 4u) : (uint32_t)tx; m.varTag = 1; m.varVal = 0;
    m.dst = g_kombi; m.src = 0; m.fblock = kFb; m.inst = g_terminal; m.fkt = fkt; m.opType = 6; m.hdrTag = 0xFFFFu;
    m.data = data;
    const bool mirror = g_mirror != 0xFF && g_mirror != g_terminal;
    pthread_mutex_lock(&g_mx);
    for (int k = 0; k < (mirror ? 2 : 1); ++k) {    // one pending entry per answer: the mirror's answer is ours too
        Pending& p = g_pend[g_pendNext++ % 128];
        p.fkt = fkt; p.inst0 = data.size() > 0 ? data[0] : 0; p.inst1 = data.size() > 1 ? data[1] : 0; p.t = nowMs(); p.used = false;
    }
    pthread_mutex_unlock(&g_mx);
    if (!g_most.send(m)) g_lost = true;
    if (mirror) {
        // the windscreen HUD on type 0: on 4 it answered in batches up to 3.3 s late, on 0 in 0.23 s on average, 0.41 at
        // most (valinet/nbt-aacp 39222f18, F11 with 6WB and HUD). The road sign pictures keep their type 1.
        if (m.txType == 4) m.txType = 0;
        m.inst = g_mirror; m.data = mirrorScaled(fkt, data); g_most.send(m);
    }
    usleep(15000);                                   // a few ms between commands, like the NBT's own bursts
}
// results of the cluster go to the NBT's own client; we see them on the tap. One that matches none of our commands of
// the last 8 s = the iDrive navigation draws.
// answers per handle for the layout probe: g_ans[fkt kind][handle] = op (0x0D ok, 0x09/0x0F error), 0 = none yet
enum { kAnsText, kAnsBar, kAnsN };
volatile uint8_t g_ans[kAnsN][64];
// learned from iDrive's own drawing (foreign results): panel (205), picture pair (20E), texts (210), bar (227)
struct Learned { unsigned panel, picA, picB, text[3], nText, bar; } g_learn;
void learn(const nbt::most::View& m) {
    if (m.len < 2) return;
    const unsigned h = (unsigned)((m.data[0] << 8) | m.data[1]);
    if (m.fkt == 0x205) g_learn.panel = h;
    else if (m.fkt == 0x20E && m.len >= 4) { g_learn.picA = h < (unsigned)((m.data[2] << 8) | m.data[3]) ? h : (unsigned)((m.data[2] << 8) | m.data[3]);
                                             g_learn.picB = g_learn.picA + 1; }
    else if (m.fkt == 0x227) g_learn.bar = h;
    else if (m.fkt == 0x210) {
        for (unsigned i = 0; i < g_learn.nText; ++i) if (g_learn.text[i] == h) return;
        if (g_learn.nText < 3) g_learn.text[g_learn.nText++] = h;
    }
}
// 6WA: the answer to our own ImageGetSize of the picture field (askSize)
volatile int g_sizeInst = -1, g_sizeAnswer = 0;      // 1 = size, 2 = error
volatile unsigned g_sizeW = 0, g_sizeH = 0;
volatile bool g_sizeErrF = false;                    // the error was op F (Error), not 9 (ErrorAck: no such field yet)
char g_sizeSaid[40] = "";                            // the error as it came, for the log
// 6WA: what the cluster refuses, and which fields iDrive's own navigation draws in, each kind once (a Mini,
// 2026-12-16: guidance came, nothing showed, and the log did not say why). First bytes only, never a text.
void sayOnce(const char* what, const nbt::most::View& m) {
    static unsigned keys[120]; static unsigned n = 0;
    const unsigned h = m.len >= 2 ? (unsigned)((m.data[0] << 8) | m.data[1]) : 0xFFFF;
    const unsigned key = ((unsigned)(m.op & 15) << 28) | ((unsigned)(m.fkt & 0xFFF) << 16) | h;
    for (unsigned i = 0; i < n; ++i) if (keys[i] == key) return;
    if (n >= sizeof(keys) / sizeof(keys[0])) return;
    keys[n++] = key;
    printf("[cluster] %s: fkt %03X op %X len %u:", what, m.fkt, m.op, (unsigned)m.len);
    for (size_t i = 0; i < m.len && i < 4; ++i) printf(" %02X", m.data[i]);
    printf("\n");
}
void onMsg(const nbt::most::View& m, nbt::most::MsgClass cls, void*) {
    if (m.fblock == kFb && m.inst == g_terminal) {
        const bool undelivered = cls == nbt::most::kTxStatus;
        const bool missing = (m.op == 0xF && m.len >= 1 && m.data[0] == 1) || (m.op == 0x9 && m.len >= 3 && m.data[2] == 1);
        if (g_kombiAsk && m.src == g_kombiAsk && m.fkt == 0 && !g_kombiAnswer) g_kombiAnswer = undelivered ? 3 : missing ? 2 : 1;
        if (!undelivered && m.src == g_kombi) {
            if (missing) { g_kombiSure = false; g_lost = true; }   // the ring has changed: looked for again
            else if (m.op == 0xC || m.op == 0xD) g_kombiSure = true;
        }
    }
    if (m.fblock == 0xE0 && m.src == g_kombi && m.fkt == 0x515 && m.op == 0xC && m.len >= 5 && m.data[3] < 24 && m.data[4] < 60) {
        const bool sec = m.len >= 6 && m.data[5] < 60;   // without seconds: the minute begins when it changes
        const int min = m.data[3] * 60 + m.data[4];
        pthread_mutex_lock(&g_clockMx);
        if (sec || min != g_carMin) { g_carMinAt = nowMs() - (sec ? m.data[5] * 1000 : 0); g_carMin = min; }
        pthread_mutex_unlock(&g_clockMx);
    }
    if (g_sizeInst >= 0 && cls != nbt::most::kTxStatus && m.fblock == kFb && m.src == g_kombi && m.fkt == 0xC04) {
        const bool mine = m.len >= 2 && (int)((m.data[0] << 8) | m.data[1]) == g_sizeInst;
        if ((m.op == 0xC || m.op == 0xD) && mine && m.len >= 6) {     // [inst]([01])[w u16][h u16]
            g_sizeW = (unsigned)((m.data[m.len - 4] << 8) | m.data[m.len - 3]);
            g_sizeH = (unsigned)((m.data[m.len - 2] << 8) | m.data[m.len - 1]);
            g_sizeAnswer = 1;
        } else if (m.op == 0xF || (m.op == 0x9 && mine)) {
            size_t o = snprintf(g_sizeSaid, sizeof(g_sizeSaid), "error %X:", m.op);
            for (size_t i = 0; i < m.len && i < 6; ++i) o += snprintf(g_sizeSaid + o, sizeof(g_sizeSaid) - o, " %02X", m.data[i]);
            g_sizeErrF = m.op == 0xF;
            g_sizeAnswer = 2;
        }
    }
    if (g_probe && m.fblock == kFb && m.src == g_kombi && (m.fkt >= 0xC00 || m.fkt == 0x300 || m.op != 0xD)) {
        char hex[100] = ""; size_t o = 0;
        for (size_t i = 0; i < m.len && i < 24; ++i) o += snprintf(hex + o, sizeof(hex) - o, "%02X ", m.data[i]);
        printf("[bmp] answer terminal %02X fkt %03X op %X tx %u len %u: %s\n", m.inst, m.fkt, m.op, m.txType, (unsigned)m.len, hex);
    }
    if (m.fblock != kFb || m.src != g_kombi) return;
    if ((m.fkt == 0x210 || m.fkt == 0x227) && m.len >= 2 && m.data[0] == 0 && m.data[1] < 64)
        g_ans[m.fkt == 0x210 ? kAnsText : kAnsBar][m.data[1]] = m.op;
    // ImageGetSize answer: [inst][01][w][h] (7 bytes, M cluster) or [inst][w][h] (6 bytes, F15 6WB cluster and HUD, car
    // 2026-12-03: 1F = 221x158 on 82/00, 176x116 on 82/02). iDrive's own question at boot answers the same way: taken too.
    if (m.fkt == 0xC04 && m.op == 0xD && (m.len == 6 || m.len >= 7) && (unsigned)((m.data[0] << 8) | m.data[1]) == kDraw) {
        const size_t o = m.len == 6 ? 2 : 3;
        const int w = (m.data[o] << 8) | m.data[o + 1], h = (m.data[o + 2] << 8) | m.data[o + 3];
        if (m.inst == 2 && g_terminal != 2) { g_mirW = w; g_mirH = h; }
        else { g_hudW = w; g_hudH = h; if (m.inst == g_terminal) { g_mainW = w; g_mainH = h; } }
    }
    if (g_6wa && cls != nbt::most::kTxStatus && m.fkt != 0xC04 && (m.op == 0x9 || m.op == 0xF)) sayOnce("refused", m);
    if (m.op != 0xD) return;
    const long long t = nowMs();
    bool ours = false;
    pthread_mutex_lock(&g_mx);
    for (unsigned i = 0; i < 128 && !ours; ++i) {
        Pending& p = g_pend[i];
        if (!p.used && p.fkt == m.fkt && t - p.t < 8000 && (m.len < 2 || (m.data[0] == p.inst0 && m.data[1] == p.inst1))) {
            p.used = true; ours = true;
        }
    }
    pthread_mutex_unlock(&g_mx);
    if (!ours) {
        learn(m);
        if (g_6wa) sayOnce("iDrive's own", m);
        // the iDrive navigation draws in bursts (polygons 21D, buffer swaps 20E, cursor C06, bar 227): only several foreign
        // drawing results within 3 s count (car 2026-11-08: single stray results made v2 yield wrongly)
        static long long first = 0; static unsigned count = 0;
        const bool drawing = m.fkt == 0x21D || m.fkt == 0x20E || m.fkt == 0xC06 || m.fkt == 0x227 || m.fkt == 0xC09;
        if (t - first > 3000) { first = t; count = 0; }
        if (drawing) ++count;
        if (m.fkt == 0x21D || m.fkt == 0x20E) g_bmwDrew = t;   // a bar or a cursor alone does not take our arrow's place
        static long long lastLog = 0;
        if (t - lastLog > 1000) {
            lastLog = t;
            printf("[cluster] foreign result fkt %03X len %u: %02X %02X %02X %02X (count %u)\n", m.fkt, (unsigned)m.len,
                   m.len > 0 ? m.data[0] : 0, m.len > 1 ? m.data[1] : 0, m.len > 2 ? m.data[2] : 0, m.len > 3 ? m.data[3] : 0, count);
        }
        if (count >= 4) { g_bmwUntil = t + 20000; ++g_bmwResults; }
    }
}

void visible(unsigned inst, bool on) { std::vector<uint8_t> b; put16(b, inst); b.push_back(on ? 1 : 0); send(0x204, b); }
void clearInst(unsigned inst) { std::vector<uint8_t> b; put16(b, inst); send(0x220, b); }
void colour(unsigned inst, uint8_t c) { std::vector<uint8_t> b; put16(b, inst); b.push_back(c); send(0x21B, b); }
void lineWidth(unsigned inst, uint8_t w) { std::vector<uint8_t> b; put16(b, inst); b.push_back(w); send(0x219, b); }
void groups6wa(bool on) {
    if (g_6waHud) for (size_t i = 0; i < sizeof(k6waGroups) / sizeof(k6waGroups[0]); ++i) visible(k6waGroups[i], on);
}
void bar(int value) {
    std::vector<uint8_t> b; put16(b, kBar);
    b.push_back(0); b.push_back(0); b.push_back((uint8_t)(value >> 8)); b.push_back((uint8_t)value);   // i32 value
    b.push_back(2); send(0x227, b);
}
// SwitchVisibility (car 2026-11-27 capture): iDrive presents the picture by swapping the two buffers; b becomes visible
void switchVis(unsigned a, unsigned b) { std::vector<uint8_t> x; put16(x, a); put16(x, b); send(0x20E, x); }
// UTF-8 -> ISO-8859-15 (Latin-1 range directly, the euro sign, everything else '?')
std::string toIso(const std::string& s) {
    std::string o;
    for (size_t i = 0; i < s.size();) {
        unsigned char c = (unsigned char)s[i];
        if (c < 0x80) { o += (char)c; ++i; continue; }
        unsigned cp = 0; size_t n = 0;
        if ((c & 0xE0) == 0xC0) { cp = c & 0x1F; n = 2; } else if ((c & 0xF0) == 0xE0) { cp = c & 0x0F; n = 3; }
        else if ((c & 0xF8) == 0xF0) { cp = c & 0x07; n = 4; } else { ++i; continue; }
        if (i + n > s.size()) break;
        for (size_t k = 1; k < n; ++k) cp = (cp << 6) | ((unsigned char)s[i + k] & 0x3F);
        i += n;
        if (cp >= 0xA0 && cp <= 0xFF) o += (char)cp; else if (cp == 0x20AC) o += (char)0xA4; else o += '?';
    }
    return o;
}
// ---- Cyrillic street names, cluster and HUD (2026-12-03) ----------------------------------------------------------------
// The text path above is ISO-8859-15, so Cyrillic came out as "?????". How text with letters outside ISO-8859-15 is sent
// is chosen by cluster.text (first word), read once at start:
//   utf16 (default, also without the file)  as a MOST UTF-16 (BE) string, in Cyrillic. NOT car-verified: whether the
//                                           cluster's / HUD's font has Cyrillic is unknown (BMW's own navigation shows
//                                           Cyrillic in markets that need it, so it probably has).
//   utf8                                    the same as a MOST UTF-8 string, if utf16 shows nothing
//   translit                                Cyrillic -> Latin letters (Bulgarian system: Ж Zh, Ц Ts, Щ Sht, Ъ A ...),
//                                           for a display that shows boxes: works with the car-verified Latin font
// Latin-only text always takes the old ISO-8859-15 path, unchanged in every mode.
enum TextMode { kTranslit, kUtf16, kUtf8 };
TextMode g_textMode = kUtf16;
void readTextMode() {
    char w[16] = "";
    FILE* f = fopen(inDir("cluster.text").c_str(), "r");
    if (f) { if (fscanf(f, "%15s", w) != 1) w[0] = 0; fclose(f); }
    g_textMode = !strcmp(w, "translit") ? kTranslit : !strcmp(w, "utf8") ? kUtf8 : kUtf16;
    printf("[cluster] Cyrillic street names: %s\n", g_textMode == kUtf16 ? "utf16" : g_textMode == kUtf8 ? "utf8" : "translit");
}
// UTF-8 -> code points (bad bytes are skipped)
std::vector<unsigned> codePoints(const std::string& s) {
    std::vector<unsigned> o;
    for (size_t i = 0; i < s.size();) {
        unsigned char c = (unsigned char)s[i];
        if (c < 0x80) { o.push_back(c); ++i; continue; }
        unsigned cp = 0; size_t n = 0;
        if ((c & 0xE0) == 0xC0) { cp = c & 0x1F; n = 2; } else if ((c & 0xF0) == 0xE0) { cp = c & 0x0F; n = 3; }
        else if ((c & 0xF8) == 0xF0) { cp = c & 0x07; n = 4; } else { ++i; continue; }
        if (i + n > s.size()) break;
        for (size_t k = 1; k < n; ++k) cp = (cp << 6) | ((unsigned char)s[i + k] & 0x3F);
        i += n; o.push_back(cp);
    }
    return o;
}
void putUtf8(std::string& o, unsigned cp) {
    if (cp < 0x80) o += (char)cp;
    else if (cp < 0x800) { o += (char)(0xC0 | (cp >> 6)); o += (char)(0x80 | (cp & 0x3F)); }
    else if (cp < 0x10000) { o += (char)(0xE0 | (cp >> 12)); o += (char)(0x80 | ((cp >> 6) & 0x3F)); o += (char)(0x80 | (cp & 0x3F)); }
    else { o += (char)(0xF0 | (cp >> 18)); o += (char)(0x80 | ((cp >> 12) & 0x3F)); o += (char)(0x80 | ((cp >> 6) & 0x3F)); o += (char)(0x80 | (cp & 0x3F)); }
}
bool latin9(unsigned cp) { return cp < 0x80 || (cp >= 0xA0 && cp <= 0xFF) || cp == 0x20AC; }
bool hasNonLatin(const std::string& utf8) {
    std::vector<unsigned> cp = codePoints(utf8);
    for (size_t i = 0; i < cp.size(); ++i) if (!latin9(cp[i])) return true;
    return false;
}
// Cyrillic letter -> Latin (upper-case form; 0 = not Cyrillic). U+0400..U+045F and Ґ/ґ.
const char* cyrLatin(unsigned cp) {
    static const char* const kLow[16] = { "E", "Yo", "Dj", "Gj", "Ye", "Dz", "I", "Yi", "J", "Lj", "Nj", "C", "Kj", "I", "U", "Dz" };  // Ѐ..Џ
    static const char* const kMain[32] = { "A", "B", "V", "G", "D", "E", "Zh", "Z", "I", "Y", "K", "L", "M", "N", "O", "P",     // А..П
                                           "R", "S", "T", "U", "F", "H", "Ts", "Ch", "Sh", "Sht", "A", "Y", "Y", "E", "Yu", "Ya" }; // Р..Я
    if (cp >= 0x400 && cp <= 0x40F) return kLow[cp - 0x400];
    if (cp >= 0x410 && cp <= 0x42F) return kMain[cp - 0x410];
    if (cp >= 0x430 && cp <= 0x44F) return kMain[cp - 0x430];
    if (cp >= 0x450 && cp <= 0x45F) return kLow[cp - 0x450];
    if (cp == 0x490 || cp == 0x491) return "G";
    return 0;
}
bool cyrLower(unsigned cp) { return (cp >= 0x430 && cp <= 0x45F) || cp == 0x491; }
// UTF-8 in, UTF-8 out: every Cyrillic letter written with Latin letters ("ул. Шипка" -> "ul. Shipka"), the rest unchanged
std::string translit(const std::string& utf8) {
    std::vector<unsigned> cp = codePoints(utf8);
    std::string o;
    for (size_t i = 0; i < cp.size(); ++i) {
        const char* l = cyrLatin(cp[i]);
        if (!l) { putUtf8(o, cp[i]); continue; }
        // a capital in an all-capital word stays all capitals ("ЩИПКА" -> "SHTIPKA"), else "Щ" -> "Sht"
        const bool lower = cyrLower(cp[i]);
        const bool shout = !lower && ((i + 1 < cp.size() && cyrLatin(cp[i + 1]) && !cyrLower(cp[i + 1])) ||
                                      (i > 0 && cyrLatin(cp[i - 1]) && !cyrLower(cp[i - 1])));
        for (size_t k = 0; l[k]; ++k)
            o += (char)(lower || (k > 0 && !shout) ? tolower((unsigned char)l[k]) : toupper((unsigned char)l[k]));
    }
    return o;
}
// the street line's width in characters: cluster ~15, HUD 24, the 6WA's HUD field 21 (an F10, valinet/nbt-aacp PR 53)
size_t streetMax() { return g_hud ? 24 : g_6waHud ? 21 : 15; }
// the same rules as fitStreet (widths above, HUD drops " / ..."), counted in letters (Unicode paths)
std::vector<unsigned> fitStreetCp(std::vector<unsigned> s) {
    const size_t maxLen = streetMax();
    if (g_hud || g_6waHud) {
        for (size_t i = 1; i + 2 < s.size(); ++i)
            if (s[i] == ' ' && s[i + 1] == '/' && s[i + 2] == ' ') { s.resize(i); break; }
    }
    if (s.size() <= maxLen) return s;
    size_t cut = std::string::npos;
    for (size_t i = 0; i <= maxLen && i < s.size(); ++i) if (s[i] == ' ') cut = i;   // whole words only
    if (cut == std::string::npos || cut < 6) cut = maxLen - 1;
    s.resize(cut);
    while (!s.empty() && (s.back() == ' ' || s.back() == '-' || s.back() == '/')) s.pop_back();
    return s;
}
// One text field as sent after the instance: [encoding][text][terminator]. Also used as the "already shown" key.
std::string fieldIso(const std::string& iso) { std::string f(1, '\x01'); f += iso; f += '\0'; return f; }   // 01 = ISO-8859-15
std::string fitStreet(const std::string& isoIn);     // below
// street / title (UTF-8 from the phone) -> the field for the street line
std::string streetField(const std::string& utf8) {
    if (g_textMode == kTranslit || !hasNonLatin(utf8)) return fieldIso(fitStreet(toIso(translit(utf8))));
    std::vector<unsigned> cp = fitStreetCp(codePoints(utf8));
    std::string f;
    if (g_textMode == kUtf8) {                       // 02 = UTF-8
        f += '\x02';
        for (size_t i = 0; i < cp.size(); ++i) putUtf8(f, cp[i]);
        f += '\0';
    } else {                                         // 00 = UTF-16, big-endian like all MOST data, 2-byte terminator
        f += '\0';
        for (size_t i = 0; i < cp.size(); ++i) {
            const unsigned u = cp[i] > 0xFFFF ? '?' : cp[i];
            f += (char)(u >> 8); f += (char)(u & 0xFF);
        }
        f += '\0'; f += '\0';
    }
    return f;
}
// readable form of a field for the log (the text as UTF-8)
std::string fieldLog(const std::string& f) {
    std::string o;
    if (f.empty()) return o;
    if (f[0] == '\x01') { for (size_t i = 1; i < f.size() && f[i]; ++i) putUtf8(o, (unsigned char)f[i]); }
    else if (f[0] == '\x02') o = f.substr(1, f.size() - 2);
    else for (size_t i = 1; i + 1 < f.size(); i += 2) { const unsigned u = ((unsigned char)f[i] << 8) | (unsigned char)f[i + 1]; if (u) putUtf8(o, u); }
    return o;
}
// 6WA: every text as [00][UTF-16BE][00 00] (the old-IC fields take no ISO-8859-15). From the ISO field (01, Latin-1 bytes
// from toIso, A4 = the euro sign) or the UTF-8 field (02); a UTF-16 field (00) is already in that form.
std::string utf16Field(const std::string& f) {
    if (f.empty() || f[0] == '\0') return f;
    std::vector<unsigned> cp;
    if (f[0] == '\x01') { for (size_t i = 1; i < f.size() && f[i]; ++i) { const unsigned c = (unsigned char)f[i]; cp.push_back(c == 0xA4 ? 0x20AC : c); } }
    else if (f.size() >= 2) cp = codePoints(f.substr(1, f.size() - 2));
    std::string o(1, '\0');
    for (size_t i = 0; i < cp.size(); ++i) { const unsigned u = cp[i] > 0xFFFF ? '?' : cp[i]; o += (char)(u >> 8); o += (char)(u & 0xFF); }
    o += '\0'; o += '\0';
    return o;
}
void textField(unsigned inst, const std::string& fieldIn) {
    const std::string field = g_6wa ? utf16Field(fieldIn) : fieldIn;
    std::vector<uint8_t> b; put16(b, inst);
    for (size_t i = 0; i < field.size(); ++i) b.push_back((uint8_t)field[i]);
    send(0x210, b);
}
void text(unsigned inst, const std::string& iso) { textField(inst, fieldIso(iso)); }   // 01 = ISO-8859-15 (car-verified, umlauts ok)
// distance and unit. 6WA with the HUD's fields: in UTF-16 (shown on an F15), then in ISO-8859-15 (an F11 took only that)
void number(unsigned inst, const std::string& ascii) {
    text(inst, ascii);
    if (!g_6waHud) return;
    const std::string f = fieldIso(ascii);
    std::vector<uint8_t> b; put16(b, inst); b.insert(b.end(), f.begin(), f.end());
    send(0x210, b);
}

// ---- the polygons (plane 0x1F, y grows downwards); what they look like: cluster_arrows.hpp ----------------------------
typedef carrow::Pt Pt;
unsigned g_item = 0x80;
unsigned g_inst = kDraw;                             // instance the polygons go to
void polyline(const std::vector<Pt>& p, int type) {
    std::vector<uint8_t> b; put16(b, g_inst); put16(b, g_item++); b.push_back((uint8_t)type); b.push_back((uint8_t)p.size());
    for (size_t i = 0; i < p.size(); ++i) {
        Pt q = p[i];
        // HUD picture: our arrow is made for a box around 116,93 (carrow::styleHud); fill the HUD picture
        // area so it is large (car 2026-11-27: it was tiny). Fall back to the old fixed scale if the size is unknown.
        if (g_hud && (g_inst == kDraw || g_inst == kOther)) {
            if (g_hudW > 0 && g_hudH > 0) {
                const double mg = 8, nw = 112, nh = 106, cx = 116, cy = 93, shrink = 0.63;   // arrow box; car 2026-11-30: another 10% smaller (did not always fit)
                double s = (g_hudW - 2 * mg) / nw; const double sy = (g_hudH - 2 * mg) / nh; if (sy < s) s = sy;
                s *= shrink;
                q.x = (int)(g_hudW / 2.0 + (q.x - cx) * s); q.y = (int)(g_hudH / 2.0 + (q.y - cy) * s);
            } else { q.x = (int)((q.x - 116) * 0.75 + 80); q.y = (int)(q.y * 0.75 + 10); }
        }
        put16(b, q.x); put16(b, q.y);
    }
    send(0x21D, b);
}
Pt P(double x, double y) { Pt p; p.x = (int)floor(x + 0.5); p.y = (int)floor(y + 0.5); return p; }
void polyline(const carrow::Shape& s) {
    std::vector<Pt> p;
    for (size_t i = 0; i < s.p.size(); ++i) p.push_back(P(s.p[i].x, s.p[i].y));
    polyline(p, s.type);
}
// The speed limit sign's place (see drawSign): right of the arrow, but not at the picture's edge. The Mini's head-up display shows
// the 120 points only up to about 106 (top) .. 112 (photo 2026-12-20: the ring cut off on the right), so the sign ends at
// 102. The arrow beside it has a box that reaches a little over the left edge: the shapes leave that much free in it
const double kSignPart = 0.235;                       // was 0.32: too big beside the arrow (discussion 46)
double signRadius() { return g_6wa && !g_6waHud && g_boxMeasured ? (g_box.y1 - g_box.y0) * kSignPart : 0; }
double signLeft() { return g_box.x1 - (g_box.x1 - g_box.x0) * 0.14 - 2 * signRadius(); }
// the big arrow: outlines on the 6WB cluster and the M cluster's HUD, filled on a 6WA, always inside the display's box
// exit: a roundabout's exit number, 0 = not known
void drawManeuver(int type, bool hasAngle, long long angle, const std::string& exits = "", bool besideSign = false, int exit = 0) {
    const double w = g_box.x1 - g_box.x0, x0 = besideSign ? g_box.x0 - 0.06 * w : g_box.x0, x1 = besideSign ? signLeft() - 2 : g_box.x1;
    const carrow::Style st = g_6wa ? carrow::style6wa(x0, g_box.y0, x1, g_box.y1)
                                   : g_hud ? carrow::styleHud() : carrow::style6wb();
    if (type < 0) return;                            // the phone named a turn it has not sent yet: no arrow
    const std::vector<carrow::Poly> v = carrow::maneuver(type, hasAngle, angle, exits, st, exit);
    bool thin = false;                               // the exit number's lines, thinner than the arrow's
    for (size_t i = 0; i < v.size(); ++i) {
        if (!g_6wa && v[i].thin != thin) { thin = v[i].thin; lineWidth(g_inst, thin ? kThinLine : g_hud ? kHudLine : kLine); }
        polyline(v[i].p, v[i].type);
    }
    if (thin) lineWidth(g_inst, g_hud ? kHudLine : kLine);
}
// ---- speed limit sign right of the arrow, in the old IC's picture only, where the cluster said its size (the
// Mini: 120 x 72). The idea of a sign from polygons is Rainer Tok's (valinet/nbt-aacp, nbt_cluster.cpp); a 6WB has its
// picture fields for it (topLine).
// Compared with BMW's own sign on a photo of a head-up display (2026-12-21):
// as BMW's, a red ring round a white disc, the number dark. A red disc, a white disc on it, the number on
// that: 21B sets the colour of what is drawn after it (CLUSTER-HUDTERMINAL.md, as above); the 6WA's palette (PR 96) has 2 red,
// 3 dark red, 4 white, 0 and 1 "empty". A head-up display shows black as nothing, so an empty colour there may be black
// or no drawing at all: the number is drawn in dark red and then in 1 over it, so it is dark either way. Dim (the fade,
// sign_fade.hpp): the disc in dark red alone, the number on it in 1.
const uint8_t k6waRed = 0x02, k6waDarkRed = 0x03, k6waInk = 0x01;
using carrow::strokes;   // the digits, also of the number in a roundabout
void signDisc(double cx, double cy, double r) {
    carrow::Shape d; d.type = 3;
    for (int i = 0; i < 24; ++i) d.p.push_back(carrow::at(carrow::mk(cx, cy), i * 15, r));
    polyline(d);
}
void signNumber(int limit, double cx, double cy, double r) {
    char num[8]; snprintf(num, sizeof(num), "%d", limit);
    const size_t len = strlen(num);
    const double sc = r * (len > 2 ? 0.56 : 0.78) / 8, gap = sc * (len > 2 ? 2.9 : 2.2), half = sc * (len > 2 ? 0.74 : 0.70);
    double x = cx - (len * 4 * sc + (len - 1) * gap) / 2;
    for (size_t k = 0; k < len; ++k, x += 4 * sc + gap) {
        int n = 0; const double* p = strokes(num[k], n);
        for (int i = 0; p && i + 1 < n; ++i)
            if (p[2 * i] >= 0 && p[2 * i + 2] >= 0)
                polyline(carrow::band(carrow::mk(x + p[2 * i] * sc, cy + (p[2 * i + 1] - 4) * sc),
                                      carrow::mk(x + p[2 * i + 2] * sc, cy + (p[2 * i + 3] - 4) * sc), half));
    }
}
void drawSign(int limit, int level = signfade::kFull) {
    const double r = signRadius(), cx = signLeft() + r, cy = (g_box.y0 + g_box.y1) / 2;
    if (level == signfade::kDim) {
        colour(g_inst, k6waDarkRed); signDisc(cx, cy, r);
        colour(g_inst, k6waInk); signNumber(limit, cx, cy, r);
    } else {
        colour(g_inst, k6waRed); signDisc(cx, cy, r);
        colour(g_inst, k6waWhite); signDisc(cx, cy, r * 0.78);
        colour(g_inst, k6waDarkRed); signNumber(limit, cx, cy, r);
        colour(g_inst, k6waInk); signNumber(limit, cx, cy, r);
    }
    colour(g_inst, k6waWhite);
}
// ---- lane row at the bottom of the plane: one small filled arrow per lane, the lane(s) to take bright ----------------
struct Lane { int shape; bool take; };
std::vector<Lane> parseLanes(const std::string& s) {      // "4h,1o,1o"
    std::vector<Lane> v;
    size_t i = 0;
    while (i < s.size()) {
        size_t e = s.find(',', i); if (e == std::string::npos) e = s.size();
        if (e > i) { Lane l; l.shape = atoi(s.c_str() + i); l.take = s[e - 1] == 'h'; v.push_back(l); }
        i = e + 1;
    }
    return v;
}
// lane row in the flat strip 0x23 (283 x 40) right above the cluster's info line, where the iDrive navigation shows its
// lanes (car 2026-11-08, frame test). One lane: filled = a lane to take, outline only = the others (grey was invisible).
void smallArrow(double cx, double angDeg, bool uturnLeft, bool uturnRight, bool take) {
    const double base = 35, knee = 21;
    std::vector<carrow::V> p; p.push_back(carrow::mk(cx, base));
    if (uturnLeft || uturnRight) {
        const double s = uturnLeft ? -1 : 1;
        p.push_back(carrow::mk(cx, 14)); p.push_back(carrow::mk(cx + s * 10, 14)); p.push_back(carrow::mk(cx + s * 10, 20));
    } else if (angDeg == 0) p.push_back(carrow::mk(cx, 14));
    else { const carrow::V k = carrow::mk(cx, knee); p.push_back(k); p.push_back(carrow::at(k, angDeg, 7)); }
    polyline(carrow::arrow(p, 3, 8, 7, take ? 3 : 2));
}
void drawLanes(const std::vector<Lane>& lanes) {
    if (!kLanes) return;                                 // HUD and 6WA layouts: no lane strip
    static const double ang[10] = { 0, 0, -45, 45, -90, 90, -135, 135, 0, 0 };
    const double step = 30, x0 = 141 - step * (lanes.size() - 1) / 2.0;
    g_inst = kLanes; g_item = 0x80;
    clearInst(kLanes); colour(kLanes, kColour); lineWidth(kLanes, kLaneLine);
    for (size_t i = 0; i < lanes.size() && i < 9; ++i) {
        int sh = lanes[i].shape; if (sh < 0 || sh > 9) sh = 1;
        smallArrow(x0 + i * step, ang[sh], sh == 8, sh == 9, lanes[i].take);
    }
    g_inst = kDraw;
}

// ---- on-board computer: arrival time and distance to the destination -----------------------------------------------
// A car trace of 2026-12-14 and a test in an F07 with the 6WB cluster: while it guides, iDrive's navigation sends two Status messages of its FBlock 52 every 2 s. Sent straight to
// the cluster from our own device they fill "arrival time" and "distance to destination" and unlock those two fields:
//   D10 [dist m u32][02][hour][minute][00 02]              no route: ff ff ff ff 02 fd fd 00 00
//   467 [00 02][dist m u32][dist m u32][minutes u16][00]   no route: 00 00, then eleven ff
// The arrival time is the car's own clock plus the phone's seconds to the destination. The clock: the cluster's Status of
// FBlock E0 fkt 515 [00 00][?][hour][minute][second]..., several a second; without it nothing is sent.
// The phone's seconds are aged by the time since its message (dest_at): a phone that says nothing new while the car stands
// still made the arrival time creep on with the clock. The seconds of the sum are dropped.
// The file cluster.noeta next to the menu app switches this off, at once.
bool g_etaOn = false;
// Until 1.8.1 our own rules for sending (most/client.hpp) stopped both, as a Status needs allowExact(): nothing ever arrived.
// False = not sent. sendEta() says it again in 2 s anyway, only clearEta() needs the second try of g_lost.
bool sendNav52(uint16_t fkt, const std::vector<uint8_t>& data) {
    nbt::most::Msg m;
    m.txType = 0; m.varTag = 1; m.varVal = 0;
    m.dst = g_kombi; m.src = 0; m.fblock = 0x52; m.inst = 0; m.fkt = fkt; m.opType = nbt::most::kOpStatus; m.hdrTag = 0xFFFFu;
    m.data = data;
    const bool sent = g_most.send(m);
    usleep(15000);
    return sent;
}
void put32(std::vector<uint8_t>& b, long long v) { put16(b, (int)((v >> 16) & 0xffff)); put16(b, (int)(v & 0xffff)); }
bool clockKnown() {
    pthread_mutex_lock(&g_clockMx);
    const bool k = g_carMin >= 0;
    pthread_mutex_unlock(&g_clockMx);
    return k;
}
// the minute of the day at now + left ms, by the car's clock: the minute carMin began at carMinAt
int arrivalMinute(int carMin, long long carMinAt, long long now, long long leftMs) {
    return (int)((carMin * 60000LL + (now - carMinAt) + leftMs) / 60000 % 1440);
}
// the phone's seconds, given at destAt (0: not known, taken as now), as ms from now on; never below 0
long long leftMs(long long etaS, long long destAt, long long now) {
    const long long age = destAt > 0 && now > destAt ? now - destAt : 0, left = etaS * 1000 - age;
    return left > 0 ? left : 0;
}
void sendEta(long long destM, long long etaS, long long destAt) {
    const long long now = nowMs(), left = leftMs(etaS, destAt, now), min = (left + 30000) / 60000;
    pthread_mutex_lock(&g_clockMx);
    const int arrive = arrivalMinute(g_carMin, g_carMinAt, now, left);
    pthread_mutex_unlock(&g_clockMx);
    std::vector<uint8_t> a, b;
    put32(a, destM); a.push_back(2); a.push_back((uint8_t)(arrive / 60)); a.push_back((uint8_t)(arrive % 60)); put16(a, 2);
    put16(b, 2); put32(b, destM); put32(b, destM); put16(b, min > 0xffff ? 0xffff : (int)min); b.push_back(0);
    sendNav52(0xD10, a); sendNav52(0x467, b);
    g_etaOn = true;
}
void clearEta() {
    static const uint8_t a[9] = { 0xff, 0xff, 0xff, 0xff, 0x02, 0xfd, 0xfd, 0x00, 0x00 };
    std::vector<uint8_t> b(13, 0xff); b[0] = b[1] = 0;
    const bool dist = sendNav52(0xD10, std::vector<uint8_t>(a, a + 9)), nav = sendNav52(0x467, b);
    if (!dist || !nav) g_lost = true;
    g_etaOn = false;
}

struct Nav { long long destM, etaS, destAt; int status, type, unit, type2, speedLimit, exit; long long angle, dist; bool hasAngle; long mtime; std::string distText, road, road2, lanes, exits; };
bool readNavFile(const char* name, Nav& n) {
    struct stat st;
    if (stat(inRam(name).c_str(), &st) != 0) return false;
    FILE* f = fopen(inRam(name).c_str(), "r");
    if (!f) return false;
    n = Nav(); n.status = n.type = n.unit = n.speedLimit = n.exit = 0; n.type2 = -1; n.angle = 0; n.dist = -1; n.hasAngle = false; n.mtime = (long)st.st_mtime;
    n.destM = n.etaS = -1; n.destAt = 0;
    char line[300];
    while (fgets(line, sizeof(line), f)) {
        size_t l = strlen(line);
        while (l && (line[l - 1] == '\n' || line[l - 1] == '\r')) line[--l] = 0;
        if (!strncmp(line, "status=", 7)) n.status = atoi(line + 7);
        else if (!strncmp(line, "type=", 5)) n.type = atoi(line + 5);
        else if (!strncmp(line, "angle=", 6)) n.angle = atoll(line + 6);
        else if (!strncmp(line, "has_angle=", 10)) n.hasAngle = atoi(line + 10) != 0;
        else if (!strncmp(line, "dist_m=", 7)) n.dist = atoll(line + 7);
        else if (!strncmp(line, "dist_text=", 10)) n.distText = line + 10;
        else if (!strncmp(line, "unit=", 5)) n.unit = atoi(line + 5);
        else if (!strncmp(line, "road=", 5)) n.road = line + 5;
        else if (!strncmp(line, "type2=", 6)) n.type2 = atoi(line + 6);
        else if (!strncmp(line, "road2=", 6)) n.road2 = line + 6;
        else if (!strncmp(line, "lanes=", 6)) n.lanes = line + 6;
        else if (!strncmp(line, "exit=", 5)) n.exit = atoi(line + 5);
        else if (!strncmp(line, "exits=", 6)) n.exits = line + 6;
        else if (!strncmp(line, "dest_m=", 7)) n.destM = atoll(line + 7);
        else if (!strncmp(line, "eta_s=", 6)) n.etaS = atoll(line + 6);
        else if (!strncmp(line, "dest_at=", 8)) n.destAt = atoll(line + 8);
    }
    fclose(f);
    if (n.angle < -360 || n.angle > 360) { n.angle = 0; n.hasAngle = false; }   // the phone's number: no angle
    return true;
}
// nbt-aad's record: "<state> <pid> ... aa | carplay | -"
std::string sessionRecord() {
    char who[80] = "";
    if (FILE* f = fopen(inRam("nbt-aad-state").c_str(), "r")) { if (!fgets(who, sizeof who, f)) who[0] = 0; fclose(f); }
    return who;
}
// iDrive's own route runs, as iDrive itself says ("route <1|0> <iDrive's pid>", rhmiapp_id4/nbt_aad4_app.cpp). A file left by
// an iDrive that is gone does not count.
bool bmwRoute() {
    int on = 0, pid = 0;
    if (FILE* f = fopen(inRam("nbt-aad-bmwroute").c_str(), "r")) {
        if (fscanf(f, "route %d %d", &on, &pid) != 2) on = 0;
        fclose(f);
    }
    return on == 1 && pid > 0 && (kill((pid_t)pid, 0) == 0 || errno == EPERM);
}
// Each phone's directions are a file of their own: an iPhone that is only connected may guide too while Android Auto is on the
// screen, and the arrow belongs to the phone the driver sees. nbt-aad's file is Android Auto's, or in a CarPlay session Waze's card off the
// picture (screen_nav.cpp), which the iPhone does not tell: it counts while the iPhone itself guides nothing.
bool readNav(Nav& n) {
    const bool aa = sessionRecord().find(" aa") != std::string::npos;
    if (aa) return readNavFile("nbt-aad-nav.state", n);
    Nav card;
    const bool own = readNavFile("nbt-carplay-nav.state", n);
    if (own && n.status == 1 && (long)time(0) - n.mtime < 15) return true;
    if (!readNavFile("nbt-aad-nav.state", card) || (own && card.status != 1)) return own;
    n = card;
    return true;
}
// the limit nbt_screennav read off the phone's picture ("limit=N"), written again at every read: 12 s old at most
int readSpeedLimit() {
    const std::string file = inRam("nbt-aad-speedlimit"); const char* const path = file.c_str();
    struct stat st;
    FILE* f = stat(path, &st) == 0 && time(0) - (long)st.st_mtime <= 12 ? fopen(path, "r") : 0;
    if (!f) return 0;
    int v = 0;
    if (fscanf(f, "limit=%d", &v) != 1 || v < 5 || v > 160) v = 0;
    fclose(f);
    return v;
}
bool aaRunning() {
    FILE* f = fopen(inRam("nbt-aad-state").c_str(), "r");   // "connected <pid> ..." (main.cpp)
    if (!f) return false;
    char st[20] = ""; int pid = 0;
    const bool got = fscanf(f, "%19s %d", st, &pid) == 2;
    fclose(f);
    return got && !strcmp(st, "connected") && pid > 0 && (kill(pid, 0) == 0 || errno != ESRCH);
}
// The menu's "Song in cluster" row (song-info.on, default off), and what the phone on the screen plays: nbt-carplay's file or
// Android Auto's (cluster/media_state.hpp). state 1 stopped, 2 playing, 3 paused; seconds, -1 not known.
struct NowPlaying { int state; long long position, duration, ageMs; std::string song, artist; };
bool readNowPlaying(NowPlaying& np) {
    np.state = 0; np.position = np.duration = -1; np.ageMs = 0; np.song.clear(); np.artist.clear();
    FILE* f = fopen(inRam(sessionRecord().find(" carplay") != std::string::npos ? "nbt-carplay-media.state" : "nbt-aad-media.state").c_str(), "r");
    if (!f) return false;
    struct stat st;
    if (fstat(fileno(f), &st) == 0) np.ageMs = ((long long)time(0) - st.st_mtime) * 1000;
    char line[300];
    while (fgets(line, sizeof(line), f)) {
        line[strcspn(line, "\r\n")] = 0;
        if (!strncmp(line, "state=", 6)) np.state = atoi(line + 6);
        else if (!strncmp(line, "title=", 6)) np.song = line + 6;
        else if (!strncmp(line, "artist=", 7)) np.artist = line + 7;
        else if (!strncmp(line, "position=", 9)) np.position = atoll(line + 9);
        else if (!strncmp(line, "duration=", 9)) np.duration = atoll(line + 9);
    }
    fclose(f);
    return true;
}
std::string unitText(int u) {
    switch (u) { case 1: return "m"; case 2: case 3: return "km"; case 4: case 5: return "mi"; case 6: return "ft"; case 7: return "yd"; default: return ""; }
}
std::string distFromMeters(long long m, int unit) {   // the phone's display units: 2/3 km, 4/5 mi (3, 5 with a decimal), 6 ft, 7 yd
    char t[16];
    switch (unit) {
    case 2: snprintf(t, sizeof(t), "%.0f", m / 1000.0); break;
    case 3: snprintf(t, sizeof(t), "%.1f", m / 1000.0); break;
    case 4: snprintf(t, sizeof(t), "%.0f", m / 1609.344); break;
    case 5: snprintf(t, sizeof(t), "%.1f", m / 1609.344); break;
    case 6: snprintf(t, sizeof(t), "%.0f", m * 3.28084); break;
    case 7: snprintf(t, sizeof(t), "%.0f", m * 1.09361); break;
    default: snprintf(t, sizeof(t), "%lld", m); break;
    }
    return t;
}
// m / ft / yd rounded as the phone's own screen shows them: steps of 10 below 100, of 50 below 500, else of 100 (54 yd ->
// 50, 276 yd -> 300). (A car, 2026-12-04: "54 yd", "33 yd" from the raw meters.)
// "1,100" in these units is thousands, never a decimal. Other units and anything not a plain number stay as they are.
std::string roundShort(const std::string& in, int unit) {
    if (unit != 1 && unit != 6 && unit != 7) return in;
    std::string d;
    for (size_t i = 0; i < in.size(); ++i) if (in[i] != ',') d += in[i];
    if (d.empty() || d.size() > 9 || d.find_first_not_of("0123456789") != std::string::npos) return in;
    const long v = atol(d.c_str()), step = v < 100 ? 10 : v < 500 ? 50 : 100;
    char t[16];
    snprintf(t, sizeof(t), "%ld", (v + step / 2) / step * step);
    return t;
}
std::string fitStreet(const std::string& isoIn) {  // 6WB cluster: about 15 characters, cut on the left; HUD: more
    const size_t maxLen = streetMax();               // car 2026-11-30: "Street Rd / Example Rd" lost everything after "/"
    std::string iso = isoIn;
    // HUD (car 2026-11-30): it shows the start of a long name in big letters and drops the rest, so "A / B" ended in "/"
    if (g_hud || g_6waHud) {
        const size_t slash = iso.find(" / ");
        if (slash != std::string::npos && slash > 0) iso.erase(slash);
    }
    const char* longForms[] = { "stra\xDF" "e", "Stra\xDF" "e", "strasse", "Strasse" };
    for (int i = 0; i < 4; ++i) {                    // "...straße" -> "...str."
        size_t p = iso.find(longForms[i]);
        if (p != std::string::npos) iso.replace(p, strlen(longForms[i]), i % 2 ? "Str." : "str.");
    }
    if (iso.size() <= maxLen) return iso;
    if (iso.compare(0, 9, "Richtung ") == 0) iso.erase(0, 9);   // "Richtung Rhönstr." -> "Rhönstr."
    if (iso.size() <= maxLen) return iso;
    size_t cut = iso.rfind(' ', maxLen);             // whole words only
    if (cut == std::string::npos || cut < 6) cut = maxLen - 1;
    std::string r = iso.substr(0, cut);
    while (!r.empty() && (r[r.size() - 1] == ' ' || r[r.size() - 1] == '-' || r[r.size() - 1] == '/')) r.erase(r.size() - 1);
    return r;
}

// 6WA: the whole street name (car 2026-12-16, Google Maps: "towards \xd1\x83\xd0\xbb. \xe2\x80\x9e...\xe2\x80\x9c" showed as "towards \xd1\x83\xd0\xbb.", the name
// itself cut off). Quotation marks and the direction word in front are left out, and what is
// still too long is shown in parts of whole words, 3 s each (also the two names of "A / B").
std::vector<std::string> roadParts(const std::string& road) {
    const size_t maxLen = streetMax();
    static const char* const kQuotes[] = { "\xe2\x80\x9e", "\xe2\x80\x9c", "\xe2\x80\x9d", "\xc2\xab", "\xc2\xbb", "\"" };
    static const char* const kTo[] = { "towards ", "Towards ", "toward ", "Toward ", "onto ", "Richtung ",
                                       "\xd0\xba\xd1\x8a\xd0\xbc " /* Bulgarian "k'm" */ };
    std::string s = road;
    for (size_t q = 0; q < sizeof(kQuotes) / sizeof(kQuotes[0]); ++q)
        for (size_t p; (p = s.find(kQuotes[q])) != std::string::npos;) s.erase(p, strlen(kQuotes[q]));
    for (size_t i = 0; i < sizeof(kTo) / sizeof(kTo[0]); ++i)
        if (s.compare(0, strlen(kTo[i]), kTo[i]) == 0) { s.erase(0, strlen(kTo[i])); break; }
    std::vector<std::string> parts;
    std::string line;
    size_t at = 0;
    while (at <= s.size()) {
        size_t end = s.find(' ', at);
        if (end == std::string::npos) end = s.size();
        const std::string word = s.substr(at, end - at);
        at = end + 1;
        if (word == "/") { if (!line.empty()) parts.push_back(line); line.clear(); continue; }
        if (word.empty()) continue;
        if (!line.empty() && codePoints(line + " " + word).size() > maxLen) { parts.push_back(line); line.clear(); }
        line += (line.empty() ? "" : " ") + word;
    }
    if (!line.empty() || parts.empty()) parts.push_back(line);
    return parts;
}

// ---- road shields as bitmaps ------------------------------------------------------------------------------------------
// ImageAddBitmap C05 into the RoadIcon areas 0x18/0x19 = the whole top line, 305 x 44 (ImageGetSize result [inst]
// [01][w u16][h u16]; car 2026-11-08: a 49 x 44 picture came out as a striped band; the size must match exactly). Format NBT_RLE32 ("Bosch", file type 1),
// from the guidance viewer's CGVRLE32Compressor (NavigationGuidanceViewer_NV 0x80f0972): packets
//   [0x80 | n][A R G B]          n (2..127) times this pixel
//   [n][n x (A R G B)]           n (1..127) single pixels
// row after row without breaks, the stream zero-padded to a multiple of 8 bytes (always at least 1 byte of padding).
const int kIconW = 305, kIconH = 44;
const uint32_t kClear = 0x00000000, kBlue = 0xFF00579C, kYellow = 0xFFFFC000, kWhite = 0xFFFFFFFF, kBlack = 0xFF000000;
// byte order on the wire A B G R (car 2026-11-08: A R G B turned the blue shield brown)
void putArgb(std::vector<uint8_t>& o, uint32_t c) { o.push_back(c >> 24); o.push_back(c); o.push_back(c >> 8); o.push_back(c >> 16); }
void flushLit(std::vector<uint8_t>& o, std::vector<uint32_t>& lit) {
    if (lit.empty()) return;
    o.push_back((uint8_t)lit.size());
    for (size_t i = 0; i < lit.size(); ++i) putArgb(o, lit[i]);
    lit.clear();
}
std::vector<uint8_t> rle32(const std::vector<uint32_t>& px) {
    std::vector<uint8_t> o;
    std::vector<uint32_t> lit;
    size_t i = 0;
    while (i < px.size()) {
        size_t n = 1;
        while (i + n < px.size() && px[i + n] == px[i] && n < 127) ++n;
        if (n >= 2) { flushLit(o, lit); o.push_back((uint8_t)(0x80 | n)); putArgb(o, px[i]); }
        else { lit.push_back(px[i]); if (lit.size() == 127) flushLit(o, lit); }
        i += n;
    }
    flushLit(o, lit);
    const size_t pad = 8 - o.size() % 8;
    o.insert(o.end(), pad, 0);
    return o;
}
// ---- smooth drawing for the top-line picture (the 5x7 pixel digits looked coarse) -------------------
// Everything is anti-aliased by coverage = distance to the shape edge. Edge pixels are blended over black and kept
// opaque (the cluster background behind the top line is black; partial alpha is not proven on the cluster).
uint32_t mixArgb(uint32_t a, uint32_t b, double t) {             // t = 0 -> a, 1 -> b
    if (t <= 0) return a; if (t >= 1) return b;
    uint32_t r = 0xFF000000;
    for (int sh = 0; sh < 24; sh += 8) {
        const double ca = (a >> sh) & 0xff, cb = (b >> sh) & 0xff;
        r |= (uint32_t)(ca + (cb - ca) * t + 0.5) << sh;
    }
    return r;
}
void blendPx(std::vector<uint32_t>& px, int x, int y, uint32_t c, double cover) {
    if (x < 0 || x >= kIconW || y < 0 || y >= kIconH || cover <= 0) return;
    uint32_t& d = px[y * kIconW + x];
    const uint32_t under = (d >> 24) ? d : 0xFF000000;              // transparent counts as the black background
    d = mixArgb(under, c, cover > 1 ? 1 : cover);
}
double lineDist(double px, double py, double ax, double ay, double bx, double by) {
    const double dx = bx - ax, dy = by - ay, l2 = dx * dx + dy * dy;
    double t = l2 > 0 ? ((px - ax) * dx + (py - ay) * dy) / l2 : 0; if (t < 0) t = 0; if (t > 1) t = 1;
    const double qx = ax + t * dx - px, qy = ay + t * dy - py;
    return sqrt(qx * qx + qy * qy);
}
// a number centred at (cx, cy), digit height h px, stroke width sw px
void drawNumber(std::vector<uint32_t>& px, const std::string& num, double cx, double cy, double h, double sw, uint32_t ink) {
    const double sc = h / 8.0, dw = 4 * sc, gap = sc * 1.6;
    const double total = num.size() * dw + (num.size() > 1 ? (num.size() - 1) * gap : 0);
    double x0 = cx - total / 2;
    for (size_t k = 0; k < num.size(); ++k, x0 += dw + gap) {
        int n = 0; const double* p = strokes(num[k], n);
        if (!p) continue;
        const int bx0 = (int)floor(x0 - sw), bx1 = (int)ceil(x0 + dw + sw), by0 = (int)floor(cy - h / 2 - sw), by1 = (int)ceil(cy + h / 2 + sw);
        for (int y = by0; y <= by1; ++y)
            for (int x = bx0; x <= bx1; ++x) {
                double best = 1e9;
                for (int i = 0; i + 1 < n; ++i) {
                    if (p[2 * i] < 0 || p[2 * i + 2] < 0) continue;
                    const double dd = lineDist(x + 0.5, y + 0.5, x0 + p[2 * i] * sc, cy - h / 2 + p[2 * i + 1] * sc,
                                               x0 + p[2 * i + 2] * sc, cy - h / 2 + p[2 * i + 3] * sc);
                    if (dd < best) best = dd;
                }
                blendPx(px, x, y, ink, sw / 2 + 0.5 - best);
            }
    }
}
// signed distance to a rounded rectangle (negative inside)
double roundRectDist(double x, double y, double x0, double y0, double x1, double y1, double r) {
    const double cx = (x0 + x1) / 2, cy = (y0 + y1) / 2, hx = (x1 - x0) / 2 - r, hy = (y1 - y0) / 2 - r;
    const double qx = fabs(x - cx) - hx, qy = fabs(y - cy) - hy;
    const double ox = qx > 0 ? qx : 0, oy = qy > 0 ? qy : 0;
    return sqrt(ox * ox + oy * oy) + (qx > qy ? (qx < 0 ? qx : 0) : (qy < 0 ? qy : 0)) - r;
}
// autobahn: white number on blue with a white rim; bundesstraße: black number on yellow with a black rim
std::vector<uint32_t> shield(bool autobahn, const std::string& number) {
    std::vector<uint32_t> px(kIconW * kIconH, kClear);
    const double x0 = 1.5, x1 = 53.5, y0 = 5.5, y1 = 38.5, r = 6;  // 52 x 33 sign at the left end of the line
    const uint32_t fill = autobahn ? kBlue : kYellow, ink = autobahn ? kWhite : kBlack;
    for (int y = 0; y < kIconH; ++y)
        for (int x = 0; x < 60; ++x) {
            const double d = roundRectDist(x + 0.5, y + 0.5, x0, y0, x1, y1, r);
            if (d > 0.5) continue;
            blendPx(px, x, y, ink, 0.5 - d);                         // outer edge of the rim
            const double di = roundRectDist(x + 0.5, y + 0.5, x0 + 2.2, y0 + 2.2, x1 - 2.2, y1 - 2.2, r - 2.2);
            if (di < 0.5) blendPx(px, x, y, fill, 0.5 - di);         // inside the rim
        }
    const double h = number.size() > 2 ? 17 : 19;
    drawNumber(px, number, (x0 + x1) / 2, (y0 + y1) / 2, h, number.size() > 2 ? 2.6 : 3.0, ink);
    return px;
}
// speed limit sign (red ring, white disc, black number) into an existing top-line picture, centre x = cx; dim (the fade,
// sign_fade.hpp): dark red round grey
const uint32_t kRed = 0xFFE01010, kDimRed = 0xFF601010, kDimWhite = 0xFF686868;
void speedSign(std::vector<uint32_t>& px, int cx, int limit, int level = signfade::kFull) {
    const uint32_t ring = level == signfade::kDim ? kDimRed : kRed, disc = level == signfade::kDim ? kDimWhite : kWhite;
    const double cy = 22, ro = 20.5, ri = 15.2;
    for (int y = 0; y < kIconH; ++y)
        for (int x = cx - 22; x <= cx + 22; ++x) {
            const double d = sqrt((x + 0.5 - cx) * (x + 0.5 - cx) + (y + 0.5 - cy) * (y + 0.5 - cy));
            if (d > ro + 0.5) continue;
            blendPx(px, x, y, ring, ro + 0.5 - d);
            if (d < ri + 0.5) blendPx(px, x, y, disc, ri + 0.5 - d);
        }
    char num[8]; snprintf(num, sizeof(num), "%d", limit);
    drawNumber(px, num, cx, cy, strlen(num) > 2 ? 13 : 15, strlen(num) > 2 ? 2.4 : 2.8, kBlack);
}
// the whole top-line picture: road shield at the left, speed limit sign next to it (either may be missing)
std::vector<uint32_t> topLine(const std::string& sh, int limit, int level = signfade::kFull) {
    std::vector<uint32_t> px = sh.empty() ? std::vector<uint32_t>(kIconW * kIconH, kClear) : shield(sh[0] == 'A', sh.substr(1));
    if (limit > 0) speedSign(px, sh.empty() ? 23 : 80, limit, level);
    return px;
}
// ImageAddBitmap, layout found on the car 2026-11-08 (ResultAck [inst][bitmapId][p5]; a wrong 4th byte = ErrorAck 06 04):
//   [inst u16][x u16][y u16][file type 1][1][0][bitmap id][RLE32 data]   on transmission type 0 (tx 4 gets no answer)
uint8_t g_bmpId = 0;
void addBitmap(unsigned inst, const std::vector<uint8_t>& rle) {
    std::vector<uint8_t> b; put16(b, inst); put16(b, 0); put16(b, 0);
    g_bmpId = (uint8_t)(g_bmpId % 200 + 1);
    b.push_back(1); b.push_back(1); b.push_back(0); b.push_back(g_bmpId);
    b.insert(b.end(), rle.begin(), rle.end());
    send(0xC05, b, 1);                                // tx 1 = asynchronous channel: tx 0 fails above ~6 KB (ErrorAck 0C)
}
// "A 66", "A66 Frankfurt", "Richtung B 40" -> "A66" / "B40"; "" if the road carries no motorway/federal road number
std::string roadShield(const std::string& s) {
    for (size_t i = 0; i < s.size(); ++i) {
        if (s[i] != 'A' && s[i] != 'B') continue;
        if (i > 0 && (isalnum((unsigned char)s[i - 1]) || (unsigned char)s[i - 1] >= 0x80)) continue;
        size_t j = i + 1;
        if (j < s.size() && s[j] == ' ') ++j;
        size_t k = j;
        while (k < s.size() && k - j < 4 && isdigit((unsigned char)s[k])) ++k;
        if (k == j || k - j > 3) continue;
        if (k < s.size() && (isalnum((unsigned char)s[k]) || (unsigned char)s[k] >= 0x80)) continue;
        return std::string(1, s[i]) + s.substr(j, k - j);
    }
    return "";
}
// "A 66 Frankfurt" -> "Frankfurt" when the shield shows the number
std::string withoutShield(const std::string& road, const std::string& sh) {
    std::string spaced = sh.substr(0, 1) + " " + sh.substr(1);
    std::string r = road; size_t p = r.find(spaced); size_t l = spaced.size();
    if (p == std::string::npos) { p = r.find(sh); l = sh.size(); }
    if (p == std::string::npos) return road;
    r.erase(p, l);
    while (!r.empty() && (r[0] == ' ' || r[0] == '-' || r[0] == ',' || r[0] == '/')) r.erase(0, 1);
    while (!r.empty() && (r[r.size() - 1] == ' ' || r[r.size() - 1] == '-')) r.erase(r.size() - 1);
    return r;
}
// ---- layout (car 2026-11-25: M cluster, the windscreen HUD shows what is drawn on 82/00) ---------------------------
// iDrive's own route that boot: panel 01 (205), picture 04/05 (21D polygons, 20E swap), overlay 08/09, texts 0C 0D 10
// (210), distance bar 13 (227). Our arrow + "TEST" / "123" / "m" in those handles showed in the HUD. The numbers change
// per boot (06/07 in an earlier one); the texts sit 8 above the picture in both.
// the cluster's answers come late and bunched (car 2026-11-25: four 210 answers in one burst, seconds after the requests)
void textProbe(const unsigned* hs, unsigned n) {
    for (unsigned i = 0; i < n; ++i) if (hs[i] && hs[i] < 64) { g_ans[kAnsText][hs[i]] = 0; text(hs[i], ""); }
    for (int i = 0; i < 150 && !g_stop; ++i) {
        bool all = true;
        for (unsigned k = 0; k < n; ++k) if (hs[k] && hs[k] < 64 && !g_ans[kAnsText][hs[k]]) all = false;
        if (all) break;
        usleep(20000);
    }
}
bool textOk(unsigned h) { if (!h || h >= 64) return false; textProbe(&h, 1); return g_ans[kAnsText][h] == 0xD; }
void useHud(unsigned panel, unsigned pic, unsigned street, unsigned dist, unsigned unit, unsigned barH, const char* how) {
    g_hud = true;
    kArea = panel; kDist = dist; kDraw = pic; kOther = pic + 1; kStreet = street; kUnit = unit; kBar = barH;
    // car 2026-11-30: handle 11 accepts text but is not shown once 205 presents the panel; the unit field (0x10) shows
    // "77 yd", the distance field (0x0D) digits only: the whole "48 yd" goes to the unit field, the distance field stays empty
    kIconA = kIconB = kLanes = kLanesAlt = 0;
    g_inst = kDraw;
    printf("[cluster] HUD layout (%s): panel %02X picture %02X/%02X texts %02X %02X %02X bar %02X\n", how, kArea, kDraw,
           kOther, kStreet, kDist, kUnit, kBar);
    FILE* f = fopen(inDir("hud.layout").c_str(), "w");
    if (f) { fprintf(f, "%x %x %x %x %x %x\n", kArea, kDraw, kStreet, kDist, kUnit, kBar); fclose(f); }
    // ask the HUD picture area its size so the arrow is scaled to fill it (car 2026-11-27)
    g_hudW = g_hudH = 0;
    { std::vector<uint8_t> b; put16(b, kDraw); b.push_back(1); send(0xC04, b); }
    for (int i = 0; i < 100 && !g_stop && !g_hudW; ++i) usleep(15000);
    printf("[cluster] HUD picture %02X size %dx%d\n", kDraw, g_hudW, g_hudH);
    if (g_hudW <= 0 || g_hudH <= 0) { g_hudW = g_hudH = 128; }   // the polygon surface reports 0x0; its coords reach 127
    g_hudFront = kOther; g_hudBack = kDraw;
}
// the 6WB cluster's fixed set when its street field answers; else the saved HUD layout if its texts answer; else probed
bool resolveLayout(char* how, size_t n) {
    if (textOk(0x1A)) {
        const bool off = !access(inDir("hud-mirror-off").c_str(), F_OK);
        if (!off && g_mirror == 0xFF && g_terminal == 0) {
            g_mirror = 2;
            printf("[cluster] 6WB cluster: everything also to the HUD (82/02); off: hud-mirror-off\n");
            // both picture areas' sizes, for scaling the HUD's arrow (ImageGetSize goes to both terminals)
            // (car 2026-12-03: [inst][01] got no answer from the 6WB cluster; iDrive's question was answered with 6 bytes)
            if (!g_mainW || !g_mirW) { std::vector<uint8_t> b; put16(b, kDraw); send(0xC04, b); }
            if (!g_mainW || !g_mirW) { std::vector<uint8_t> b; put16(b, kDraw); b.push_back(1); send(0xC04, b); }
            for (int i = 0; i < 100 && !g_stop && (!g_mainW || !g_mirW); ++i) usleep(15000);
            const bool measured = g_mainW > 0 && g_mirW > 0;
            if (!measured) { g_mainW = 221; g_mainH = 158; g_mirW = 176; g_mirH = 116; }   // F15 6WB + HUD, car 2026-12-03
            printf("[cluster] picture %02X: cluster %dx%d, HUD %dx%d (%s)\n", kDraw, g_mainW, g_mainH, g_mirW, g_mirH,
                   measured ? "measured" : "no answer: sizes of the F15 6WB cluster and HUD");
        }
        snprintf(how, n, "6WB cluster layout%s", off ? " (HUD mirror off)" : "");
        return true;
    }
    unsigned v[6];
    FILE* f = fopen(inDir("hud.layout").c_str(), "r");
    if (f) {
        const bool got = fscanf(f, "%x %x %x %x %x %x", &v[0], &v[1], &v[2], &v[3], &v[4], &v[5]) == 6;
        fclose(f);
        if (got) { v[2] = v[1] + 8; v[3] = v[1] + 9; v[4] = v[1] + 12; textProbe(&v[2], 3); }   // texts from the picture, as below
        if (got && g_ans[kAnsText][v[2] & 63] == 0xD && g_ans[kAnsText][v[3] & 63] == 0xD && g_ans[kAnsText][v[4] & 63] == 0xD) {
            useHud(v[0], v[1], v[2], v[3], v[4], v[5], "saved");
            snprintf(how, n, "HUD %02X/%02X texts %02X %02X %02X (saved)", v[1], v[1] + 1, v[2], v[3], v[4]);
            return true;
        }
    }
    unsigned t0 = 0, all[0x2F];
    for (unsigned h = 0x01; h < 0x30; ++h) all[h - 1] = h;
    textProbe(all, 0x2F);
    for (unsigned h = 0x01; h < 0x30 && !t0; ++h) if (g_ans[kAnsText][h] == 0xD) t0 = h;
    {
        char seen[200] = ""; size_t o = 0;
        for (unsigned h = 0x01; h < 0x30 && o + 8 < sizeof(seen); ++h)
            if (g_ans[kAnsText][h]) o += snprintf(seen + o, sizeof(seen) - o, " %02X:%X", h, g_ans[kAnsText][h]);
        printf("[cluster] layout probe, text answers (handle:op, D ok, 9 error):%s\n", o ? seen : " none");
    }
    // car 2026-11-25: text fields 0C..12 (iDrive used 0C street, 0D distance, 10 unit), bars 13/14, picture 04/05: the
    // roles by their place after the first text field
    if (t0 < 9 || t0 + 4 >= 0x30 || g_ans[kAnsText][t0 + 4] != 0xD) {
        snprintf(how, n, "no HUD layout found (first text field %02X)", t0);
        return false;
    }
    useHud(1, t0 - 8, t0, t0 + 1, t0 + 4, t0 + 7, "probed");
    snprintf(how, n, "HUD %02X/%02X texts %02X %02X %02X bar %02X (probed)", t0 - 8, t0 - 7, t0, t0 + 1, t0 + 4, t0 + 7);
    return true;
}
// iDrive's own route drew: take its panel and picture; the texts sit 8, 9 and 12 above the picture, as in the probe
// (car 2026-11-30: iDrive's own text writes went to 0E 0F 11, taking those hid the distance)
void adoptLearned() {
    const Learned L = g_learn;
    if (!L.panel || !L.picA || L.picA + 12 >= 0x30) return;
    if (g_hud && kArea == L.panel && kDraw == L.picA) return;
    useHud(L.panel, L.picA, L.picA + 8, L.picA + 9, L.picA + 12, L.bar ? L.bar : kBar, "learned from iDrive");
}

// ---- the driver's cluster choice, cluster.type: "auto", "6wb", "6wa" (the cluster is asked which of its two field sets it
// has), or one of the two fixed: "6wa hud" (street, bar; the colour head-up display of an F11 / F15) and "6wa ic" (the old
// IC's). No file, an empty or unknown one = "" = off: nothing is sent
std::string readClusterType() {
    char w[16] = "", v[16] = "";
    FILE* f = fopen(inDir("cluster.type").c_str(), "r");
    if (f) { if (fscanf(f, "%15s %15s", w, v) < 1) w[0] = 0; fclose(f); }
    if (strcmp(w, "6wa")) return !strcmp(w, "auto") ? "auto" : !strcmp(w, "6wb") ? "6wb" : "";
    return !strcmp(v, "hud") ? "6wa hud" : !strcmp(v, "ic") ? "6wa ic" : "6wa";
}
const char* clusterName(const std::string& type) {
    return type.empty() ? "off" : type == "auto" ? "automatic" : type == "6wa" ? "6WA" : type == "6wa hud" ? "6WA, the HUD's fields (fixed)" : type == "6wa ic" ? "6WA, the old IC's fields (fixed)" : "6WB";
}
// one ImageGetSize: 1 = size came, 2 = error, 0 = no answer
int askSize(unsigned inst, bool threeBytes, int tx) {
    g_sizeAnswer = 0; g_sizeW = g_sizeH = 0; g_sizeInst = (int)inst;
    std::vector<uint8_t> b; put16(b, inst); if (threeBytes) b.push_back(1);
    send(0xC04, b, tx);
    const long long t0 = nowMs();
    while (!g_sizeAnswer && nowMs() - t0 < 1500 && !g_stop) usleep(20000);
    const int r = g_sizeAnswer;
    g_sizeInst = -1;
    return r;
}
// which device has the cluster's terminal: the list of functions (82/00 fkt 000, a Get) is asked for at 0101 and, only if that one
// has no terminal, at the next places in the ring. No answer at all = the address in use stays, asked again later.
bool findKombi() {
    if (g_kombiSure) return true;
    for (unsigned a = 0x0101; a <= 0x0108 && !g_stop; ++a) {
        nbt::most::Msg m;
        m.txType = 0; m.varTag = 1; m.varVal = 0;
        m.dst = (uint16_t)a; m.src = 0; m.fblock = kFb; m.inst = g_terminal; m.fkt = 0; m.opType = 1; m.hdrTag = 0xFFFFu;
        g_kombiAnswer = 0; g_kombiAsk = (uint16_t)a;
        g_most.send(m);
        const long long t0 = nowMs();
        while (!g_kombiAnswer && nowMs() - t0 < 1500 && !g_stop) usleep(20000);
        const int r = g_kombiAnswer;
        g_kombiAsk = 0;
        if (r == 1) {
            g_kombi = (uint16_t)a; g_kombiSure = true;
            printf("[cluster] the cluster is at %04X\n", a);
            return true;
        }
        if (!r) break;
    }
    printf("[cluster] the cluster is not found yet, %04X is used\n", (unsigned)g_kombi);
    return false;
}
// back to the 6WB cluster's handles and drawing (as at program start); resolveLayout() then picks 6WB / HUD as before
void set6wb() {
    g_6wa = g_6waHud = false; g_hud = false;
    kIconA = 0x18; kIconB = 0x19; kLanes = 0x23; kLanesAlt = 0x24;
    kArea = 0x17; kStreet = 0x1a; kDist = 0x1b; kUnit = 0x1c; kDraw = 0x1f; kOther = 0x20; kBar = 0x35;
    g_inst = kDraw;
}
// the old-IC layout, one of its two field sets (see the top). Field 15's size tells which: 286 x 150 = the HUD's fields.
// No lanes or bitmaps (handle 0 = nothing is sent). No HUD mirror: 82/00 itself is what the head-up display shows there.
// Only a size settles it. Until then the first set is taken and g_6waSure stays false: asked again later. That is without
// an answer (right after a cold start) and, since 2026-12-16, also with an error: the fields may not exist yet (ErrorAck
// 07), and one wrong error kept the wrong fields until the next start. A cluster that always answers with an error (F10)
// keeps the first set, which is its own.
//
// A third answer (two cars, NBTevo_E16382A): field 15 is there but 0 x 0, picture 5 is about 176 x 126, and the old IC's fields
// work. A cluster whose fields come late may look the same for a while, so it counts only after kLateAsks questions in a row,
// 15 s apart or more, and field 15 is asked now and then afterwards too: 286 x 150 still wins.
// That is 83 s and more, and a Restart or a route begins before it is over (discussion 45). So a cluster found once is kept in
// cluster.third: "yes" = at the next starts the first answer counts; "no" = it was another kind after all, always asked in full.
const int kLateAsks = 5;
int g_lateSeen = 0;
const char* const kClusterThird = "cluster.third";       // next to the menu app
char thirdKnown() {                                      // 'y', 'n', 0 = not known
    FILE* f = fopen(inDir(kClusterThird).c_str(), "r");
    const int c = f ? fgetc(f) : 0;
    if (f) fclose(f);
    return c == 'y' || c == 'n' ? (char)c : 0;
}
void thirdKeep(bool yes) {
    const char k = thirdKnown();
    if (yes ? k != 0 : k != 'y') return;                 // a "no" stays; and there is nothing to take back
    if (FILE* f = fopen(inDir(kClusterThird).c_str(), "w")) { fputs(yes ? "yes\n" : "no\n", f); fclose(f); }
    printf("[cluster] the third kind of 6WA: %s\n", yes ? "kept for the next start" : "it was another one");
}
int said6wa(unsigned inst, bool threeBytes) {           // askSize, its answer in the log when it is a new one
    static std::string last[4][2];
    const int r = askSize(inst, threeBytes, 0);
    char a[60];
    if (r == 1) snprintf(a, sizeof(a), "%u x %u", (unsigned)g_sizeW, (unsigned)g_sizeH);
    else snprintf(a, sizeof(a), "%s", r ? g_sizeSaid : "no answer");
    std::string& l = last[inst == 0x15 ? 1 : inst == 2 ? 2 : inst == 0x1F ? 3 : 0][threeBytes];
    if (l != a) printf("[cluster] size of field %02X%s: %s\n", inst, threeBytes ? " (with 01)" : "", a);
    l = a;
    return r;
}
bool lateIc(bool empty) {                                // empty: field 15 has just answered 0 x 0
    static long long counted = 0;
    if (!empty || said6wa(5, false) != 1 || g_sizeW < 160 || g_sizeW > 195 || g_sizeH < 115 || g_sizeH > 140) { g_lateSeen = 0; return false; }
    if (!g_lateSeen) said6wa(2, false);                  // the street field's size, for the log only
    if (!g_lateSeen && thirdKnown() == 'y') { g_lateSeen = kLateAsks; counted = nowMs(); printf("[cluster] the third kind of 6WA, as found before\n"); }
    if (!g_lateSeen || nowMs() - counted >= 15000) { ++g_lateSeen; counted = nowMs(); }
    return g_lateSeen >= kLateAsks;
}
bool ask6wa(int rounds, bool& hud) {                     // true = the cluster said which; 3 s a round at most
    hud = false;
    for (int round = 0; round < rounds && !g_stop; ++round) {
        if (round) sleep(1);
        int r = said6wa(0x15, false);
        bool error = r == 2;
        if (r != 1) { r = said6wa(0x15, true); error = error || r == 2; }   // the form with [01], which the 6WB generation wants
        if (r == 1) {
            hud = g_sizeW == 286 && g_sizeH == 150;
            if (g_sizeW > 0 && g_sizeH > 0) { g_lateSeen = 0; thirdKeep(false); return true; }
        }
        if (lateIc(r == 1)) return true;
        // field 15 is not there, but the cluster talks: the old IC's picture has a size of its own (F45: 126 x 77)
        if (error && said6wa(5, false) == 1 && g_sizeW > 0 && g_sizeH > 0) return true;
        if (error) return false;                         // asked again at once it says the same
    }
    return false;
}
void use6wa(bool sure, bool hud) {
    g_6wa = true; g_hud = false; g_mirror = 0xFF;
    g_6waSure = sure; g_6waHud = hud;
    if (sure && !hud && g_lateSeen >= kLateAsks) thirdKeep(true);
    kIconA = kIconB = kLanes = kLanesAlt = 0;
    kArea = 1;
    if (g_6waHud) { kStreet = 0x0C; kDist = 0x10; kUnit = 0x0D; kDraw = 4; kOther = 5; kBar = 0x13; }
    else { kStreet = 2; kDist = 3; kUnit = 4; kDraw = 5; kOther = 6; kBar = 0; }
    g_inst = kDraw;
    g_box = k6waBox;
    const bool measured = g_boxMeasured = askSize(kDraw, false, 0) == 1 && g_sizeW > 0 && g_sizeH > 0;   // F45: 126 x 77; others 0 x 0
    if (measured) { g_box.x0 = g_box.y0 = 2; g_box.x1 = g_sizeW - 2.0; g_box.y1 = g_sizeH - 2.0; }
    printf("[cluster] layout 6WA, %s fields (%s): street %02X distance %02X unit %02X bar %02X pictures %02X/%02X, arrow in "
           "x %.0f..%.0f y %.0f..%.0f (%s)\n", g_6waHud ? "the HUD's" : "the old IC's",
           g_6waSure ? "known" : "not sure yet", kStreet, kDist, kUnit, kBar, kDraw, kOther,
           g_box.x0, g_box.x1, g_box.y0, g_box.y1, measured ? "measured" : "BMW's box");
}
bool oldIc();
void use6wa(const std::string& type) {
    if (type == "6wa hud" || type == "6wa ic") { use6wa(true, type == "6wa hud"); return; }   // the driver's word
    // the old IC by its own sizes first, unlike the NBT: a 6WA on iDrive 4 works with those fields, and
    // whatever its field 15 says must not move the directions somewhere else
    bool hud = false;
    const bool sure = oldIc() || ask6wa(3, hud);
    use6wa(sure, hud);
}

// ---- automatic -----------------------------------------------------------------------------------------------------
const char* const kClusterAuto = "cluster.auto";   // next to the menu app: "6wb", "hud", "6wa ic", "6wa hud"
std::string autoKnown() {
    char b[16] = "";
    FILE* f = fopen(inDir(kClusterAuto).c_str(), "r");
    if (f) { if (!fgets(b, sizeof(b), f)) b[0] = 0; fclose(f); b[strcspn(b, "\r\n")] = 0; }
    return b;
}
void autoKeep(const std::string& type) {
    printf("[cluster] automatic: %s\n", type == "hud" ? "the HUD of an M cluster" : clusterName(type));
    if (autoKnown() == type) return;
    FILE* f = fopen(inDir(kClusterAuto).c_str(), "w");
    if (f) { fprintf(f, "%s\n", type.c_str()); fclose(f); }
}
// a text field only the 6WB cluster (1A) or an M cluster (0C, 0E: its handles change per boot) takes as ISO text with
// transmission type 4; a 6WA refuses 1A and does not answer the others (car 2026-12-16)
bool newerCluster() {
    const bool old = g_6wa;
    const unsigned hs[3] = { 0x1A, 0x0C, 0x0E };
    g_6wa = false;                                       // send() and text() as for those
    textProbe(hs, 3);
    g_6wa = old;
    return g_ans[kAnsText][0x1A] == 0xD || g_ans[kAnsText][0x0C] == 0xD || g_ans[kAnsText][0x0E] == 0xD;
}
// 1 = a 6WA and which one, 2 = a 6WA that tells no size (an F10: Error to both questions; the old IC's fields are its
// own), 0 = not known: no answer, or ErrorAck (the fields do not exist yet, on any cluster)
int auto6wa(bool& hud) {
    g_sizeErrF = false;
    const int r = ask6wa(1, hud) ? 1 : g_sizeErrF ? 2 : 0;
    if (g_lateSeen >= kLateAsks && said6wa(0x1F, false) == 1 && g_sizeW > 0 && g_sizeH > 0) return 0;   // a 6WB's plane, as in oldIc()
    // An M cluster found before looks the same until a route in iDrive has made its fields: it stays what it is.
    if (g_lateSeen >= kLateAsks) { const std::string k = autoKnown(); if (k == "hud" || k == "6wb") return 0; }
    return r && !newerCluster() ? r : 0;
}
// the old IC by its own measures: picture 5 about 126 x 77, street 2 about 250 x 27 (F45 126 x 77 and 250 x 27, a Mini
// 120 x 72 and 250 x 27), and no 6WB plane 1F (221 x 158). Asked first: the Mini has fields up to 20, so it may take the texts by
// which the 6WB and the M cluster are told. Only sizes are asked, nothing is written.
bool oldIc() {
    if (askSize(5, false, 0) != 1 || g_sizeW < 100 || g_sizeW > 150 || g_sizeH < 60 || g_sizeH > 95) return false;
    if (askSize(2, false, 0) != 1 || g_sizeW < 200 || g_sizeW > 300 || g_sizeH < 15 || g_sizeH > 45) return false;
    return askSize(0x1F, false, 0) != 1 || !g_sizeW || !g_sizeH;
}
// true = a layout to draw with; else asked again every 20 s while a session runs, as before
bool autoLayout(char* how, size_t n) {
    set6wb();
    if (oldIc()) {
        use6wa(true, false);
        autoKeep("6wa ic");
        snprintf(how, n, "6WA, found automatically");
        return true;
    }
    if (resolveLayout(how, n)) { autoKeep(g_hud ? "hud" : "6wb"); thirdKeep(false); return true; }
    bool hud = false;
    const int r = auto6wa(hud);
    if (r) {
        use6wa(r == 1, hud);
        autoKeep(hud ? "6wa hud" : "6wa ic");
        snprintf(how, n, "6WA, found automatically");
        return true;
    }
    const std::string k = autoKnown();
    if (k.compare(0, 3, "6wa") == 0) {                   // known from before, the cluster does not say it yet
        use6wa(false, k == "6wa hud");
        snprintf(how, n, "6WA, as found before");
        return true;
    }
    return false;
}

void songOpen(bool first); void songText(const std::string& field); void songBar(int v); void songClose();   // below
}  // namespace
#include "cluster/song_progress.hpp"
namespace {
// HUD and 6WA: the picture is a double buffer (g_hudFront shown, g_hudBack hidden), presented by 20E
bool twoBuffers() { return g_hud || g_6wa; }
const long long k6waRefreshMs = 10000;
// takes everything of ours out of the guidance area and hides it
void hideGuidance() {
    clearInst(kDraw); if (twoBuffers()) clearInst(kOther);
    text(kStreet, ""); number(kDist, ""); number(kUnit, "");
    visible(kIconA, false); visible(kIconB, false); clearInst(kLanes); visible(kLanes, false);
    if (g_6waHud) { visible(kStreet, false); visible(kDist, false); visible(kUnit, false); groups6wa(false); }
    visible(kBar, false); visible(kArea, false);
    // the old IC's pictures as iDrive's navigation leaves them: 6 shown, 5 hidden
    if (g_6wa && !g_6waHud) { visible(kDraw, false); visible(kOther, true); }
}

// ---- the song (song_progress.hpp): its name in the street line, the bar where the arrow / the lanes are else ----
void songOpen(bool first) {
    if (first) {
        // 6WA with the HUD's fields: only the text line and the picture; the other fields bring the distance bar up (car 2026-12-16)
        groups6wa(false);
        if (g_6wa && !g_6waHud) { visible(kDist, false); visible(kUnit, false); }   // the old fields: the name and the bar alone
        if (twoBuffers()) { clearInst(kDraw); clearInst(kOther); g_hudFront = kOther; g_hudBack = kDraw; }
        else { clearInst(kDraw); clearInst(kLanes); }
    }
    visible(kArea, true); visible(kStreet, true);
    if (!twoBuffers()) visible(kLanes, true);
}
void songText(const std::string& field) { textField(kStreet, field); }
void songRect(double x0, double y0, double x1, double y1) {
    std::vector<Pt> p;
    p.push_back(P(x0, y0)); p.push_back(P(x1, y0)); p.push_back(P(x1, y1)); p.push_back(P(x0, y1));
    polyline(p, 3);
}
// a frame, and v of kSteps of it filled from the left; -1 none. Two buffers: drawn into the hidden one, as the arrow
void songBar(int v) {
    const unsigned buf = twoBuffers() ? g_hudBack : kLanes;
    if (!buf) return;
    double x0 = 5, x1 = 278, y0 = 12, y1 = 28, line = 3;                    // 6WB: the flat strip, 283 x 40
    if (g_6wa) { x0 = g_box.x0; x1 = g_box.x1; y0 = (g_box.y0 + g_box.y1) / 2 - 6; y1 = y0 + 12; line = 2; }
    else if (g_hud) { x0 = 62; x1 = 170; y0 = 84; y1 = 102; line = 3; }     // the box polyline() scales into the HUD's picture
    clearInst(buf);
    if (v >= 0) {
        g_inst = buf; g_item = 0x80;
        colour(buf, g_6wa ? k6waWhite : kColour); lineWidth(buf, 0);
        songRect(x0, y0, x1, y0 + line); songRect(x0, y1 - line, x1, y1);
        songRect(x0, y0 + line, x0 + line, y1 - line); songRect(x1 - line, y0 + line, x1, y1 - line);
        const double w = (x1 - x0 - 2 * line) * v / songbar::kSteps;
        if (w >= 1) songRect(x0 + line, y0 + line, x0 + line + w, y1 - line);
        g_inst = kDraw;
    }
    if (!twoBuffers()) return;
    switchVis(g_hudFront, buf);
    if (g_6wa && !g_6waHud) { visible(buf, true); visible(g_hudFront, false); }   // as after the arrow
    if (g_hud) {                                                            // as after the arrow: 205, then the text again
        std::vector<uint8_t> b; put16(b, kArea); b.push_back(1); send(0x205, b);
        visible(kStreet, true);
    }
    g_hudBack = g_hudFront; g_hudFront = buf;
    clearInst(g_hudBack);
}
void songClose() {
    if (twoBuffers()) { clearInst(kDraw); clearInst(kOther); } else { clearInst(kLanes); visible(kLanes, false); }
    text(kStreet, "");
    if (g_6wa && !g_6waHud) { visible(kArea, false); visible(kDraw, false); visible(kOther, true); return; }   // as hideGuidance() leaves them
    visible(kStreet, false); visible(kArea, false);
}

}

int nbt::runId4ClusterCommand(int argc, char** argv) {
    long seconds = 0;
    bool demo = false, present = false, sizes = false;
    std::string forcedLayout;
    for (int i = 2; i < argc; ++i) {
        if (!strcmp(argv[i], "--seconds") && i + 1 < argc) seconds = atol(argv[++i]);
        else if (!strcmp(argv[i], "--layout") && i + 1 < argc && (!strcmp(argv[i + 1], "6wa") || !strcmp(argv[i + 1], "6wb") ||
                                                                  !strcmp(argv[i + 1], "auto") ||
                                                                  !strcmp(argv[i + 1], "6wa-hud") || !strcmp(argv[i + 1], "6wa-ic"))) {
            forcedLayout = argv[++i];                    // ignores cluster.type (the iDrive menu's choice)
            if (forcedLayout.size() > 4) forcedLayout[3] = ' ';
        }
        else if (!strcmp(argv[i], "--terminal") && i + 1 < argc) g_terminal = (uint8_t)strtoul(argv[++i], 0, 16);
        else if (!strcmp(argv[i], "--sizes")) sizes = true;   // ImageGetSize for surfaces 01..60: which ones exist
        else if (!strcmp(argv[i], "--present")) present = true;   // 6WA: 205 [1][1] after every swap, as the M cluster's HUD wants
        else if (!strcmp(argv[i], "--demo")) demo = true;   // fixed test data instead of the phone (with --seconds)
        else { fprintf(stderr, "usage: --id4-cluster [--seconds N] [--layout auto|6wa|6wb|6wa-hud|6wa-ic] [--demo] [--present] [--sizes]\n"); return 2; }
    }
    setvbuf(stdout, NULL, _IOLBF, 0);
    signal(SIGTERM, onSignal); signal(SIGINT, onSignal); signal(SIGPIPE, SIG_IGN);
    if (forcedLayout.empty() && readClusterType().empty()) {
        printf("[cluster] off in the iDrive menu: nothing is sent\n");
        while (!g_stop && readClusterType().empty() && (!seconds || seconds-- > 0)) sleep(1);
        if (g_stop || readClusterType().empty()) return 0;
    }
    readTextMode();
    if (!g_most.setTap(&onMsg, NULL) || !g_most.allowSend(kFb, 0) || !g_most.allowSend(kFb, 2) ||
        !g_most.allowExact(0x52, 0, 0xD10, nbt::most::kOpStatus, 0x0101, 0x0108) ||   // the on-board computer's distance and arrival
        !g_most.allowExact(0x52, 0, 0x467, nbt::most::kOpStatus, 0x0101, 0x0108) ||   // (sendNav52), only to where findKombi() looks
        !g_most.start("NBTAAD_CLUSTER")) return 3;
    // started early (start.early) the car may not be ready yet, and nobody starts this program again: it waits
    for (int w = 0; g_most.state() != nbt::most::kUp && !g_stop; ++w) {
        if (w == 50) printf("[cluster] MOST link not up yet: waiting\n");
        usleep(100000);
    }
    if (g_stop) return 0;
    printf("[cluster] v2 up, own device 0x%04X\n", g_most.selfAddress());
    findKombi();
    if (sizes) {
        g_probe = true;
        for (unsigned s = 1; s <= 0x60 && !g_stop; ++s) { std::vector<uint8_t> b; put16(b, s); b.push_back(1); send(0xC04, b); usleep(60000); }
        for (int i = 0; i < 30 && !g_stop; ++i) usleep(100000);
        printf("[sizes] done\n"); fflush(stdout); _exit(0);
    }
    bool layoutOk;
    // the instrument cluster: --layout, else the iDrive menu's choice (cluster.type), checked again every 2 s below
    std::string clusterType = forcedLayout.empty() ? readClusterType() : forcedLayout;
    printf("[cluster] instrument cluster %s (%s)\n", clusterName(clusterType),
           forcedLayout.empty() ? "iDrive menu, cluster.type" : "--layout");
    if (clusterType != "6wb" && clusterType != "auto") { use6wa(clusterType); layoutOk = true; }
    else {
        char how[120] = "";
        layoutOk = clusterType == "auto" ? autoLayout(how, sizeof(how)) : resolveLayout(how, sizeof(how));
        printf("[cluster] layout: %s%s\n", how, layoutOk ? "" : " (again in 20 s)");
    }
    long long nextResolve = nowMs() + 20000, nextTypeCheck = nowMs() + 2000;
    const long long t0 = nowMs();
    bool shown = false, barShown = false;
    int drawn = -1000, drawnSign = 0, drawnLevel = 0, drawnExit = 0; long long drawnAngle = -999; std::string drawnExits, drawnLanes;
    std::string shownStreet = "\x01", shownDist = "\x01", shownUnit = "\x01", shownShield;
    signfade::State fadePic, fadeTop;                // the speed limit sign's, in the 6WA's picture and in the 6WB's top line
    std::string heldDist, heldStep;   // the step's last distance: shown while the phone sends none (biofotis 2e32c58d)
    int lastBar = -1; unsigned lastBmw = 0;
    long long etaAt = -2000, etaSeen = 0;            // on-board computer: last look, last values
    long long nextRefresh = 0, nextAutoBmw = 0; int asks6wa = 0; unsigned autoBmw = 0;
    long long nextKombi = 0; int asksKombi = 0;
    int asksLate = 0; bool bmwSince = false;         // the third kind of 6WA is asked on (kLateAsks); iDrive's route drew since
    // iDrive's route goes first, also while it draws nothing (settings: NBT_BMW_ROUTE_FIRST=0). At its start iDrive has 3 s to
    // draw over what is ours; if it does not, ours is cleared.
    const bool routeFirst = nbt::envFlag("NBT_BMW_ROUTE_FIRST") != 0;
    bool route = false; long long routeAt = 0;
    bool ours = false, oursEta = false;              // on the display since iDrive's navigation last had it
    long long nextBack = 0; int saidBack = 0;
    // The song while no navigation uses the area: 6WB, HUD and 6WA. On the 6WA's old fields a trial since 1.7.3: PR 96 found no
    // line there for a text alone, but iDrive itself leaves the street field on and only the frame around it off (F36, 2026-12). Seen there with 1.7.3: name and bar in the head-up display.
    songbar::Clock songClock;
    songbar::Show song;
    std::string songTitle, songArtist, songKey;
    long long songLength = -1, nextTrackRead = 0;
    bool songPlays = false;
    std::vector<std::string> parts(1); std::string partsRoad; long long partsSince = 0;   // 6WA: roadParts(n.road)
    while (!g_stop && (!seconds || nowMs() - t0 < seconds * 1000LL)) {
        nbt::ramlog::startAgain();
        const long long t = nowMs();
        Nav n;
        bool haveNav;
        if (demo) {                                       // keep right onto the motorway, 2 of 4 lanes, counting down
            n = Nav(); haveNav = true; n.mtime = (long)time(0);
            n.status = 1; n.type = 4; n.hasAngle = false;
            if (g_6wa) {                                  // 6WA: every 8 s the next arrow (no lanes there)
                static const int kTypes[] = { 8, 7, 0, 11, 34, 39 };
                n.type = kTypes[(t - t0) / 8000 % 6]; n.hasAngle = n.type == 34;
            }
            n.angle = g_6wa ? 90 : 0; n.unit = 1; n.type2 = -1;
            n.dist = 800 - ((t - t0) / 1000 * 25) % 800;
            char d[16]; snprintf(d, sizeof(d), "%lld", n.dist); n.distText = d;
            n.road = ((t - t0) / 20000) % 2 ? "B 40 Fulda" : "A 66 Frankfurt";   // shield changes every 20 s
            n.lanes = "1o,1o,3h,3h"; n.speedLimit = 50;
            n.destM = 44000; n.etaS = 40 * 60;
        } else if ((haveNav = readNav(n))) n.speedLimit = readSpeedLimit();
        if (access(inDir("speed-limit.off").c_str(), F_OK) == 0) n.speedLimit = 0;   // the menu's Settings page; read each time
        // The phone updates the position about every second while it drives, but an Android phone says nothing for up to
        // a minute at a standstill (seen in other cars: 15 to 56 s), and the arrow went away there. The end of a route
        // comes as a status of its own and the session removes the file when it ends, so 2 minutes while a session runs.
        const long navAge = haveNav ? (long)time(0) - n.mtime : 0;
        const bool fresh = haveNav && (navAge < 15 || (n.status == 1 && navAge < 120 && aaRunning()));
        const bool draws = t < g_bmwUntil, runs = !demo && routeFirst && bmwRoute();
        if (runs != route) {
            route = runs; routeAt = t;
            printf("[cluster] iDrive's own route %s\n", runs ? "runs: the display is iDrive's" : "is over");
        }
        const bool bmw = draws || route;
        // one thing is enough at a route's start (it may draw before it says so): a simple arrow is less than what g_bmwUntil wants
        const bool handOver = draws || (route && g_bmwDrew > routeAt - 1500);
        const bool clearOurs = !bmw || (!handOver && t - routeAt >= 3000);                  // neither: iDrive's 3 s
        // automatic and nothing known yet: iDrive's route makes the fields, so a 6WA can say now that it is one
        if (bmw && !layoutOk && clusterType == "auto" && autoBmw != g_bmwResults && t >= nextAutoBmw) {
            bool hud = false;
            autoBmw = g_bmwResults; nextAutoBmw = t + 5000;
            const int r = auto6wa(hud);
            if (r) { use6wa(r == 1, hud); autoKeep(hud ? "6wa hud" : "6wa ic"); layoutOk = true; shown = false; nextResolve = nowMs() + 20000; }
        }
        if (bmw && !g_6wa && !clusterType.empty()) { adoptLearned(); layoutOk = layoutOk || g_hud; }   // 6WA: the driver's choice stays
        // the driver switched the cluster in the iDrive menu: clear what is shown, then the other layout
        if (forcedLayout.empty() && t >= nextTypeCheck) {
            nextTypeCheck = t + 2000;
            const std::string ct = readClusterType();
            if (ct != clusterType) {
                printf("[cluster] instrument cluster changed in the iDrive menu: %s\n", clusterName(ct));
                if ((shown || song.on) && !bmw) hideGuidance();
                shown = false; song.forget();
                clusterType = ct;
                asks6wa = asksLate = 0; asksKombi = 0; g_lateSeen = 0;
                if (ct.empty()) layoutOk = false;
                else if (ct != "6wb" && ct != "auto") { use6wa(ct); layoutOk = true; nextResolve = nowMs() + 20000; }
                else {
                    set6wb();
                    char how[120] = "";
                    layoutOk = ct == "auto" ? autoLayout(how, sizeof(how)) : resolveLayout(how, sizeof(how));
                    printf("[cluster] layout: %s%s\n", how, layoutOk ? "" : " (again in 20 s)");
                    nextResolve = nowMs() + 20000;
                }
            }
        }
        // the cluster was not found at the start, or is at another address now: look again, only while a session runs
        if (!g_kombiSure && asksKombi < 20 && t >= nextKombi && (demo || aaRunning())) {
            const unsigned before = g_kombi;
            ++asksKombi;
            if (findKombi() && g_kombi != before) {
                if (shown || song.on) hideGuidance();   // what the same cluster still shows from before
                shown = false; song.forget(); asks6wa = 0; asksKombi = 0;
                if (clusterType != "6wb" && clusterType != "auto") { use6wa(clusterType); layoutOk = true; nextResolve = nowMs() + 20000; }
                else { set6wb(); layoutOk = false; nextResolve = 0; }
            }
            nextKombi = nowMs() + 20000;
        }
        // 6WA and the cluster did not say which fields it uses: ask again, as below only while a session runs
        // (20 times at most: one that never answers keeps the first set, and each question holds the guidance for 3 s)
        if (g_6wa && !g_6waSure && !bmw && asks6wa < 20 && t >= nextResolve && (demo || aaRunning())) {
            bool hud = false;
            ++asks6wa;
            if (clusterType == "auto" && oldIc()) { if (shown || song.on) hideGuidance(); shown = false; song.forget(); use6wa(true, false); autoKeep("6wa ic"); }
            else if (clusterType == "auto" && newerCluster()) {   // taken for a 6WA (as found before) and it is none
                char how[120] = "";
                if (shown || song.on) hideGuidance();
                shown = false; song.forget();
                layoutOk = autoLayout(how, sizeof(how));
                printf("[cluster] layout: %s\n", how);
            } else if (ask6wa(1, hud)) {
                if (shown || song.on) hideGuidance();    // with the old fields
                shown = false; song.forget();
                use6wa(true, hud);
                if (clusterType == "auto") autoKeep(hud ? "6wa hud" : "6wa ic");
            }
            nextResolve = nowMs() + 20000;
        }
        // the third kind of 6WA is taken for the old IC: asked on once a minute, 20 times, and again after a route in iDrive,
        // which makes the fields. Not for a kind the driver has fixed.
        if (g_6wa && !g_6waHud && g_6waSure && g_lateSeen >= kLateAsks && (clusterType == "auto" || clusterType == "6wa") && !bmw &&
            asksLate < 20 && t >= nextResolve && (demo || aaRunning())) {
            ++asksLate;
            const bool newer = bmwSince && clusterType == "auto" && newerCluster();
            bmwSince = false;
            if (newer || (said6wa(0x15, false) == 1 && g_sizeW == 286 && g_sizeH == 150)) {
                if (shown || song.on) hideGuidance();
                shown = false; song.forget(); g_lateSeen = 0; thirdKeep(false);
                if (newer) {
                    char how[120] = "";
                    layoutOk = autoLayout(how, sizeof(how));
                    printf("[cluster] layout: %s\n", how);
                } else {
                    use6wa(true, true);
                    if (clusterType == "auto") autoKeep("6wa hud");
                }
            }
            nextResolve = nowMs() + 60000;
        }
        // car 2026-11-25: right after boot the HUD terminal's handles do not exist yet; car 2026-11-26: after the car slept
        // they appear only once an iDrive route ran, so keep looking while Android Auto guides too, then show again.
        // Only while a session runs (biofotis 727185d7, his car 2026-12-05: the NBT stayed on with the ignition off;
        // probing the handles every 20 s and starting the wake route every 10 min keep MOST busy with no phone at all)
        if (!layoutOk && !clusterType.empty() && t >= nextResolve && (demo || aaRunning())) {
            char how[120] = "";
            layoutOk = clusterType == "auto" ? autoLayout(how, sizeof(how)) : resolveLayout(how, sizeof(how));
            printf("[cluster] layout: %s\n", how);
            nextResolve = nowMs() + 20000;
            if (layoutOk) shown = false;
        }
        if (g_bmwResults != lastBmw && g_6wa && !g_6waSure) asks6wa = 0;   // the fields exist now at the latest: ask again
        if (g_bmwResults != lastBmw) { asksLate = 0; bmwSince = true; }
        if (g_bmwResults != lastBmw) { if (!bmw || shown) printf("[cluster] iDrive navigation draws: yielding\n"); lastBmw = g_bmwResults; }
        const bool want = !clusterType.empty() && layoutOk && !bmw && fresh && (n.status == 1 || n.status == 3) && (demo || aaRunning());
        // The MOST link or the cluster was away: what it shows now is not known, and the end of a route may have been lost too.
        // Not more often than every 20 s, for a cluster that refuses one thing again and again.
        if (bmw) ours = false;                           // iDrive's navigation has the area, and what it drew stays
        if (route) oursEta = false;                      // the arrival time only with a route of its own: it sends that every 2 s
        if (g_most.state() != nbt::most::kUp) g_lost = true;
        else if (g_lost && g_kombiSure && t >= nextBack) {
            g_lost = false; nextBack = t + 20000; asksLate = 0;
            if (ours && ++saidBack <= 20) printf("[cluster] the link or the cluster was away: drawn again\n");
            if (!want && !bmw && ours && layoutOk) hideGuidance();
            if (!want && oursEta) { if (bmw) g_etaOn = true; else clearEta(); }   // iDrive draws: below, once it has done
            shown = false; song.forget();
        }
        if (want && !shown) {
            printf("[cluster] show (AA navigation active)\n");
            song.forget();                                // the guidance takes the area over; the song shows again after it
            clearInst(kDraw); if (twoBuffers()) clearInst(kOther);
            visible(kLanesAlt, false); clearInst(kLanes);
            visible(kArea, true); visible(kLanes, true);
            if (twoBuffers()) { g_hudFront = kOther; g_hudBack = kDraw; } else { visible(kOther, false); visible(kDraw, true); }
            visible(kStreet, true); visible(kDist, true); visible(kUnit, true); groups6wa(true);
            nextRefresh = t + k6waRefreshMs;
            shown = true; drawn = -1000; lastBar = -1; barShown = false; drawnLanes = "\x01";
            shownStreet = shownDist = shownUnit = "\x01"; shownShield.clear();
        }
        if (want && shown) {
            // 6WA with the HUD's fields: a Check Control message empties the HUD ("0" until the next maneuver on an F15,
            // valinet/nbt-aacp): everything again every 10 s
            if (g_6waHud && t >= nextRefresh) {
                nextRefresh = t + k6waRefreshMs;
                visible(kArea, true); visible(kStreet, true); visible(kDist, true); visible(kUnit, true); groups6wa(true);
                drawn = -1000; shownStreet = shownDist = shownUnit = "\x01"; lastBar = -1;
            }
            const int big = n.type;                       // the current step, always (bar = its distance)
            const long long ang = n.hasAngle ? n.angle : -999;
            const bool fade = access(inDir("speed-limit.nofade").c_str(), F_OK) != 0;
            signfade::step(fadePic, signRadius() > 0 ? n.speedLimit : 0, t, fade);   // in the arrow's picture: drawn anew with it
            const int sign = fadePic.shown, signLevel = fadePic.level;
            if (big != drawn || ang != drawnAngle || n.exit != drawnExit || n.exits != drawnExits || sign != drawnSign || signLevel != drawnLevel) {
                if (drawn != -1000 || !g_6waHud)          // not the 10 s refresh
                    printf("[cluster] big arrow: type %d (%lld m) exit %d, next: type %d '%s'\n", big, n.dist, n.exit, n.type2, logRoad(n.road2).c_str());
                const unsigned buf = twoBuffers() ? g_hudBack : kDraw;   // HUD, 6WA: draw into the hidden buffer, then swap it in
                g_inst = buf;
                clearInst(buf); g_item = 0x80;
                // 6WA: white is 4 there, filled polygons with line width 0 (PR 96)
                colour(buf, g_6wa ? k6waWhite : kColour); lineWidth(buf, g_6wa ? 0 : g_hud ? kHudLine : kLine);
                drawManeuver(big, n.hasAngle, n.angle, n.exits, sign != 0, n.exit);
                if (sign) drawSign(sign, signLevel);
                if (sign != drawnSign || signLevel != drawnLevel)
                    printf("[cluster] speed limit sign: %d%s\n", sign, signLevel == signfade::kDim ? " (dim)" : "");
                if (g_hud) {                              // present the just-drawn buffer, iDrive-style (SwitchVisibility)
                    switchVis(g_hudFront, buf);
                    // iDrive follows every swap with 205 [panel][01]; without it the HUD shows no arrow (car 2026-11-30)
                    { std::vector<uint8_t> b; put16(b, kArea); b.push_back(1); send(0x205, b); }
                    // car 2026-11-30: from the build with 205 on, the distance number was gone: show the texts again after it
                    visible(kStreet, true); visible(kUnit, true);
                    shownStreet = shownDist = shownUnit = "\x01";
                    g_hudBack = g_hudFront; g_hudFront = buf;
                    clearInst(g_hudBack);
                } else if (g_6wa) {                       // no 205 there: F10, F11, F15 and F31 show the picture without it
                    switchVis(g_hudFront, buf);
                    if (!g_6waHud) { visible(buf, true); visible(g_hudFront, false); }   // the F45's HUD ignores 20E (PR 96)
                    if (present) { std::vector<uint8_t> b; put16(b, kArea); b.push_back(1); send(0x205, b); }   // --present
                    g_hudBack = g_hudFront; g_hudFront = buf;
                    clearInst(g_hudBack);
                }
                g_inst = kDraw;
                drawn = big; drawnAngle = ang; drawnExit = n.exit; drawnExits = n.exits; drawnSign = sign; drawnLevel = signLevel;
            }
            // the lane row has its own strip: a new one alone does not clear and draw the arrow again
            if (n.lanes != drawnLanes) {
                const std::vector<Lane> lanes = parseLanes(n.lanes);
                if (!lanes.empty()) { printf("[cluster] lanes %s\n", n.lanes.c_str()); drawLanes(lanes); }
                else clearInst(kLanes);
                drawnLanes = n.lanes;
            }
            // top line: street and distance of the current step (the following step later)
            std::string street;
            if (g_6wa) {
                if (n.road != partsRoad) { partsRoad = n.road; parts = roadParts(n.road); partsSince = t; }
                street = streetField(parts[(size_t)((t - partsSince) / 3000) % parts.size()]);
            } else street = streetField(n.road);
            std::string dist = n.distText;
            if ((dist.empty() || dist == "0") && n.dist > 0) dist = distFromMeters(n.dist, n.unit);   // the phone's text is "0" at times
            dist = roundShort(dist, n.unit);
            // biofotis 2e32c58d (his car 2026-12-04): with the arrow up the distance went blank for a few seconds now and
            // then (no text from the phone): this step's last distance stays
            {
                char step[32];
                snprintf(step, sizeof(step), "%d|%d|", n.type, n.unit);
                const std::string stepKey = step + n.road;
                if (stepKey != heldStep) { heldStep = stepKey; heldDist.clear(); }
                if (!dist.empty()) heldDist = dist;
                else if (!heldDist.empty()) dist = heldDist;
            }
            // the cluster's big distance font has no comma (car 2026-11-10: "5,4" showed as "5 4"), the point works
            for (size_t i = 0; i < dist.size(); ++i) if (dist[i] == ',') dist[i] = '.';
            if (dist.size() > 5) dist = dist.substr(0, 5);
            if (g_6waHud && dist.size() > 4) {               // the big number there has 4 places
                dist.resize(4);
                if (dist[3] == '.') dist.resize(3);
            }
            std::string unit = unitText(n.unit);
            // road shield (A = blue, B = yellow) in both RoadIcon areas when the step's road carries a number
            std::string sh = roadShield(n.road);
            if (sh.empty()) sh = roadShield(n.road2);
            // speed limit: no phone sends one; from nbt_screennav or the demo (sign drawn into the same picture)
            signfade::step(fadeTop, kIconA ? n.speedLimit : 0, t, fade);
            char key[40]; snprintf(key, sizeof(key), "%s|%d|%d", sh.c_str(), fadeTop.shown, fadeTop.level);
            if (key != shownShield) {
                if (kIconA && (!sh.empty() || fadeTop.shown > 0)) {   // HUD and 6WA: no bitmap areas
                    std::vector<uint8_t> rle = rle32(topLine(sh, fadeTop.shown, fadeTop.level));
                    printf("[cluster] top-line picture %s (%u bytes)\n", key, (unsigned)rle.size());
                    addBitmap(kIconA, rle); addBitmap(kIconB, rle);
                    visible(kIconA, true); visible(kIconB, true);
                } else { visible(kIconA, false); visible(kIconB, false); }
                shownShield = key;
            }
            if (!sh.empty() && !g_6wa) street = streetField(withoutShield(n.road, sh));   // 6WA: no shield, so the number stays
            // HUD: number and unit together in the unit field (see useHud)
            std::string distField = dist, unitField = unit;
            if (g_hud) {
                unitField = dist.empty() ? "" : dist + " " + unit;
                // the HUD shows 5 characters at most ("77 yd" ok, "4.6 mi" stayed empty, "593 yd" split): squeeze
                if (unitField.size() > 5) unitField = dist + unit;
                if (unitField.size() > 5 && dist.find('.') != std::string::npos) unitField = dist.substr(0, dist.find('.')) + unit;
                if (unitField.size() > 5) unitField = dist;   // "1100yd" stayed empty: the number alone (biofotis 2e32c58d)
                distField.clear();
            }
            if (street != shownStreet) {
                if (shownStreet != "\x01" && (!g_6wa || t - partsSince < 1000)) printf("[cluster] street '%s', distance '%s'\n", logRoad(fieldLog(street)).c_str(), (g_hud ? unitField : distField).c_str());
                textField(kStreet, street); shownStreet = street;
            }
            if (distField != shownDist) { number(kDist, distField); shownDist = distField; }
            if (unitField != shownUnit) {
                if (unitField.empty() && shownUnit != "\x01")
                    printf("[cluster] distance blank (phone: '%s', %lld m)\n", n.distText.c_str(), n.dist);
                number(kUnit, unitField); shownUnit = unitField;
            }
            // distance bar only from 1 km on, empty at the maneuver
            if (n.dist >= 0 && n.dist < kNear) {
                const int v = (int)(n.dist * 255 / kNear);
                if (lastBar < 0 || abs(v - lastBar) >= 4) { bar(v); lastBar = v; }
                if (!barShown) { visible(kBar, true); barShown = true; }
            } else if (g_6waHud) {                           // its bar must stay visible for the texts: full from 1 km on
                if (lastBar != 255) { bar(255); lastBar = 255; }
            } else if (barShown) { visible(kBar, false); barShown = false; lastBar = -1; }
        }
        if (!want && shown && (clearOurs || handOver)) {
            if (clearOurs) {
                printf("[cluster] hide\n");
                hideGuidance();
            } else printf("[cluster] handing the cluster to the iDrive navigation\n");
            shown = false;
        }
        // on-board computer: every 2 s like iDrive's navigation, whose own route keeps its own values. The phone leaves the
        // time out for a moment when it plans a route again: cleared only after 10 s without one
        if (t - etaAt >= 2000 || (g_etaOn && !want)) {
            const bool eta = want && n.destM >= 0 && n.destM < 20000000 && n.etaS > 0 && clockKnown() && access(inDir("cluster.noeta").c_str(), F_OK) != 0;
            etaAt = t;
            if (eta) {
                if (!g_etaOn) printf("[cluster] on-board computer: %lld km, %lld min to the destination\n", n.destM / 1000, n.etaS / 60);
                etaSeen = t;
                sendEta(n.destM, n.etaS, n.destAt);
            } else if (g_etaOn && (!want || t - etaSeen >= 10000 || access(inDir("cluster.noeta").c_str(), F_OK) == 0)) {
                if (route) g_etaOn = false;
                else if (!bmw && g_most.state() == nbt::most::kUp) { printf("[cluster] on-board computer: cleared\n"); clearEta(); }
            }
        }
        const bool songFits = !g_6wa || g_6waHud || g_6waSure;   // the trial only where the cluster said that these are its fields
        if (songFits && !demo && !shown && t >= nextTrackRead) {
            nextTrackRead = t + 1000;
            const bool songOn = access(inDir("song-info.on").c_str(), F_OK) == 0 && layoutOk && !clusterType.empty();
            NowPlaying np;
            const bool playing = songOn && readNowPlaying(np) && np.state == 2 && !np.song.empty() && aaRunning();
            if (playing) {
                songClock.update(np.song, true, np.position, np.ageMs, t);
                songLength = access(inDir("song-bar.off").c_str(), F_OK) != 0 ? np.duration : -1;
                songTitle = streetField(np.song);
                songArtist = np.artist.empty() ? "" : streetField(np.artist);
                if (np.song + "\x01" + np.artist != songKey) {
                    songKey = np.song + "\x01" + np.artist;
                    printf("[cluster] a song: shown, %s%s\n", songLength > 0 ? "with its bar" : "no bar", g_6wa && !g_6waHud ? ", on the old IC's fields (a trial)" : "");   // never its name
                }
            } else if (songClock.known) songClock.update(songClock.title, false, np.song == songClock.title ? np.position : songClock.phone, 0, t);
            songPlays = playing;
            if (!songOn && !bmw) song.hide();            // switched off while a song shows
        }
        if (bmw) {                                       // iDrive's own navigation took over: its street text is already there
            if (handOver) song.forget();
            else if (clearOurs) song.hide();
        }
        else if (songFits && !demo && !shown)
            song.step(songPlays, songTitle, songArtist, layoutOk ? songbar::value(songClock.played(t), songLength) : -1, t);
        ours = ours || shown || song.on;
        oursEta = oursEta || g_etaOn;
        usleep(250000);
    }
    if ((shown || song.on) && !(nowMs() < g_bmwUntil)) {
        hideGuidance();
        usleep(300000);
    }
    if (g_etaOn) clearEta();                             // with iDrive's own route it is false
    printf("[cluster] end\n");
    fflush(stdout);
    _exit(0);
}
