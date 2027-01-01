/* nbt_carplay: iAP2 over the carkit service: identification, authentication with the car's chip, CarPlay start.
 * SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Valentin Radu
 *
 * As nbt_carplay_probe (car 2026-11-23: identification accepted, authentication succeeded with the 2.0B chip,
 * CarPlayAvailability came), then as xcertplay's wired control client: PowerSourceUpdate, the subscriptions,
 * StartHID (media playback remote), and CarPlayStartSession (4301: our IPv6 address on the NCM link, the AirPlay port,
 * our MAC, our Ed25519 key, the source version) for each CarPlayAvailability (4300). The iPhone then connects to the
 * AirPlay receiver (cp_airplay.c). NowPlayingUpdate (5001) gives the playback state for nbt_knob
 * (/fs/ram3/nbt-aa-media: 2 playing, 3 paused).
 * Link layer: marker FF 55 02 00 EE 10 and a SYN from us; packets FF 5A, length, control (80 SYN, 40 ACK, 10 RST),
 * sequence, acknowledgement, session, header checksum, payload, payload checksum. Session 10 carries the control
 * messages: 40 40, length, id, parameters (length, id, data; groups nest).
 *
 * Wireless (cp->wireless; iDrive 4): the same over a Bluetooth serial link. What differs: the marker is repeated until the
 * iPhone answers with its own and only then the SYN goes out, with real timeouts and acknowledgements; we keep to the
 * number of unanswered packets the iPhone allows and send one again that stays unanswered; the identification names a
 * Bluetooth and a wireless CarPlay transport instead of USB, and no power; the iPhone asks for the hotspot (5702), gets its
 * name and password (5703), and CarPlayStartSession (4301) carries the wireless group. The message numbers and layouts
 * are the published facts of several open projects (docs/how-it-works.md).
 */
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#include "cp.h"
#include "cp_lockdown.h"

enum { CONTROL = 10, FILES = 12 };   /* the sessions named in the SYN (iap2_run) */

static struct {
    struct stream* s;
    unsigned char in[140000];
    unsigned inn;
    unsigned sent_seq, last_rx, synced, peer_maxlen, peer_acks, normal;
    unsigned char csm[140000];
    unsigned csmn;
    int identified, authenticated, failed, started, carplay_sent;
    /* wireless */
    unsigned acked, peer_window;   /* the iPhone's last acknowledgement; how many packets may wait for one */
    int marker_seen, wifi_sent;
    unsigned short refused[32];    /* message numbers and (0x8000 |) parameters left out of the second identification */
    unsigned nrefused;
    int id_tries;
    long long rg_at;               /* the directions are asked for again then, when none came (0: done; route_guidance_ask) */
    int rg_seen, rg_tries;
    int loc_offer, loc_less;       /* the car's position: LOC_* named in the identification; what the iPhone refused of it: 1 the speed, 2 all */
    struct loc_link loc;           /* its request for it (fffa) */
    long long held_at, heard_at, asked_at, first_at, last_at;   /* stick_start */
    const struct iap2_carplay* cp;
} g_l;

static unsigned char csum(const unsigned char* b, unsigned n)
{
    unsigned s = 0, i;
    for (i = 0; i < n; ++i)
        s += b[i];
    return (unsigned char)(0x100 - (s & 0xff));
}

static int link_packet(unsigned control, unsigned seq, unsigned session, const unsigned char* p, unsigned n)
{
    static unsigned char f[70000];
    const unsigned len = 9 + (n ? n + 1 : 0);
    if (len > sizeof(f))
        return -1;
    f[0] = 0xff;
    f[1] = 0x5a;
    put16(f + 2, len);
    f[4] = (unsigned char)control;
    f[5] = (unsigned char)seq;
    f[6] = (unsigned char)g_l.last_rx;
    f[7] = (unsigned char)session;
    f[8] = csum(f, 8);
    if (n) {
        memcpy(f + 9, p, n);
        f[9 + n] = csum(p, n);
    }
    return stream_write(g_l.s, f, len);
}

/* wireless: control packets wait here for the iPhone's acknowledgement (the link thread only) */
enum { QUEUE = 64 };
static struct {
    unsigned char* p;
    unsigned n;
    unsigned seq, tries, session;
    long long at;   /* when it was sent, 0 = not yet */
} g_q[QUEUE];
static unsigned g_qn;

static unsigned seq_diff(unsigned a, unsigned b)
{
    return (a - b) & 0xff;
}

static void queue_clear(void)
{
    while (g_qn)
        free(g_q[--g_qn].p);
}

/* sends what the iPhone has room for, and again what it has not acknowledged for 3 s. Not inside the CarPlay session: TCP brings it
 * there. An iPhone that reads nothing for half a minute goes on afterwards, and a link given up does not come back in that session */
static int queue_run(void)
{
    unsigned i, gone = 0;
    while (gone < g_qn && g_q[gone].at && seq_diff(g_l.acked, g_q[gone].seq) < 128) {
        free(g_q[gone].p);
        ++gone;
    }
    if (gone) {
        memmove(g_q, g_q + gone, (g_qn - gone) * sizeof(g_q[0]));
        g_qn -= gone;
    }
    for (i = 0; i < g_qn && i < g_l.peer_window; ++i) {
        if (g_q[i].at && (g_l.cp->air || ms_now() - g_q[i].at < 3000))
            continue;
        if (g_q[i].at && ++g_q[i].tries > 5) {
            say("iap2: packet %u not acknowledged", g_q[i].seq);
            return -1;
        }
        g_q[i].at = ms_now();
        if (link_packet(0x40, g_q[i].seq, g_q[i].session, g_q[i].p, g_q[i].n))
            return -1;
    }
    return 0;
}

static int queue_put(unsigned session, const unsigned char* p, unsigned n)
{
    unsigned char* c = (unsigned char*)malloc(n);
    if (!c || g_qn == QUEUE) {
        free(c);
        return -1;
    }
    memcpy(c, p, n);
    g_l.sent_seq = (g_l.sent_seq + 1) & 0xff;
    g_q[g_qn].p = c;
    g_q[g_qn].n = n;
    g_q[g_qn].seq = g_l.sent_seq;
    g_q[g_qn].tries = 0;
    g_q[g_qn].session = session;
    g_q[g_qn].at = 0;
    ++g_qn;
    return 0;
}

static int csm_send(unsigned id, const unsigned char* params, unsigned n)
{
    static unsigned char m[70000];
    unsigned off = 0;
    const unsigned chunk = g_l.peer_maxlen > 10 ? g_l.peer_maxlen - 10 : 1000;
    if (n + 6 > 0xffff)
        return -1;
    m[0] = 0x40;
    m[1] = 0x40;
    put16(m + 2, n + 6);
    put16(m + 4, id);
    memcpy(m + 6, params, n);
    if (id != 0xfffb)   /* the car's position, every second */
        say("iap2: -> %04x (%u bytes)", id, n + 6);
    while (off < n + 6) {
        const unsigned k = n + 6 - off < chunk ? n + 6 - off : chunk;
        if (g_l.cp->wireless) {
            if (queue_put(CONTROL, m + off, k))
                return -1;
            off += k;
            continue;
        }
        g_l.sent_seq = (g_l.sent_seq + 1) & 0xff;
        if (link_packet(0x40, g_l.sent_seq, CONTROL, m + off, k))
            return -1;
        off += k;
    }
    return g_l.cp->wireless ? queue_run() : 0;
}

/* ---- parameters ---- */

static unsigned prm(unsigned char* b, unsigned at, unsigned id, const void* data, unsigned n)
{
    put16(b + at, n + 4);
    put16(b + at + 2, id);
    if (n)
        memcpy(b + at + 4, data, n);
    return at + 4 + n;
}

static unsigned prm_str(unsigned char* b, unsigned at, unsigned id, const char* s)
{
    return prm(b, at, id, s, (unsigned)strlen(s) + 1);
}

static unsigned prm_u8(unsigned char* b, unsigned at, unsigned id, unsigned v)
{
    const unsigned char x = (unsigned char)v;
    return prm(b, at, id, &x, 1);
}

static unsigned prm_u16(unsigned char* b, unsigned at, unsigned id, unsigned v)
{
    unsigned char x[2];
    put16(x, v);
    return prm(b, at, id, x, 2);
}

static unsigned prm_u32(unsigned char* b, unsigned at, unsigned id, unsigned v)
{
    unsigned char x[4];
    put32(x, v);
    return prm(b, at, id, x, 4);
}

static unsigned prm_u16s(unsigned char* b, unsigned at, unsigned id, const unsigned short* v, unsigned count)
{
    unsigned char x[128];
    unsigned i;
    for (i = 0; i < count; ++i)
        put16(x + 2 * i, v[i]);
    return prm(b, at, id, x, 2 * count);
}

