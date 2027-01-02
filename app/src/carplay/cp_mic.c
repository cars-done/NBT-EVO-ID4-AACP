/* nbt_carplay: the car's microphone to the iPhone (Siri, calls).
 * SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Valentin Radu
 *
 * The iPhone gives its microphone port in the main audio stream's SETUP and takes RTP packets as the audio it sends:
 * 12-byte header (payload type 100), big-endian LPCM (by cable) or one 20 ms Opus packet (wireless), sealed with ChaCha20-Poly1305 (key "DataStream-Input-Encryption-
 * Key", AAD = header bytes 4..11, nonce = 4 zero bytes + a 64-bit little-endian counter, which follows the tag).
 * Captured as Android Auto's aa_mic does: A2I endpoint /output_multich_0, 22050 Hz, 4 channels (the plain NBT's
 * microphone bus); channels 0 and 1 averaged, resampled to the iPhone's rate, amplified (NBT_MIC_GAIN, default 4).
 * /fs/ram3/nbt-aa-mic exists while it runs (nbt_knob: the car's own source is muted meanwhile).
 * Calls: these are the bare microphones, they hear the car's speakers, and nothing in the car takes that out for us (BMW's
 * hands-free program does it for its own calls only). So the far end would hear itself. While it speaks the microphone is
 * turned down, unless the driver speaks over it (struct echo; NBT_MIC_ECHO=0: off).
 * NBT_CALL_MIC=/output_mono_MIC_Prepro (off by default, since 1.7): for calls, the microphone as the car itself has worked on
 * it. This unit's sound router names it (44100 Hz there); whether it is open to us, and has the echo taken out, only a car can tell, so the log
 * has its level. NBT_CALL_MIC_RATE, default 44100, one channel. Not to be opened, nothing from it for 2.5 s or silent for 5 s: the way
 * above, within the same call.
 */
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "cp.h"
#include "cp_a2i.h"
#include "cp_crypto.h"

#define MIC_FLAG CP_RAM "mic"

static pthread_t g_thread;
static int g_on;
static pthread_mutex_t g_op = PTHREAD_MUTEX_INITIALIZER;   /* mic_start / mic_stop: one at a time (an old session and the next) */
static volatile int g_closing;
static struct net_addr g_to;
static unsigned char g_key[32];
static int g_rate, g_channels, g_frames, g_codec, g_call;

/* How much of the far end the microphone hears (echo = microphone / far end) is learnt while the far end speaks: quickly
 * down, slowly up, so that the driver's own words count little. The microphone is down to a fortieth while the far end
 * speaks and for 350 ms after it (the way through the car's amplifier and the cabin), and fully open as soon as it is
 * much louder than the learnt echo. Peaks are compared, because the echo comes later than the word itself; the far end's
 * is kept for PEAK_MS before it fades, or an echo that comes late would look louder than it is. Up to 1.8.3 it was a twelfth,
 * 250 ms and nothing kept: an owner's calls had an echo (issue 60).
 * The price: while both speak, more of the driver's words are lost the longer it is held (measured with made-up speech); a longer
 * hold than this cost more than it held back.
 * Speaking is what stands out of the far end's steady noise (a street, another car): three times its quietest tenth of a
 * second in the last 5 to 10 s, or somebody who speaks for long without a pause would count as noise himself. Up to 1.7.1 that noise counted as speaking all the time: the driver's words were learnt as
 * its echo, and the microphone went down in the middle of them. */
struct echo {
    double ratio, gain, near, far;    /* near, far: the peaks */
    long long far_at;
    double smooth, low, low_before;   /* the far end over about a tenth of a second; its lowest in this window and the last */
    long long window_at, peak_at;     /* peak_at: when far was last that loud */
    unsigned buffers, down;           /* for the log */
};
#define ECHO_START {0.5, 1.0, 0, 0, 0, 0, 1e9, 1e9, 0, 0, 0, 0}

static double echo_noise(const struct echo* e)
{
    return e->low < e->low_before ? e->low : e->low_before;
}

