/* nbt_carplay host test: the car's position from nbt-aad's file to the iPhone, over a pretend iAP2 link: offered in the
 * identification, taken out again when the iPhone refuses it, sent once it asks. By cable, and with WIRELESS over Bluetooth.
 * The place in here is made up. Then the directions: what nav.state says when a turn or a route changes.
 * SPDX-License-Identifier: GPL-3.0-only
 * Built by tests/test_carplay_host.sh with cp_loc_feed.c and cp_location.c. */
#include <math.h>
#include "cp_iap2.c"
struct cp_options g_opt;
static long long g_clk = 5000000000LL;   /* past 32 bits: nbt_knob's times are cut to them */
static int g_bad;
static unsigned char g_out[200000];
static unsigned g_outn;
long long ms_now(void) { return g_clk; }
void say(const char* f, ...) { (void)f; }
void hexdump(const char* w, const void* b, unsigned n) { (void)w; (void)b; (void)n; }
void put16(unsigned char* p, unsigned v) { p[0] = (unsigned char)(v >> 8); p[1] = (unsigned char)v; }
void put32(unsigned char* p, unsigned v) { put16(p, v >> 16); put16(p + 2, v & 0xffff); }
unsigned get16(const unsigned char* p) { return (unsigned)p[0] << 8 | p[1]; }
unsigned get32(const unsigned char* p) { return get16(p) << 16 | get16(p + 2); }
int file_read(const char* path, void* b, unsigned size)
{ FILE* f = fopen(path, "rb"); const int n = f ? (int)fread(b, 1, size, f) : -1; if (f) fclose(f); return n; }
int file_write(const char* path, const void* d, unsigned n)
{ FILE* f = fopen(path, "wb"); if (!f) return -1; fwrite(d, 1, n, f); fclose(f); return 0; }
static int g_full;   /* so many writes fail */
int ram_write(const char* path, const void* d, unsigned n) { return g_full && g_full-- ? -1 : file_write(path, d, n); }
volatile int g_stop;
void cp_step(int r, const char* t) { (void)r; (void)t; }
void cp_reached(int s) { (void)s; }
int acp_open(void) { return 0; }
int acp_cert(const unsigned char** c, unsigned* n) { (void)c; (void)n; return -1; }
int acp_sign(const unsigned char* c, unsigned n, unsigned char* s, unsigned* sn) { (void)c; (void)n; (void)s; (void)sn; return -1; }
void audio_set_playing(int p) { (void)p; }
void flag_set(const char* p, const char* t) { (void)p; (void)t; }
void flag_clear(const char* p) { (void)p; }
int usb_gone(void) { return 0; }
int stream_read_some(struct stream* s, unsigned char* b, unsigned n, unsigned ms) { (void)s; (void)b; (void)n; (void)ms; return -1; }
int state_read(const char* n, void* b, unsigned s) { (void)n; (void)b; (void)s; return -1; }
int state_write(const char* n, const void* d, unsigned s) { (void)n; (void)d; (void)s; return 0; }
static int out(const unsigned char* b, unsigned n) { memcpy(g_out + g_outn, b, n); g_outn += n; return 0; }
const char* car_name(void) { return "BMW"; }
int stream_write(struct stream* s, const unsigned char* b, unsigned n) { (void)s; return out(b, n); }
#ifdef WIRELESS
#define IDENT() send_identification_wireless()
#define TRIES (g_l.id_tries = 0)
#else
#define IDENT() send_identification()
#define TRIES 0
#endif
/* over Bluetooth a packet waits until the iPhone acknowledged the one before: it does, at once */
static void acked(void) { while (g_qn) { queue_run(); g_l.acked = g_l.sent_seq; } }
#define MSG(id, p, n) (on_message(id, p, n), acked())
#define SEND() (location_send(), acked())
#define L g_l
static void ok(const char* what, int yes) { if (!yes) { printf("WRONG: %s\n", what); ++g_bad; } }
static void car(const char* text) { file_write(CAR_FILE, text, (unsigned)strlen(text)); }
/* parameter id of the last message sent; 0 = not there */
static const unsigned char* last(unsigned msg, unsigned id, unsigned* n)
{
    unsigned at = 0;
    const unsigned char* r = 0;
    while (at + 9 <= g_outn) {
        const unsigned len = get16(g_out + at + 2);
        if (len > 16 && get16(g_out + at + 13) == msg)
            r = prm_find(g_out + at + 15, len - 16, id, n);
        at += len;
    }
    return r;
}
static int has(unsigned msg, unsigned id, unsigned want)
{
    unsigned n = 0, i;
    const unsigned char* v = last(msg, id, &n);
    for (i = 0; v && i + 2 <= n; i += 2)
        if (get16(v + i) == want)
            return 1;
    return 0;
}
static int sentence(const char* kind, char* text)   /* of those sent since g_outn = 0 */
{
    unsigned at = 0, n;
    while (at + 9 <= g_outn) {
        const unsigned len = get16(g_out + at + 2);
        if (len > 16 && get16(g_out + at + 13) == 0xfffb) {
            const unsigned char* v = prm_find(g_out + at + 15, len - 16, 0, &n);
            if (v && !strncmp((const char*)v, kind, strlen(kind))) { strcpy(text, (const char*)v); return 1; }
        }
        at += len;
    }
    text[0] = 0;
    return 0;
}