static const unsigned char* prm_find(const unsigned char* p, unsigned n, unsigned id, unsigned* len)
{
    unsigned at = 0;
    while (at + 4 <= n) {
        const unsigned l = get16(p + at), i = get16(p + at + 2);
        if (l < 4 || at + l > n)
            return 0;
        if (i == id) {
            *len = l - 4;
            return p + at + 4;
        }
        at += l;
    }
    return 0;
}

#include "cp_phone.h"

/* The car's position in the identification: GGA 17, RMC 18, and the speed PASCD 20 when the car gives it now (16 + the
 * component's number in the iPhone's fffa). iOS binds an accessory's location to the first iAP2 link that names it: there is
 * only this one. */
static unsigned location_offer(unsigned char* b, unsigned at)
{
    unsigned char g[256];
    unsigned gn;
    if (!g_l.loc_offer)
        return at;
    gn = prm_u16(g, 0, 0, 0);
    gn = prm_str(g, gn, 1, car_name());
    gn = prm(g, gn, 17, 0, 0);
    gn = prm(g, gn, 18, 0, 0);
    if (g_l.loc_offer & LOC_PASCD)
        gn = prm(g, gn, 20, 0, 0);
    say("iap2: location: offered to the iPhone%s", g_l.loc_offer & LOC_PASCD ? ", with the speed" : "");
    return prm(b, at, 22, g, gn);
}

static void location_offer_now(void)
{
    g_l.loc_offer = location_enabled() && g_l.loc_less < 2 ? LOC_GGA | LOC_RMC | (g_l.loc_less ? 0 : location_offers()) : 0;
}

/* IdentificationInformation (1D01) as the probe's (accepted on the car): identity strings, the messages we send and
 * take, power, an external accessory protocol, English, the USB host transport (the NCM control interface) and a
 * media playback HID remote */
static int send_identification(void)
{
    static const unsigned short sent[] = {0x5000, 0x5002, 0x5200, 0x5203, 0xae00, 0xae02, 0x4157, 0x4159,
                                          0x4154, 0x4156, 0xae03, 0x4301, 0x6800, 0x6802, 0x6803, 0xfffb};
    /* 5204 = lanes; accepted with the display's lane limits by iOS 27 on the car, 2026-11-25 */
    static const unsigned short taken[] = {0xea00, 0xea01, 0x5001, 0x5201, 0x5202, 0xae01, 0x4158, 0x4155, 0x4300,
                                           0x6801, 0x5204, 0xfffa, 0xfffc};   /* the last one / two: the position */
    unsigned char b[2048], g[256];
    unsigned short s[64], t[64];
    unsigned at = 0, gn, sn = 0, tn = 0, i;
    location_offer_now();
    for (i = 0; i < sizeof(sent) / sizeof(sent[0]) - (g_l.loc_offer ? 0 : 1); ++i)
        s[sn++] = sent[i];
    for (i = 0; i < sizeof(taken) / sizeof(taken[0]) - (g_l.loc_offer ? 0 : 2); ++i)
        t[tn++] = taken[i];
    phone_names(s, &sn, t, &tn);
    at = prm_str(b, at, 0, car_name());   /* what the iPhone calls the car (cp_airplay.c) */
    at = prm_str(b, at, 1, "NBT");
    at = prm_str(b, at, 2, "BMW");
    at = prm_str(b, at, 3, "nbt-android-auto");
    at = prm_str(b, at, 4, "1.0");
    at = prm_str(b, at, 5, "1.0");
    at = prm_u16s(b, at, 6, s, sn);
    at = prm_u16s(b, at, 7, t, tn);
    at = prm_u8(b, at, 8, 2);
    at = prm_u16(b, at, 9, 20);
    gn = prm_u8(g, 0, 0, 1);
    gn = prm_str(g, gn, 1, "com.nbtaa.carplay");
    gn = prm_u8(g, gn, 2, 0);
    at = prm(b, at, 10, g, gn);
    at = prm_str(b, at, 12, "en");
    at = prm_str(b, at, 13, "en");
    gn = prm_u16(g, 0, 0, 0);
    gn = prm_str(g, gn, 1, "USBHostTransport");
    gn = prm(g, gn, 2, 0, 0);
    gn = prm_u8(g, gn, 3, g_l.cp->ncm_interface);
    gn = prm(g, gn, 4, 0, 0);
    at = prm(b, at, 16, g, gn);
    if (g_opt.bt_address) {
        /* BluetoothTransportComponent (17): the car's Bluetooth address, no iAP2 over it (cp_btaddr.c, car 2026-12-10) */
        gn = prm_u16(g, 0, 0, 2);
        gn = prm_str(g, gn, 1, "Bluetooth");
        gn = prm(g, gn, 3, g_opt.bt_mac, 6);
        at = prm(b, at, 17, g, gn);
        say("iap2: Bluetooth transport component %s", g_opt.bt_address);
    }
    gn = prm_u16(g, 0, 0, 0);
    gn = prm_str(g, gn, 1, "Media Playback Remote");
    gn = prm_u8(g, gn, 2, 1);
    at = prm(b, at, 18, g, gn);
    at = location_offer(b, at);
    {   /* a route guidance display: without one the iPhone sends no 5201 / 5202 (car 2026-11-24, iOS 27) */
        gn = prm_u16(g, 0, 0, 1);
        gn = prm_str(g, gn, 1, "Instrument Cluster");
        gn = prm_u16(g, gn, 2, 64);
        gn = prm_u16(g, gn, 3, 64);
        gn = prm_u16(g, gn, 4, 64);
        gn = prm_u16(g, gn, 5, 64);
        gn = prm_u16(g, gn, 6, 8);
        gn = prm_u16(g, gn, 7, 64);   /* lane guidance: description length, storage */
        gn = prm_u16(g, gn, 8, 8);
        at = prm(b, at, 30, g, gn);
    }
    return csm_send(0x1d01, b, at);
}

/* ---- wireless ---- */

static int refused(unsigned what)
{
    unsigned i;
    for (i = 0; i < g_l.nrefused; ++i)
        if (g_l.refused[i] == what)
            return 1;
    return 0;
}

static unsigned messages(unsigned char* b, unsigned at, unsigned id, const unsigned short* list, unsigned count)
{
    unsigned short keep[64];
    unsigned i, n = 0;
    for (i = 0; i < count; ++i)
        if (!refused(list[i]))
            keep[n++] = list[i];
    return prm_u16s(b, at, id, keep, n);
}

static int send_identification_wireless(void)
{
    static const unsigned short sent[] = {0xaa01, 0xaa03, 0x5000, 0x5002, 0x5200, 0x5203, 0xae00, 0xae02,
                                          0x4157, 0x4159, 0x4154, 0x4156, 0x5703, 0x4301, 0xfffb};
    static const unsigned short taken[] = {0xaa00, 0xaa02, 0xaa04, 0xaa05, 0xea00, 0xea01, 0x5001, 0x5201, 0x5202,
                                           0x5204, 0xae01, 0x4158, 0x4155, 0x4300, 0x4e0d, 0x4e0e, 0x5702,
                                           0xfffa, 0xfffc};   /* the last one / two: the position */
    unsigned char b[2048], g[256];
    unsigned short s[64], t[64];
    unsigned at, gn, sn = 0, tn = 0, i;
    location_offer_now();
    for (i = 0; i < sizeof(sent) / sizeof(sent[0]) - (g_l.loc_offer ? 0 : 1); ++i)
        s[sn++] = sent[i];
    for (i = 0; i < sizeof(taken) / sizeof(taken[0]) - (g_l.loc_offer ? 0 : 2); ++i)
        t[tn++] = taken[i];
    phone_names(s, &sn, t, &tn);
    at = prm_str(b, 0, 0, car_name());
    at = prm_str(b, at, 1, "NBT Evo");
    at = prm_str(b, at, 2, "BMW");
    at = prm_str(b, at, 3, "nbt-android-auto");
    at = prm_str(b, at, 4, "1.0");
    at = prm_str(b, at, 5, "1.0");
    at = messages(b, at, 6, s, sn);
    at = messages(b, at, 7, t, tn);
    at = prm_u8(b, at, 8, 0);    /* no power */
    at = prm_u16(b, at, 9, 20);
    if (!refused(0x8000 | 10)) {
        gn = prm_u8(g, 0, 0, 1);
        gn = prm_str(g, gn, 1, "com.nbtaa.carplay");
        gn = prm_u8(g, gn, 2, 0);
        at = prm(b, at, 10, g, gn);
    }
    at = prm_str(b, at, 12, "en");
    at = prm_str(b, at, 13, "en");
    gn = prm_u16(g, 0, 0, 0);    /* the Bluetooth link this runs over: the car's own address */
    gn = prm_str(g, gn, 1, "BluetoothTransport");
    gn = prm(g, gn, 2, 0, 0);
    gn = prm(g, gn, 3, g_opt.bt_mac, 6);
    at = prm(b, at, 17, g, gn);
    at = location_offer(b, at);
    gn = prm_u16(g, 0, 0, 1);    /* CarPlay over the car's hotspot */
    gn = prm_str(g, gn, 1, g_l.cp->ssid);
    gn = prm(g, gn, 2, 0, 0);
    gn = prm_u16(g, gn, 3, 1);
    gn = prm(g, gn, 4, 0, 0);
    gn = prm(g, gn, 5, 0, 0);
    at = prm(b, at, 24, g, gn);
    if (!refused(0x8000 | 30)) {   /* the route guidance display, as wired */
        gn = prm_u16(g, 0, 0, 1);
        gn = prm_str(g, gn, 1, "Instrument Cluster");
        gn = prm_u16(g, gn, 2, 64);
        gn = prm_u16(g, gn, 3, 64);
        gn = prm_u16(g, gn, 4, 64);
        gn = prm_u16(g, gn, 5, 64);
        gn = prm_u16(g, gn, 6, 8);
        gn = prm_u16(g, gn, 7, 64);
        gn = prm_u16(g, gn, 8, 8);
        at = prm(b, at, 30, g, gn);
    }
    g_l.id_tries++;
    return csm_send(0x1d01, b, at);
}

