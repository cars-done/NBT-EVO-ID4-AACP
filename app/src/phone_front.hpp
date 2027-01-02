// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Required Notice: Copyright (c) 2026 nanaisu - NBT-AAD (https://github.com/Sq00ky/Supra-iDrive6-Android-Auto)
// "Phone to front: Always / At start / Never" (iDrive 4's Settings page, one choice for both phones; the original NBT
// has the same row): whether a phone that connects takes the screen by itself. Always: each time, as before 1.5. At start: only
// the first one since the head unit started. Never: only when the driver opens it. Two things go before the choice:
//   - the driver pressed Open and no phone was there yet: the one that comes within 5 minutes is what they asked for;
//   - the phone was on screen when its connection broke, and is back within a minute.
#ifndef NBT_PHONE_FRONT_HPP
#define NBT_PHONE_FRONT_HPP
#include <stdint.h>
#include <stdio.h>
#include <string.h>

namespace nbt {
class PhoneFront {
public:
    enum { kBackMs = 60000, kAskedS = 300 };
    PhoneFront() : lost_(false), lostMs_(0) {}
    // a session is over; shown: its picture was on screen until then, or would have been but for a camera or the parking view
    void ended(bool shown, uint32_t now) { lost_ = shown; lostMs_ = now; }
    // a session begins. mode: the file's word; first: none before it since the head unit started; asked: see above
    bool begins(const char* mode, bool first, bool asked, uint32_t now) {
        const bool back = lost_ && now - lostMs_ <= (uint32_t)kBackMs;
        lost_ = false;
        if (asked || back) return true;
        if (!strcmp(mode, "never")) return false;
        if (!strcmp(mode, "start")) return first;
        return true;
    }
    // Open was pressed within kAskedS: the menu's file holds when, in ms since the start
    static bool askedSince(const char* path, uint32_t now) {
        FILE* f = fopen(path, "r");
        if (!f) return false;
        unsigned at = 0;
        const bool ok = fscanf(f, "%u", &at) == 1;
        fclose(f);
        return ok && now - (uint32_t)at <= (uint32_t)kAskedS * 1000u;
    }
private:
    bool lost_;
    uint32_t lostMs_;
};
}  // namespace nbt
#endif
