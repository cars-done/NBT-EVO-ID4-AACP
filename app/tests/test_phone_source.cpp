// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Host test: phone_source.hpp with the real MOST client on the fake DsiClient. When the phone starts to play and the car is on the radio, the car
// is asked once for the phone's source, and never otherwise: not when it is there already, when the driver chooses, in a call, when switched off.
#undef NDEBUG
#include "phone_source.hpp"
#include "carplay_sound.hpp"
#include "most_fixture.hpp"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string>
#include <unistd.h>

using namespace nbt;
using namespace nbt::most;

static const uint16_t kMaster = 0x100E, kMe = 0x205D;
static uint16_t g_handle;
static size_t g_at;
static int g_looked;   // how often the car was asked to tell us its table,
static int g_off;      // and not to any more

static void registry(uint16_t address) {
    std::vector<uint8_t> p;
    putLe32(p, address ? 2 : 1);
    putLe16(p, 0x2021); putLe16(p, 0x5200);
    if (address) { putLe16(p, address); putLe16(p, 0x0300); }
    fake_dsi::data(kAttrRegistry, &p[0], (uint32_t)p.size());
}
static void from03(uint16_t fkt, uint8_t op, const std::vector<uint8_t>& d) {
    Msg m;
    m.txType = 1; m.varTag = 2; m.varVal = 0; m.dst = kMe; m.src = kMaster;
    m.fblock = 3; m.inst = 0; m.fkt = fkt; m.opType = op; m.hdrTag = 33; m.data = d;
    const std::vector<uint8_t> f = buildMessage(m);
    fake_dsi::data(kInfoMessage, &f[0], (uint32_t)f.size());
}
static void comm(int state) { std::vector<uint8_t> p; putLe32(p, (uint32_t)state); fake_dsi::data(kAttrCommState, &p[0], (uint32_t)p.size()); }
static void table(const char* hex) {
    std::vector<uint8_t> d(2, 0);
    for (; *hex; hex += 2) { char b[3] = { hex[0], hex[1], 0 }; d.push_back((uint8_t)strtoul(b, NULL, 16)); }
    from03(0xC03, kOpStatus, d);
}
static std::vector<uint8_t> answer(uint16_t handle, int extra = -1) {
    std::vector<uint8_t> d;
    d.push_back((uint8_t)(handle >> 8)); d.push_back((uint8_t)handle);
    if (extra >= 0) d.push_back((uint8_t)extra);
    return d;
}
// requests since the last call. Each can only be: build the phone's source, or tell us the table or not any more (counted apart)
static int asked() {
    int n = 0;
    const std::vector<fake_dsi::Call> c = fake_dsi::snapshot();
    for (; g_at < c.size(); ++g_at) {
        if (c[g_at].kind != fake_dsi::Call::kRequest || c[g_at].id != kReqProcessMessage) continue;
        Msg m;
        assert(parseMessage(&c[g_at].payload[4], c[g_at].payload.size() - 4, m));
        assert(m.dst == kMaster && m.src == kMe && m.fblock == 3 && m.inst == 0);
        if (m.fkt == 0x001) {                          // byte for byte what an original NBT takes
            const uint8_t d[5] = { m.data[0], kMe >> 8, kMe & 0xFF, 0x0C, 0x03 };
            assert(m.opType == kOpSet && m.data == std::vector<uint8_t>(d, d + 5) && (d[0] == 1 || d[0] == 2));
            ++(d[0] == 1 ? g_looked : g_off);
            continue;
        }
        assert(m.fkt == 0x053 && m.opType == kOpStartResultAck);
        assert(m.data.size() == 4 && m.data[0] == 0x4B && m.data[2] == 0 && m.data[3] == 0xC7);
        g_handle = (uint16_t)(m.data[0] << 8 | m.data[1]);
        ++n;
    }
    return n;
}

struct Rig {
    Client c;
    PhoneSource s;
    Rig(bool ask = true, uint16_t address = kMaster) {
        fake_dsi::reset();
        g_at = 0;
        g_looked = g_off = 0;
        assert(s.attach(c, ask));
        most_fixture::startClient(c);
        registry(address);
        asked();
    }
    int until(uint32_t from, uint32_t to) { for (uint32_t t = from; t <= to; t += 250) s.service(t); return asked(); }   // main's round
};