/* 1D03 lists what the iPhone does not take: once more without it */
static int identify_again(const unsigned char* p, unsigned n)
{
    unsigned a = 0, i;
    if (!g_l.cp->wireless || g_l.id_tries >= 3)
        return 0;
    while (a + 4 <= n) {
        const unsigned l = get16(p + a), id = get16(p + a + 2);
        if (l < 4 || a + l > n)
            break;
        if (id == 6 || id == 7) {
            for (i = 4; i + 2 <= l && g_l.nrefused < 32; i += 2)
                g_l.refused[g_l.nrefused++] = (unsigned short)get16(p + a + i);
        } else if (g_l.nrefused < 32)
            g_l.refused[g_l.nrefused++] = (unsigned short)(0x8000 | id);
        a += l;
    }
    if (!g_l.nrefused)
        return 0;
    say("iap2: identification once more without what the iPhone refused (%u)", g_l.nrefused);
    return !send_identification_wireless();
}

/* the hotspot for the iPhone (never in the log) */
static void send_wifi(void)
{
    unsigned char b[512];
    unsigned at;
    const struct iap2_carplay* cp = g_l.cp;
    if (g_l.wifi_sent >= 5)
        return;
    at = prm(b, 0, 0, cp->bssid, 6);
    at = prm_str(b, at, 1, cp->ssid);
    at = prm_str(b, at, 2, cp->passphrase);
    at = prm_u8(b, at, 3, 2);   /* WPA / WPA2 */
    at = prm_u8(b, at, 4, cp->channel);
    g_l.wifi_sent++;
    say("iap2: hotspot \"%s\" (channel %u) and its password for the iPhone", log_name(cp->ssid), cp->channel);
    csm_send(0x5703, b, at);
}

static const unsigned char MEDIA_REMOTE[] = {0x05, 0x0c, 0x09, 0x01, 0xa1, 0x01, 0x15, 0x00, 0x25, 0x01, 0x75, 0x01,
                                             0x95, 0x04, 0x09, 0xb0, 0x09, 0xb1, 0x09, 0xb5, 0x09, 0xb6, 0x81, 0x02,
                                             0x75, 0x04, 0x95, 0x01, 0x81, 0x03, 0xc0};

/* StartRouteGuidanceUpdate for the display named in the identification; while no guidance message came on this link,
 * Stop and Start 15 s later, then every 30 s, 3 times in all (NBT 2.3) */
static void route_guidance_ask(void)
{
    unsigned char b[16];
    unsigned at;
    if (g_l.rg_tries) {
        at = prm_u16(b, 0, 0, 1);
        csm_send(0x5203, b, at);
    }
    at = prm_u16(b, 0, 0, 1);
    csm_send(0x5200, b, at);
    say("iap2: directions asked for%s", g_l.rg_tries ? ", after a stop: none came yet" : "");
    g_l.rg_at = ms_now() + (g_l.rg_tries ? 30000 : 15000);
}

/* after authentication: power, subscriptions, the HID media remote (as xcertplay's wired control client) */
static void start_control(void)
{
    unsigned char b[512], g[64];
    unsigned at, gn;
    if (!g_l.cp->wireless) {
    /* --power (default 500 mA, was 1000; 0 = no charging). Car 2026-12-08, iPhone 16 Pro Max: offered 1000 mA the
     * iPhone dropped off USB 0.1 to 60 s into each session; 0 mA held 9 min, 500 mA 6+ min (the iPhone showed charging
     * with 0 too). Likely it drew more than the car's port delivers (see CHANGELOG, iPhone hotspot) */
    at = prm_u16(b, 0, 0, (unsigned short)g_opt.power_ma);
    at = prm_u8(b, at, 1, g_opt.power_ma > 0);   /* charging */
    csm_send(0xae03, b, at);
    say("iap2: power offered to the iPhone: %d mA%s", g_opt.power_ma, g_opt.power_ma > 0 ? ", charging" : ", no charging");
    }
    gn = prm(g, 0, 1, 0, 0);       /* NowPlaying: title, duration, album, artist, artwork id */
    gn = prm(g, gn, 4, 0, 0);
    gn = prm(g, gn, 6, 0, 0);
    gn = prm(g, gn, 12, 0, 0);
    gn = prm(g, gn, 26, 0, 0);
    at = prm(b, 0, 0, g, gn);
    gn = prm(g, 0, 0, 0, 0);       /* playback: status, elapsed, queue index, queue count, app name */
    gn = prm(g, gn, 1, 0, 0);
    gn = prm(g, gn, 2, 0, 0);
    gn = prm(g, gn, 3, 0, 0);
    gn = prm(g, gn, 7, 0, 0);
    at = prm(b, at, 1, g, gn);
    csm_send(0x5000, b, at);
    route_guidance_ask();
    at = prm(b, 0, 4, 0, 0);
    at = prm(b, at, 5, 0, 0);
    at = prm(b, at, 6, 0, 0);
    csm_send(0xae00, b, at);
    at = prm(b, 0, 0, 0, 0);
    at = prm(b, at, 4, 0, 0);
    at = prm(b, at, 5, 0, 0);
    csm_send(0x4157, b, at);
    at = prm(b, 0, 0, 0, 0);
    at = prm(b, at, 1, 0, 0);
    at = prm(b, at, 2, 0, 0);
    at = prm(b, at, 3, 0, 0);
    at = prm(b, at, 4, 0, 0);
    at = prm(b, at, 11, 0, 0);
    csm_send(0x4154, b, at);
    phone_start();
    g_l.started = 1;
    if (g_l.cp->wireless)   /* no HID over this link: the keys go over AirPlay */
        return;
    at = prm_u16(b, 0, 0, 0);
    at = prm_u16(b, at, 1, 2);
    at = prm_u16(b, at, 2, 1);
    at = prm(b, at, 4, MEDIA_REMOTE, sizeof(MEDIA_REMOTE));
    csm_send(0x6800, b, at);
}

static void carplay_start(void)
{
    unsigned char b[512], g[256];
    unsigned at, gn;
    const struct iap2_carplay* cp = g_l.cp;
    if (cp->wireless) {
        gn = prm_str(g, 0, 0, cp->ssid);
        gn = prm_str(g, gn, 1, cp->passphrase);
        gn = prm_u8(g, gn, 2, cp->channel);
        gn = prm_str(g, gn, 3, cp->address);
        gn = prm_u8(g, gn, 4, 2);
        at = prm(b, 0, 1, g, gn);
    } else {
        gn = prm_str(g, 0, 0, cp->address);
        at = prm(b, 0, 0, g, gn);
    }
    at = prm_u32(b, at, 2, cp->port);
    at = prm_str(b, at, 3, cp->mac);
    at = prm_str(b, at, 4, cp->public_key);
    at = prm_str(b, at, 5, cp->source_version);
    say("iap2: CarPlayStartSession: [%s]:%u, ..%s", log_ip(cp->address), cp->port, log_end(cp->mac));
    csm_send(0x4301, b, at);
    g_l.carplay_sent++;
    cp_step(STEP_WIFI, cp->wireless ? "CarPlay: the iPhone joins the Wi-Fi" : "CarPlay: waiting for the iPhone");
    cp_reached(STOP_IAP2);
}