static double echo_gain(struct echo* e, const short* sm, size_t count, unsigned ch, long long now)
{
    enum { FAR_ON = 150, HOLD_MS = 350, PEAK_MS = 350, NOISE_MS = 5000 };
    const int far = audio_far_level();
    long long sum = 0;
    double near, want = 1.0;
    size_t f;
    if (!count)
        return e->gain;
    for (f = 0; f < count; ++f, sm += ch) {
        const int v = ch > 1 ? (sm[0] + sm[1]) / 2 : sm[0];
        sum += v < 0 ? -v : v;
    }
    near = (double)sum / (double)count;
    if (!e->window_at) {
        e->window_at = now;
        e->smooth = far;
    }
    e->smooth += (far - e->smooth) * 0.1;
    if (now - e->window_at >= NOISE_MS) {
        e->window_at = now;
        e->low_before = e->low;
        e->low = e->smooth;
    } else if (e->smooth < e->low)
        e->low = e->smooth;
    e->near = near > e->near * 0.94 ? near : e->near * 0.94;
    if (far >= e->far) {
        e->far = far;
        e->peak_at = now;
    } else if (now - e->peak_at > PEAK_MS)
        e->far = far > e->far * 0.94 ? far : e->far * 0.94;
    if (far >= FAR_ON && far > echo_noise(e) * 3)
        e->far_at = now;
    if (e->far_at && now - e->far_at <= HOLD_MS) {
        const double r = e->near / e->far;
        if (r <= e->ratio * 2)
            want = 1.0 / 40;
        e->ratio += (r - e->ratio) * (r < e->ratio ? 0.014 : 0.004);
    }
    e->gain += (want - e->gain) * (want < e->gain ? 0.6 : 0.35);
    ++e->buffers;
    e->down += e->gain < 0.5;
    return e->gain;
}

/* Where an echo comes from, for the log: for each of the car's four channels how loud it is, and how late it follows the far end
 * best. The far end is noted before its sound goes to the car, so nothing comes at once: the car's own sound on a channel is 50 to 100 ms
 * late, near 100 % alike and not on the channel next to it; through the air it is later, less alike and on both microphones. Only
 * channels 0 and 1 go to the iPhone. Loudness is compared buffer by buffer, for delays of up to a second, and only while the far
 * end speaks or has just spoken: the driver's own words would hide the echo. */
enum { TRACE_CH = 4, TRACE_LAGS = 96, TRACE_LINES = 12, TRACE_AFTER_MS = 600 };
struct trace {
    float far[TRACE_LAGS];
    unsigned at, n, lines;
    double near1[TRACE_CH], near2[TRACE_CH], far1[TRACE_LAGS], far2[TRACE_LAGS], both[TRACE_CH][TRACE_LAGS];
};

static void trace_zero(struct trace* t)
{
    const unsigned at = t->at, lines = t->lines;
    float far[TRACE_LAGS];
    memcpy(far, t->far, sizeof(far));
    memset(t, 0, sizeof(*t));
    memcpy(t->far, far, sizeof(far));
    t->at = at;
    t->lines = lines;
}

static void trace_add(struct trace* t, int far, int spoken, const short* sm, size_t count, unsigned ch)
{
    const unsigned n = ch < TRACE_CH ? ch : TRACE_CH;
    unsigned c, l;
    size_t f;
    if (t->lines >= TRACE_LINES || !count)
        return;
    t->at = (t->at + 1) % TRACE_LAGS;
    t->far[t->at] = (float)far;
    if (!spoken)
        return;
    for (l = 0; l < TRACE_LAGS; ++l) {
        const double v = t->far[(t->at + TRACE_LAGS - l) % TRACE_LAGS];
        t->far1[l] += v;
        t->far2[l] += v * v;
    }
    for (c = 0; c < n; ++c) {
        double v = 0;
        for (f = 0; f < count; ++f)
            v += abs(sm[f * ch + c]);
        v /= (double)count;
        t->near1[c] += v;
        t->near2[c] += v * v;
        for (l = 0; l < TRACE_LAGS; ++l)
            t->both[c][l] += v * t->far[(t->at + TRACE_LAGS - l) % TRACE_LAGS];
    }
    ++t->n;
}

