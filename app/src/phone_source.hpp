// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Android Auto's sound comes over the phone's Bluetooth, a source of the car's own. After RADIO the car stays on the radio, also when Android Auto
// is back and the phone plays again. So when the phone starts to play, and the car plays something else, the car's ConnectionMaster (MOST function
// block 03) is asked for the phone's source. Nothing is ever taken away again: the next source is the driver's choice.
// It also writes down which sources the car has, whenever that changes. NBT_PLAY_SOURCE=0: only that.
// Not seen in an iDrive 4 yet: the request and the numbers are the original NBT's, where they work.
//   playing(), ended()        the session's thread
//   onMessage(), onRegistry() the MOST callback thread: they only note things
//   service()                 main's thread: the only one that sends
#ifndef NBT_PHONE_SOURCE_HPP
#define NBT_PHONE_SOURCE_HPP

#include "most/client.hpp"
#include "most/connmaster.hpp"

#include <pthread.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <vector>

namespace nbt {

class PhoneSource {
public:
    enum { kPhone = 0x0C7, kCall = 0x090, kCall2 = 0x093, kPlaying = 2,
           kSettleMs = 1000, kAnswerMs = 2000, kAgainMs = 3000, kTries = 3, kGiveUpMs = 20000,
           kSources = 8, kLogLines = 300 };   // sources looked at, lines in a run

    PhoneSource() : most_(NULL), ask_(false), addr_(0), inst_(0), state_(0), started_(false), startedAt_(0), first_(0), tries_(0), handle_(0), askedAt_(0),
                    waiting_(false), result_(0), code_(-1), known_(false), len_(0), lines_(0) {
        pthread_mutex_init(&m_, NULL);
    }

    // Before the client starts. ask = false: only the log.
    bool attach(most::Client& c, bool ask) {
        namespace cm = most::connmaster;
        ask_ = ask;
        if ((ask && (!c.allowHeadUnit(cm::kFBlock, cm::kFktBuild, cm::kFktRemove) || !c.addRoute(cm::kFBlock, most::kAny, cm::kFktBuild, most::kAny, &message, this))) ||
            !c.addRoute(cm::kFBlock, most::kAny, cm::kFktTable, most::kOpStatus, &message, this) || !c.addRegistryListener(&registry, this)) return false;
        most_ = &c;
        return true;
    }

    // Android Auto's own word, about once a second: 1 stopped, 2 playing, 3 paused
    void playing(int state) {
        pthread_mutex_lock(&m_);
        if (state == kPlaying && state_ != kPlaying) { started_ = true; startedAt_ = 0; waiting_ = false; }   // an answer still to come is the last time's
        else if (state != kPlaying) { started_ = false; startedAt_ = 0; }
        state_ = state;
        pthread_mutex_unlock(&m_);
    }
    void ended() { playing(0); }

    void service(uint32_t now) {
        if (!most_ || !ask_) return;
        pthread_mutex_lock(&m_);
        if (waiting_ && (result_ || now - askedAt_ >= kAnswerMs)) {
            printf("[Sound] the car %s (code %d)\n", result_ > 0 ? "takes the phone's sound" : result_ < 0 ? "refuses the phone's sound" : "does not answer", code_);
            waiting_ = false;
            if (result_ > 0) stop();
        }
        if (started_ && !startedAt_) {                       // from here on, and only if the car is on something else now
            startedAt_ = now ? now : 1;
            tries_ = 0;
            first_ = source();
            if (has(kPhone)) stop();
        }
        if (started_ && !waiting_ && now - startedAt_ >= kSettleMs) {
            const uint16_t s = source();
            if (has(kPhone)) stop();                         // it changed by itself
            else if (s && first_ && s != first_) stop();     // the driver chose another one meanwhile
            else if (now - startedAt_ >= kGiveUpMs || tries_ >= kTries) {
                printf("[Sound] %s\n", known_ ? "the car stays on its own source" : "the car has not named its source, so nothing is asked");
                stop();
            } else if (known_ && addr_ && most_->state() == most::kUp && !busy() && (!tries_ || now - askedAt_ >= kAgainMs)) {
                if (s) first_ = s;
                ask(now);
            }
        }
        pthread_mutex_unlock(&m_);
    }

private:
    // all of these: m_ held
    void stop() { started_ = false; startedAt_ = 0; }
    unsigned id(size_t i) const { return (unsigned)(table_[i] << 8 | table_[i + 1]); }
    bool has(unsigned which) const { for (size_t i = 0; i + 3 <= len_; i += 3) if (id(i) == which) return true; return false; }
    // what the car plays, 0 = nothing. Something that only interrupts is no source.
    uint16_t source() const {
        for (size_t i = 0; i + 3 <= len_; i += 3) if (!passing(id(i))) return (uint16_t)id(i);
        return 0;
    }
    static bool passing(unsigned i) { return i == kCall || i == kCall2 || i == most::connmaster::kConnBrowserFront; }
    // a call, an announcement or CarPlay's own sound: not now
    bool busy() const {
        for (size_t i = 0; i + 3 <= len_; i += 3) if (passing(id(i)) || table_[i + 2] != 0) return true;
        return false;
    }
    void ask(uint32_t now) {
        handle_ = (uint16_t)(0x4B00 | ((handle_ + 1) & 0xff));   // away from iDrive's own and from carplay_sound.hpp's
        result_ = 0;
        code_ = -1;
        waiting_ = true;
        askedAt_ = now;
        ++tries_;
        const unsigned s = source();
        const most::Msg q = most::connmaster::connectionRequest(true, addr_, inst_, handle_, kPhone);
        pthread_mutex_unlock(&m_);                               // the answer may come before send() is back
        printf("[Sound] the phone plays and the car is on %03x: asked for the phone's sound\n", s);
        const bool ok = most_->send(q);
        pthread_mutex_lock(&m_);
        if (!ok) { waiting_ = false; printf("[Sound] the request could not be sent\n"); }
    }

