/* nbt_carplay: CarPlay sound into the car (the NBT's audio manager, A2I).
 * SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Valentin Radu
 *
 * Streams (SETUP): 100 main (audioType media, default, alert, telephony, speechRecognition), 101 alternate (navigation
 * prompts). Each is RTP over UDP: a 12-byte header, the payload sealed with ChaCha20-Poly1305 (AAD = header bytes
 * 4..11, nonce = 4 zero bytes + the packet's last 8 bytes), big-endian LPCM. Here: decrypted, converted to 48 kHz
 * stereo and queued as "media" (100 / media) or "prompt" (everything else).
 * One output: music, ducked under the prompts. audio_dump: each stream also as a WAV file as it came (tests).
 * Wireless: music is stream 102, AAC-LC, sent ahead and out of order, so it is put in order,
 * asked for again and covered where it is lost; Siri, directions and calls are Opus (cp_codec.c).
 * iDrive 4 (link_port): one output, open only while there is something to hear; nbt-aad builds connection b8 for that
 * time and says so (audio_link). See "iDrive 4" below.
 */
#include <dlfcn.h>
#include <errno.h>
#include <fcntl.h>
#include <pthread.h>
#include <sched.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include "cp.h"
#include "cp_a2i.h"
#include "cp_bplist.h"
#include "cp_crypto.h"
#include "hq_resample.h"

#define RATE 48000

int a2i_load(struct a2i* a)
{
    void* lib = dlopen("/opt/sys/lib/liba2i_client.so", RTLD_NOW);
    if (!lib)
        lib = dlopen("liba2i_client.so", RTLD_NOW);
    if (!lib)
        return -1;
    a->open = (int (*)(void**, const struct a2i_config*))dlsym(lib, "A2I_Client_Open");
    a->close = (int (*)(void**))dlsym(lib, "A2I_Client_Close");
    a->start = (int (*)(void*))dlsym(lib, "A2I_Client_Start");
    a->stop = (int (*)(void*))dlsym(lib, "A2I_Client_Stop");
    a->notification = (int (*)(void*))dlsym(lib, "A2I_Client_GetNotification");
    a->buffer = (int (*)(void*, void**, size_t*))dlsym(lib, "A2I_Client_GetBuffer");
    a->write = (int (*)(void*, const void*, size_t, uint32_t))dlsym(lib, "A2I_Client_Out_Write");
    a->error = (const char* (*)(int))dlsym(lib, "A2I_Client_GetErrorDescription");
    return a->open && a->close && a->notification && a->buffer && a->write && a->start && a->stop ? 0 : -1;
}

/* ---- queues: 48 kHz stereo frames ---- */

struct queue {
    const char* name;
    short* buf;
    unsigned cap, rd, count, reserve, start_reserve;
    int waiting;
    unsigned long long in, out, dry, dropped;
    long long last_in;
};

/* music; navigation (101); Siri and calls (the rest of 100). A queue each: directions that came while Siri or a call spoke
 * were put behind it in one queue, late and with holes */
enum { Q_MEDIA, Q_PROMPT, Q_VOICE, Q_N };
static struct queue g_q[Q_N];
static pthread_mutex_t g_m = PTHREAD_MUTEX_INITIALIZER;

static void q_init(struct queue* q, const char* name, unsigned cap, unsigned reserve)
{
    q->name = name;
    q->buf = (short*)calloc(cap * 2, sizeof(short));
    q->cap = q->buf ? cap : 0;
    q->reserve = reserve;
    q->start_reserve = 0;
    q->waiting = 1;
}

static void q_push(struct queue* q, int l, int r)
{
    if (!q->cap)
        return;
    if (q->count == q->cap) {   /* full: the oldest goes */
        q->rd = (q->rd + 1) % q->cap;
        --q->count;
        ++q->dropped;
    }
    {
        const unsigned w = (q->rd + q->count) % q->cap;
        q->buf[2 * w] = (short)l;
        q->buf[2 * w + 1] = (short)r;
    }
    ++q->count;
    ++q->in;
}

static int q_take(struct queue* q, int* l, int* r)
{
    if (q->waiting) {
        if (q->count < (q->start_reserve ? q->start_reserve : q->reserve))
            return 0;
        q->waiting = 0;
        q->start_reserve = 0;
    }
    if (!q->count) {
        q->waiting = 1;
        ++q->dry;
        return 0;
    }
    *l = q->buf[2 * q->rd];
    *r = q->buf[2 * q->rd + 1];
    q->rd = (q->rd + 1) % q->cap;
    --q->count;
    ++q->out;
    return 1;
}

static int q_take_prompts(int* l, int* r)   /* the navigation's and Siri's or the call's, added (*l, *r: 0 before) */
{
    int vl = 0, vr = 0;
    const int p = q_take(&g_q[Q_PROMPT], l, r), v = q_take(&g_q[Q_VOICE], &vl, &vr);
    *l += vl;
    *r += vr;
    return p || v;
}

/* ---- streams ---- */

#define CONCEAL_N 1024   /* frames of one AAC packet */
#define BLEND_N 256

struct stream {
    int on, type, queue, rate, channels, codec;
    struct decoder* dec;
    char audio_type[32];
    unsigned long long format, connection;
    unsigned char key[32];
    int data, control;
    unsigned short data_port, control_port;
    pthread_t thread;
    volatile int closing;
    /* resampling */
    int prev_l, prev_r;
    unsigned pos, quiet_gen;
    struct hqrs hq;   /* another rate than 48 kHz: the filter converter, see hq_resample.h */
    /* timestamps: the jumps mark a new track (and are logged) */
    unsigned last_ts, last_seq;
    int last_delta, have_last, jumps_logged;
    /* lost packets (wireless media): asked for at the iPhone's control port, else covered (conceal) */
    volatile unsigned short peer_control;
    unsigned asked, came, missing;
    short hist[2 * CONCEAL_N];   /* the last packet's sound, stereo */
    int hist_have, blend;        /* blend: frames still to go over from the covering sound into the next packet */
    int cover_l, cover_r;
    /* feedback */
    int started;
    unsigned first_sample;
    long long origin_ms;
    unsigned long long packets, bad;
    FILE* wav;
    unsigned wav_bytes;
};

static struct stream g_s[3];   /* types 100, 101, 102 */
volatile int audio_playing;

/* After a pause key the queued music would play on (0.2-0.4 s, plus the car's output), and the iPhone still sends a
 * little after it paused (car 2026-11-24: a short burst after the pause). So: the queue is dropped and arriving media
 * ignored until the iPhone plays again (NowPlaying after it reported the pause, or a play key); if it does not report
 * the pause within 1.5 s (the key did not pause), media is taken again (the iPhone also sends FLUSH on a pause).
 * After next / previous: no request comes and nothing in the stream marks the new track (car 2026-11-24: timestamps
 * and sequence numbers run on, no marker bit, nothing on the control port); NowPlaying reports it after 0.6 s while the
 * old one still arrives. Ignoring what arrives for a time cut the new one's start, with 2.5 s and still with 1 s (MINI
 * F54, 2026-12); in the same car the skips were fine whenever nothing was dropped. So all of it is played, as after a skip
 * on the iPhone: the old track runs on for a moment, the new one starts with its first sound. For tuning in a car: with the
 * milliseconds in CP_RAM skip-ms (100-3000, read at each key) the queue is dropped and arriving media ignored that long; a
 * timestamp jump, if one comes, ends it earlier. The quiet places in
 * the first 3 s after the key are logged: the new track may start after one. Ignored packets are counted in the log;
 * timestamp jumps, marker bits and control port packets are logged too. All of this only wireless (--wireless):
 * over the cable the media is LPCM sent as it plays, and pause / next / previous behave as before. */