/* Over a USB Wi-Fi stick, as on the NBT. There, 4 of 4 sessions (2026-12-17): an iPhone that joined the stick's Wi-Fi only after
 * CarPlayStartSession never opened a connection, also not when it was sent again; one that was on the Wi-Fi already did. So it
 * goes out 2 s after the iPhone is heard there, without that after 15 s all the same; then again when its address came later,
 * or after 10 s without a connection. After 45 s the link ends, and the next one begins from the start. 0, -1 = the end */
static int stick_start(void)
{
    const struct iap2_stick* k = g_l.cp->stick;
    const long long now = ms_now();
    if (!k)
        return 0;
    if (!k->up()) {
        say("iap2: the stick's network is gone");
        return -1;
    }
    if (g_l.held_at && !g_l.carplay_sent) {
        if (!g_l.heard_at && k->heard() >= g_l.held_at) {
            g_l.heard_at = now;
            say("iap2: the iPhone is on the stick's Wi-Fi (%lld ms after it asked)", now - g_l.held_at);
        }
        if (!g_l.heard_at && now - g_l.asked_at >= 500) {
            g_l.asked_at = now;
            k->ask();
        }
        if (!(g_l.heard_at && now - g_l.heard_at >= 2000) && now - g_l.held_at < 15000)
            return 0;
        if (!g_l.heard_at)
            say("iap2: the iPhone is not on the stick's Wi-Fi after 15 s: CarPlayStartSession all the same");
        g_l.first_at = g_l.last_at = now;
        carplay_start();
        return 0;
    }
    if (!g_l.carplay_sent || k->reached())
        return 0;
    if (now - g_l.first_at >= 45000) {
        say("iap2: no AirPlay connection within 45 s of CarPlayStartSession: from the start again");
        return -1;
    }
    if (g_l.carplay_sent < 4 && ((k->lease() > g_l.last_at && now - k->lease() >= 3000) || now - g_l.last_at >= 10000)) {
        say("iap2: no AirPlay connection yet, %lld s after CarPlayStartSession: sent again", (now - g_l.first_at) / 1000);
        g_l.last_at = now;
        carplay_start();
    }
    return 0;
}

/* What the iPhone plays, in the file this project's displays read (the iPod entry of nbt_ipod_tap / nbt_aa_ipod, which
 * only counts as playing with state=2 there; the instrument cluster; nbt_knob's skip keys): the same media.state as
 * oneplus_native writes for Android Auto (state 1 stopped, 2 playing, 3 paused; seconds). An update carries only what
 * changed, so the values are kept here. The cover (media.cover, "cover" = its size) comes as a file transfer, below. */
#define MEDIA_STATE CP_RAM "media.state"
#define MEDIA_COVER CP_RAM "media.cover"
static struct {
    unsigned seq, track, state, cover;
    long long position, duration;
    char source[64], title[204], artist[204], album[204];
} g_np = {0, 0, 0, 0, -1, -1, "", "", "", ""};


static void np_write(void)
{
    char buf[900];
    const int m = snprintf(buf, sizeof(buf),
                           "seq=%u\ntrack=%u\nstate=%u\nposition=%lld\nduration=%lld\nsource=%s\ntitle=%s\nartist=%s\n"
                           "album=%s\ncover=%u\n",
                           ++g_np.seq, g_np.track, g_np.state, g_np.position, g_np.duration, g_np.source, g_np.title,
                           g_np.artist, g_np.album, g_np.cover);
    ram_write(MEDIA_STATE, buf, (unsigned)m);
}

/* The artwork of the song (attribute 26 of the song names the transfer): file transfer session, each packet the
 * transfer's identifier and a type - 04 set-up (then the size, 8 bytes), 80 / 00 / 40 first / more / last data (c0 = all
 * in one), 02 cancel. We answer 01 (start) to the set-up and 05 (success) to the last data. ponytail: the packet types
 * are from memory of the iAP2 specification, not from a document at hand; an unknown type is logged, not guessed at. */
static struct {
    int on, id;   /* on: a transfer was set up and is not over */
    unsigned n;
    unsigned char b[1024 * 1024];
} g_ft;

static int link_packet(unsigned control, unsigned seq, unsigned session, const unsigned char* p, unsigned n);

static void ft_answer(unsigned id, unsigned type)
{
    const unsigned char b[2] = {(unsigned char)id, (unsigned char)type};
    if (g_l.cp->wireless) {
        queue_put(FILES, b, 2);
        return;
    }
    g_l.sent_seq = (g_l.sent_seq + 1) & 0xff;
    link_packet(0x40, g_l.sent_seq, FILES, b, 2);
}

static void ft_in(const unsigned char* p, unsigned n)
{
    if (n < 2)
        return;
    if (p[1] == 0x04) {
        say("iap2: artwork transfer %u: %u bytes", p[0], n >= 10 ? get32(p + 6) : 0);
        g_ft.on = 1;
        g_ft.id = p[0];
        g_ft.n = 0;
        ft_answer(p[0], 0x01);
        return;
    }
    if (p[1] & 0x3f) {
        say("iap2: file transfer %u: type %02x (%u bytes)", p[0], p[1], n);
        return;
    }
    if (!g_ft.on || p[0] != g_ft.id)
        return;
    if (p[1] & 0x80)
        g_ft.n = 0;
    if (n - 2 > sizeof(g_ft.b) - g_ft.n) {   /* larger than any cover: given up */
        g_ft.on = 0;
        return;
    }
    memcpy(g_ft.b + g_ft.n, p + 2, n - 2);
    g_ft.n += n - 2;
    if (p[1] & 0x40) {
        ft_answer(p[0], 0x05);
        g_ft.on = 0;
        if (!ram_write(MEDIA_COVER, g_ft.b, g_ft.n)) {
            say("iap2: artwork %u bytes", g_ft.n);
            g_np.cover = g_ft.n;
            np_write();
        }
    }
}

/* a text parameter into out (one line); 1 if it changed */
static int np_text(const unsigned char* g, unsigned len, unsigned id, char* out, unsigned size)
{
    char t[204];
    unsigned l, i;
    const unsigned char* v = prm_find(g, len, id, &l);
    if (!v)
        return 0;
    if (l >= size)
        l = size - 1;
    for (i = 0; i < l && v[i]; ++i)
        t[i] = v[i] == '\n' || v[i] == '\r' ? ' ' : (char)v[i];
    t[i] = 0;
    if (!strcmp(t, out))
        return 0;
    strcpy(out, t);
    return 1;
}

/* The iPhone's route guidance for the instrument cluster: the same nav.state as oneplus_native writes for Android Auto
 * (read by nbt_cluster). 5202 = one manoeuvre of the route (1 index, 3 type, 4 road after it, 10 exit angle, counted
 * counter-clockwise: -90 = right); 5201 = the state (1: 1 = guiding), the distance to the next manoeuvre (10 metres, 11
 * text, 12 unit: 0 km, 1 mi, 2 m, 3 yd, 4 ft) and the coming manoeuvres' indices (13). Seen on the car 2026-11-24.
 * Also in 5201: 5 the arrival (seconds since 1970), 6 the seconds left, 7 the metres left, 8 the same as text (our logs of
 * 2026-12-16, Google Maps and Waze: 2160 s with 38000 m "38", 4260 s with 56000 m "56"). While a route starts, 6 is 0 for
 * a moment and 7 is missing: no time then.
 * In 5202, 10 (several) are the angles of the junction's other roads and 11 is the exit's, clockwise from straight on:
 * 90 = right, -90 = left (car log 2026-11-24: a right turn has 11 = 90, a left turn -90).
 * 5204 = one lane picture (1 index, 2 per lane: 1 status, 0 = not to take, 2 angles, 3 the angle to drive); 5201 says
 * which one to show (16 index, 17 how many, 18 showing; car log 2026-11-24).
 * 8 = 1: left-hand traffic.
 * ponytail: the type numbers beyond 1, 2 and 11 and all of 5204 are from memory of the iAP2 specification; an unknown
 * type draws the straight arrow. Roundabouts are drawn from the exit angle, the other roads as stubs (exits=).
 * nav.state's angle is Android Auto's: the way round the roundabout from the entry (90 right, 180 straight on, 270
 * left), so 180 - the iPhone's. */
#define NAV_STATE (g_opt.nav_state ? g_opt.nav_state : CP_RAM "nav.state")
/* The indices of manoeuvres and lane pictures count up over the whole route (valinet/nbt-aacp e497dd9d, b6935158, their issue
 * 249: past 63 there were no arrows, past 15 no lanes), 8 of each ahead; an emulator sends a whole route ahead. A route's end
 * empties the slots: the next one counts from 0 again. */
