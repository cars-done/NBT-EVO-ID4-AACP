// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Host test: touch_pad.hpp. First what a finger on the controller's touchpad means, then the car's side with the real MOST client on the fake
// DsiClient: one kind of request only, to the controller only, only while it is wanted, and never an "off".
#undef NDEBUG
#include "car/touch_pad.hpp"
#include "phone_source.hpp"
#include "car/car_calls.hpp"
#include "car/phone_link.hpp"
#include "most_fixture.hpp"
#include <assert.h>
#include <stdio.h>
#include <time.h>
#include <vector>

using namespace nbt;
using namespace nbt::car;
using namespace nbt::most;

struct P { int x, y, state, first; };

// The pad: two samples in a message, a message every 80 ms
struct Pad {
    PadTouch t;
    uint32_t now;
    uint8_t count;
    int turn, left, right, push;
    Pad() : now(100000), count(0), turn(0), left(0), right(0), push(0) {}
    static void put(uint8_t* d, const P& p) {
        d[0] = (uint8_t)(p.x >> 8); d[1] = (uint8_t)p.x; d[2] = (uint8_t)(p.y >> 8); d[3] = (uint8_t)p.y; d[4] = (uint8_t)p.state; d[5] = (uint8_t)p.first;
    }
    void got(const PadStep& s) {
        turn += s.turn;
        if (s.key == AAK_DPAD_LEFT) ++left;
        else if (s.key == AAK_DPAD_RIGHT) ++right;
        else if (s.key == AAK_DPAD_CENTER) ++push;
        else assert(!s.key);
    }
    void msg(const P& a, const P& b, int copies = 1) {
        uint8_t d[13];
        d[0] = ++count;
        put(d + 1, a);
        put(d + 7, b);
        for (int i = 0; i < copies; ++i) got(t.message(d, 13, now));
        wait(80);
    }
    void wait(unsigned ms) { for (unsigned i = 0; i < ms; i += 20) { now += 20; got(t.later(now)); } }
    // from a to b in n messages
    void stroke(int x0, int y0, int x1, int y1, int n, int copies = 1) {
        for (int i = 0; i < n; ++i) {
            const int k = 2 * n - 1;
            const P a = { x0 + (x1 - x0) * (2 * i) / k, y0 + (y1 - y0) * (2 * i) / k, 0, i == 0 }, b = { x0 + (x1 - x0) * (2 * i + 1) / k, y0 + (y1 - y0) * (2 * i + 1) / k, 0, 0 };
            msg(a, b, copies);
        }
    }
    void tap(int x, int y, int copies = 1) { stroke(x, y, x + 40, y - 30, 1, copies); }
    bool none() const { return !turn && !left && !right && !push; }
    void zero() { turn = left = right = push = 0; }
};