/* r * r with its sign: 1 = the channel does just what the far end did l buffers ago */
static double trace_fit(const struct trace* t, unsigned c, unsigned l)
{
    const double n = t->n, xy = n * t->both[c][l] - t->near1[c] * t->far1[l];
    const double xx = n * t->near2[c] - t->near1[c] * t->near1[c], yy = n * t->far2[l] - t->far1[l] * t->far1[l];
    return xx > 1 && yy > 1 && xy > 0 ? xy * xy / (xx * yy) : 0;
}

static void trace_say(struct trace* t, unsigned ch, double buffer_ms)
{
    char line[160] = "";
    unsigned c, l, at = 0;
    if (t->n && t->far1[0] / t->n >= 100 && t->lines < TRACE_LINES) {   /* the far end has spoken */
        for (c = 0; c < ch && c < TRACE_CH; ++c) {
            unsigned best = 0;
            for (l = 1; l < TRACE_LAGS; ++l)
                if (trace_fit(t, c, l) > trace_fit(t, c, best))
                    best = l;
            at += (unsigned)snprintf(line + at, sizeof(line) - at, "%s %u: %d, %d ms, %d %%", c ? ";" : "", c, (int)(t->near1[c] / t->n),
                                     (int)(best * buffer_ms + 0.5), (int)(trace_fit(t, c, best) * 100));
        }
        say("mic: the far end %d; channel: its level, how late, how much alike:%s", (int)(t->far1[0] / t->n), line);
        ++t->lines;
    }
    trace_zero(t);
}

static unsigned car_mic_rate(void)
{
    const int r = getenv("NBT_CALL_MIC_RATE") ? atoi(getenv("NBT_CALL_MIC_RATE")) : 44100;
    return r >= 8000 && r <= 48000 ? (unsigned)r : 44100;
}