#define SKIP_FILE CP_RAM "skip-ms"
enum { QUIET_PAUSE = 1, QUIET_SKIP, QUIET_LEFT };   /* LEFT: the driver chose another source in iDrive */
static struct {
    int on, saw_paused;
    long long since;
    unsigned ignored, skip_ms, gen;
} g_quiet;
static struct {
    int left;             /* frames of the stream still to look at after a skip, 0: none */
    unsigned at, run;     /* frames since the skip; quiet ones in a row */
} g_look;
static long long g_media_loud = -100000;   /* when music that can be heard arrived last, also while it is ignored */
static long long g_skip_at = -100000;   /* the last next / previous key */

static void quiet_end(const char* why)   /* with g_m held */
{
    say("audio: %s, media taken (%u packets ignored in %lld ms)", why, g_quiet.ignored, ms_now() - g_quiet.since);
    g_quiet.on = 0;
}

/* with g_m held: arriving media after a skip, places of 20 ms and more without sound (never the sound itself) */
static void look_for_start(const short* p, unsigned frames, unsigned channels, unsigned rate)
{
    unsigned i, c;
    for (i = 0; i < frames && g_look.left > 0; ++i, ++g_look.at, --g_look.left) {
        int quiet = 1;
        for (c = 0; c < channels; ++c)
            quiet = quiet && p[i * channels + c] <= 16 && p[i * channels + c] >= -16;
        if (quiet)
            ++g_look.run;
        else {
            if (g_look.run >= rate / 50)
                say("audio: after the skip: sound again at %u ms, %u ms quiet before it",
                    (unsigned)(1000ull * g_look.at / rate), 1000 * g_look.run / rate);
            g_look.run = 0;
        }
    }
}

static void quiet_start(int kind, const char* why)
{
    unsigned n;
    pthread_mutex_lock(&g_m);
    n = g_q[Q_MEDIA].count;
    g_q[Q_MEDIA].rd = g_q[Q_MEDIA].count = 0;
    g_q[Q_MEDIA].waiting = 1;
    g_quiet.on = kind;
    g_quiet.saw_paused = !audio_playing;   /* without reports (-1): not known */
    g_quiet.since = ms_now();
    g_quiet.ignored = 0;
    ++g_quiet.gen;
    pthread_mutex_unlock(&g_m);
    say("audio: %s: %u queued media frames dropped", why, n);
}

/* wireless only: over the cable the media is LPCM on stream 100, sent as it plays, and the keys were fine as they were */
void audio_media_pause(void)
{
    if (!g_opt.wireless)
        return;
    quiet_start(QUIET_PAUSE, "pause");
}

void audio_media_skip(void)
{
    char b[16];
    if (!g_opt.wireless)
        return;
    int ms = 0;
    const int n = file_read(SKIP_FILE, b, sizeof(b) - 1);
    if (n > 0) {
        b[n] = 0;
        ms = atoi(b);
    }
    g_quiet.skip_ms = ms >= 100 && ms <= 3000 ? (unsigned)ms : 0;
    if (g_quiet.skip_ms)
        quiet_start(QUIET_SKIP, "next / previous");
    pthread_mutex_lock(&g_m);
    if (g_quiet.skip_ms)   /* the same 500 ms one-shot startup preroll as fresh SETUP: no stutter in the gap after the skip */
        g_q[Q_MEDIA].start_reserve = RATE / 2;
    else if (g_quiet.on)
        quiet_end("next / previous");
    g_look.left = 3 * 44100;
    g_look.at = g_look.run = 0;
    g_skip_at = ms_now();
    pthread_mutex_unlock(&g_m);
}

void audio_media_resume(void)
{
    pthread_mutex_lock(&g_m);
    if (g_quiet.on)
        quiet_end("play key");
    pthread_mutex_unlock(&g_m);
}

/* Wireless, the iAP2 link ends a few seconds after CarPlay came up. Its last word was kept for the whole session: a play key
 * was then taken for a pause, and up to 1.5 s of the music ignored. So from here on what arrives decides (audio_media_on) */
void audio_reports_over(void)
{
    audio_media_resume();
    audio_playing = -1;
}

int audio_media_on(void)
{
    int on;
    pthread_mutex_lock(&g_m);
    on = audio_playing >= 0 ? audio_playing : !g_quiet.on && ms_now() - g_media_loud < 500;
    pthread_mutex_unlock(&g_m);
    return on;
}

void audio_main_audio_active(void)
{
    pthread_mutex_lock(&g_m);
    if ((g_quiet.on == QUIET_PAUSE || g_quiet.on == QUIET_LEFT) && g_quiet.saw_paused)
        quiet_end("MainAudio active");
    pthread_mutex_unlock(&g_m);
}

void audio_set_playing(int playing)
{
    pthread_mutex_lock(&g_m);
    {
        const int was = audio_playing;
        audio_playing = playing;
        const int paused = g_quiet.on == QUIET_PAUSE || g_quiet.on == QUIET_LEFT;
        if (paused && !playing)
            g_quiet.saw_paused = 1;
        else if (paused && playing && g_quiet.saw_paused)
            quiet_end("playing again");
        else if (g_opt.wireless && !g_quiet.on && was > 0 && !playing && ms_now() - g_skip_at >= 1000) {   /* a track change is no pause */
            /* Paused via CarPlay screen / iPhone: flush buffered audio at once and ignore the ~7 s of trailing
             * packets the iPhone sends before TEARDOWN so pause is responsive and the queue does not balloon. */
            const unsigned n = g_q[Q_MEDIA].count;
            g_q[Q_MEDIA].rd = g_q[Q_MEDIA].count = 0;
            g_q[Q_MEDIA].waiting = 1;
            g_quiet.on = QUIET_PAUSE;
            g_quiet.saw_paused = 1;
            g_quiet.since = ms_now();
            g_quiet.ignored = 0;
            ++g_quiet.gen;
            say("audio: paused on iPhone / screen: %u queued media frames dropped", n);
        }
    }
    pthread_mutex_unlock(&g_m);
}