static void fingers() {
    { Pad p; p.stroke(2000, 1000, 2050, 1700, 3); p.wait(1000); assert(p.turn == 1 && !p.left && !p.right && !p.push); }        // down
    { Pad p; p.stroke(2000, 2000, 2050, 1300, 3); p.wait(1000); assert(p.turn == -1 && !p.left && !p.right && !p.push); }       // up
    { Pad p; p.stroke(1000, 2000, 1900, 2100, 3); p.wait(1000); assert(p.right == 1 && !p.turn && !p.left && !p.push); }
    { Pad p; p.stroke(3000, 2000, 1000, 2100, 5); p.wait(1000); assert(p.left == 1 && !p.turn && !p.right && !p.push); }        // one, however long
    { Pad p; p.stroke(2000, 300, 2000, 3700, 8); p.wait(1000); assert(p.turn == 7); }                                           // 300, then every 500
    { Pad p; p.stroke(2000, 300, 2000, 3700, 8, 3); p.wait(1000); assert(p.turn == 7); }                                        // three copies of each
    { Pad p; p.stroke(2000, 300, 2000, 3700, 1); p.wait(1000); assert(p.turn == 7); }                                           // a very quick one
    { Pad p; p.stroke(1000, 1000, 2000, 2000, 4); p.wait(1000); assert(p.none()); }                                             // between the two
    {   // there and back in one touch: back where it was, give or take the first one
        Pad p;
        p.stroke(2000, 500, 2000, 2500, 6);
        const int down = p.turn;
        assert(down == 4);
        for (int i = 1; i <= 6; ++i) { const P a = { 2000, 2500 - i * 330, 0, 0 }; p.msg(a, a); }
        assert(p.turn >= 0 && p.turn <= 1);
    }
    {   // sideways after it began as a scroll stays a scroll
        Pad p;
        p.stroke(1000, 1000, 1000, 1500, 2);
        for (int i = 1; i <= 5; ++i) { const P a = { 1000 + i * 400, 1500, 0, 0 }; p.msg(a, a); }
        assert(p.turn == 1 && !p.right);
    }
    { Pad p; p.stroke(2000, 1000, 2000, 1600, 40); p.wait(1000); assert(p.none()); }                                            // a resting finger creeps
    {   // rests a second, then swipes
        Pad p;
        p.stroke(2000, 1000, 2010, 1010, 13);
        for (int i = 1; i <= 3; ++i) { const P a = { 2010, 1010 + i * 250, 0, 0 }; p.msg(a, a); }
        assert(p.turn == 1);
    }

    // taps
    { Pad p; p.tap(2000, 2000); p.wait(1500); assert(p.none()); }
    { Pad p; p.tap(2000, 2000); p.wait(160); p.tap(2100, 1900); p.wait(400); assert(p.push == 1 && !p.turn && !p.left && !p.right); }
    { Pad p; p.tap(2000, 2000, 2); p.wait(160); p.tap(2100, 1900, 2); p.wait(400); assert(p.push == 1); }
    { Pad p; p.tap(2000, 2000); p.wait(700); p.tap(2100, 1900); p.wait(1000); assert(p.none()); }                               // too late
    { Pad p; p.tap(1000, 2000); p.wait(100); p.tap(3000, 2000); p.wait(1000); assert(p.none()); }                               // too far apart
    { Pad p; p.tap(2000, 2000); p.wait(100); p.stroke(2000, 2000, 2000, 2000, 12); p.wait(1000); assert(p.none()); }            // the second stays
    { Pad p; p.tap(2000, 2000); p.wait(100); p.stroke(2000, 1000 + 1000, 2000, 2700, 3); p.wait(1000); assert(p.turn == 1 && !p.push); }   // a swipe after a tap
    { Pad p; p.stroke(2000, 1000, 2000, 1700, 3); p.wait(100); p.tap(2000, 2000); p.wait(100); p.tap(2000, 2000); p.wait(1000); assert(p.turn == 1 && !p.push); }   // right after a swipe
    { Pad p; for (int i = 0; i < 3; ++i) { p.tap(2000, 2000); p.wait(120); } p.wait(1000); assert(p.push == 1); }               // three: one press
    { Pad p; for (int i = 0; i < 2; ++i) { for (int k = 0; k < 2; ++k) { p.tap(2000, 2000); p.wait(120); } p.wait(600); } assert(p.push == 2); }
    {   // both taps in the pad's own words, the lift told with the next touch and at the end
        Pad p;
        const P a = { 2000, 2000, 0, 1 }, b = { 2000, 2010, 0, 0 }, up = { 2000, 2010, 1, 0 };
        p.msg(a, b); p.msg(up, a); assert(!p.push); p.msg(b, up); assert(p.push == 1);
        p.wait(1000); assert(p.push == 1);
    }
    {   // one tap that bounces as the finger lands is one tap, and two of them are a press
        const P a = { 2000, 2000, 0, 1 }, again = { 2010, 2000, 0, 1 }, off = { 2000, 2000, 1, 0 }, end = { 2010, 2000, 0, 0 };
        { Pad p; p.msg(a, again); p.wait(1000); assert(p.none()); }
        { Pad p; p.msg(a, off); p.msg(again, end); p.wait(1000); assert(p.none()); }
        { Pad p; p.msg(a, again); p.wait(160); p.msg(a, again); p.wait(1000); assert(p.push == 1); }
        { Pad p; p.msg(a, off); p.msg(again, end); p.wait(160); p.msg(a, off); p.msg(again, end); p.wait(1000); assert(p.push == 1); }
    }
    {   // a resting finger that flickers: long touches, hardly a pause between them
        Pad p;
        for (int i = 0; i < 10; ++i) { p.stroke(2000, 2000, 2010, 2000, 6); p.wait(100); p.tap(2000, 2000); p.wait(40); }
        assert(p.none());
    }

    // the hand on the knob
    { Pad p; p.t.hand(p.now); p.stroke(2000, 1000, 2000, 2700, 4); p.tap(2000, 2000); p.wait(1000); assert(p.none()); p.stroke(2000, 1000, 2000, 1700, 3); assert(p.turn == 1); }
    { Pad p; p.stroke(2000, 1000, 2000, 1100, 2); p.t.hand(p.now); p.stroke(2000, 1100, 2000, 2700, 4); assert(p.none()); }

    // not what we know
    {
        Pad p;
        uint8_t d[13] = { 1, 0xff, 0xff, 0xff, 0xff, 0, 1, 0x0f, 0xff, 0x0f, 0xff, 0x0f, 3 };
        p.got(p.t.message(d, 13, p.now)); p.got(p.t.message(d, 12, p.now + 80)); p.got(p.t.message(NULL, 13, p.now + 90)); p.got(p.t.message(NULL, 0, p.now + 95));
        assert(!p.t.waiting() && p.none());
        // "no position" in the middle of a stroke
        const P a = { 2000, 1000, 0, 1 }, b = { 2000, 1200, 0, 0 }, no = { 4095, 4095, 0x0f, 3 }, c = { 2000, 1400, 0, 0 };
        p.now += 1000;
        p.msg(a, b); p.msg(no, c); p.wait(1000);
        assert(p.turn == 1);
        // a swipe to the side is one tilt, also when two messages in a row do not say where the finger is
        Pad s;
        const P s1 = { 1000, 2000, 0, 1 }, s2 = { 1400, 2000, 0, 0 }, s3 = { 1800, 2000, 0, 0 }, s4 = { 2400, 2000, 0, 0 };
        s.msg(s1, s2); s.msg(no, no); s.msg(no, no); s.msg(s3, s4); s.wait(1000);
        assert(s.right == 1 && !s.left && !s.turn && !s.push);
        for (int i = 0; i < 12; ++i) s.msg(no, no);      // and never for good
        s.msg(s1, s1);
        for (int i = 0; i < 8; ++i) s.msg(no, no);
        assert(!s.t.waiting());
    }
    {   // over the clock's end
        Pad p;
        p.now = 0xffffff80u;
        p.tap(2000, 2000); p.wait(160); p.tap(2000, 2000); p.wait(400);
        assert(p.push == 1);
        p.stroke(2000, 1000, 2000, 1700, 3);
        assert(p.turn == 1);
    }
}

