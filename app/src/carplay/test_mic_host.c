/* nbt_carplay host test: the microphone for calls (cp_mic.c) with a pretend sound router: the car's own processed microphone
 * when asked for, and the usual one when that cannot be opened, brings nothing or is silent. And the echo control: noise from the
 * far end does not chop the driver's voice (issue 14), and the far end does not hear itself.
 * SPDX-License-Identifier: GPL-3.0-only */
#include "cp_mic.c"
#include <unistd.h>
struct cp_options g_opt;
volatile int g_stop;
static int g_bad, g_mode, g_packets;   /* car's microphone: 0 works, 1 not to be opened, 2 nothing comes, 3 silent */
static long long g_clk = 1000;
static char g_endpoint[64];
static unsigned g_ch, g_opens;
static short g_buf[1024];
static pthread_mutex_t g_tm = PTHREAD_MUTEX_INITIALIZER;
long long ms_now(void) { long long r; pthread_mutex_lock(&g_tm); r = g_clk; pthread_mutex_unlock(&g_tm); return r; }
static void on(int ms) { pthread_mutex_lock(&g_tm); g_clk += ms; pthread_mutex_unlock(&g_tm); usleep(50); }
void sleep_ms(unsigned ms) { on((int)ms); }
#include <stdarg.h>
static char g_said[400];
void say(const char* f, ...) { va_list a; if (strncmp(f, "mic: the far end", 16)) return; va_start(a, f); vsnprintf(g_said, sizeof(g_said), f, a); va_end(a); }
void flag_set(const char* p, const char* t) { (void)p; (void)t; }
void flag_clear(const char* p) { (void)p; }
void put16(unsigned char* p, unsigned v) { p[0] = (unsigned char)(v >> 8); p[1] = (unsigned char)v; }
void put32(unsigned char* p, unsigned v) { put16(p, v >> 16); put16(p + 2, v & 0xffff); }
void nonce_counter(unsigned char n[12], unsigned long long c) { (void)c; memset(n, 0, 12); }
void put64le(unsigned char* p, unsigned long long v) { (void)p; (void)v; }
int aead_seal(const unsigned char k[32], const unsigned char n[12], const unsigned char* a, unsigned an, const unsigned char* i, unsigned in, unsigned char* o)
{ (void)k; (void)n; (void)a; (void)an; (void)i; (void)in; (void)o; return 0; }
int net_udp(unsigned short p, unsigned short* b) { (void)p; (void)b; return 7; }
int net_sendto(int s, const void* b, int n, const struct net_addr* t) { (void)s; (void)b; (void)t; ++g_packets; return n; }
void net_close(int s) { (void)s; }
static int g_far_now;
int audio_far_level(void) { return g_far_now; }
const char* codec_name(int c) { (void)c; return "x"; }
struct encoder* encoder_open(int r, int c) { (void)r; (void)c; return 0; }
int encoder_run(struct encoder* e, const short* i, unsigned f, unsigned char* o, unsigned s) { (void)e; (void)i; (void)f; (void)o; (void)s; return -1; }
void encoder_close(struct encoder* e) { (void)e; }
static int car(void) { return !strcmp(g_endpoint, "/output_mono_MIC_Prepro"); }
static int o(void** h, const struct a2i_config* c)
{
    snprintf(g_endpoint, sizeof(g_endpoint), "%s", c->endpoint);
    g_ch = c->channels;
    ++g_opens;
    *h = 0;
    if ((car() && g_mode == 1) || (g_mode == 4 && g_opens <= 30))
        return -5;
    *h = g_buf;
    return 0;
}
static int cl(void** h) { *h = 0; return 0; }
static int st(void* h) { (void)h; return 0; }
static int no(void* h) { (void)h; if (car() && g_mode == 2) return 1; if (g_mode != 5) on(16); return 0; }
static int bu(void* h, void** b, size_t* n)
{
    unsigned i;
    (void)h;
    if (g_mode == 5)
        return -1;
    for (i = 0; i < 1024; ++i)
        g_buf[i] = car() && g_mode == 3 ? 0 : (short)(i % 2 ? 100 : -100);
    *b = g_buf;
    *n = 512;
    return 0;
}
int a2i_load(struct a2i* a) { memset(a, 0, sizeof(*a)); a->open = o; a->close = cl; a->start = st; a->stop = st; a->notification = no; a->buffer = bu; return 0; }
static void run(int mode, int call, int ms)
{
    const long long end = ms_now() + ms;
    pthread_t t;
    g_mode = mode; g_call = call; g_closing = 0; g_opens = 0; g_packets = 0;
    g_rate = 16000; g_channels = 1; g_frames = 320; g_codec = 0;
    pthread_create(&t, 0, mic_thread, 0);
    while (ms_now() < end)
        usleep(200);
    g_closing = 1;
    pthread_join(t, 0);
}
static void ok(const char* w, int y) { if (!y) { printf("WRONG: %s (%s, %u channels, opened %u times)\n", w, g_endpoint, g_ch, g_opens); ++g_bad; } }
static unsigned g_rand;
static double u(void) { g_rand = g_rand * 1103515245 + 12345; return ((g_rand >> 16) & 32767) / 32768.0; }
/* a call of 5 minutes, in buffers of 11.6 ms: the driver says words of 0.35 s; the far end has this noise and speaks (3000, phrases of
 * 1 s to the longest) in its share of the turns; the microphone hears it so many steps of 21 ms later, times echo. How much of the driver's words and of the
 * echo was turned down, in % */