/* with g_m held: whether arriving media is ignored now */
static int media_quiet(void)
{
    if (g_quiet.on == QUIET_PAUSE && !g_quiet.saw_paused && ms_now() - g_quiet.since > 1500)
        quiet_end("no pause reported");
    else if (g_quiet.on == QUIET_PAUSE && ms_now() - g_quiet.since > 10000)   /* the iPhone's reports may have ended */
        quiet_end("it goes on arriving 10 s after the pause");
    else if (g_quiet.on == QUIET_SKIP && ms_now() - g_quiet.since >= (long long)g_quiet.skip_ms)
        quiet_end("the iPhone's audio lead passed");
    if (g_quiet.on)
        ++g_quiet.ignored;
    return g_quiet.on;
}

static void wav_header(FILE* f, int rate, int channels, unsigned bytes)
{
    unsigned char h[44];
    memcpy(h, "RIFF", 4);
    put32le(h + 4, 36 + bytes);
    memcpy(h + 8, "WAVEfmt ", 8);
    put32le(h + 16, 16);
    put16le(h + 20, 1);
    put16le(h + 22, (unsigned)channels);
    put32le(h + 24, (unsigned)rate);
    put32le(h + 28, (unsigned)(rate * channels * 2));
    put16le(h + 32, (unsigned)channels * 2);
    put16le(h + 34, 16);
    memcpy(h + 36, "data", 4);
    put32le(h + 40, bytes);
    fseek(f, 0, SEEK_SET);
    fwrite(h, 1, 44, f);
    fseek(f, 0, SEEK_END);
}

static void hq_emit(void* q, int l, int r)
{
    q_push((struct queue*)q, l, r);
}

/* one frame at the stream's rate in: 48 kHz frames out. The iPhone's music mostly comes at 44.1 kHz: through the filter
 * converter (valinet/nbt-aacp abdcbd69), flat to 20 kHz; the straight line between two samples of before (it cost the
 * highs: -2.9 dB at 15 kHz) only if the filter's table could not be made or the file audio-linear is there. */
static void resample(struct stream* s, struct queue* q, int l, int r)
{
    if (s->rate == RATE) {
        q_push(q, l, r);
        return;
    }
    if (!hqrs_init(&s->hq, (unsigned)s->rate, RATE)) {
        hqrs_push(&s->hq, l, r, hq_emit, q);
        return;
    }
    while (s->pos < RATE) {
        const int ol = s->prev_l + (int)((long long)(l - s->prev_l) * s->pos / RATE);
        const int orr = s->prev_r + (int)((long long)(r - s->prev_r) * s->pos / RATE);
        q_push(q, ol, orr);
        s->pos += (unsigned)s->rate;
    }
    s->pos -= RATE;
    s->prev_l = l;
    s->prev_r = r;
}

/* Lost packets (wireless media, under g_m): their time is filled, so the sound after them does not come early (a skip) and
 * the queue does not run down packet by packet to a pause. With the sound just heard, backwards (no step at its start) and
 * fading, for one packet; silence for more */
static void conceal(struct stream* s, unsigned lost)
{
    unsigned k, i;
    if (!s->hist_have || lost > 8)
        return;
    for (k = 0; k < lost; ++k)
        for (i = 0; i < CONCEAL_N; ++i) {
            const int g = k ? 0 : (int)(CONCEAL_N - i);
            const short* f = s->hist + 2 * (CONCEAL_N - 1 - i);
            s->cover_l = f[0] * g / CONCEAL_N;
            s->cover_r = f[1] * g / CONCEAL_N;
            resample(s, &g_q[s->queue], s->cover_l, s->cover_r);
        }
    s->blend = BLEND_N;
}

/* AirPlay's request for lost packets: type 85 to the iPhone's control port, the first one's sequence number and how many;
 * each comes back to our control port as type 86, 4 bytes before the packet as it was */
static void ask_again(struct stream* s, const struct net_addr* iphone, unsigned first, unsigned count)
{
    unsigned char b[8] = {0x80, 0xd5, 0, 1, 0, 0, 0, 0};
    struct net_addr to = *iphone;
    if (!s->peer_control || !iphone->port)
        return;
    to.port = s->peer_control;
    b[4] = (unsigned char)(first >> 8);
    b[5] = (unsigned char)first;
    b[6] = (unsigned char)(count >> 8);
    b[7] = (unsigned char)count;
    net_sendto(s->control, b, sizeof(b), &to);
    if (!s->asked)
        say("audio %d: a packet is missing: asked for again (port %u)", s->type, to.port);
    s->asked += count;
}

static void raise_priority_to(int prio)
{
    struct sched_param p;
    int policy;
    pthread_getschedparam(pthread_self(), &policy, &p);
    p.sched_priority = prio;
    pthread_setschedparam(pthread_self(), SCHED_RR, &p);
}

/* Wireless stream 102 (buffered AAC-LC over Wi-Fi) frequently delivers UDP RTP packets out of order by 1..12 packets
 * (car 2026-12-08, carplay-2.log: seq 59952 -> 59941 arriving 6..76 ms late). Without a sequence reorder buffer,
 * late packets were fed backwards into FAAD2 and played scrambled. Hold missing gaps up to 200 ms before advancing
 * (or flush early if the decoded queue runs low) so packets are decoded in exact sequence order. */
#define REORDER_N 64
#define REORDER_MAX_PKT 2048
#define REORDER_WAIT_MS 200

struct reorder_slot {
    int have;
    unsigned short seq;
    unsigned ts;
    int marker;
    unsigned len;
    long long rx_ms;
    unsigned char data[REORDER_MAX_PKT];
};

static int seq_diff(unsigned a, unsigned b)
{
    return (int)(int16_t)((a - b) & 0xffffu);
}

static volatile long long g_loud_ms;   /* when something that can be heard came last */

static int is_loud(const short* p, unsigned n)
{
    unsigned i;
    for (i = 0; i < n; ++i)
        if (p[i] > 16 || p[i] < -16)
            return 1;
    return 0;
}