/* a 5201: the state, metres (-1: none), their text, the coming turn (-1: none) */
static void guide(int state, int metres, const char* text, int turn)
{
    unsigned char m[100], v[8] = {0};
    unsigned n = 0;
    v[0] = (unsigned char)state;
    if (state >= 0) n = prm(m, n, 1, v, 1);
    put32(v, (unsigned)metres);
    if (metres >= 0) n = prm(m, n, 10, v, 4);
    if (text) n = prm(m, n, 11, text, (unsigned)strlen(text) + 1);
    put16(v, (unsigned)turn);
    if (turn >= 0) n = prm(m, n, 13, v, 2);
    route_guidance(m, n);
}
static void turn_is(unsigned index, unsigned type, const char* road)
{
    unsigned char m[100], v[2];
    unsigned n;
    put16(v, index);
    n = prm(m, 0, 1, v, 2);
    v[0] = (unsigned char)type;
    n = prm(m, n, 3, v, 1);
    manoeuvre(m, prm(m, n, 4, road, (unsigned)strlen(road) + 1));
}
static int nav_says(const char* a, const char* b, const char* c)
{
    char t[900];
    const int n = file_read(NAV_STATE, t, sizeof(t) - 1);
    t[n > 0 ? n : 0] = 0;
    return strstr(t, a) && strstr(t, b) && strstr(t, c);
}
static void directions(void)
{
    static char path[] = CAR_FILE "-nav";
    unsigned char m[40], v[8] = {0};
    g_opt.nav_state = path;
    route_forget();
    g_rg.state = 0;
    turn_is(5, 2, "Old"); turn_is(6, 1, "Next"); turn_is(7, 2, "Third"); turn_is(8, 1, "Fourth");
    guide(1, 300, "300", -1); guide(-1, -1, 0, 5);
    ok("the first turn keeps the distance that came before it", nav_says("dist_m=300\ndist_text=300\n", "\ntype=8\n", "road=Old\n"));
    guide(-1, -1, 0, 6);
    ok("the next turn without a distance: none", nav_says("dist_m=-1\ndist_text=\n", "\ntype=7\n", "road=Next\n"));
    guide(-1, 200, "200", -1); guide(-1, 20, "20", -1); guide(-1, 900, "900", -1); guide(-1, -1, 0, 7);
    ok("its distance came just before it: kept", nav_says("dist_m=900\ndist_text=900\n", "\ntype=8\n", "road=Third\n"));
    guide(-1, -1, 0, 7);
    ok("the same turn again changes nothing", nav_says("dist_m=900\ndist_text=900\n", "\ntype=8\n", "road=Third\n"));
    guide(-1, 700, 0, 8);
    ok("metres only: the old text goes", nav_says("dist_m=700\ndist_text=\n", "\ntype=7\n", "road=Fourth\n"));
    put32(v, 0); put32(v + 4, 1200);
    { const unsigned n = prm(m, 0, 6, v, 8); put32(v, 9000); route_guidance(m, prm(m, n, 7, v, 4)); }
    ok("the way to the destination", nav_says("dest_m=9000\n", "eta_s=1200\n", "status=1\n"));
    g_full = 1; guide(0, -1, 0, -1);
    ok("the end could not be written", nav_says("status=1\n", "road=Fourth\n", "") && g_nav_on);
    nav_write();
    ok("so it is written again", nav_says("status=0\n", "\ntype=0\n", "road=\n") && !g_nav_on);
    guide(1, -1, 0, -1);
    ok("a new route without anything writes nothing", nav_says("status=0\n", "", ""));
    turn_is(0, 2, "New"); guide(-1, -1, 0, 0);
    ok("nothing of the old route in the new one", nav_says("status=1\n", "dist_m=-1\ndist_text=\n", "dest_m=-1\neta_s=-1\n") && nav_says("road=New\n", "", ""));
    guide(0, -1, 0, -1);
    ok("over", nav_says("status=0\n", "", "") && !g_nav_on);
    unlink(path);
}