static void* mic_thread(void* arg)
{
    struct a2i a;
    struct a2i_config c;
    void* h = 0;
    const char* const own_endpoint = getenv("NBT_MIC_ENDPOINT") ? getenv("NBT_MIC_ENDPOINT") : "/output_multich_0";
    const unsigned own_rate = getenv("NBT_MIC_RATE") ? (unsigned)atoi(getenv("NBT_MIC_RATE")) : 22050;
    const unsigned own_ch = getenv("NBT_MIC_CHANNELS") ? (unsigned)atoi(getenv("NBT_MIC_CHANNELS")) : 4;
    const char* const cars = g_call ? getenv("NBT_CALL_MIC") : 0;
    int car_mic = cars && cars[0] == '/';
    const char* endpoint = car_mic ? cars : own_endpoint;
    unsigned in_rate = car_mic ? car_mic_rate() : own_rate;
    unsigned in_ch = car_mic ? 1 : own_ch;
    const int gain = getenv("NBT_MIC_GAIN") ? atoi(getenv("NBT_MIC_GAIN")) : 4;
    const unsigned per_packet = g_frames > 0 && g_codec != CODEC_OPUS ? (unsigned)g_frames : (unsigned)g_rate / 50;   /* 20 ms */
    const int echo_on = g_call && !(getenv("NBT_MIC_ECHO") && !strcmp(getenv("NBT_MIC_ECHO"), "0"));
    struct encoder* enc = g_codec == CODEC_OPUS ? encoder_open(g_rate, g_channels) : 0;
    struct echo echo = ECHO_START;
    struct trace* trace = echo_on ? (struct trace*)calloc(1, sizeof(struct trace)) : 0;
    unsigned char opus[1500];
    short* pkt = (short*)malloc(per_packet * 2 * (unsigned)g_channels);
    unsigned char* wire = (unsigned char*)malloc(12 + per_packet * 2 * (unsigned)g_channels + sizeof(opus) + 16 + 8);
    unsigned n = 0, pos = 0, seq = 0, ts = 0;
    unsigned long long counter = 0, sent = 0;
    int prev = 0, s = -1, r, reopened = 0, came = 0;
    long long opened_at, car_at = ms_now(), heard = 0;
    unsigned long long level_sum = 0, level_n = 0;
    (void)arg;
    if (!pkt || !wire || own_ch < 1 || own_rate < 8000 || (g_codec == CODEC_OPUS && !enc) || a2i_load(&a)) {
        say("mic: no microphone (A2I library or memory)");
        goto out;
    }
    s = net_udp(0, 0);
    if (s < 0)
        goto out;
    memset(&c, 0, sizeof(c));
    c.magic = 0x02000000;
    c.direction = 1;
    c.one = 1;
    c.buffers = 8;
    c.buffer_bytes = 2048;
    c.channels = in_ch;
    c.bytes_per_sample = 2;
    c.rate = in_rate;
    c.endpoint = endpoint;
    c.interleaved = in_ch > 1;
    c.cookie = 0x0ABABABA;
    c.timeout_ms = 2000;
    r = a.open(&h, &c);
    if (!r && h && (r = a.start(h)) != 0)
        a.close(&h);
    if (r || !h) {
        say("mic: %s: open failed (%d): tried again", endpoint, r);
        h = 0;
    }
    flag_set(MIC_FLAG, 0);
    say("mic: %s %u Hz %u ch -> %s %d Hz %d ch, %u frames per packet, gain %d%s", endpoint, in_rate, in_ch,
        codec_name(g_codec), g_rate, g_channels, per_packet, gain, echo_on && !car_mic ? ", down while the far end speaks" : "");
    opened_at = ms_now();
    while (!g_closing && !g_stop) {
        void* buf = 0;
        size_t size = 0;
        const short* sm;
        size_t count, f;
        double level = gain;
        if (car_mic && ms_now() - (heard ? heard : car_at) > (heard ? 15000 : came ? 5000 : 2500)) {
            say("mic: %s: %s: the usual microphone instead", endpoint, came ? "silent" : "nothing came");
            if (h) {
                a.stop(h);
                a.close(&h);
            }
            car_mic = 0;
            c.endpoint = endpoint = own_endpoint;
            c.rate = in_rate = own_rate;
            c.channels = in_ch = own_ch;
            c.interleaved = in_ch > 1;
            h = 0;
            pos = 0;
            prev = came = reopened = 0;
            opened_at = 0;   /* opened at once, below */
        }
        /* after 20 times only every 5 s, but never given up: a call can be long */
        if (ms_now() - opened_at > (reopened >= 20 ? 5000 : came ? 1500 : 800)) {
            /* the car's phone program had the microphone when this opened it: nothing comes then (2026-12-16); or it took
             * it in the middle, and what is not opened again stays silent to the end of the call */
            if (h) {
                a.stop(h);
                a.close(&h);
            }
            h = 0;
            r = a.open(&h, &c);
            if (!r && h)
                r = a.start(h);
            ++reopened;
            opened_at = ms_now();
            if (reopened <= 20 || reopened % 12 == 0)
                say("mic: nothing came%s: opened again (%d), result %d", came ? " any more" : "", reopened, r);
            if (r || !h) {
                if (h)
                    a.close(&h);
                h = 0;
            }
        }
        if (!h) {
            sleep_ms(50);
            continue;
        }
        if (a.notification(h)) {
            sleep_ms(1);
            continue;
        }
        if (a.buffer(h, &buf, &size) || !buf || !size) {
            sleep_ms(2);
            continue;
        }
        opened_at = ms_now();
        came = 1;
        reopened = 0;
        sm = (const short*)buf;
        count = size / (2 * in_ch);
        if (car_mic) {
            for (f = 0; f < count; ++f)
                level_sum += (unsigned long long)abs(sm[f]);
            for (f = 0; f < count && !sm[f]; ++f)
                ;
            if (f < count)
                heard = ms_now();
            level_n += count;
            if (level_n >= 10ULL * in_rate) {
                say("mic: %s: level %u over 10 s, the far end %d", endpoint, (unsigned)(level_sum / level_n), audio_far_level());
                level_sum = level_n = 0;
            }
        } else if (echo_on) {
            const int far = audio_far_level();
            level = gain * echo_gain(&echo, sm, count, in_ch, ms_now());
            if (trace)
                trace_add(trace, far, echo.far_at && ms_now() - echo.far_at <= TRACE_AFTER_MS, sm, count, in_ch);
            if (count && echo.buffers >= 10 * in_rate / count) {
                say("mic: down %u %% of the last 10 s: the far end %d, its noise %d, echo %.2f", echo.down * 100 / echo.buffers,
                    audio_far_level(), (int)echo_noise(&echo), echo.ratio);
                echo.buffers = echo.down = 0;
                if (trace)
                    trace_say(trace, in_ch, count * 1000.0 / in_rate);
            }
        }
        for (f = 0; f < count; ++f, sm += in_ch) {
            const int cur = in_ch > 1 ? (sm[0] + sm[1]) / 2 : sm[0];
            while (pos < (unsigned)g_rate) {   /* outputs between prev and cur */
                int v = (int)((prev + (int)((long long)(cur - prev) * pos / g_rate)) * level), k;
                if (v > 32767)
                    v = 32767;
                if (v < -32768)
                    v = -32768;
                for (k = 0; k < g_channels; ++k)
                    pkt[n * g_channels + k] = (short)v;
                if (++n == per_packet) {
                    unsigned char nonce[12];
                    unsigned i;
                    unsigned bytes = per_packet * 2 * (unsigned)g_channels;
                    unsigned char* body = (unsigned char*)pkt;
                    n = 0;
                    if (enc) {
                        const int c1 = encoder_run(enc, pkt, per_packet, opus, sizeof(opus));
                        if (c1 <= 0) {
                            pos += in_rate;
                            continue;
                        }
                        body = opus;
                        bytes = (unsigned)c1;
                    } else
                        for (i = 0; i + 1 < bytes; i += 2) {   /* to big-endian */
                            const unsigned char t = body[i];
                            body[i] = body[i + 1];
                            body[i + 1] = t;
                        }
                    wire[0] = 0x80;
                    wire[1] = 100 & 0x7f;
                    put16(wire + 2, seq & 0xffff);
                    put32(wire + 4, ts);
                    memset(wire + 8, 0, 4);
                    nonce_counter(nonce, counter);
                    aead_seal(g_key, nonce, wire + 4, 8, body, bytes, wire + 12);
                    put64le(wire + 12 + bytes + 16, counter);
                    net_sendto(s, wire, (int)(12 + bytes + 16 + 8), &g_to);
                    ++counter;
                    ++seq;
                    ts += per_packet;
                    ++sent;
                }
                pos += in_rate;
            }
            pos -= (unsigned)g_rate;
            prev = cur;
        }
    }
    if (h) {
        a.stop(h);
        a.close(&h);
    }
    say("mic: closed after %llu packets", sent);
out:
    flag_clear(MIC_FLAG);
    net_close(s);
    encoder_close(enc);
    free(trace);
    free(pkt);
    free(wire);
    return 0;
}