static void process_audio_packet(struct stream* s, short* dec, unsigned char* pcm, unsigned m, unsigned ts,
                                 unsigned seq, int marker, unsigned payload_type)
{
    unsigned i, frames, lost = 0;
    int loud;
    if (!g_opt.wireless) {
        if (s->have_last)
            s->missing += (seq - s->last_seq - 1) & 0xffffu;
        s->last_seq = seq;
        s->have_last = 1;
    } else {
        if (s->have_last) {
            const unsigned step = (seq - s->last_seq) & 0xffffu;
            const int d = (int)(ts - s->last_ts);
            if (step > 1 && step < 100 && s->last_delta && d == s->last_delta * (int)step) {
                lost = step - 1;
                s->missing += lost;
                if (s->jumps_logged++ < 200)
                    say("audio %d: %u packet(s) lost", s->type, step - 1);
            } else if ((s->last_delta && d != s->last_delta * (int)step) || marker) {
                if (s->jumps_logged++ < 200)
                    say("audio %d: timestamp %u -> %u (%+d, usual %+d), sequence %u -> %u%s", s->type, s->last_ts, ts,
                        d, s->last_delta, s->last_seq, seq, marker ? ", marker" : "");
                if (s->queue == Q_MEDIA && s->last_delta && d != s->last_delta * (int)step && step < 32768u) {
                    pthread_mutex_lock(&g_m);
                    if (g_quiet.on == QUIET_SKIP)
                        quiet_end("timestamp jump (the new track)");
                    pthread_mutex_unlock(&g_m);
                }
            } else if (!s->last_delta && step == 1 && d > 0)
                s->last_delta = d;
        }
        s->last_ts = ts;
        s->last_seq = seq;
        s->have_last = 1;
    }
    if (!s->started) {
        s->started = 1;
        s->first_sample = ts;
        s->origin_ms = ms_now();
        say("audio %d (%s): first packet, %s %u Hz %u channel(s), %u bytes, RTP payload type %u", s->type,
            s->audio_type, codec_name(s->codec), s->rate, s->channels, m, payload_type);
    }
    if (s->dec) {   /* AAC-LC / Opus: s->rate and s->channels become the decoder's output */
        const int k = decoder_run(s->dec, pcm, m, dec, 5760);
        if (k <= 0) {
            if (k < 0 && !s->bad++)
                say("audio %d: %s packet not decoded", s->type, codec_name(s->codec));
            return;
        }
        s->rate = decoder_rate(s->dec);
        s->channels = decoder_channels(s->dec);
        frames = (unsigned)k;
        m = frames * 2u * (unsigned)s->channels;
    } else {
        for (i = 0; i + 1 < m; i += 2) {   /* big-endian samples */
            const unsigned char t = pcm[i];
            pcm[i] = pcm[i + 1];
            pcm[i + 1] = t;
        }
        frames = m / (2u * (unsigned)s->channels);
    }
    if (s->wav) {
        fwrite(s->dec ? (const void*)dec : (const void*)pcm, 1, m & ~1u, s->wav);
        s->wav_bytes += m & ~1u;
    }
    loud = is_loud(s->dec ? dec : (const short*)pcm, frames * (unsigned)s->channels);
    if (s->rate != RATE)
        (void)hqrs_table((unsigned)s->rate, (unsigned)RATE);   /* made here if new, not under g_m */
    pthread_mutex_lock(&g_m);
    if (s->queue == Q_MEDIA) {
        if (g_look.left > 0 && s->rate > 0)
            look_for_start(s->dec ? dec : (const short*)pcm, frames, (unsigned)s->channels, (unsigned)s->rate);
        if (s->quiet_gen != g_quiet.gen) {
            s->quiet_gen = g_quiet.gen;
            s->pos = 0;
            s->prev_l = 0;
            s->prev_r = 0;
            if (s->hq.t)
                hqrs_reset(&s->hq);
        }
        if (loud) {
            const long long now = ms_now(), before = g_media_loud > g_quiet.since ? g_media_loud : g_quiet.since;
            /* no reports: that it stopped for a second was the pause, this is the iPhone playing again (its screen was touched).
             * Not in the first 3 s: that is what the Wi-Fi brings late */
            if (g_quiet.on == QUIET_LEFT && audio_playing < 0 && now - before > 1000 && now - g_quiet.since > 3000)
                quiet_end("music again");
            g_media_loud = now;
        }
        if (media_quiet())
            frames = 0;   /* sent around and after the pause */
        if (lost && frames && s->last_delta == CONCEAL_N)
            conceal(s, lost);
        if (!frames)
            s->hist_have = s->blend = 0;
    }
    for (i = 0; i < frames; ++i) {
        const short* f = s->dec ? dec + i * s->channels : (const short*)(pcm + i * 2 * s->channels);
        int l = f[0], r = s->channels > 1 ? f[1] : f[0];
        if (s->blend) {
            l += (s->cover_l - l) * s->blend / BLEND_N;
            r += (s->cover_r - r) * s->blend / BLEND_N;
            --s->blend;
        }
        if (g_opt.wireless && frames == CONCEAL_N) {
            s->hist[2 * i] = (short)l;
            s->hist[2 * i + 1] = (short)r;
        }
        resample(s, &g_q[s->queue], l, r);
    }
    if (frames)
        s->hist_have = g_opt.wireless && frames == CONCEAL_N;
    g_q[s->queue].last_in = ms_now();
    if (frames && loud)
        g_loud_ms = ms_now();
    pthread_mutex_unlock(&g_m);
}

static long long ro_earliest(const struct reorder_slot* ro)
{
    int i;
    long long best = 0;
    for (i = 0; i < REORDER_N; ++i)
        if (ro[i].have && (!best || ro[i].rx_ms < best))
            best = ro[i].rx_ms;
    return best;
}