// --- the car's side
static int g_turn, g_keys;
static uint32_t g_key;
static void onStep(const PadStep& s, void* user) { assert(user == &g_turn); g_turn += s.turn; if (s.key) { ++g_keys; g_key = s.key; } }

static void from(uint16_t src, uint16_t fkt, uint8_t op, const std::vector<uint8_t>& d) {
    Msg m;
    m.txType = 1; m.varTag = 2; m.varVal = 0; m.dst = 0x2022; m.src = src;
    m.fblock = 0xE5; m.inst = 1; m.fkt = fkt; m.opType = op; m.hdrTag = 33; m.data = d;
    const std::vector<uint8_t> f = buildMessage(m);
    fake_dsi::data(kInfoMessage, &f[0], (uint32_t)f.size());
}
static size_t g_at;
static int g_count;
// requests since the last call: each can only be the pad's "on", to the controller
static int asked() {
    int n = 0;
    const std::vector<fake_dsi::Call> c = fake_dsi::snapshot();
    for (; g_at < c.size(); ++g_at) {
        if (c[g_at].kind != fake_dsi::Call::kRequest || c[g_at].id != kReqProcessMessage) continue;
        Msg m;
        assert(parseMessage(&c[g_at].payload[4], c[g_at].payload.size() - 4, m));
        assert(m.dst == 0x3002 && m.src == 0x205D && m.fblock == 0xE5 && m.inst == 1 && m.fkt == 0xC41 && m.opType == kOpSet);
        g_count = g_count % 14 + 1;
        const uint8_t on[8] = { (uint8_t)g_count, 0x0F, 0xFF, 0, 0, 0, 0, 1 };
        assert(m.data == std::vector<uint8_t>(on, on + 8));
        ++n;
    }
    return n;
}
static void swipe(uint8_t count) {             // in one message
    std::vector<uint8_t> d(13, 0);
    d[0] = count;
    Pad::put(&d[1], (P){ 2000, 1000, 0, 1 });
    Pad::put(&d[7], (P){ 2000, 1400, 0, 0 });
    from(0x3002, 0xC44, kOpStatus, d);
}

