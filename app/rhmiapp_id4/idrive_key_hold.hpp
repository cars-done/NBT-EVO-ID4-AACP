// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Key hold: while a phone's picture is on screen, iDrive's menu gets no turns, pushes, tilts and BACK of the controller.
//
// Why: iDrive always gets the controller too. Parking it on our page (nbt_aad4_app.cpp, "Screen hold") is enough as long
// as that page has the focus. In a phone call it has not: BMW's call popup lies over the page without the page being told,
// and a focusEvent does not get past the call screen; the knob then worked the menu behind the phone's picture
// (2026-12-20).
//
// How (read from HmiMain3D of NBTevo_D15252I, HMI 3D1507-490-1508J Build 38; it has no symbols):
//   CHmiCCSController turns the controller's MOST messages into CHmiControllerEvents and hands each one to the event queue
//   of iDrive's main thread: CHmiProcUnit, virtual function 7 (0xac9530, "internalPushIaEvent"). Five places do that.
//   Everything before them (key states, the knob's absolute position) is done by then, so an event left out here leaves
//   nothing behind: no jump of the knob afterwards, no stuck key.
//   Here the queue objects get a copy of their virtual table with function 7 replaced. The replacement looks at the
//   address it was called from: only those five places are ever held back, every other event goes straight on.
//   CHmiControllerEvent: +16 key, +20 pressed (byte), +24 repeat count; virtual function 7 disposes of it. The queue
//   counts its first owner, so one that was never queued is ours to dispose of.
//   Keys: 1 MENU 2 BACK 3 OPTION 4 MEDIA 5 (or 15) COM 6 MAP 7 NAV, 8 push, 9 up 10 down 11 left 12 right, 13 / 14 turn.
// A release goes the way of its press, whatever is on screen by then.
//
// Other software: the same functions, partly at other addresses. Each known version has its own list below (kLayouts), and the one
// whose code is there is used. "Save logs" names the places of a new version (../src/idrive_places.hpp).
//
// Guards: nothing is touched unless the code at all these places is byte for byte the known one (read through
// /proc/self/as, so a wrong address is an error and no crash). holdUntil() has to be renewed: if the plug-in's thread or
// nbt-aad stops, iDrive has the controller back after kHoldMs. nbt_aad4_app.cpp adds a file that turns all this off for
// good if iDrive goes down soon after it was put in, and the switch <plugin dir>/no-key-hold.
#ifndef NBT_IDRIVE_KEY_HOLD_HPP
#define NBT_IDRIVE_KEY_HOLD_HPP
#include <fcntl.h>
#include <stdint.h>
#include <string.h>
#include <sys/types.h>
#include <unistd.h>
#include "../src/keys_back.hpp"   // MenuTwice