static void* stream_thread(void* arg)
{
    struct stream* s = (struct stream*)arg;
    unsigned char p[4096], pcm[4096], nonce[12];
    static short decoded[3][5760 * 2];   /* per stream type: up to 120 ms at 48 kHz, stereo */
    short* dec = decoded[s->type - 100];
    struct net_addr from, iphone;
    long long last_log = ms_now(), asked_at = 0;
    unsigned asked_seq = 0, asked_n = 0, asked_times = 0;   /* the latest request: the first packet, how many */
    struct reorder_slot* ro = 0;
    int ro_have = 0;
    unsigned ro_next = 0, ro_count = 0, ro_reordered = 0, ro_late = 0, last_pt = 0;
    long long ro_gap_since = 0;
    if (g_opt.wireless && s->queue == Q_MEDIA)
        ro = (struct reorder_slot*)calloc(REORDER_N, sizeof(*ro));
    memset(&iphone, 0, sizeof(iphone));
    raise_priority_to(18);   /* above normal apps / video bursts, below the 21 SCHED_RR A2I writers */
    while (!s->closing && !g_stop) {
        /* a TEARDOWN waits for this receive (audio_stream_close), its answer and the iPhone's next SETUP too: at 500 ms
         * the music after a call came that much later (car 2026-12-17) */
        int n = net_recvfrom(s->data, p, sizeof(p), ro && ro_count ? 5 : 50, &from), again = 0;
        const long long now = ms_now();
        if (n > 0)
            iphone = from;
        else if (n == -2 && ro && ro_count && asked_times) {   /* a packet asked for, at the control port */
            /* only one that is still waited for: the answer for a packet that came by itself stays unread until the next
             * request, and was then taken for a new start of the stream (car 2026-12-17: a jerk, sound from 17 s before) */
            int k, got;
            for (k = 0; k < 32 && !again && (got = net_recvfrom(s->control, p, sizeof(p), 2, &from)) >= 0; ++k)
                if (got > 4 + 12 && (p[1] & 0x7f) == 86) {
                    const int d = seq_diff(get16(p + 4 + 2), ro_next);
                    if (d >= 0 && d < REORDER_N) {
                        n = got - 4;
                        memmove(p, p + 4, (size_t)n);
                        again = 1;
                    }
                }
        }
        if (n >= 12 + 16 + 8) {
            unsigned m = (unsigned)n - 12 - 8;
            memset(nonce, 0, 4);
            memcpy(nonce + 4, p + n - 8, 8);
            if (aead_open(s->key, nonce, p + 4, 8, p + 12, m, pcm)) {
                if (!s->bad++)
                    say("audio %d: packet not authentic (or another stream's, all on one port)", s->type);
            } else {
                const unsigned ts = get32(p + 4), seq = get16(p + 2);
                const int marker = p[1] & 0x80;
                const unsigned pt = p[1] & 0x7fu;
                m -= 16;
                cp_heard();
                if (!s->packets++)
                    net_udp_claim(s->data, &from);
                last_pt = pt;
                if (!ro || m > REORDER_MAX_PKT) {
                    process_audio_packet(s, dec, pcm, m, ts, seq, marker, pt);
                } else {
                    int diff;
                    if (!ro_have) {
                        ro_next = seq;
                        ro_have = 1;
                    }
                    diff = seq_diff(seq, ro_next);
                    if (diff < -500 || diff > 500) {   /* stream sequence reset: drain buffered slots then re-sync */
                        unsigned k;
                        for (k = 0; k < REORDER_N && ro_count; ++k) {
                            struct reorder_slot* sl = &ro[(ro_next + k) & (REORDER_N - 1)];
                            if (sl->have) {
                                process_audio_packet(s, dec, sl->data, sl->len, sl->ts, sl->seq, sl->marker, last_pt);
                                sl->have = 0;
                                --ro_count;
                            }
                        }
                        ro_next = seq;
                        ro_gap_since = 0;
                        diff = 0;
                    }
                    if (diff < 0) {
                        ++ro_late;   /* late duplicate / already played: never feed backwards into FAAD2 */
                    } else {
                        struct reorder_slot* sl;
                        if (diff >= REORDER_N) {
                            const unsigned target = (seq - (REORDER_N - 1)) & 0xffffu;
                            while (seq_diff(ro_next, target) < 0) {
                                struct reorder_slot* old = &ro[ro_next & (REORDER_N - 1)];
                                if (old->have) {
                                    process_audio_packet(s, dec, old->data, old->len, old->ts, old->seq, old->marker,
                                                         last_pt);
                                    old->have = 0;
                                    --ro_count;
                                }
                                ro_next = (ro_next + 1) & 0xffffu;
                            }
                            ro_gap_since = ro_count ? ro_earliest(ro) : 0;
                        }
                        sl = &ro[seq & (REORDER_N - 1)];
                        if (!sl->have) {
                            s->came += (unsigned)again;
                            sl->have = 1;
                            sl->seq = (unsigned short)seq;
                            sl->ts = ts;
                            sl->marker = marker;
                            sl->len = m;
                            sl->rx_ms = now;
                            memcpy(sl->data, pcm, m);
                            ++ro_count;
                            if (seq == ro_next && ro_count > 1)
                                ++ro_reordered;
                        }
                        if (ro_count && !ro[ro_next & (REORDER_N - 1)].have && !ro_gap_since)
                            ro_gap_since = now;
                    }
                }
            }
        } else if (n < 0 && n != -2) {
            break;
        }
        if (ro && ro_count) {
            while (ro[ro_next & (REORDER_N - 1)].have) {
                struct reorder_slot* sl = &ro[ro_next & (REORDER_N - 1)];
                process_audio_packet(s, dec, sl->data, sl->len, sl->ts, sl->seq, sl->marker, last_pt);
                sl->have = 0;
                --ro_count;
                ro_next = (ro_next + 1) & 0xffffu;
            }
            if (!ro_count) {
                ro_gap_since = 0;
            } else {
                unsigned q_cnt;
                int q_wait;
                pthread_mutex_lock(&g_m);
                q_cnt = g_q[Q_MEDIA].count;
                q_wait = g_q[Q_MEDIA].waiting;
                pthread_mutex_unlock(&g_m);
                if (!ro_gap_since)
                    ro_gap_since = ro_earliest(ro);
                if (asked_times && ((ro_next - asked_seq) & 0xffffu) >= asked_n)
                    asked_times = 0;   /* another gap */
                /* not at once: packets overtake each other by some ms; then again 50 ms later, three times at most */
                if (asked_times < 3 && now - (asked_times ? asked_at : ro_gap_since) >= (asked_times ? 50 : 10)) {
                    unsigned k = 1;
                    while (k < REORDER_N && !ro[(ro_next + k) & (REORDER_N - 1)].have)
                        ++k;
                    ask_again(s, &iphone, ro_next, k);
                    asked_seq = ro_next;
                    asked_n = k;
                    asked_at = now;
                    ++asked_times;
                }
                if (now - ro_gap_since >= REORDER_WAIT_MS ||
                    (!q_wait && q_cnt < (unsigned)RATE / 8 && now - ro_gap_since >= 40)) {
                    while (ro_count && !ro[ro_next & (REORDER_N - 1)].have)
                        ro_next = (ro_next + 1) & 0xffffu;
                    while (ro[ro_next & (REORDER_N - 1)].have) {
                        struct reorder_slot* sl = &ro[ro_next & (REORDER_N - 1)];
                        process_audio_packet(s, dec, sl->data, sl->len, sl->ts, sl->seq, sl->marker, last_pt);
                        sl->have = 0;
                        --ro_count;
                        ro_next = (ro_next + 1) & 0xffffu;
                    }
                    ro_gap_since = ro_count ? ro_earliest(ro) : 0;
                }
            }
        }
        if (now - last_log > 30000) {
            last_log = now;
            if (ro)
                say("audio %d: %llu packets, %llu not authentic, %u reordered, %u late, %u asked for again, %u of them came, "
                    "%u lost", s->type, s->packets, s->bad, ro_reordered, ro_late, s->asked, s->came, s->missing);
            else
                say("audio %d: %llu packets, %llu not authentic, %u lost", s->type, s->packets, s->bad, s->missing);
        }
    }
    free(ro);
    return 0;
}

/* audio_stream_open / audio_stream_close: one at a time (an old session and the next, and the exit). Before g_m; the
 * streams' own threads never take it, as they are waited for with it held */
static pthread_mutex_t g_op = PTHREAD_MUTEX_INITIALIZER;

static void close_locked(int type)
{
    int i;
    for (i = 0; i < 3; ++i) {
        struct stream* s = &g_s[i];
        if (!s->on || (type >= 0 && s->type != type))
            continue;
        s->closing = 1;
        pthread_join(s->thread, 0);
        net_close(s->data);
        net_close(s->control);
        if (s->wav) {
            wav_header(s->wav, s->rate, s->channels, s->wav_bytes);
            fclose(s->wav);
        }
        decoder_close(s->dec);
        s->dec = 0;
        say("audio %d (%s): closed after %llu packets", s->type, s->audio_type, s->packets);
        pthread_mutex_lock(&g_m);
        if (g_q[s->queue].count)
            g_q[s->queue].waiting = 0;   /* the rest plays even if shorter than the reserve */
        pthread_mutex_unlock(&g_m);
        s->on = 0;
    }
}