static void stop_locked(void)
{
    if (!g_on)
        return;
    g_closing = 1;
    pthread_join(g_thread, 0);
    g_on = 0;
}

static void start_locked(const struct net_addr* to, const unsigned char key[32], int codec, int rate, int channels,
                         int frames_per_packet, int call)
{
    stop_locked();
    if (rate < 8000 || channels < 1 || channels > 2 || (codec != CODEC_LPCM && codec != CODEC_OPUS)) {
        say("mic: the iPhone's format %s %d Hz %d ch is not taken", codec_name(codec), rate, channels);
        return;
    }
    g_to = *to;
    memcpy(g_key, key, 32);
    g_codec = codec;
    g_call = call;
    g_rate = rate;
    g_channels = channels;
    g_frames = frames_per_packet > 0 && frames_per_packet <= 4096 ? frames_per_packet : 0;
    g_closing = 0;
    g_on = !pthread_create(&g_thread, 0, mic_thread, 0);
}

void mic_start(const struct net_addr* to, const unsigned char key[32], int codec, int rate, int channels, int payload_type,
               int frames_per_packet, int call)
{
    (void)payload_type;
    pthread_mutex_lock(&g_op);
    start_locked(to, key, codec, rate, channels, frames_per_packet, call);
    pthread_mutex_unlock(&g_op);
}

void mic_stop(void)
{
    pthread_mutex_lock(&g_op);
    stop_locked();
    pthread_mutex_unlock(&g_op);
}