int main(void)
{
    static struct iap2_carplay cp;
    static const unsigned char no22[4] = {0, 4, 0, 22};
    unsigned char ask[32];
    char b[300], s[1300];
    unsigned n = 0, t;
    double course = 0;
    cp.address = cp.mac = cp.public_key = cp.source_version = "x";
    cp.port = 7000;
    L.cp = &cp;
    L.peer_maxlen = 4096;
#ifdef WIRELESS
    cp.wireless = 1;
    cp.ssid = cp.passphrase = "x";
    L.peer_window = 4;
    L.acked = L.sent_seq;
#endif
    setenv("NBT_CAR_GPS", "0", 1); location_start(); (void)TRIES; IDENT(); acked();
    ok("off: nothing of it in the identification", !last(0x1d01, 22, &n) && !has(0x1d01, 6, 0xfffb) && has(0x1d01, 6, 0x4301));
    unsetenv("NBT_CAR_GPS"); location_start(); (void)TRIES; IDENT(); acked();
    ok("on without the car's file: the position is offered, the speed not", (t = last(0x1d01, 22, &n) != 0) && n && !prm_find(last(0x1d01, 22, &n), n, 20, &t));
    ok("its messages are named", has(0x1d01, 6, 0xfffb) && has(0x1d01, 7, 0xfffa) && has(0x1d01, 7, 0xfffc) && has(0x1d01, 7, 0x5204) && !has(0x1d01, 6, 0xfffa));
    t = (unsigned)g_clk;
    snprintf(b, sizeof(b), "speed 13900 %u\ngear 100\nbrake 0\nfix 100000000 200000000 2500 %u 13900 90000000\nsats 9 %u\n", t - 100, t - 200, t);
    car(b);
    (void)TRIES; IDENT(); acked();
    ok("with the speed", last(0x1d01, 22, &n) && prm_find(last(0x1d01, 22, &n), n, 20, &t));
    MSG(0x1d03, no22, 4);
    ok("refused: again without the speed", last(0x1d01, 22, &n) && !prm_find(last(0x1d01, 22, &n), n, 20, &t) && !L.failed);
    MSG(0x1d03, no22, 4);
    ok("refused: again without the position", !last(0x1d01, 22, &n) && !has(0x1d01, 6, 0xfffb) && !L.failed);
    MSG(0xfffa, ask, prm(ask, 0, 1, 0, 0));
    g_outn = 0; SEND();
    ok("then nothing is sent", !g_outn);
    L.loc_less = 0; (void)TRIES; IDENT(); acked();
    n = prm(ask, 0, 1, 0, 0); n = prm(ask, n, 2, 0, 0); n = prm(ask, n, 4, 0, 0);
    MSG(0xfffa, ask, n);
    g_clk += 1000; t = (unsigned)g_clk;
    snprintf(b, sizeof(b), "speed 13900 %u\ngear 100\nfix 100000000 200001000 2500 %u 13900 90000000\n", t - 50, t - 100);
    car(b); g_outn = 0; SEND();
    ok("GGA: valid, 10 N 20 E", sentence("$GPGGA", s) && strstr(s, ",1000.0000,N,02000.") && strstr(s, ",E,1,"));
    ok("RMC: valid", sentence("$GPRMC", s) && strstr(s, ",A,1000.0000,N,"));
    if (strstr(s, ",E,")) sscanf(strstr(s, ",E,") + 3, "%*[^,],%lf", &course);
    ok("the course is the car's", fabs(course - 90) < 1.5);
    ok("the speed goes as well", sentence("$PASCD", s) && strstr(s, ",C,D,"));
    /* the file has the speed for the other phone, but this one is not to get it */
    setenv("NBT_CAR_SPEED", "0", 1); g_clk += 60000; t = (unsigned)g_clk;
    snprintf(b, sizeof(b), "speed 13900 %u\ngear 100\nfix 100000000 200001000 2500 %u 13900 90000000\n", t - 50, t - 100);
    car(b); g_outn = 0; SEND();
    ok("NBT_CAR_SPEED=0: the position without the speed", sentence("$GPRMC", s) && strstr(s, ",A,1000.0000,N,") && !sentence("$PASCD", s));
    unsetenv("NBT_CAR_SPEED");
    g_clk += 1000; g_outn = 0; t = (unsigned)g_clk;
    snprintf(b, sizeof(b), "speed -900 %u\ngear 102\nfix 100000000 200001000 2500 %u 900 -1\n", t - 50, t - 1100);
    car(b); SEND();
    ok("reverse", sentence("$PASCD", s) && strstr(s, ",C,R,") && !strstr(s, "-0.9"));
    g_clk += 60000; g_outn = 0; SEND();
    ok("a minute without the GPS: not valid any more", sentence("$GPRMC", s) && strstr(s, ",V,"));
    MSG(0xfffc, ask, 0); g_clk += 2000; g_outn = 0; SEND();
    ok("the iPhone stopped asking", !g_outn);
    directions();
    printf("the car's GPS for the iPhone: %s\n", g_bad ? "FAILED" : "passed");
    return g_bad;
}