static int open_locked(int type, const char* audio_type, unsigned long long format, unsigned long long connection,
                       const unsigned char key[32], unsigned short* data_port, unsigned short* control_port)
{
    struct stream* s;
    if (type < 100 || type > 102)
        return -1;
    close_locked(type);
    s = &g_s[type - 100];
    memset(s, 0, sizeof(*s));
    s->type = type;
    snprintf(s->audio_type, sizeof(s->audio_type), "%s", audio_type);
    s->format = format;
    s->connection = connection;
    if (audio_format(format, &s->codec, &s->rate, &s->channels) || (s->codec != CODEC_LPCM && !g_opt.wireless)) {
        say("audio %d (%s): format 0x%llx not taken", type, audio_type, format);
        return -1;
    }
    if (s->codec != CODEC_LPCM && !(s->dec = decoder_open(s->codec, s->rate, s->channels))) {
        say("audio %d (%s): no %s decoder for %d Hz %d channel(s)", type, audio_type, codec_name(s->codec), s->rate,
            s->channels);
        return -1;
    }
    if (s->dec) {
        s->rate = decoder_rate(s->dec);
        s->channels = decoder_channels(s->dec);
    }
    /* the filter's table is made here, before the first packet and not under the queues' lock */
    if (s->rate != RATE && !hqrs_table((unsigned)s->rate, RATE))
        say("audio %d (%s): %d Hz to 48 kHz by a straight line (%s)", type, audio_type, s->rate,
            g_hqrs_off ? "audio-linear" : "no filter table");
    s->queue = (type == 100 || type == 102) && !strcmp(audio_type, "media") ? Q_MEDIA : type == 101 ? Q_PROMPT : Q_VOICE;
    memcpy(s->key, key, 32);
    s->data = net_udp_in(0, &s->data_port);
    s->control = net_udp_in(1, &s->control_port);
    if (s->data < 0 || s->control < 0) {
        net_close(s->data);
        net_close(s->control);
        decoder_close(s->dec);
        s->dec = 0;
        return -1;
    }
    if (g_opt.audio_dump) {
        char path[300];
        snprintf(path, sizeof(path), "%s/carplay-%d-%s-%lld.wav", g_opt.audio_dump, type, audio_type, ms_now());
        s->wav = fopen(path, "wb");
        if (s->wav)
            wav_header(s->wav, s->rate, s->channels, 0);
    }
    if (g_opt.wireless && s->queue == Q_MEDIA) {   /* the iPhone often pauses 300 - 500 ms after this SETUP: that much first */
        pthread_mutex_lock(&g_m);
        if (g_quiet.on)
            quiet_end("new media stream");
        g_q[Q_MEDIA].rd = g_q[Q_MEDIA].count = 0;
        g_q[Q_MEDIA].waiting = 1;
        g_q[Q_MEDIA].start_reserve = RATE / 2;
        ++g_quiet.gen;
        pthread_mutex_unlock(&g_m);
    }
    if (pthread_create(&s->thread, 0, stream_thread, s)) {
        net_close(s->data);
        net_close(s->control);
        decoder_close(s->dec);
        s->dec = 0;
        return -1;
    }
    s->on = 1;
    *data_port = s->data_port;
    *control_port = s->control_port;
    say("audio %d (%s): %s %u Hz, %u channel(s) -> %s, ports %u / %u", type, audio_type, codec_name(s->codec), s->rate,
        s->channels, g_q[s->queue].name, s->data_port, s->control_port);
    return 0;
}

int audio_stream_open(int type, const char* audio_type, unsigned long long format, unsigned long long connection,
                      const unsigned char key[32], unsigned short* data_port, unsigned short* control_port)
{
    int r;
    pthread_mutex_lock(&g_op);
    r = open_locked(type, audio_type, format, connection, key, data_port, control_port);
    pthread_mutex_unlock(&g_op);
    return r;
}

void audio_stream_close(int type)
{
    pthread_mutex_lock(&g_op);
    close_locked(type);
    pthread_mutex_unlock(&g_op);
}

void audio_stream_control(int type, unsigned short port)
{
    if (type >= 100 && type <= 102 && g_s[type - 100].on)
        g_s[type - 100].peer_control = port;
}

int audio_call_on(void)
{
    return g_s[0].on && !strcmp(g_s[0].audio_type, "telephony");
}

void audio_feedback(struct bp* streams, unsigned long long ntp)
{
    int i;
    for (i = 0; i < 3; ++i) {
        const struct stream* s = &g_s[i];
        struct bp* e;
        if (!s->on)
            continue;
        e = bp_add(streams, bp_dict());
        bp_set(e, "type", bp_int(s->type));
        bp_set(e, "sampleRate", bp_int(s->rate));
        if (s->started) {
            const long long elapsed = ms_now() - s->origin_ms;
            bp_set(e, "streamConnectionID", bp_uint(s->connection));
            bp_set(e, "timestamp", bp_uint(ntp));
            bp_set(e, "timestampRawNs", bp_int(ms_now() * 1000000LL));
            bp_set(e, "sampleTime", bp_uint((s->first_sample + (unsigned long long)elapsed * (unsigned)s->rate / 1000) &
                                            0xffffffffULL));
        }
    }
}

/* ---- the outputs ---- */

struct out {
    const char* name;
    char endpoint[48];
    void* h;
    unsigned primed;
    long long last_write, package_ms;
    long long failing;     /* it has taken nothing since then, 0: it does */
    unsigned good, said;   /* buffers taken, and a failure logged, since it was opened */
};

static struct a2i g_a2i;
static struct out g_main = {"main", "", 0, 0, 0, 0, 0, 0, 0};
static pthread_t g_main_thread;
static int g_running;
static volatile int g_audio_stop;
static int g_ready;   /* b8 is built; under g_m */
static double g_duck = 1.0;
/* iDrive 4: the car turns this input down to 25 of 100 at most, which is still heard. So the music fades out over the car's
 * last FADE_LEVELS above its minimum, to silence at the minimum. Directions, Siri and calls stay as they are. Up to 1.8.3 these
 * were 16 levels: music at a low or middle volume was quieter than over Bluetooth. */
enum { FADE_LEVELS = 6 };
static volatile int g_above = FADE_LEVELS;   /* the car's level above its minimum; not known: no fade */
static double g_fade = 1.0;                  /* main thread */

void audio_level(int level, int min)
{
    const int n = level - min;
    g_above = n < 0 ? 0 : n > FADE_LEVELS ? FADE_LEVELS : n;
}

static double fade_target(void)
{
    const double n = g_above;
    return n * n / (FADE_LEVELS * FADE_LEVELS);
}

static volatile int g_far;   /* how loud a call's far end is right now (cp_mic.c) */

static int out_open(struct out* o)
{
    struct a2i_config c;
    int r;
    memset(&c, 0, sizeof(c));
    c.magic = 0x02000000;
    c.direction = 0;
    c.one = 1;
    c.buffers = 3;
    c.buffer_bytes = 4096;
    c.channels = 2;
    c.bytes_per_sample = 2;
    c.rate = RATE;
    c.endpoint = o->endpoint;
    c.interleaved = 1;
    c.cookie = 0x05555555;
    c.timeout_ms = 2000;
    o->h = 0;
    o->primed = 0;
    o->last_write = 0;
    o->failing = 0;
    o->good = o->said = 0;
    r = g_a2i.open(&o->h, &c);
    if (r || !o->h) {
        say("audio: %s output %s: open failed (%d %s)", o->name, o->endpoint, r, g_a2i.error ? g_a2i.error(r) : "");
        o->h = 0;
        return -1;
    }
    o->package_ms = 4096 / 4 * 1000 / RATE;
    say("audio: %s output %s open", o->name, o->endpoint);
    return 0;
}