    static void registry(const std::vector<most::RegistryEntry>& reg, void* self) { static_cast<PhoneSource*>(self)->onRegistry(reg); }
    void onRegistry(const std::vector<most::RegistryEntry>& reg) {
        pthread_mutex_lock(&m_);
        addr_ = 0;
        for (size_t i = 0; i < reg.size() && !addr_; ++i)
            if ((reg[i].key >> 8) == most::connmaster::kFBlock) { addr_ = reg[i].address; inst_ = (uint8_t)reg[i].key; }
        pthread_mutex_unlock(&m_);
    }

    static void message(const most::View& v, void* self) { static_cast<PhoneSource*>(self)->onMessage(v); }
    void onMessage(const most::View& v) {
        namespace cm = most::connmaster;
        char line[16 * kSources + 32] = "";
        const uint16_t me = most_->selfAddress();
        pthread_mutex_lock(&m_);
        if (v.fkt == cm::kFktTable) {
            // 00 00, then for each connection its number (16 bits, high byte first) and state: 0 plays, 4 muted by another
            if (v.len >= 2 && (v.len - 2) % 3 == 0) note(v.data + 2, v.len - 2, line, sizeof line);
        } else if (waiting_ && !result_) {
            const bool ours = cm::resultAckHandle(v.data, v.len) == (int)handle_;
            if (v.op == cm::kOpResultAck && ours) result_ = 1;
            else if ((v.op == cm::kOpErrorAck && ours) || (v.op == cm::kOpError && me && v.dst == me)) {
                const size_t at = v.op == cm::kOpErrorAck ? 2 : 0;
                code_ = v.len > at ? v.data[at] : -1;
                result_ = -1;
            }
        }
        pthread_mutex_unlock(&m_);
        if (*line) printf("%s\n", line);
    }
    // The table comes once for each of the car's receivers: a line only when it is another one.
    void note(const uint8_t* d, size_t n, char* to, size_t size) {
        if (n > sizeof table_) n = sizeof table_;
        if (known_ && n == len_ && !memcmp(d, table_, n)) return;
        known_ = true;
        memcpy(table_, d, n);
        len_ = n;
        if (lines_ >= kLogLines) return;
        ++lines_;
        int at = snprintf(to, size, "[Sound] the car's sources:%s", n ? "" : " none");
        for (size_t i = 0; i + 3 <= n; i += 3)
            at += snprintf(to + at, size - at, " %03x%s", id(i), d[i + 2] == 0 ? " plays" : d[i + 2] == 4 ? " muted" : " ?");
    }

    PhoneSource(const PhoneSource&);
    PhoneSource& operator=(const PhoneSource&);

    most::Client* most_;
    bool ask_;
    pthread_mutex_t m_;      // everything below
    uint16_t addr_;
    uint8_t inst_;
    int state_;              // the phone's
    bool started_;           // it began to play, and the car may have to follow
    uint32_t startedAt_;     // 0: service() has not seen it yet
    uint16_t first_;         // what the car played then
    int tries_;
    uint16_t handle_;
    uint32_t askedAt_;
    bool waiting_;
    int result_, code_;
    bool known_;             // a table came
    uint8_t table_[3 * kSources];
    size_t len_;
    int lines_;
};

} // namespace nbt
#endif
