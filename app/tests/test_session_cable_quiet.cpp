// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// By cable, with iDrive on the screen, no music and no route, a healthy phone sends nothing (aa_session.cpp, askSilentPhone):
// the session has to stay, and a phone that is really gone still ends it. Each case is a process of its own, all at once:
// they wait for the real 15 s. Built with stub_cryptor.hpp (tests/Makefile): the frames are plain text here.
#include "aa_session.hpp"
#include <assert.h>
#include <poll.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>
using namespace nbt;

static double now() {
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return t.tv_sec + t.tv_nsec / 1e9;
}

struct Phone {
    AASession s;
    int fd;
    bool answers;        // PingRequest -> PingResponse
    unsigned pings;
    uint8_t buf[4096];
    size_t have;

    explicit Phone(bool cable, bool ans) : fd(-1), answers(ans), pings(0), have(0) {
        int sv[2];
        s.setCable(cable);
        assert(socketpair(AF_UNIX, SOCK_STREAM, 0, sv) == 0 && s.start(sv[0]));
        fd = sv[1];
        say(6, 0x80, 0x00);       // its video channel
    }
    void say(uint8_t channel, uint8_t id0, uint8_t id1) {
        const uint8_t f[6] = { channel, 0x0B, 0, 2, id0, id1 };
        assert(write(fd, f, sizeof f) == (ssize_t)sizeof f);
    }
    // Takes what the car sends for up to that long; how long the session lasted.
    double live(double seconds) {
        const double t0 = now();
        while (now() - t0 < seconds) {
            if (!s.isActive()) return now() - t0;
            struct pollfd pf = { fd, POLLIN, 0 };
            if (poll(&pf, 1, 50) <= 0) continue;
            const ssize_t r = read(fd, buf + have, sizeof buf - have);
            if (r <= 0) continue;
            have += (size_t)r;
            size_t off = 0;
            while (have - off >= 4) {
                const size_t n = 4 + (size_t)(buf[off + 2] << 8 | buf[off + 3]);
                if (have - off < n) break;
                frame(buf + off, n);
                off += n;
            }
            memmove(buf, buf + off, have - off);
            have -= off;
        }
        return seconds;
    }
    void frame(const uint8_t* f, size_t n) {
        if (f[0] != 0 || n < 7 || f[4] != 0 || f[5] != 0x0B) return;
        assert(f[1] == 0x03 && f[6] == 0x08);      // plain, with a time stamp
        ++pings;
        if (!answers) return;
        uint8_t a[64];
        assert(n <= sizeof a);
        memcpy(a, f, n);
        a[5] = 0x0C;
        assert(write(fd, a, n) == (ssize_t)n);
    }
};

// iDrive has the screen, and the phone answers our pings: it stays. Then it answers no more: gone, and to be reset.
static int answering() {
    Phone p(true, true);
    p.s.postVideoFocus(false);
    assert(p.live(18) == 18 && p.pings >= 3);
    p.answers = false;
    const double t = p.live(25);
    assert(t > 10 && t < 17 && p.s.outcome() == AASession::kStale);
    return 0;
}
// It has sent something all the time (a song) when it dies behind iDrive's screen: known by then that it answers pings, so gone.
static int dies() {
    Phone p(true, true);
    p.s.postVideoFocus(false);
    for (int i = 0; i < 40; ++i) { p.say(6, 0x80, 0x01); assert(p.live(0.25) == 0.25); if (i == 8) assert(!p.pings); }   // not in its first 2 s
    assert(p.pings >= 1 && p.pings <= 2);        // asked early on, and no more once it has answered
    p.answers = false;
    const double t = p.live(25);
    assert(t > 14 && t < 17 && p.s.outcome() == AASession::kStale);
    return 0;
}
// It answers no ping at all: it stays while iDrive has the screen, and has its 15 s again once it is back.
static int mute() {
    Phone p(true, false);
    p.s.postVideoFocus(false);
    assert(p.live(18) == 18 && p.pings >= 3);
    p.s.postVideoFocus(true);
    const double t = p.live(25);
    assert(t > 14.5 && t < 17 && p.s.outcome() == AASession::kStale);
    return 0;
}
// Back on the screen after a long silence, and its picture comes: nothing happened.
static int back() {
    Phone p(true, false);
    p.s.postVideoFocus(false);
    assert(p.live(17) == 17);
    p.s.postVideoFocus(true);
    assert(p.live(3) == 3);
    p.say(6, 0x80, 0x01);
    assert(p.live(5) == 5 && p.s.outcome() == AASession::kEstablished);
    return 0;
}
// The phone gives the screen to iDrive itself, with its "exit to car" icon (VideoFocusRequest, mode 2).
static int leaves() {
    Phone p(true, false);
    const uint8_t f[8] = { 6, 0x0B, 0, 4, 0x80, 0x07, 0x10, 0x02 };
    assert(write(p.fd, f, sizeof f) == (ssize_t)sizeof f);
    assert(p.live(18) == 18);
    p.s.postVideoFocus(true);
    const double t = p.live(25);
    assert(t > 14.5 && t < 17);
    return 0;
}
// The phone's own picture is on the screen and nothing comes: ends after 15 s as before.
static int shown() {
    Phone p(true, false);
    const double t = p.live(25);
    assert(t > 14.5 && t < 17);
    return 0;
}
// It freezes while the Assistant listens: it takes nothing any more, so the microphone's send() finds out first. Its old session is
// still there, as with the silent ones above.
static int listening() {
    Phone p(true, true);
    assert(p.live(4) == 4);
    const uint8_t f[8] = { 14, 0x0B, 0, 4, 0x80, 0x05, 0x08, 0x01 };
    assert(write(p.fd, f, sizeof f) == (ssize_t)sizeof f);
    assert(p.live(0.5) == 0.5);
    std::vector<uint8_t> pcm(512);
    const double t0 = now();
    while (p.s.isActive() && now() - t0 < 40) { p.s.postMicData(&pcm[0], pcm.size()); usleep(2000); }
    assert(now() - t0 < 33 && p.s.outcome() == AASession::kStale);
    return 0;
}
// Without a cable nothing is new: 5 s, no pings of ours, also behind iDrive's screen.
static int wireless() {
    Phone p(false, true);
    p.s.postVideoFocus(false);
    const double t = p.live(12);
    assert(t > 4.5 && t < 7 && p.pings == 0 && p.s.outcome() == AASession::kEstablished);
    return 0;
}

int main() {
    alarm(70);
    signal(SIGPIPE, SIG_IGN);
    unsetenv("NBT_RX_TIMEOUT_S");
    static const struct { const char* name; int (*run)(); } kCases[] = {
        { "answering", answering }, { "dies", dies }, { "mute", mute }, { "back", back }, { "leaves", leaves }, { "shown", shown }, { "listening", listening }, { "wireless", wireless } };
    enum { kN = sizeof kCases / sizeof kCases[0] };
    pid_t pid[kN];
    for (int i = 0; i < kN; ++i) {
        fflush(stdout);
        pid[i] = fork();
        if (!pid[i]) { const int r = kCases[i].run(); fflush(stdout); _exit(r); }
    }
    bool ok = true;
    for (int i = 0; i < kN; ++i) {
        int st = 0;
        waitpid(pid[i], &st, 0);
        printf("%s: %s\n", kCases[i].name, st == 0 ? "ok" : "FAILED");
        ok = ok && st == 0;
    }
    printf("test_session_cable_quiet %s\n", ok ? "OK" : "FAILED");
    return ok ? 0 : 1;
}