static void out_close(struct out* o)
{
    if (o->h) {
        g_a2i.close(&o->h);
        o->h = 0;
        say("audio: %s output closed", o->name);
    }
}

static void clamp(int* v)
{
    if (*v > 32767)
        *v = 32767;
    else if (*v < -32768)
        *v = -32768;
}

static void mix_main(short* o, unsigned frames)
{
    unsigned i;
    const int call = audio_call_on();   /* the iPhone pauses its music for a call; what still comes is not heard */
    const double fade = fade_target();
    long long far_sum = 0;
    pthread_mutex_lock(&g_m);
    if (call && g_opt.link_port && g_q[Q_VOICE].count > RATE * 3 / 10) {   /* a call must not lag behind */
        const unsigned drop = g_q[Q_VOICE].count - RATE / 10;
        g_q[Q_VOICE].rd = (g_q[Q_VOICE].rd + drop) % g_q[Q_VOICE].cap;
        g_q[Q_VOICE].count -= drop;
        g_q[Q_VOICE].dropped += drop;
    }
    for (i = 0; i < frames; ++i) {
        int ml = 0, mr = 0, pl = 0, pr = 0, l, r;
        const int m = q_take(&g_q[Q_MEDIA], &ml, &mr) && !call;
        const int p = q_take_prompts(&pl, &pr);
        if (p && g_duck > 0.25)
            g_duck -= 1.0 / 2400;
        else if (!p && g_duck < 1.0)
            g_duck += 1.0 / 24000;
        if (g_fade < fade)   /* 50 ms from end to end: no clicks */
            g_fade = g_fade + 1.0 / 2400 < fade ? g_fade + 1.0 / 2400 : fade;
        else if (g_fade > fade)
            g_fade = g_fade - 1.0 / 2400 > fade ? g_fade - 1.0 / 2400 : fade;
        l = (m ? (int)(ml * g_duck * g_fade) : 0) + pl;
        r = (m ? (int)(mr * g_duck * g_fade) : 0) + pr;
        clamp(&l);
        clamp(&r);
        far_sum += pl < 0 ? -pl : pl;
        o[2 * i] = (short)l;
        o[2 * i + 1] = (short)r;
    }
    pthread_mutex_unlock(&g_m);
    g_far = call && frames ? (int)(far_sum / frames) : 0;
}

int audio_far_level(void)
{
    return g_far;
}

static void mix_link(short* o, unsigned frames)   /* iDrive 4: silence until the car has switched */
{
    if (g_ready)
        mix_main(o, frames);
    else {
        g_fade = fade_target();   /* it starts at the right loudness */
        memset(o, 0, frames * 4);
    }
}

static void out_failed(struct out* o, const char* what, int r)
{
    if (!o->failing)
        o->failing = ms_now();
    if (!o->said++)
        say("audio: %s output: %s failed (%d)", o->name, what, r);
}

/* one buffer: wait until the input wants it, fill, hand it over; 0 = nothing done */
static int pump(struct out* o, void (*fill)(short*, unsigned))
{
    void* b = 0;
    size_t size = 0;
    int r;
    if (o->primed >= 2) {
        const long long due = o->last_write + o->package_ms - 2, now = ms_now();
        if (due - now > 1) {
            sleep_ms((unsigned)(due - now));
            return 0;
        }
        if (g_a2i.notification(o->h) != 0) {
            sleep_ms(1);
            return 0;
        }
    }
    r = g_a2i.buffer(o->h, &b, &size);
    if (r || !b || !size) {
        if (r)
            out_failed(o, "buffer", r);
        sleep_ms(2);
        return 0;
    }
    fill((short*)b, (unsigned)(size / 4));
    r = g_a2i.write(o->h, b, size, 0);
    if (r) {
        out_failed(o, "write", r);
        sleep_ms(20);
        return 0;
    }
    ++o->primed;
    ++o->good;
    o->failing = 0;
    o->last_write = ms_now();
    return 1;
}

static void raise_priority(void)
{
    struct sched_param p;
    int policy;
    pthread_getschedparam(pthread_self(), &policy, &p);
    p.sched_priority = 21;   /* above the normal applications, as aa_media_out */
    pthread_setschedparam(pthread_self(), SCHED_RR, &p);
}

/* ---- iDrive 4 ----
 * CarPlay is no source of iDrive's. Its sound goes to the browser's input (input_stereo_3) over the browser's connection
 * b8, which nbt-aad has the car build (carplay_sound.hpp): the source that plays is muted for that time and comes back
 * after it. So the output is open, and b8 asked for, only while there is something to hear: a call or Siri from its first
 * moment to its last, anything else until 3 s after it went silent. Siri has no stream while it thinks (MINI F54, 2026-12: 10 s,
 * and the car's own source played in between): then the iPhone's speech state counts, for SIRI_MAX_MS at most, and SIRI_END_MS
 * more for the music that follows. What comes before the car has switched waits in the
 * queues. Answers (audio_link): the car switched / it is off / it refuses / the driver chose another source in iDrive.
 * The last one pauses the iPhone, and its music stays unheard until it is played again. Three refusals in a row: no more
 * CarPlay sound in this run; the session ends, and the iPhone's next one leaves sound and calls to the car's Bluetooth. */
#define SOUND_FLAG CP_RAM "sound"   /* a session with CarPlay sound: nbt-aad --id4-bt carplay (by cable: sound) keeps the car's phone link off */
enum { HEAR_MS = 3000, SIRI_MAX_MS = 20000, SIRI_END_MS = 1000, ANSWER_MS = 2500, REFUSED_MAX = 3, OUT_AGAIN_MAX = 3 };
static volatile int g_link_answer;   /* the latest answer, 0 = none new */
static volatile int g_link_anew;     /* nbt-aad came (back): it knows nothing of what was asked */
static int g_asked, g_refused;       /* main thread */
static long long g_asked_at, g_not_before;

void audio_link(int answer)
{
    if (answer == LINK_SOUND_ANEW)
        g_link_anew = 1;
    else
        g_link_answer = answer;
}

void audio_session(int on)
{
    if (on && g_opt.audio)
        flag_set(SOUND_FLAG, 0);
    else
        flag_clear(SOUND_FLAG);
}

static void sound_ready(int on)
{
    pthread_mutex_lock(&g_m);
    g_ready = on;
    pthread_mutex_unlock(&g_m);
}

static int siri_wanted(long long now)   /* main thread */
{
    static long long heard, thinks;      /* its stream / its stream or its speech state were there last */
    if (g_s[0].on && !strcmp(g_s[0].audio_type, "speechRecognition"))
        heard = thinks = now;
    else if (heard && airplay_in_speech() && now - heard < SIRI_MAX_MS)
        thinks = now;
    if (heard && now - thinks >= SIRI_END_MS)
        heard = 0;
    return heard != 0;
}

