// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// The touchpad on top of the iDrive controller, for the phone's picture: a swipe up or down turns the knob, a swipe to the left
// or right tilts it, a double tap presses it. Settings' "Touchpad (test)", off at first. Not seen in an iDrive 4 yet.
//
// The pad says nothing until it is switched on: function C41 of the controller (block E5, instance 01), which iDrive itself sends
// before it reads handwriting. We send the same, and never an "off": one that comes late could undo what iDrive has just set.
// With a finger on the pad function C44 then comes about every 80 ms, 13 bytes: a counter and two samples of 6 bytes, each X and Y
// (0 to 4095, high byte first; X grows to the right, Y towards the driver), a state (0 finger, 1 none, more: no position) and 1 for
// the first sample of a touch. That the finger is gone is often only told with the next touch: silence says it here.
//
//   PadTouch   what the finger means. No clock and no car in it: tests/test_touch_pad.cpp
//   TouchPad   the car's side. onMessage() runs on the MOST callback thread, service() on main's: the only one that sends.
#ifndef CAR_TOUCH_PAD_HPP
#define CAR_TOUCH_PAD_HPP

#include "aa_keys.hpp"
#include "most/client.hpp"

#include <pthread.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

namespace nbt {
namespace car {

struct PadStep {
    int turn;        // steps of the knob, down and clockwise > 0
    uint32_t key;    // AAK_DPAD_LEFT, AAK_DPAD_RIGHT or AAK_DPAD_CENTER, 0 = none
    PadStep() : turn(0), key(0) {}
    bool any() const { return turn != 0 || key != 0; }
};

class PadTouch {
public:
    enum {
        kSwipe = 300,         // so far within kSwipeMs: a swipe
        kSwipeMs = 500,       // slower is a resting finger that creeps: counted from where it is now
        kTurn = 500,          // each further step of the knob
        kStill = 180,         // a tap moves less
        kTapMs = 260,         // and is shorter
        kBetweenMs = 450,     // from the first tap's end to the second's start
        kNear = 900,          // how far apart the two may be
        kBeforeMs = 300,      // nothing on the pad before the first tap: a resting finger flickers
        kGoneMs = 170,        // no message for so long: the finger is gone
        kLostMs = 400,        // messages, but none of them says where the finger is
        kSplitMs = 100,       // a touch begins once: 'first' said again, or the finger gone for a moment so soon, is the same touch
        kHandMs = 700,        // after the knob was used: the hand lies on it, and on the pad
        kSampleMs = 40,
        kBytes = 13
    };

    PadTouch() { reset(); haveLast_ = false; hand_ = false; handMs_ = 0; lastMs_ = 0; }

    void reset() { down_ = false; way_ = kOpen; taps_ = 0; ended_ = false; endMs_ = 0; x0_ = y0_ = x_ = y_ = 0; t0_ = at_ = heard_ = begin_ = 0; moved_ = mayTap_ = false; }

    // The knob was turned, tilted or pressed, or a key of the controller: this touch is none, and no new one for a while.
    void hand(uint32_t now) { hand_ = true; handMs_ = now; way_ = kDead; taps_ = 0; }

    PadStep message(const uint8_t* d, size_t n, uint32_t now) {
        PadStep out;
        if (!d || n < (size_t)kBytes) return out;
        if (haveLast_ && now - lastMs_ < 1000u && !memcmp(last_, d, kBytes)) return out;   // one copy for each receiver
        out = later(now - kSampleMs);                      // before this message's own touch begins
        memcpy(last_, d, kBytes);
        haveLast_ = true;
        lastMs_ = now;
        sample(d + 1, now - kSampleMs, out);
        sample(d + 7, now, out);
        return out;
    }

    // From time to time: the end of a touch that nobody tells us about.
    PadStep later(uint32_t now) {
        PadStep out;
        if (down_ && (since(heard_, now) >= kGoneMs || since(at_, now) >= kLostMs)) lift(out);
        return out;
    }
    bool waiting() const { return down_; }

private:
    enum Way { kOpen, kTurns, kSide, kDead };

    static int far(int a) { return a < 0 ? -a : a; }
    static int32_t since(uint32_t then, uint32_t now) { return (int32_t)(now - then); }   // below 0: a little before it