static void call(double share, double noise, double echo, int steps, double longest, int* voice, int* away)
{
    struct echo e = ECHO_START;
    double late[16] = {0}, level = 0, t, tick = 0, syllable = 0, phrase = 0, turn = 0;
    int theirs = 0, speaks = 0, dip = 0, i;
    long own = 0, own_down = 0, back = 0, back_down = 0;
    g_rand = 1;
    for (t = 1; t < 300000; t += 11.61) {
        short b[256];
        double near = 100;
        int driver;
        if (t >= turn) { theirs = u() < share; turn = t + 3000 + u() * 9000; phrase = t; speaks = 0; }
        if (t >= phrase) { speaks = !speaks; phrase = t + (speaks ? 1000 + u() * (longest - 1000) : 200 + u() * 500); }
        if (t >= syllable) { dip = !dip; level = dip ? 0.05 + 0.15 * u() : 0.3 + 0.7 * u(); syllable = t + (dip ? 30 + u() * 60 : 80 + u() * 170); }
        if (t >= tick) {
            memmove(late + 1, late, sizeof(late) - sizeof(late[0]));
            late[0] = noise * (0.6 + 0.8 * u()) + (theirs && speaks ? 3000 * level : 0);
            tick = t + 21.3;
        }
        g_far_now = (int)late[0];
        driver = !theirs && (long)t % 470 < 350;
        near += (driver ? 1000 * (0.5 + u()) : 0) + echo * late[steps];
        for (i = 0; i < 256; ++i)
            b[i] = (short)(i % 2 ? near : -near);
        const int down = echo_gain(&e, b, 256, 1, (long long)t + 1000) < 0.5;
        if (t < 5000)
            continue;
        if (driver) { ++own; own_down += down; }
        else if (late[steps] > noise * 4 + 300) { ++back; back_down += down; }
    }
    g_far_now = 0;
    *voice = own ? (int)(own_down * 100 / own) : 0;
    *away = back ? (int)(back_down * 100 / back) : 100;
}
static void echo_test(void)
{
    static const struct { const char* what; double share, noise, echo; int steps; double longest; } c[] = {
        {"a quiet line", 0.5, 0, 0.3, 4, 4000}, {"noise 200", 0.5, 200, 0.3, 4, 4000}, {"noise 400", 0.5, 400, 0.3, 4, 4000}, {"noise 800", 0.5, 800, 0.3, 4, 4000},
        {"noise 400, only the driver speaks", 0, 400, 0.3, 4, 4000}, {"loud speakers", 0.5, 0, 1, 4, 4000}, {"only the far end speaks", 1, 0, 0.3, 4, 4000},
        {"170 ms late", 0.5, 0, 0.3, 8, 4000}, {"300 ms late", 0.5, 0, 0.3, 14, 4000}, {"300 ms late, loud", 0.5, 0, 1, 14, 4000},
        {"the far end speaks without a pause for up to 11 s", 1, 0, 0.3, 4, 11000}};
    unsigned i;
    for (i = 0; i < sizeof(c) / sizeof(c[0]); ++i) {
        int voice, away;
        call(c[i].share, c[i].noise, c[i].echo, c[i].steps, c[i].longest, &voice, &away);
        if (getenv("SHOW")) printf("%s: %d %% of the driver's words down, %d %% of the echo\n", c[i].what, voice, away);
        if (voice > 3 || away < 88) {
            printf("WRONG: echo control, %s: %d %% of the driver's words down, %d %% of the echo\n", c[i].what, voice, away);
            ++g_bad;
        }
    }
}
/* both speak at once, for 5 minutes: how many of the driver's loud syllables are turned down, in %. Some are, but not all */
static int both(double echo, int steps)
{
    struct echo e = ECHO_START;
    double late[16] = {0}, far = 0, own = 0, t, tick = 0, fs = 0, os = 0;
    int fd = 0, od = 0, i;
    long n = 0, down = 0;
    g_rand = 5;
    for (t = 1; t < 300000; t += 11.61) {
        short b[256];
        double near;
        if (t >= fs) { fd = !fd; far = fd ? 0.05 + 0.15 * u() : 0.3 + 0.7 * u(); fs = t + (fd ? 30 + u() * 60 : 80 + u() * 170); }
        if (t >= os) { od = !od; own = od ? 0.05 + 0.15 * u() : 0.3 + 0.7 * u(); os = t + (od ? 30 + u() * 60 : 80 + u() * 170); }
        if (t >= tick) { memmove(late + 1, late, sizeof(late) - sizeof(late[0])); late[0] = 3000 * far; tick = t + 21.3; }
        g_far_now = (int)late[0];
        near = 40 + ((long)t % 6000 < 2000 ? 1500 * own : 0) + echo * late[steps];
        for (i = 0; i < 256; ++i)
            b[i] = (short)(i % 2 ? near : -near);
        i = echo_gain(&e, b, 256, 1, (long long)t + 1000) < 0.5;
        if (t > 8000 && (long)t % 6000 < 2000 && own > 0.25) { ++n; down += i; }
    }
    g_far_now = 0;
    return (int)(down * 100 / n);
}
/* the log's line on where an echo comes from: channel 0 hears the far end 255 ms late, 1 hears only noise, 2 has the car's own sound, 3 nothing */
static void trace_test(void)
{
    struct trace t;
    double far[1000], v = 0;
    int i, f;
    memset(&t, 0, sizeof(t));
    g_rand = 3;
    g_said[0] = 0;
    for (i = 0; i < 1000; ++i) {
        short b[64 * 4];
        if (i % 9 == 0)
            v = u() < 0.4 ? 0 : 3000 * u();
        far[i] = v;
        for (f = 0; f < 64; ++f) {
            b[4 * f] = (short)(20 + 20 * u() + (i >= 22 ? 0.2 * far[i - 22] : 0));
            b[4 * f + 1] = (short)(200 * u());
            b[4 * f + 2] = (short)(-0.5 * far[i]);
            b[4 * f + 3] = 0;
        }
        trace_add(&t, (int)far[i], 1, b, 64, 4);
    }
    for (i = 0; i < 1000; ++i) { short b[4] = {9000, 9000, 9000, 9000}; trace_add(&t, 0, 0, b, 1, 4); }   /* the driver alone: left out */
    trace_say(&t, 4, 11.61);
    {
        int a[4][4], e, n = sscanf(g_said, "mic: the far end %d; channel: its level, how late, how much alike: 0: %d, %d ms, %d %%; 1: %d, %d ms, %d %%; 2: %d, %d ms, %d %%; 3: %d, %d ms, %d %%",
            &e, &a[0][0], &a[0][1], &a[0][2], &a[1][0], &a[1][1], &a[1][2], &a[2][0], &a[2][1], &a[2][2], &a[3][0], &a[3][1], &a[3][2]);
        if (n != 13 || a[0][1] != 255 || a[0][2] < 90 || a[1][2] > 20 || a[2][1] != 0 || a[2][2] < 95 || a[3][0] || a[3][2]) { printf("WRONG: where the echo comes from: %s\n", g_said); ++g_bad; }
    }
    g_said[0] = 0;
    for (i = 0; i < 1000; ++i) { short b[8] = {1, 2, 3, 4, 5, 6, 7, 8}; trace_add(&t, 0, 1, b, 2, 4); }
    trace_say(&t, 4, 11.61);
    if (g_said[0]) { printf("WRONG: the far end was silent, and still: %s\n", g_said); ++g_bad; }
}
int main(void)
{
    {
        const int a = both(0.03, 4), b = both(0.1, 8), c = both(0.3, 14);
        if (getenv("SHOW")) printf("both speak: %d, %d, %d %% of the driver's words down\n", a, b, c);
        if (a > 12 || b > 22 || c > 46) { printf("WRONG: both speak: %d, %d, %d %% of the driver's words down\n", a, b, c); ++g_bad; }
    }
    echo_test();
    trace_test();
    unsetenv("NBT_CALL_MIC");
    run(0, 1, 3000); ok("not asked for: the usual one", !car() && g_ch == 4 && g_opens == 1);
    setenv("NBT_CALL_MIC", "/output_mono_MIC_Prepro", 1);
    run(0, 0, 3000); ok("Siri: the usual one", !car() && g_opens == 1);
    run(0, 1, 30000); ok("a call: the car's", car() && g_ch == 1 && g_opens == 1);
    run(1, 1, 8000); ok("not to be opened: the usual one", !car() && g_ch == 4);
    run(2, 1, 8000); ok("nothing comes: the usual one", !car() && g_ch == 4);
    run(3, 1, 8000); ok("silent: the usual one", !car() && g_ch == 4 && g_opens == 2);
    unsetenv("NBT_CALL_MIC");
    run(4, 1, 80000); ok("refused 30 times: tried on, and it comes", g_opens == 31 && g_packets > 100);
    run(5, 1, 3000); ok("nothing to be had from it: waits, does not spin", g_opens >= 3 && g_opens <= 5);
    setenv("NBT_CALL_MIC", "1", 1);
    run(0, 1, 1000); ok("no endpoint: the usual one", !car());
    printf(g_bad ? "FAILED (%d)\n" : "the microphone for calls OK\n", g_bad);
    return g_bad != 0;
}