static int sound_wanted(long long now)
{
    const int siri = siri_wanted(now);
    return airplay_connected() && (audio_call_on() || siri ||
                                   (g_loud_ms && now - g_loud_ms < HEAR_MS));
}

static void sound_refused(const char* why, long long now)
{
    say("audio: %s (%d of %d)", why, ++g_refused, REFUSED_MAX);
    link_send(LINK_SOUND, "\0", 1);
    sound_ready(0);
    out_close(&g_main);
    g_asked = 0;
    g_not_before = now + 1000;
    if (g_refused >= REFUSED_MAX) {
        say("audio: no CarPlay sound in this car now: the next session leaves sound and calls to Bluetooth");
        if (!g_opt.wireless)
            flag_set(NO_SOUND_FILE, 0);   /* by cable the next session is a program of its own */
        g_opt.audio = 0;
        g_audio_stop = 1;
        audio_session(0);
        airplay_drop();
    }
}

/* Nothing to hear, the output closed, but the iPhone may go on sending silence: kept, it would be played before the sound that
 * comes next, and all that follows would stay as late (2 s by cable, 4 s wireless). heard: g_loud_ms when that was found */
static void silence_drop(long long heard)
{
    int i;
    pthread_mutex_lock(&g_m);
    if (g_loud_ms == heard)   /* else sound has come meanwhile: it stays */
        for (i = 0; i < Q_N; ++i) {
            g_q[i].rd = g_q[i].count = 0;
            g_q[i].waiting = 1;
        }
    pthread_mutex_unlock(&g_m);
}

/* An output that gives an error for a second while the car plays it: opened again, or all would be silent until the next pause.
 * Three times at most without 5 s of sound in between: then opening is no help */
static void out_again(long long now)
{
    static unsigned tries;
    if (g_main.good > 5000 / 21)
        tries = 0;
    if (!g_ready)
        g_main.failing = 0;
    if (!g_main.failing || now - g_main.failing <= 1000 || tries >= OUT_AGAIN_MAX)
        return;
    ++tries;
    out_close(&g_main);
    if (out_open(&g_main)) {   /* the car's sound service is away for a moment: no refusal, asked for anew a little later */
        link_send(LINK_SOUND, "\0", 1);
        sound_ready(0);
        g_asked = 0;
        g_not_before = now + 5000;
    }
}

static void link_pump(void)
{
    const long long heard = g_loud_ms, now = ms_now();
    const int want = sound_wanted(now), answer = g_link_answer;
    g_link_answer = 0;
    if (g_link_anew) {
        g_link_anew = 0;
        g_asked = 0;
        sound_ready(0);
    }
    if (answer == LINK_SOUND_LEFT && g_main.h) {
        say("audio: another source was chosen in iDrive: the iPhone's music pauses");
        quiet_start(QUIET_LEFT, "other source");
        input_media_pause();
        g_loud_ms = 0;
        return;
    }
    if (answer == LINK_SOUND_ON && g_asked && !g_ready) {
        say("audio: the car plays CarPlay's sound, %lld ms after it was asked", now - g_asked_at);
        g_refused = 0;
        sound_ready(1);
    } else if (answer == LINK_SOUND_FAILED && g_asked)
        sound_refused("the car refuses the connection", now);
    else if (answer == LINK_SOUND_OFF && g_asked) {   /* the car took it away */
        g_asked = 0;
        g_not_before = now + 1000;
        sound_ready(0);
    }
    if (g_audio_stop)
        return;
    if (!want) {
        if (g_main.h) {
            say("audio: nothing to hear: the car's own source plays again");
            link_send(LINK_SOUND, "\0", 1);
            sound_ready(0);
            g_asked = 0;
            out_close(&g_main);
        }
        silence_drop(heard);
        sleep_ms(10);
        return;
    }
    if (!g_asked && now >= g_not_before) {
        if (!g_main.h && out_open(&g_main)) {
            sound_refused("the output does not open", now);
            return;
        }
        if (link_send(LINK_SOUND, "\1", 1))
            g_not_before = now + 500;   /* nbt-aad is not there: asked again */
        else {
            g_asked = 1;
            g_asked_at = now;
        }
    } else if (g_asked && !g_ready && now - g_asked_at > ANSWER_MS)
        sound_refused("no answer about the connection", now);
    if (g_main.h) {
        pump(&g_main, mix_link);
        out_again(now);
    } else
        sleep_ms(10);
}

static void* main_thread(void* arg)
{
    long long next = ms_now() + 30000;
    (void)arg;
    raise_priority();
    while (!g_audio_stop) {
        if (g_opt.link_port)
            link_pump();
        else
            pump(&g_main, mix_main);
        if (ms_now() >= next) {
            int i;
            next = ms_now() + 30000;
            pthread_mutex_lock(&g_m);
            for (i = 0; i < Q_N; ++i)
                if (g_q[i].in)
                    say("audio: %s: in %llu out %llu queued %u dry %llu dropped %llu frames", g_q[i].name,
                        g_q[i].in, g_q[i].out, g_q[i].count, g_q[i].dry, g_q[i].dropped);
            pthread_mutex_unlock(&g_m);
        }
    }
    return 0;
}

int audio_start(void)
{
    if (g_running)
        return 0;
    g_hqrs_off = access(HQRS_OFF_FILE, F_OK) == 0;
    /* wireless: a quarter of a second against the gaps of Wi-Fi, and room for what the iPhone sends ahead */
    q_init(&g_q[Q_MEDIA], "media", RATE * (g_opt.wireless ? 4 : 2), g_opt.wireless ? RATE / 4 : RATE / 10);
    q_init(&g_q[Q_PROMPT], "prompts", RATE * 3, RATE / 20);
    q_init(&g_q[Q_VOICE], "voice", RATE * 3, RATE / 20);
    if (a2i_load(&g_a2i)) {
        say("audio: no liba2i_client.so: the streams are taken but not played");
        return -1;
    }
    if (!g_opt.media_out || !g_opt.media_out[0]) {
        say("audio: no media output");
        return -1;
    }
    snprintf(g_main.endpoint, sizeof(g_main.endpoint), "%s", g_opt.media_out);
    if (out_open(&g_main))
        return -1;
    if (g_opt.link_port)   /* it opens: that was the question; from here on only while there is something to hear */
        out_close(&g_main);
    g_audio_stop = 0;
    if (pthread_create(&g_main_thread, 0, main_thread, 0)) {
        out_close(&g_main);
        return -1;
    }
    g_running = 1;
    return 0;
}

void audio_stop(void)
{
    audio_stream_close(-1);
    audio_session(0);
    if (!g_running)
        return;
    g_audio_stop = 1;
    pthread_join(g_main_thread, 0);
    if (g_opt.link_port && g_main.h)
        link_send(LINK_SOUND, "\0", 1);
    out_close(&g_main);
    g_running = 0;
}
