// SPDX-License-Identifier: GPL-3.0-only
// NBT-Project (2026-11-15): requests to the original HU_NBT's audio ConnectionMaster, FBlock 0x03, as HmiMain3D sends them.
#ifndef MOST_CONNMASTER_HPP
#define MOST_CONNMASTER_HPP

#include "most/msg.hpp"
#include <stdint.h>

namespace nbt {
namespace most {
namespace connmaster {

const uint8_t  kFBlock     = 0x03;
const uint16_t kFktBuild   = 0x053;   // BuildHighSyncConnection  (HmiMain3D request builder 0x8b832e6)
const uint16_t kFktRemove  = 0x054;   // RemoveHighSyncConnection (0x8b83258)
const uint16_t kFktNotify  = 0x001;   // who is told when a property changes
const uint16_t kFktTable   = 0xC03;   // HighSyncConnectionTable  (property)
const uint8_t  kOpStartResultAck = 0x6, kOpSet = 0x0, kOpResultAck = 0xD, kOpErrorAck = 0x9, kOpError = 0xF;

// The browser audio connections (EAudioSource 0x53/0x54/0x55 -> ConnID, table 0x9879224): front, rear 1, rear 2.
const uint16_t kConnBrowserFront = 0xB8;

// Build (build=true) or remove a connection: StartResultAck, payload big-endian { u16 senderHandle, u16 connId }.
// dst / inst come from the DSYSMOSTServer registry; src 0 and hdrTag 0xFFFF are filled in by Client::send.
inline Msg connectionRequest(bool build, uint16_t dst, uint8_t inst, uint16_t handle, uint16_t conn) {
    Msg m;
    m.txType = 0; m.varTag = 1; m.varVal = 0;   // eTransmissionTXControl, as nbt_hwvideo sends (vehicle-tested)
    m.dst = dst; m.src = 0;
    m.fblock = kFBlock; m.inst = inst;
    m.fkt = build ? kFktBuild : kFktRemove;
    m.opType = kOpStartResultAck;
    m.hdrTag = 0xFFFFu;
    m.data.push_back((uint8_t)(handle >> 8));
    m.data.push_back((uint8_t)handle);
    m.data.push_back((uint8_t)(conn >> 8));
    m.data.push_back((uint8_t)conn);
    return m;
}

// "Tell me too what is connected": our address `me` goes onto the list for this one property, or off it. The answer is the table's Status
// as it is now, and then one with each change. A plain Get of the table is refused (error 05, original NBT, car 2026-11-17).
inline Msg tableNotify(bool on, uint16_t dst, uint8_t inst, uint16_t me) {
    Msg m;
    m.txType = 0; m.varTag = 1; m.varVal = 0;
    m.dst = dst; m.src = 0;
    m.fblock = kFBlock; m.inst = inst;
    m.fkt = kFktNotify;
    m.opType = kOpSet;
    m.hdrTag = 0xFFFFu;
    m.data.push_back(on ? 0x01 : 0x02);
    m.data.push_back((uint8_t)(me >> 8));
    m.data.push_back((uint8_t)me);
    m.data.push_back((uint8_t)(kFktTable >> 8));
    m.data.push_back((uint8_t)kFktTable);
    return m;
}

// ResultAck payload: u16 senderHandle, big-endian. -1 when too short.
inline int resultAckHandle(const uint8_t* d, size_t n) { return n >= 2 ? (int)(d[0] << 8 | d[1]) : -1; }

} // namespace connmaster
} // namespace most
} // namespace nbt

#endif