    void sample(const uint8_t* s, uint32_t t, PadStep& out) {
        if (s[4] > 1) { heard_ = t; return; }               // no position, and no end either
        if (s[4] == 1) { lift(out); return; }
        const int x = s[0] << 8 | s[1], y = s[2] << 8 | s[3];
        if (x > 4095 || y > 4095) return;
        if (down_ && s[5] == 1 && since(begin_, t) >= kSplitMs) lift(out);
        if (!down_) { begin(x, y, t); return; }
        at_ = heard_ = t;
        x_ = x;
        y_ = y;
        move(out);
    }

    void begin(int x, int y, uint32_t t) {
        if (hand_ && since(handMs_, t) >= kHandMs) hand_ = false;
        if (taps_ == 1 && since(begin_, t) < kSplitMs) { taps_ = 0; ended_ = false; }   // one tap, not two
        // the second tap comes soon after the first and near it; the first one after a pause
        if (taps_ == 1 && !(since(endMs_, t) <= kBetweenMs && far(x - x0_) <= kNear && far(y - y0_) <= kNear)) taps_ = 0;
        mayTap_ = taps_ == 1 || !ended_ || since(endMs_, t) >= kBeforeMs;
        down_ = true;
        moved_ = false;
        way_ = hand_ ? kDead : kOpen;
        x0_ = x_ = x;
        y0_ = y_ = y;
        t0_ = at_ = heard_ = begin_ = t;
    }

    void move(PadStep& out) {
        const int dx = x_ - x0_, dy = y_ - y0_;
        if (far(dx) > kStill || far(dy) > kStill) moved_ = true;
        if (way_ == kOpen) {
            if (since(t0_, at_) > kSwipeMs) { x0_ = x_; y0_ = y_; t0_ = at_; return; }
            if (far(dy) >= kSwipe && 2 * far(dy) >= 3 * far(dx)) {
                way_ = kTurns;
                out.turn += dy > 0 ? 1 : -1;
                y0_ += dy > 0 ? kSwipe : -kSwipe;          // the further steps count from here
            } else if (far(dx) >= kSwipe && 2 * far(dx) >= 3 * far(dy)) {
                way_ = kSide;                              // one tilt for each touch
                out.key = dx > 0 ? AAK_DPAD_RIGHT : AAK_DPAD_LEFT;
                return;
            } else return;                                 // too short, or between the two
        }
        if (way_ != kTurns) return;
        const int steps = (y_ - y0_) / kTurn;              // towards zero: back again takes a whole step too
        out.turn += steps;
        y0_ += steps * kTurn;
    }

    void lift(PadStep& out) {
        if (!down_) return;
        down_ = false;
        const bool tap = way_ == kOpen && !moved_ && mayTap_ && since(begin_, at_) <= kTapMs;
        if (!tap) taps_ = 0;
        else if (++taps_ == 2) { out.key = AAK_DPAD_CENTER; taps_ = 0; }
        ended_ = true;
        endMs_ = at_;
    }

    bool down_, moved_, mayTap_, ended_, hand_, haveLast_;
    Way way_;
    int taps_;                          // good ones so far
    int x0_, y0_, x_, y_;               // counted from, now
    uint32_t t0_, begin_, at_, heard_, endMs_, handMs_, lastMs_;
    uint8_t last_[kBytes];
};

typedef void (*PadCb)(const PadStep& step, void* user);

class TouchPad {
public:
    enum { kBlock = 0xE5, kInst = 0x01, kOn = 0xC41, kData = 0xC44, kAddr = 0x3002, kAgainMs = 3000, kRawLines = 150, kLines = 300 };

    TouchPad() : most_(NULL), cb_(NULL), user_(NULL), want_(false), sends_(0), sentMs_(0), count_(0), src_(0), said_(false), raw_(0), lines_(0), answers_(0) {
        pthread_mutex_init(&m_, NULL);
    }

    // Before the client starts. cb: from the MOST thread, and from service().
    bool attach(most::Client& c, PadCb cb, void* user) {
        cb_ = cb;
        user_ = user;
        if (!c.allowExact(kBlock, kInst, kOn, most::kOpSet, kAddr, kAddr) ||
            !c.addRoute(kBlock, kInst, most::kAny, most::kAny, &message, this)) return false;
        most_ = &c;
        return true;
    }