enum { SLOTS = 512 };
static struct man {
    unsigned id;   /* its index + 1, 0 = none here */
    int type, angle, lht;   /* type -1: not known; lht: 5202's driving side (8) says left-hand traffic */
    char road[124];
    char exits[36];   /* the junction's other roads, as nav.state's exits= */
    int has_angle;    /* the iPhone gave one: not for every roundabout */
} g_man[SLOTS];
static struct {
    unsigned seq, state, unit, cur, next, has_next, lane, lanes_on, shown;   /* shown: 5201's 15, see iap2_route() */
    long long dist, written, dest_m, eta_s;   /* dest_m, eta_s: to the destination; -1 = not known, dist too */
    long long dest_at;   /* ms_now() when the iPhone gave eta_s: the cluster ages the seconds from there */
    unsigned named, rose;   /* the iPhone named a turn on this route; its last distance was longer than the one before */
    char dist_text[16];
} g_rg = {.dist = -1, .dest_m = -1, .eta_s = -1};

static struct {
    unsigned id;     /* as g_man's */
    char text[40];   /* per lane picture: "4h,1o,1o" as nbt_cluster reads it */
} g_lanes[SLOTS];
/* 1 = on the route, 6 = "proceed to the route" (parked beside the road: the first manoeuvre is already given; car
 * 2026-11-25) */
#define GUIDING (g_rg.state == 1 || g_rg.state == 6)

/* iAP2 manoeuvre type -> Android Auto's (as nbt_cluster draws it). An off-ramp (8) turns to the side of its exit angle,
 * without one to the driving side's; a U-turn to the driving side's (its angle is about +-180, the sign tells no side);
 * 22 / 23 are the motorway off-ramps left / right (Apple's CarPlay guide: highwayOffRampLeft "Exit highway on left"); a
 * ring in left-hand traffic goes clockwise */
static int nav_type(int t, int angle, int lht)
{
    const int right = angle > 0 && angle <= 180 ? 1 : angle < 0 && angle >= -180 ? 0 : -1;
    switch (t) {
    case -1: return -1;                        /* no arrow */
    case 1: case 20: return 7;                 /* left */
    case 2: case 21: return 8;                 /* right */
    case 47: return 9;                         /* sharp left */
    case 48: return 10;                        /* sharp right */
    case 49: return 5;                         /* slight left */
    case 50: return 6;                         /* slight right */
    case 13: return 3;                         /* keep left */
    case 14: return 4;                         /* keep right */
    case 4: case 18: case 26: return lht ? 12 : 11;   /* U-turn */
    case 52: return 13;                        /* change of motorway to the left */
    case 53: return 14;                        /* ... to the right */
    case 22: return 21;                        /* off-ramp left */
    case 23: return 22;                        /* ... right */
    case 8: return (right < 0 ? !lht : right) ? 22 : 21;   /* off-ramp */
    case 10: case 12: case 24: case 25: case 27: return 39;   /* arrival */
    case 6: case 7: case 19: return lht ? 32 : 34;   /* roundabout */
    default: return t >= 28 && t <= 46 ? (lht ? 32 : 34) : 0;   /* roundabout exit 1..19; else straight */
    }
}

/* Waze sends an empty guidance (no distance, no turn): not over what nbt_screennav reads off its picture; and one that never
 * guided has nothing to clear (as upstream) */
static int g_nav_on;

static const struct man* man_at(unsigned index)
{
    static const struct man none = {.type = -1};   /* the iPhone names one it has not sent yet */
    const struct man* m = &g_man[index % SLOTS];
    return m->id == index + 1 ? m : &none;
}

/* one line per turn when it becomes the coming one (or its data came later): what the iPhone sent, and the arrow made of it. Never
 * a street's name */
static void turn_log(const struct man* cur, const struct man* next, int on, int two)
{
    static unsigned id;
    static int type, angle, type2;
    const int t2 = two ? next->type : -1;
    char a[24] = "no angle", n[64] = "";
    if (!on || cur->type < 0) {
        id = 0;
        return;
    }
    if (cur->id == id && cur->type == type && cur->angle == angle && t2 == type2)
        return;
    id = cur->id;
    type = cur->type;
    angle = cur->angle;
    type2 = t2;
    if (cur->has_angle)
        snprintf(a, sizeof(a), "angle %d", angle);
    if (t2 >= 0)
        snprintf(n, sizeof(n), ", then type %d (arrow %d)", t2, nav_type(t2, next->angle, next->lht));
    say("iap2: turn %u: the iPhone's type %d, %s, drives on the %s -> arrow %d%s", id - 1, type, a, cur->lht ? "left" : "right",
        nav_type(type, angle, cur->lht), n);
}

static void nav_write(void)
{
    char buf[800];
    const struct man *cur = man_at(g_rg.cur), *next = man_at(g_rg.next);
    const unsigned lane = g_rg.lane % SLOTS;
    if (GUIDING && (g_rg.dist > 0 || g_rg.dist_text[0] || cur->type > 0))
        g_nav_on = 1;
    else if (!g_nav_on)
        return;
    const int on = GUIDING, two = on && g_rg.has_next;
    turn_log(cur, next, on, two);
    const int type = on ? nav_type(cur->type, cur->angle, cur->lht) : 0;
    const int ring = type == 34 || type == 32;
    /* 28 .. 46 = "take the first .. nineteenth exit": without an angle nbt_cluster draws the way by that number, not
     * straight on (as valinet/nbt-aacp) */
    const int exit = ring && cur->type >= 28 && cur->type <= 46 ? cur->type - 27 : 0;
    const int m = snprintf(buf, sizeof(buf),
                           "seq=%u\nstatus=%d\ntype=%d\nangle=%d\nhas_angle=%d\ndist_m=%lld\ndist_text=%s\nunit=%u\nroad=%s\n"
                           "type2=%d\nroad2=%s\nlanes=%s\nexits=%s\nexit=%d\ndest_m=%lld\neta_s=%lld\ndest_at=%lld\n",
                           ++g_rg.seq, on, type,
                           !on ? 0 : type == 32 ? 180 + cur->angle : 180 - cur->angle, ring && (cur->has_angle || !exit), g_rg.dist, g_rg.dist_text,
                           g_rg.unit, on ? cur->road : "", two ? nav_type(next->type, next->angle, next->lht) : -1, two ? next->road : "",
                           on && g_rg.lanes_on && g_lanes[lane].id == g_rg.lane + 1 ? g_lanes[lane].text : "",
                           ring ? cur->exits : "", exit, on ? g_rg.dest_m : -1LL, on ? g_rg.eta_s : -1LL,
                           on ? g_rg.dest_at : 0LL);
    if (m > 0 && m < (int)sizeof(buf) && !ram_write(NAV_STATE, buf, (unsigned)m) && !on)
        g_nav_on = 0;   /* the end is in the file; if not, iap2_run() writes it again */
    g_rg.written = ms_now();
}

/* a route's end, or a new link: the next one counts from 0 again */
static void route_forget(void)
{
    memset(g_man, 0, sizeof(g_man));
    memset(g_lanes, 0, sizeof(g_lanes));
    g_rg.cur = g_rg.next = g_rg.has_next = g_rg.lane = g_rg.lanes_on = g_rg.named = g_rg.rose = 0;
    g_rg.dist = g_rg.dest_m = g_rg.eta_s = -1;
    g_rg.dest_at = 0;
    g_rg.dist_text[0] = 0;
}

static void manoeuvre(const unsigned char* p, unsigned n)
{
    unsigned l, i, at = 0, len = 0;
    const unsigned char* v = prm_find(p, n, 1, &l);
    if (!v || l < 2)
        return;
    const unsigned index = get16(v);
    i = index % SLOTS;
    v = prm_find(p, n, 3, &l);
    if ((v && l >= 1) || g_man[i].id != index + 1) {   /* without its type it only adds to the one that is there */
        memset(&g_man[i], 0, sizeof(g_man[i]));
        g_man[i].id = index + 1;
        g_man[i].type = v && l >= 1 ? v[0] : -1;       /* -1: not known, no arrow */
    }
    while (at + 4 <= n) {   /* every parameter 10 is another road of the junction; the one we came from is left out */
        const unsigned pl = get16(p + at);
        if (pl < 4 || at + pl > n)
            break;
        if (get16(p + at + 2) == 10 && pl >= 6 && len + 6 < sizeof(g_man[i].exits)) {
            const int a = (short)get16(p + at + 4);
            if (a > -160 && a < 160)
                len += (unsigned)snprintf(g_man[i].exits + len, sizeof(g_man[i].exits) - len, "%s%d", len ? "," : "",
                                          180 - a);
        }
        at += pl;
    }
    if ((v = prm_find(p, n, 11, &l)) != 0 && l >= 2)
        g_man[i].angle = (short)get16(v), g_man[i].has_angle = 1;
    if ((v = prm_find(p, n, 8, &l)) != 0 && l >= 1)
        g_man[i].lht = v[0] == 1;
    np_text(p, n, 4, g_man[i].road, sizeof(g_man[i].road));
    const int t = nav_type(g_man[i].type, 0, g_man[i].lht);
    if (t == 34 || t == 32)
        say("iap2: manoeuvre %u: roundabout type %d, exit at %d degrees, others %s", index, g_man[i].type, g_man[i].angle,
            g_man[i].exits);
    if (index == g_rg.cur || (g_rg.has_next && index == g_rg.next))
        nav_write();   /* named before it came */
}