namespace keyhold {
namespace {   // both entries are loaded into one program: each its own copy

const unsigned kHoldMs = 1500;
const unsigned kPostSlot = 7, kDisposeSlot = 7;
enum { kBefore = 2, kCopied = 32, kMaxQueues = 16 };   // table words in front of and behind its start
enum Key { kMenu = 1, kBack = 2, kOption = 3, kMedia = 4, kCom = 5, kMap = 6, kNav = 7, kPush = 8, kUp = 9, kRight = 12, kCom2 = 15 };

typedef void* (*PostFn)(void* queue, void* event);
typedef void (*DisposeFn)(void* event);

struct Range { uintptr_t at; uint32_t size, crc; };
struct Layout {
    const char* name;            // for the log
    const Range* code;           // must be as known
    unsigned codes;
    uintptr_t turn, touch;       // return addresses of the five places
    uintptr_t keys[3];
    uintptr_t threads;           // the list of iDrive's threads: +192 the array, +196 its size
    unsigned threadPart;         // where in a queue object its thread part begins
    struct { uintptr_t queue, thread; } tables[4];   // virtual tables of the queue classes and of their thread parts
};

#ifndef NBT_AAD4_HOST_TEST
// NBTevo_D15252I, 3D1507-490-1508J Build 38
const Range kCode[] = {
    { 0x1503a0, 0x48, 0x21d41921 },    // makes the event
    { 0x150e94, 0x14, 0xd312087e },    // knob turned
    { 0x151258, 0x18, 0xdd1305b3 },    // touch pad
    { 0x1513c8, 0x38, 0xbc959ed0 },    // all keys let go
    { 0x151c78, 0x38c, 0xd0380771 },   // a key
    { 0xac9530, 0x80, 0xad9f5222 },    // the queue's function 7
    { 0xab9280, 0x64, 0xf4cdf057 },    // the thread list
    { 0xacf5f0, 0x2c, 0x1699aa99 },    // the event's function 7
};
// NBTevo_E16382A and NBTevo_E17235A (the same program in both), 3D1511-501-1533C Build 45; "Save logs" of an NBTevo_E16202A shows the same version and places. The places were
// found by "Save logs" in a car and read again in the program: the controller's functions are where they were, the instructions differ only in addresses.
const Range kCode1511[] = {
    { 0x1503a0, 0x48, 0x0320b08b },
    { 0x150e94, 0x14, 0xb68a582d },
    { 0x151258, 0x18, 0x621ba82f },
    { 0x1513c8, 0x38, 0x4a9e93c2 },
    { 0x151c78, 0x38c, 0x050a0b44 },
    { 0xacf2d0, 0x80, 0x1f557abb },
    { 0xabf024, 0x64, 0x86982c02 },
    { 0xad5390, 0x2c, 0x1699aa99 },
};
// NBTevo_C14484J, 3D1503-490-1440H Build 32. Places from an owner's "Save logs"; not read again in the program itself. The controller's functions are the
// same ones 0x28c lower and call the same functions at the same steps. "Save logs" does not print the last one: it stands behind the queue's function 7
// as far as in the two versions above, and the key's function calls 0xb4 behind it, as there. A wrong place only leaves the hold out.
const Range kCode1503[] = {
    { 0x150114, 0x48, 0x5b3c6187 },
    { 0x150c08, 0x14, 0x67e45a80 },
    { 0x150fcc, 0x18, 0x3df4ec1f },
    { 0x15113c, 0x38, 0x76d13fba },
    { 0x1519ec, 0x38c, 0x6c4a505c },
    { 0xab9e60, 0x80, 0x8c4b9c41 },
    { 0xaa9bb0, 0x64, 0x812b8bb7 },
    { 0xabff20, 0x2c, 0x1699aa99 },
};
// NBTevo_E15413A, 3D1511-501-1533B Build 33. Places from an owner's "Save logs"; not read again in the program itself. Everything is where 1533C has it
// except the list of threads and the fourth class's tables, and the key's function calls the same places. The last one is not among the three that
// "Save logs" prints; the key's function calls 0xb4 behind it, as in the others.
const Range kCode1511B[] = {
    { 0x1503a0, 0x48, 0x25740912 },
    { 0x150e94, 0x14, 0xb68a582d },
    { 0x151258, 0x18, 0x621ba82f },
    { 0x1513c8, 0x38, 0x4a9e93c2 },
    { 0x151c78, 0x38c, 0xec130edb },
    { 0xacf2d0, 0x80, 0x1f557abb },
    { 0xabf024, 0x64, 0x59fe9f1b },
    { 0xad5390, 0x2c, 0x1699aa99 },
};
const Layout kLayouts[] = {
    { "3D1507-490-1508J", kCode, sizeof kCode / sizeof kCode[0], 0x150ea8, 0x151270, { 0x151400, 0x151e94, 0x151f04 }, 0x1a40d6c, 24,
      { { 0x1595150, 0x15951cc }, { 0x177e910, 0x177e984 }, { 0x15ea368, 0x15ea3dc }, { 0x181b9d0, 0x181ba44 } } },
    // CHmiAppProcUnit, CHmiProcUnit, CHmiICProcUnit, CA4AProcUnit. A fifth class, CRemotingProcUnit, is left alone
    { "3D1511-501-1533C", kCode1511, sizeof kCode1511 / sizeof kCode1511[0], 0x150ea8, 0x151270, { 0x151400, 0x151e94, 0x151f04 }, 0x1a49650, 24,
      { { 0x159bfa0, 0x159c01c }, { 0x1785db0, 0x1785e24 }, { 0x15f11b0, 0x15f1224 }, { 0x1822f00, 0x1822f74 } } },
    // the fifth class has its thread part 0x78 behind its table in both, so it is told from the other four here too
    { "3D1503-490-1440H", kCode1503, sizeof kCode1503 / sizeof kCode1503[0], 0x150c1c, 0x150fe4, { 0x151174, 0x151c08, 0x151c78 }, 0x1a18904, 24,
      { { 0x157a2c8, 0x157a344 }, { 0x1761040, 0x17610b4 }, { 0x15cee00, 0x15cee74 }, { 0x17fce58, 0x17fcecc } } },
    { "3D1511-501-1533B", kCode1511B, sizeof kCode1511B / sizeof kCode1511B[0], 0x150ea8, 0x151270, { 0x151400, 0x151e94, 0x151f04 }, 0x1a49620, 24,
      { { 0x159bfa0, 0x159c01c }, { 0x1785db0, 0x1785e24 }, { 0x15f11b0, 0x15f1224 }, { 0x1822ed0, 0x1822f44 } } },
};
#endif

const char kOther[] = "another iDrive software", kUnread[] = "this iDrive cannot be read";
struct Queue { void* object; void** table; void* copy[kBefore + kCopied]; };
Queue g_queues[kMaxQueues];
unsigned g_count = 0;
const Layout* g_layout = NULL;
PostFn g_post = NULL;
volatile uint32_t g_until = 0;       // monotonic ms, 0 = not held
volatile bool g_toPhone = false;     // MEDIA, NAV and MAP (TEL) are the phone's too, and MENU unless pressed twice (keys_back.hpp)
volatile bool g_menuTwice = true;    // Settings, "MENU double press"; false: MENU is iDrive's at the first press
nbt::MenuTwice g_menu;               // iDrive's key thread only
volatile uint32_t g_navUntil = 0;    // the same for NAV (and MENU) alone, on iDrive's own screens: it brings the phone back there
volatile uint32_t g_heldKeys = 0;    // a press of these was held back: so is the release
volatile unsigned g_dropped = 0;

uint32_t ms();                       // the includer's clock (namespace keyhold { namespace { ...

inline bool holding() { const uint32_t u = g_until; return u && (int32_t)(ms() - u) < 0; }
inline void holdUntil(bool on) { g_until = on ? (ms() + kHoldMs) | 1u : 0; }
inline bool holdingNav() { const uint32_t u = g_navUntil; return u && (int32_t)(ms() - u) < 0; }
inline void holdNavUntil(bool on) { g_navUntil = on ? (ms() + kHoldMs) | 1u : 0; }

inline bool ours(unsigned key) {
    if (key == kBack || (key >= kPush && key <= kRight)) return true;
    return g_toPhone && (key == kMedia || key == kMap || key == kNav);   // not COM: it is the RADIO button, and iDrive has the radio
}

inline bool drop(uintptr_t from, const uint8_t* event) {
    const Layout& l = *g_layout;
    if (from == l.turn || from == l.touch) return holding();
    if (from != l.keys[0] && from != l.keys[1] && from != l.keys[2]) return false;
    const unsigned key = *reinterpret_cast<const uint32_t*>(event + 16);
    if (key > 31) return false;
    const uint32_t bit = 1u << key;
    const bool held = (g_heldKeys & bit) != 0;       // these three run on one thread of iDrive's
    if (!event[20]) { g_heldKeys &= ~bit; if (key == kMenu) g_menu.release(); return held; }
    if (key == kMenu) {
        if (!held && g_menu.press(ms(), nbt::MenuTwice::kHoldTwiceMs, g_toPhone && g_menuTwice && (holding() || holdingNav()))) { g_heldKeys |= bit; return true; }
        return held;
    }
    g_menu.other();
    if (!held && ((holding() && ours(key)) || (key == kNav && holdingNav()))) { g_heldKeys |= bit; return true; }
    return held;                                     // a repeat goes the way of the first press
}

void* post(void* queue, void* event) __attribute__((noinline));
void* post(void* queue, void* event) {
    const uintptr_t from = reinterpret_cast<uintptr_t>(__builtin_return_address(0));
    if (event && drop(from, static_cast<const uint8_t*>(event))) {
        ++g_dropped;
        reinterpret_cast<DisposeFn>((*reinterpret_cast<void***>(event))[kDisposeSlot])(event);
        return NULL;
    }
    return g_post(queue, event);
}

inline uint32_t crc32(const uint8_t* p, size_t n) {
    uint32_t c = 0xffffffffu;
    while (n--) {
        c ^= *p++;
        for (int k = 0; k < 8; ++k) c = c & 1 ? c >> 1 ^ 0xedb88320u : c >> 1;
    }
    return ~c;
}

// Reads this process through the system, so that an address that is not there is only an error.
class Memory {
public:
    Memory() : fd_(open("/proc/self/as", O_RDONLY)) {}
    ~Memory() { if (fd_ >= 0) close(fd_); }
    bool read(uintptr_t at, void* to, size_t n) const {
#ifdef NBT_AAD4_HOST_TEST
        if (at < 4096) return false;
        memcpy(to, reinterpret_cast<const void*>(at), n);
        return true;
#else
        return fd_ >= 0 && lseek(fd_, (off_t)at, SEEK_SET) != (off_t)-1 && ::read(fd_, to, n) == (ssize_t)n;
#endif
    }
private:
    Memory(const Memory&);
    Memory& operator=(const Memory&);
    int fd_;
};

// What was written before it is seen before what follows, on the other processor too. __sync_synchronize() is nothing with GCC 4.4 for ARM.
inline void barrier() {
#ifdef __arm__
    __asm__ __volatile__("dmb" : : : "memory");
#else
    __sync_synchronize();
#endif
}

// "" when it is in (or was already), else why not. Called on the plug-in's thread, once iDrive is up.
inline const char* install(const Layout& l) {
    if (g_count) return "";
    const Memory mem;
    uint8_t code[0x400];
    for (unsigned i = 0; i < l.codes; ++i) {
        const Range& r = l.code[i];
        if (r.size > sizeof code || !mem.read(r.at, code, r.size)) return kUnread;
        if (crc32(code, r.size) != r.crc) return kOther;
    }
    uintptr_t list = 0;
    uint32_t size = 0;
    if (!mem.read(l.threads + 192, &list, sizeof list) || !mem.read(l.threads + 192 + sizeof list, &size, sizeof size) ||
        !list || !size || size > 512)
        return "no list of threads";
    Queue found[kMaxQueues];
    unsigned n = 0;
    for (uint32_t i = 0; i < size; ++i) {
        uintptr_t thread = 0, threadTable = 0, table = 0;
        if (!mem.read(list + i * sizeof thread, &thread, sizeof thread) || !thread || thread <= l.threadPart ||
            !mem.read(thread, &threadTable, sizeof threadTable) ||
            !mem.read(thread - l.threadPart, &table, sizeof table))
            continue;
        for (unsigned k = 0; k < 4; ++k) {
            if (threadTable != l.tables[k].thread || !threadTable) continue;
            if (table != l.tables[k].queue) return "already held by the other entry, or not as known";
            if (n == kMaxQueues) return "too many queues";
            found[n].object = reinterpret_cast<void*>(thread - l.threadPart);
            found[n].table = reinterpret_cast<void**>(table);
            if (!mem.read(table - kBefore * sizeof(void*), found[n].copy, sizeof found[n].copy)) return "no table";
            void* f = found[n].copy[kBefore + kPostSlot];
            if (n && f != found[0].copy[kBefore + kPostSlot]) return "two kinds of queues";
            ++n;
            break;
        }
    }
    if (!n) return "no queue found";
    g_layout = &l;
    g_post = reinterpret_cast<PostFn>(found[0].copy[kBefore + kPostSlot]);
    for (unsigned i = 0; i < n; ++i) {
        g_queues[i] = found[i];
        g_queues[i].copy[kBefore + kPostSlot] = reinterpret_cast<void*>(&post);
    }
    barrier();   // the tables are complete before iDrive's threads can find them
    for (unsigned i = 0; i < n; ++i)
        *reinterpret_cast<void** volatile*>(g_queues[i].object) = g_queues[i].copy + kBefore;   // one word: at once or not
    g_count = n;
    return "";
}

// The one whose code this iDrive has. Only that one's queues are looked for.
template <unsigned N> inline const char* install(const Layout (&all)[N]) {
    const char* why = "";
    for (unsigned i = 0; i < N; ++i) {
        why = install(all[i]);
        if (strcmp(why, kOther) && strcmp(why, kUnread)) return why;
    }
    return why;
}

// Before the library goes: the queues get their own tables back.
inline void remove() {
    g_until = 0;
    g_navUntil = 0;
    for (unsigned i = 0; i < g_count; ++i) {
        void** volatile* t = reinterpret_cast<void** volatile*>(g_queues[i].object);
        if (*t == g_queues[i].copy + kBefore) *t = g_queues[i].table;
    }
    g_count = 0;
}

}  // namespace
}  // namespace keyhold
#endif