    // want: the setting is on and the phone's picture has the controller. Switched on when that begins and once more after
    // kAgainMs, as iDrive may set the pad itself while its screen changes.
    void service(uint32_t now, bool want) {
        if (!most_) return;
        const bool up = most_->state() == most::kUp;
        pthread_mutex_lock(&m_);
        if (want != want_) { touch_.reset(); sends_ = 0; }
        want_ = want;
        if (!up) sends_ = 0;
        const PadStep s = want ? touch_.later(now) : PadStep();
        const bool other = src_ && src_ != kAddr;
        const bool send = want && up && !other && (sends_ == 0 || (sends_ == 1 && now - sentMs_ >= (uint32_t)kAgainMs));
        const bool sayOther = want && other && !said_;
        if (sayOther) said_ = true;
        if (send) { ++sends_; sentMs_ = now; }
        const unsigned src = src_;
        pthread_mutex_unlock(&m_);
        if (sayOther) printf("[Pad] the controller has another address (%04X): the touchpad is not switched on\n", src);
        if (send) switchOn();
        give(s);
    }
    // The controller was used in another way.
    void hand(uint32_t now) { pthread_mutex_lock(&m_); touch_.hand(now); pthread_mutex_unlock(&m_); }
    // A finger may be on the pad: service() is wanted soon.
    bool waiting() { pthread_mutex_lock(&m_); const bool w = want_ && touch_.waiting(); pthread_mutex_unlock(&m_); return w; }

private:
    void switchOn() {
        count_ = count_ % 14 + 1;
        const uint8_t d[8] = { (uint8_t)count_, 0x0F, 0xFF, 0, 0, 0, 0, 1 };
        most::Msg m;
        m.txType = 0; m.varTag = 1; m.varVal = 0; m.hdrTag = 0xFFFFu;
        m.dst = kAddr; m.src = 0; m.fblock = kBlock; m.inst = kInst; m.fkt = kOn; m.opType = most::kOpSet;
        m.data.assign(d, d + sizeof d);
        const bool ok = most_->send(m);
        printf("[Pad] the touchpad is switched on: %s\n", ok ? "sent" : "FAILED");
    }
    void give(const PadStep& s) {
        if (!s.any()) return;
        pthread_mutex_lock(&m_);
        const bool say = lines_ < kLines;
        if (say) ++lines_;
        pthread_mutex_unlock(&m_);
        if (say) {
            if (s.turn) printf("[Pad] swipe %s: %d\n", s.turn > 0 ? "down" : "up", s.turn > 0 ? s.turn : -s.turn);
            if (s.key) printf("[Pad] %s\n", s.key == AAK_DPAD_LEFT ? "swipe left" : s.key == AAK_DPAD_RIGHT ? "swipe right" : "double tap");
        }
        if (cb_) cb_(s, user_);
    }
    static void message(const most::View& v, void* self) { static_cast<TouchPad*>(self)->onMessage(v); }
    void onMessage(const most::View& v) {
        if (v.src == most_->selfAddress() && v.src) return;
        if (v.fkt == kOn && answers_ < 6) {               // iDrive's own, or what the pad says to ours
            ++answers_;
            line("answer", v);
        }
        if (v.op != most::kOpStatus) return;
        pthread_mutex_lock(&m_);
        if (!src_ && v.src) src_ = v.src;
        const bool take = v.fkt == kData && want_;
        const PadStep s = take ? touch_.message(v.data, v.len, v.rxMs) : PadStep();
        pthread_mutex_unlock(&m_);
        if (!take) return;
        if (raw_ < kRawLines) { ++raw_; line("touch", v); }   // the first ones of a run, to get the distances right
        give(s);
    }
    static void line(const char* what, const most::View& v) {
        char b[16 * 3 + 1] = "";
        for (size_t i = 0; i < v.len && i < 16; ++i) snprintf(b + i * 3, 4, " %02x", v.data[i]);
        printf("[Pad] %s %04X fkt=%03X op=%X len=%u:%s\n", what, v.src, v.fkt, v.op, (unsigned)v.len, b);
    }

    most::Client* most_;
    PadCb cb_;
    void* user_;
    pthread_mutex_t m_;                 // want_, touch_, sends_, src_, lines_
    PadTouch touch_;
    bool want_;
    int sends_;
    uint32_t sentMs_;
    unsigned count_;
    uint16_t src_;                      // who sends as the controller
    bool said_;
    unsigned raw_;
    unsigned lines_;
    unsigned answers_;
};

} // namespace car
} // namespace nbt
#endif