/* an angle (clockwise from straight on) -> the lane arrow's shape in nav.state */
static int lane_shape(int a)
{
    const int right = a > 0, m = a < 0 ? -a : a;
    return m < 20 ? 1 : m < 68 ? 2 + right : m < 113 ? 4 + right : m < 170 ? 6 + right : 8 + right;
}

static void lane_guidance(const unsigned char* p, unsigned n)
{
    static unsigned shown;
    unsigned l, i, at = 0, len = 0;
    const unsigned char* v = prm_find(p, n, 1, &l);
    if (log_verbose() && shown < 8) {   /* the first ones whole: the layout is unconfirmed */
        shown++;
        hexdump("iap2: lanes", p, n < 400 ? n : 400);
    }
    if (!v || l < 2)
        return;
    const unsigned index = get16(v);
    g_lanes[i = index % SLOTS].id = index + 1;
    while (at + 4 <= n) {   /* every parameter 2 is one lane, left to right */
        const unsigned gl = get16(p + at), id = get16(p + at + 2);
        unsigned sl, al;
        const unsigned char *s, *a;
        if (gl < 4 || at + gl > n)
            break;
        if (id == 2 && len + 6 < sizeof(g_lanes[i].text)) {
            const unsigned char* g = p + at + 4;
            const int take = (s = prm_find(g, gl - 4, 1, &sl)) != 0 && sl >= 1 && s[0] != 0;
            a = take ? prm_find(g, gl - 4, 3, &al) : 0;
            if (!a || al < 2)
                a = prm_find(g, gl - 4, 2, &al);
            len += (unsigned)snprintf(g_lanes[i].text + len, sizeof(g_lanes[i].text) - len, "%s%d%c", len ? "," : "",
                                      a && al >= 2 ? lane_shape((short)get16(a)) : 1, take ? 'h' : 'o');
        }
        at += gl;
    }
    g_lanes[i].text[len] = 0;
    if (g_rg.lanes_on && g_rg.lane == index)
        nav_write();
}

/* for the log of the NAV key only (cp_input.c): 15 is "the route is shown in its app" (luka-dev/mib2q-carplay-rgi, the TLV
 * list), but our logs have it 0 all along a route, so nothing is decided by it */
int iap2_route(void)
{
    return GUIDING ? (int)g_rg.shown : -1;
}

static void route_guidance(const unsigned char* p, unsigned n)
{
    static const unsigned char units[5] = {3, 5, 1, 7, 6};   /* -> nav.state: km, mi, m, yd, ft */
    unsigned l;
    const unsigned char* v;
    if ((v = prm_find(p, n, 1, &l)) != 0 && l >= 1) {
        if (v[0] != g_rg.state) {
            say("iap2: route guidance state %u", v[0]);
            if (!v[0])
                route_forget();
        }
        g_rg.state = v[0];
    }
    if ((v = prm_find(p, n, 15, &l)) != 0 && l >= 1)
        g_rg.shown = v[0];
    const int metres = (v = prm_find(p, n, 10, &l)) != 0 && l >= 4;
    if (metres) {
        g_rg.rose = g_rg.dist >= 0 && get32(v) > g_rg.dist;
        g_rg.dist = get32(v);
    }
    if ((v = prm_find(p, n, 12, &l)) != 0 && l >= 1)
        g_rg.unit = v[0] < 5 ? units[v[0]] : 0;
    np_text(p, n, 11, g_rg.dist_text, sizeof(g_rg.dist_text));
    if ((v = prm_find(p, n, 6, &l)) != 0 && l >= 8) {
        const long long s = ((long long)get32(v) << 32) | get32(v + 4);
        g_rg.eta_s = s > 0 && s < 7 * 86400 ? s : -1;
        g_rg.dest_at = ms_now();
    }
    if ((v = prm_find(p, n, 7, &l)) != 0 && l >= 4)
        g_rg.dest_m = get32(v) < 20000000u ? (long long)get32(v) : -1;
    if ((v = prm_find(p, n, 13, &l)) != 0 && l >= 2) {
        /* The next turn without a distance: the old turn's does not belong to it, unless the new one came just before (then it
         * is longer). Of metres and text what did not come goes: the cluster makes its text from the metres */
        if (g_rg.named && g_rg.cur != get16(v) && (metres || !g_rg.rose)) {
            if (!metres)
                g_rg.dist = -1;
            if (!prm_find(p, n, 11, &l))
                g_rg.dist_text[0] = 0;
        }
        if (g_rg.cur != get16(v))
            g_rg.rose = 0;
        g_rg.named = 1;
        v = prm_find(p, n, 13, &l);
        g_rg.cur = get16(v);
        g_rg.has_next = l >= 4;
        if (g_rg.has_next)
            g_rg.next = get16(v + 2);
    }
    if ((v = prm_find(p, n, 16, &l)) != 0 && l >= 2)
        g_rg.lane = get16(v);
    if ((v = prm_find(p, n, 18, &l)) != 0 && l >= 1)
        g_rg.lanes_on = v[0];
    nav_write();
}

static void now_playing(const unsigned char* p, unsigned n)
{
    unsigned len, l2;
    const unsigned char *g, *v;
    if ((g = prm_find(p, n, 0, &len)) != 0) {   /* the song: 1 title, 4 duration in ms, 6 album, 12 artist */
        if (np_text(g, len, 1, g_np.title, sizeof(g_np.title)) | np_text(g, len, 12, g_np.artist, sizeof(g_np.artist)) |
            np_text(g, len, 6, g_np.album, sizeof(g_np.album)))
            ++g_np.track;   /* the cover stays until the next one came: it may arrive before the title (car 2026-11-24) */
        if ((v = prm_find(g, len, 4, &l2)) != 0 && l2 >= 4)
            g_np.duration = get32(v) / 1000;
    }
    if ((g = prm_find(p, n, 1, &len)) != 0) {   /* the playback: 0 status, 1 elapsed ms, 7 app name */
        if ((v = prm_find(g, len, 0, &l2)) != 0 && l2 >= 1) {
            say("iap2: playback state %u", v[0]);
            flag_set(CP_RAM "media", v[0] == 1 ? "2\n" : "3\n");
            g_np.state = v[0] == 1 ? 2 : v[0] == 0 ? 1 : 3;
            audio_set_playing(v[0] == 1);
        }
        if ((v = prm_find(g, len, 1, &l2)) != 0 && l2 >= 4)
            g_np.position = get32(v) / 1000;
        np_text(g, len, 7, g_np.source, sizeof(g_np.source));
    }
    np_write();
}

/* CallStateUpdate (4155): Status 2 as iap2_call (cp.h); Direction 3 = 1 incoming, 2 outgoing. The steering wheel's phone
 * button answers or ends over the telephony HID by it (cp_input.c). An update whose Status is empty, missing or not one of
 * the seven is ignored: the state stays as it was. The caller's number and name go to cp_phone.h only, never into the log. */
volatile int iap2_call;

static void call_state(const unsigned char* p, unsigned n)
{
    static const char* const names[] = {"disconnected", "sending", "ringing", "connecting", "active", "held", "disconnecting"};
    unsigned vn = 0, dn = 0;
    const unsigned char* v = prm_find(p, n, 2, &vn);
    const unsigned char* d = prm_find(p, n, 3, &dn);
    const int dir = d && dn >= 1 ? d[0] : 0, before = iap2_call;
    if (!v || vn < 1 || v[0] > 6) {
        say("iap2: call update without a status we know: ignored (the state stays %d)", iap2_call);
        return;
    }
    iap2_call = v[0];
    phone_call(before, v[0], dir, p, n);
    say("iap2: call %s%s", names[v[0]], dir == 1 ? " (incoming)" : dir == 2 ? " (outgoing)" : "");
}