static uint32_t clockMs() { timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return (uint32_t)(t.tv_sec * 1000ull + t.tv_nsec / 1000000); }

static void theCar() {
    Client c;
    TouchPad p;
    p.service(0, true);                        // not attached
    assert(p.attach(c, &onStep, &g_turn));
    p.service(1000, true);                     // no link yet
    assert(asked() == 0);
    most_fixture::startClient(c);
    uint32_t t = 2000;
    p.service(t, false);
    swipe(1);
    assert(asked() == 0 && g_turn == 0);       // not wanted: nothing sent, nothing taken
    p.service(t += 250, true);
    assert(asked() == 1);
    p.service(t += 250, true);
    assert(asked() == 0);
    for (int i = 0; i < 40; ++i) p.service(t += 250, true);
    assert(asked() == 1);                      // once more, and no more
    swipe(2);
    assert(g_turn == 1 && g_keys == 0);
    swipe(2);                                  // its copy
    assert(g_turn == 1 && p.waiting());
    p.service(t += 250, false);                // iDrive has the screen: no "off"
    assert(!p.waiting());
    swipe(3);
    assert(g_turn == 1 && asked() == 0);
    p.service(t += 250, true);
    assert(asked() == 1);
    p.hand(clockMs());                         // the knob is turned
    swipe(4);
    assert(g_turn == 1);
    from(0x3002, 0xC41, kOpError, std::vector<uint8_t>(1, 6));
    from(0x3002, 0xC44, kOpError, std::vector<uint8_t>(13, 0));
    from(0x3002, 0xC44, kOpStatus, std::vector<uint8_t>());
    assert(g_turn == 1 && g_keys == 0);
}

static void otherAddress() {
    fake_dsi::reset();
    g_at = 0;
    Client c;
    TouchPad p;
    assert(p.attach(c, &onStep, &g_turn));
    most_fixture::startClient(c);
    from(0x3003, 0xC20, kOpStatus, std::vector<uint8_t>(7, 0));
    p.service(1000, true);
    p.service(9000, true);
    assert(asked() == 0);
}

// Beside all the others that ask for single requests, there has to be room for this one.
static void room() {
    fake_dsi::reset();
    static Client c;
    static CarCalls calls;
    static PhoneLink link;
    static PhoneSource s;
    static TouchPad p;
    assert(calls.attach(c, "build/touch-pad-none-", "build/touch-pad-none", NULL, NULL, NULL));
    assert(link.attach(c, "build", "build/touch-pad-none", "build/touch-pad-none2"));
    assert(s.attach(c, true));
    assert(p.attach(c, &onStep, &g_turn));
}

int main() {
    fingers();
    theCar();
    otherAddress();
    room();
    printf("touch_pad: all tests passed\n");
    return 0;
}