int main() {
    {   // issue 58: RADIO, the phone pauses; Android Auto again, the phone plays and the car does not follow
        Rig r;
        table("00c700");
        r.s.playing(2);
        assert(r.until(1000, 5000) == 0);              // the phone's source already
        table(""); table("000100");                    // RADIO
        assert(r.until(5250, 6000) == 0);
        r.s.playing(3);
        assert(r.until(6250, 20000) == 0);             // the driver listens to the radio
        r.s.playing(2);
        assert(r.until(20250, 21000) == 0);            // it may still change by itself
        assert(r.until(21250, 21250) == 1);
        from03(0x053, kOpResultAck, answer(g_handle));
        table(""); table("00c700");
        r.s.playing(2);
        assert(r.until(21500, 60000) == 0);
        table("000100");                               // RADIO again, and the phone goes on playing: the driver's choice stays
        r.s.playing(2);
        assert(r.until(60250, 90000) == 0);
    }
    {   // the car follows by itself; the phone pauses again at once; the driver chooses another source meanwhile; the phone is gone
        Rig r;
        table("000100");
        r.s.playing(2); assert(r.until(1000, 1500) == 0); table("00c700"); assert(r.until(1750, 30000) == 0);
        table("000100");
        r.s.playing(3); r.s.playing(2); assert(r.until(31000, 31500) == 0); r.s.playing(3); assert(r.until(31750, 60000) == 0);
        r.s.playing(2); assert(r.until(61000, 61500) == 0); table("00bb00"); assert(r.until(61750, 90000) == 0);
        r.s.playing(3); r.s.playing(2); assert(r.until(91000, 91500) == 0); r.s.ended(); assert(r.until(91750, 120000) == 0);
    }
    {   // a new session that plays at once counts, also with no source at all
        Rig r;
        table("");
        r.s.playing(2);
        assert(r.until(1000, 2000) == 1);
        from03(0x053, kOpResultAck, answer(g_handle));
        r.s.ended();
        table("000100");
        r.s.playing(2);
        assert(r.until(3000, 4000) == 1);
    }
    {   // not in a call, an announcement or CarPlay's own sound; after it, if it is soon over
        const char* const over[] = { "00010400900000", "00010400240000", "00010400b80000", "00900000" };
        for (int i = 0; i < 4; ++i) {
            Rig r;
            table(over[i]);
            r.s.playing(2);
            assert(r.until(1000, 9000) == 0);
            table("000100");
            assert(r.until(9250, 9250) == 1);
        }
        Rig r;
        table(over[0]);
        r.s.playing(2);
        assert(r.until(1000, 22000) == 0);
        table("000100");
        assert(r.until(22250, 60000) == 0);            // too long ago
    }
    {   // refused, as while the phone's Bluetooth is not there yet: three times in all. Somebody else's answers do not count
        Rig r;
        table("000100");
        r.s.playing(2);
        assert(r.until(1000, 2000) == 1);
        from03(0x053, kOpResultAck, answer(0x1234));
        from03(0x053, kOpErrorAck, answer(g_handle, 0x42));
        assert(r.until(2250, 4750) == 0);
        assert(r.until(5000, 5000) == 1);
        from03(0x053, kOpErrorAck, answer(g_handle, 0x42));
        assert(r.until(5250, 8000) == 1);              // and now no answer at all
        assert(r.until(8250, 60000) == 0);
        r.s.playing(3); r.s.playing(2);                // the next time it is tried again
        assert(r.until(61000, 62000) == 1);
    }
    {   // no answer: three times, and again when the phone plays. Without a source, or a ConnectionMaster, nothing else is asked
        Rig r;
        assert(r.until(0, 30000) == 0 && g_looked == 3);
        from03(0x001, kOpError, std::vector<uint8_t>(1, 5));
        r.s.playing(2);
        assert(r.until(31000, 60000) == 0 && g_looked == 6);
        Rig n(true, 0);
        table("000100");
        n.s.playing(2);
        assert(n.until(1000, 40000) == 0 && !g_looked);
        n.s.stop();
        assert(asked() == 0 && !g_off);
        Rig f(true, 0x205E);                            // not where a ConnectionMaster was ever seen: nothing leaves
        f.s.playing(2);
        assert(f.until(1000, 40000) == 0 && !g_looked);
    }
    {   // issue 58, the other way: a cold start with the radio on. Asked at the start, the car names the radio before the phone plays
        Rig r;
        assert(r.until(0, 0) == 0 && g_looked == 1);
        table("000100");
        assert(r.until(250, 30000) == 0 && g_looked == 1);
        r.s.playing(2);
        assert(r.until(30250, 31000) == 0);
        assert(r.until(31250, 31250) == 1);
        from03(0x053, kOpResultAck, answer(g_handle));
        table("00c700");
        r.s.ended(); r.s.playing(2);
        assert(r.until(31500, 90000) == 0 && g_looked == 1);
        Rig q;                                          // the phone plays at once, and the first answer is lost
        q.s.playing(2);
        assert(q.until(1000, 3250) == 0 && g_looked == 2);
        table("000100");
        assert(q.until(3500, 3500) == 1);
        q.s.stop();                                     // the end: taken back, and nothing after it
        assert(asked() == 0 && g_off == 1 && q.until(3750, 30000) == 0 && g_looked == 2);
    }
    {   // MOST away and back, or a ConnectionMaster at another address: asked again, and what was known counts no more
        Rig r;
        comm(kCommStateOk);
        assert(r.until(0, 0) == 0 && g_looked == 1);
        table("000100");
        comm(1);
        r.s.playing(2);
        assert(r.until(250, 5000) == 0 && g_looked == 1);
        comm(kCommStateOk);
        assert(r.until(5250, 9000) == 0 && g_looked == 3);      // the radio of before is not taken for the one of now
        table("00c700");
        assert(r.until(9250, 60000) == 0 && g_looked == 3);
        registry(0);                                    // the registry without it for a moment: still on its list
        assert(r.until(60250, 61000) == 0 && g_looked == 3);
        registry(kMaster);
        assert(r.until(61250, 70000) == 0 && g_looked == 3);
    }
    {   // NBT_PLAY_SOURCE=0: only the log, and the client would not even send it
        char path[] = "/tmp/phonesourceXXXXXX";
        const int log = mkstemp(path);
        assert(log >= 0);
        Rig r(false);
        fflush(stdout);
        const int out = dup(1);
        assert(out >= 0 && dup2(log, 1) == 1);
        table("00c700"); table("00c700"); table(""); table("000100"); table("00010400b80000c707");
        r.s.playing(2);
        const int n = r.until(1000, 30000);
        fflush(stdout);
        dup2(out, 1); close(out); close(log);
        std::string ours;
        char text[400];
        FILE* f = fopen(path, "r");
        assert(f);
        while (fgets(text, sizeof text, f)) if (!strncmp(text, "[Sound]", 7)) ours += text;   // not the client's own lines
        fclose(f);
        unlink(path);
        assert(ours == "[Sound] the car's sources: 0c7 plays\n[Sound] the car's sources: none\n[Sound] the car's sources: 001 plays\n"
                       "[Sound] the car's sources: 001 muted 0b8 plays 0c7 ?\n");
        assert(n == 0 && !g_looked && !r.c.send(connmaster::tableNotify(true, kMaster, 0, kMe)) && !r.c.send(connmaster::connectionRequest(true, kMaster, 0, 0x4B00, 0xC7)));
    }
    {   // beside CarPlay's own sound on the same client: each takes only its own answers
        fake_dsi::reset();
        g_at = 0;
        Client c; CarplaySound cp; PhoneSource ps;
        assert(cp.attach(c, "/tmp/phonesource-none", NULL, NULL) && ps.attach(c, true));
        most_fixture::startClient(c);
        registry(kMaster);
        asked();
        table("000100");
        ps.playing(2);
        ps.service(1000); ps.service(2000);
        assert(asked() == 1);
        from03(0x053, kOpResultAck, answer(g_handle));
        cp.service(2100); ps.service(2100);
        assert(asked() == 0 && !cp.ours());
    }
    printf("[PASS] test_phone_source\n");
    return 0;
}