/* StartLocationInformation (fffa): its parameters' ids are the sentences asked for. An iPhone's:
 * 0 (which component, a u16), 1, 2, 4 and 8001 (an interval; once a second whatever it says) */
static void location_asked(const unsigned char* p, unsigned n)
{
    unsigned a = 0, kinds = 0, k = 0;
    char ids[80] = "";
    if (!g_l.loc_offer)
        return;
    while (a + 4 <= n) {
        const unsigned pl = get16(p + a), id = get16(p + a + 2);
        if (pl < 4 || a + pl > n)
            break;
        if (id && id < 32)
            kinds |= 1u << id;
        if (k + 8 < sizeof(ids))
            k += (unsigned)snprintf(ids + k, sizeof(ids) - k, id < 32 ? " %u" : " 0x%x", id);
        a += pl;
    }
    say("iap2: location: the iPhone asks for the car's position (components%s, kinds 0x%x%s)", k ? ids : " none",
        kinds, kinds & ~(unsigned)(LOC_GGA | LOC_RMC | LOC_PASCD) ? ", some not sent" : "");
    location_request(&g_l.loc, kinds);
}

static void location_send(void)
{
    char s[LOC_MAX][LOC_SENTENCE];
    unsigned char b[LOC_SENTENCE + 8];
    const unsigned n = location_due(&g_l.loc, s);
    unsigned i;
    for (i = 0; i < n && g_qn < 8; ++i)   /* wireless: an iPhone that is behind does not get this second's too */
        csm_send(0xfffb, b, prm_str(b, 0, 0, s[i]));
}

/* IdentificationRejected (1d03): its parameters are the ones refused, the message lists 6 / 7 with the messages refused in
 * them. 1 = the car's position is among them (22, or fffa / fffb / fffc), 0 = it is not, -1 = not said */
static int location_refused(const unsigned char* p, unsigned n)
{
    unsigned a = 0, i;
    int said = 0, vague = 0;
    while (a + 4 <= n) {
        const unsigned pl = get16(p + a), id = get16(p + a + 2);
        if (pl < 4 || a + pl > n)
            break;
        if (id == 22)
            return 1;
        if (id == 6 || id == 7) {
            if (pl < 6)
                vague = 1;   /* a list as a whole */
            for (i = 4; i + 2 <= pl; i += 2)
                if (get16(p + a + i) >= 0xfffa && get16(p + a + i) <= 0xfffc)
                    return 1;
        }
        said = 1;
        a += pl;
    }
    return said && !vague ? 0 : -1;
}

static void on_message(unsigned id, const unsigned char* p, unsigned n)
{
    unsigned char out[1400], sig[128];
    unsigned at, len, sl;
    const unsigned char* v;
    if (id != 0x5001 && id != 0xae01 && id != 0x5201 && id != 0x5202 && id != 0x5204)
        say("iap2: <- %04x (%u bytes)", id, n + 6);
    if (id == 0x5201 || id == 0x5202 || id == 0x5204)
        g_l.rg_seen = 1;
    switch (id) {
    case 0x1d00:
        if (g_l.cp->wireless)
            send_identification_wireless();
        else
            send_identification();
        break;
    case 0x1d02:
        say("iap2: identification accepted");
        g_l.identified = 1;
        if (!g_l.cp->air)
            cp_step(STEP_CHECK, "CarPlay: the iPhone checks the car");
        break;
    case 0x1d03: {
        unsigned a = 0;
        say("iap2: identification REJECTED");
        while (a + 4 <= n) {
            const unsigned l = get16(p + a);
            say("iap2:   parameter %u", get16(p + a + 2));
            if (l < 4)
                break;
            a += l;
        }
        if (g_l.loc_offer && location_refused(p, n)) {   /* the car's position first: without the speed, then without all of it */
            g_l.loc_less = g_l.loc_offer & LOC_PASCD ? 1 : 2;
            say("iap2: location: identification again without %s", g_l.loc_less == 1 ? "the speed" : "it");
            if (g_l.cp->wireless) {
                --g_l.id_tries;   /* not one of identify_again()'s */
                send_identification_wireless();
            } else
                send_identification();
            break;
        }
        if (phone_refused(p, n)) {   /* then the calls for the cluster */
            say("iap2: identification again without the calls for the cluster");
            if (g_l.cp->wireless) {
                --g_l.id_tries;
                send_identification_wireless();
            } else
                send_identification();
            break;
        }
        if (identify_again(p, n))
            break;
        g_l.failed = 1;
        break;
    }
    case 0xaa00: {
        const unsigned char* cert;
        unsigned cn;
        if (acp_cert(&cert, &cn)) {
            g_l.failed = 1;
            break;
        }
        at = prm(out, 0, 0, cert, cn);
        csm_send(0xaa01, out, at);
        break;
    }
    case 0xaa02:
        v = prm_find(p, n, 0, &len);
        if (!v || acp_sign(v, len, sig, &sl)) {
            g_l.failed = 1;
            break;
        }
        at = prm(out, 0, 0, sig, sl);
        csm_send(0xaa03, out, at);
        break;
    case 0xaa04:
        say("iap2: authentication FAILED");
        g_l.failed = 1;
        break;
    case 0xaa05:
        say("iap2: authentication succeeded");
        g_l.authenticated = 1;
        if (!g_l.started)
            start_control();
        break;
    case 0xfffa:
        location_asked(p, n);
        break;
    case 0xfffc:
        if (g_l.loc.on)
            say("iap2: location: the iPhone stopped asking for the car's position");
        g_l.loc.on = 0;
        break;
    case 0x4e0e:   /* the iPhone's wireless CarPlay state: the hotspot without being asked, twice at most */
        if (log_verbose())   /* the iPhone's address and device number are in it, and in 4300 */
            hexdump("iap2: wireless CarPlay", p, n < 64 ? n : 64);
        if (g_l.cp->wireless && !g_l.cp->air && g_l.wifi_sent < 2)
            send_wifi();
        break;
    case 0x5702:
        if (g_l.cp->wireless)
            send_wifi();
        break;
    case 0x4300:
        if (g_l.cp->air) {   /* it runs: started once more, the iPhone would begin from the start */
            say("iap2: CarPlay available: it runs already");
            break;
        }
        if (g_l.cp->wireless) {
            unsigned l2 = 0;
            const unsigned char* a = (v = prm_find(p, n, 1, &len)) != 0 ? prm_find(v, len, 0, &l2) : 0;
            if (log_verbose())
                hexdump("iap2: CarPlay availability", p, n < 128 ? n : 128);
            say("iap2: wireless CarPlay available: %s", a && l2 ? (a[0] ? "yes" : "no") : "not said");
            if (a && l2 && !a[0])
                break;
            if (g_l.cp->stick) {
                if (!g_l.held_at) {
                    g_l.held_at = ms_now();
                    say("iap2: CarPlayStartSession waits for the iPhone to be on the stick's Wi-Fi");
                    cp_step(STEP_WIFI, "CarPlay: the iPhone joins the Wi-Fi");
                }
                break;
            }
            carplay_start();
            break;
        }
        if ((v = prm_find(p, n, 0, &len)) != 0) {
            unsigned l2;
            const unsigned char* a = prm_find(v, len, 0, &l2);
            say("iap2: CarPlay available over USB: %s", a && l2 ? (a[0] ? "yes" : "no") : "?");
        }
        carplay_start();
        break;
    case 0x5001:
        now_playing(p, n);
        break;
    case 0x5201: {
        /* Google Maps reaches the cluster, Waze not (nav.state: guiding, roads, but distance 0 and
         * manoeuvre type 0): the first ones whole, to see which parameters Waze fills */
        static unsigned dumped;
        if (log_verbose() && dumped++ < 25)   /* road names are in it */
            hexdump("iap2: route guidance 5201", p, n < 400 ? n : 400);
        route_guidance(p, n);
        break;
    }
    case 0x5202: {
        static unsigned dumped;
        if (log_verbose() && dumped++ < 25)   /* road names are in it */
            hexdump("iap2: manoeuvre 5202", p, n < 400 ? n : 400);
        manoeuvre(p, n);
        break;
    }
    case 0x5204:
        lane_guidance(p, n);
        break;
    case 0x4155:
        call_state(p, n);
        break;
    case 0x4158:
        phone_signal(p, n);
        break;
    case PHONE_TAKEN:
        phone_lists(p, n);
        break;
    default:
        break;
    }
}

static void csm_in(const unsigned char* b, unsigned n)
{
    if (n > sizeof(g_l.csm) - g_l.csmn)
        g_l.csmn = 0;
    memcpy(g_l.csm + g_l.csmn, b, n);
    g_l.csmn += n;
    for (;;) {
        unsigned skip = 0, len;
        while (skip + 1 < g_l.csmn && !(g_l.csm[skip] == 0x40 && g_l.csm[skip + 1] == 0x40))
            ++skip;
        if (skip) {
            memmove(g_l.csm, g_l.csm + skip, g_l.csmn - skip);
            g_l.csmn -= skip;
        }
        if (g_l.csmn < 6)
            return;
        len = get16(g_l.csm + 2);
        if (len < 6) {
            memmove(g_l.csm, g_l.csm + 1, --g_l.csmn);
            continue;
        }
        if (g_l.csmn < len)
            return;
        on_message(get16(g_l.csm + 4), g_l.csm + 6, len - 6);
        memmove(g_l.csm, g_l.csm + len, g_l.csmn - len);
        g_l.csmn -= len;
    }
}

static void link_in(void)
{
    for (;;) {
        unsigned skip = 0, len, control, seq, session, pn;
        const unsigned char* pl;
        while (skip + 1 < g_l.inn && !(g_l.in[skip] == 0xff && g_l.in[skip + 1] == 0x5a)) {
            if (g_l.in[skip] == 0xff && g_l.in[skip + 1] == 0x55 && skip + 6 > g_l.inn)
                break;   /* a marker that is not whole yet */
            if (g_l.in[skip] == 0xff && skip + 6 <= g_l.inn && g_l.in[skip + 1] == 0x55) {
                g_l.marker_seen = 1;
                skip += 6;   /* the iPhone's marker */
                continue;
            }
            ++skip;
        }
        if (skip) {
            memmove(g_l.in, g_l.in + skip, g_l.inn - skip);
            g_l.inn -= skip;
        }
        if (g_l.inn < 9)
            return;
        if (csum(g_l.in, 8) != g_l.in[8]) {
            memmove(g_l.in, g_l.in + 1, --g_l.inn);
            continue;
        }
        len = get16(g_l.in + 2);
        control = g_l.in[4];
        seq = g_l.in[5];
        session = g_l.in[7];
        if (len < 9) {
            memmove(g_l.in, g_l.in + 1, --g_l.inn);
            continue;
        }
        if (g_l.inn < len)
            return;
        pl = g_l.in + 9;
        pn = len > 9 ? len - 10 : 0;
        if (len > 9 && csum(pl, pn) != pl[pn])
            say("iap2: packet %u with a bad payload checksum (ignored)", seq);
        else if (control & 0x10) {
            say("iap2: the iPhone reset the link");
            g_l.failed = 1;
        } else {
            if (control & 0x80) {
                if (pn >= 10) {
                    g_l.peer_maxlen = get16(pl + 2);
                    g_l.peer_acks = pl[9];
                    g_l.peer_window = pl[1] ? pl[1] : 1;
                }
                if (control & 0x40)
                    g_l.acked = g_l.in[6];
                g_l.last_rx = seq;
                if (!g_l.synced && !g_l.cp->air)   /* there CarPlay runs already */
                    cp_step(STEP_LINK, "CarPlay: connecting to the iPhone");
                g_l.synced = 1;
                link_packet(0x40, g_l.sent_seq, 0, 0, 0);
            }
            if ((control & 0x40) && g_l.normal && seq_diff(g_l.in[6], g_l.acked) < 128)
                g_l.acked = g_l.in[6];
            if ((control & 0x40) && !g_l.normal && g_l.synced) {
                g_l.normal = 1;
                say("iap2: link up");
            }
            if (control == 0x40 && pn) {
                if (seq == ((g_l.last_rx + 1) & 0xff)) {   /* else: one sent again, or one we missed */
                    g_l.last_rx = seq;
                    if (session == CONTROL)
                        csm_in(pl, pn);
                    else if (session == FILES)
                        ft_in(pl, pn);
                }
                if (g_l.peer_acks || g_l.cp->wireless)
                    link_packet(0x40, g_l.sent_seq, 0, 0, 0);
            }
        }
        memmove(g_l.in, g_l.in + len, g_l.inn - len);
        g_l.inn -= len;
    }
}

int iap2_run(struct stream* s, const struct iap2_carplay* cp)
{
    static const unsigned char marker[6] = {0xff, 0x55, 0x02, 0x00, 0xee, 0x10};
    static const unsigned char syn[19] = {1, 4, 0xff, 0xff, 0, 0, 0, 0, 0, 0, 10, 0, 2, 11, 2, 1, 12, 1, 2};
    /* wireless: 4 packets, 65535 bytes, 4 s until one is sent again, 500 ms until an acknowledgement, 4 times, 3 packets */
    static const unsigned char syn_bt[19] = {1, 4, 0xff, 0xff, 0x0f, 0xa0, 0x01, 0xf4, 4, 3, 10, 0, 2, 11, 2, 1, 12, 1, 2};
    long long t0 = ms_now(), last_marker = 0, syn_at = 0;
    int resent = 0;
    queue_clear();
    memset(&g_l, 0, sizeof(g_l));
    route_forget();   /* the iPhone says everything again on a new link */
    g_rg.state = 0;
    g_nav_on = 0;
    iap2_call = 0;
    phone_over();
    g_l.s = s;
    g_l.cp = cp;
    g_l.sent_seq = 99;
    if (acp_open())
        return -1;
    g_l.acked = g_l.sent_seq;
    g_l.peer_window = 1;
    if (!cp->wireless &&
        (stream_write(s, marker, sizeof(marker)) || link_packet(0x80, g_l.sent_seq, 0, syn, sizeof(syn))))
        return -1;
    while (!g_stop && !g_l.failed && !usb_gone()) {
        unsigned char b[16384];
        int r;
        if (cp->wireless && !g_l.synced) {
            if (!g_l.marker_seen && ms_now() - last_marker >= 1000) {
                last_marker = ms_now();
                if (stream_write(s, marker, sizeof(marker)))
                    break;
            } else if (g_l.marker_seen && ms_now() - syn_at >= 2000) {
                if (!syn_at)
                    say("iap2: the iPhone speaks iAP2");
                syn_at = ms_now();
                if (link_packet(0x80, g_l.sent_seq, 0, syn_bt, sizeof(syn_bt)))
                    break;
            }
        }
        r = stream_read_some(s, b, sizeof(b), (unsigned)location_wait(&g_l.loc, cp->wireless ? 100 : 300));
        if (r < 0) {
            say("iap2: the carkit connection ended");
            break;
        }
        if (r > 0) {
            if ((unsigned)r > sizeof(g_l.in) - g_l.inn)
                g_l.inn = 0;
            memcpy(g_l.in + g_l.inn, b, (unsigned)r);
            g_l.inn += (unsigned)r;
            link_in();
        }
        if (cp->leave && cp->leave())
            break;
        location_send();
        if (g_l.started)
            phone_step();
        if (cp->wireless && g_l.normal && queue_run())
            break;
        if (stick_start())
            break;
        /* nbt_cluster shows the guidance only while nav.state is younger than 15 s; the iPhone sends nothing while
         * nothing changes (standing at a light), so the file is written again every 5 s (car 2026-11-24: the arrow
         * went on and off) */
        if ((GUIDING && ms_now() - g_rg.written > 5000) || (!GUIDING && g_nav_on && ms_now() - g_rg.written > 1000))
            nav_write();   /* the second: a route's end that could not be written */
        if (g_l.rg_at && ms_now() >= g_l.rg_at) {
            g_l.rg_at = 0;
            if (!g_l.rg_seen && g_l.authenticated && g_l.rg_tries < 3) {
                ++g_l.rg_tries;
                route_guidance_ask();
            } else if (!g_l.rg_seen)
                say("iap2: no directions from the iPhone on this connection");
        }
        if (!cp->wireless && !g_l.synced && !resent && ms_now() - t0 > 5000) {
            resent = 1;
            link_packet(0x80, g_l.sent_seq, 0, syn, sizeof(syn));
            say("iap2: SYN again");
        }
        if (!g_l.identified && ms_now() - t0 > (cp->air ? 20000 : 60000)) {
            say("iap2: no identification within %d s%s", cp->air ? 20 : 60, !cp->wireless || g_l.marker_seen ? "" : " (the iPhone said nothing)");
            break;
        }
    }
    say("iap2: over (identification %s, authentication %s, %d CarPlay start(s))",
        g_l.identified ? "accepted" : "not accepted", g_l.authenticated ? "succeeded" : "not succeeded",
        g_l.carplay_sent);
    iap2_call = 0;
    phone_over();
    flag_clear(CP_RAM "media");
    unlink(MEDIA_STATE);
    unlink(MEDIA_COVER);
    unlink(NAV_STATE);
    queue_clear();
    return g_l.authenticated ? 0 : -1;
}
