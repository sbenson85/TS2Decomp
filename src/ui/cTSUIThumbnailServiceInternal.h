#pragma once
// What the files of cTSUIThumbnailService share: the services it works with and small helpers around buffers and answers.
#include "gz/cGZBuffer.h"
#include "gz/cIGZBuffer.h"
#include "gz/cIGZCOM.h"
#include "gz/cIGZPersistResourceManager.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/ServiceGetters.h"
#include "rz/StaticGetters.h"
#include "ts/cTSPersistSystem.h"

#include <cstdint>

namespace thumbsvc {

using BufferRef = cRZAutoRefCount<cIGZBuffer>;

constexpr uint32_t kLockWrite = 0x8010;
constexpr uint32_t kLockFill = 0x8001;

constexpr uint32_t kPersistResourceIid = 0x456b8f1d; // cIGZPersistResource

// The messages the service listens to.
constexpr uint32_t kMessageNeighborhoodAdded = 0xc3;       // string: the neighbourhood's file prefix
constexpr uint32_t kMessageMainNeighborhoodRemoved = 0xc4; // string: the prefix; its attached neighbourhoods go with it
constexpr uint32_t kMessageNeighborhoodRemoved = 0xc6;     // data 1: the neighbourhood's number
constexpr uint32_t kMessageServiceStart = 0xcd;
constexpr uint32_t kMessageLoad = 0x2bea2063;              // another neighbourhood or lot is about to load (cTSAppFW)
// Sent for a lot to be loaded or reloaded (the control panel's and the standard actions' requests). DoMessage
// (0x725cb2) forgets the neighbourhoods' pictures, as for kMessageLoad.
constexpr uint32_t kMessageNeighborhoodsChanged = 0x2f90ce2e;

// The state an object is shown in when nobody names one.
constexpr uint32_t kFieldDefaultState = 0xcc;

// Results of which only the low byte is an answer.
inline bool Byte(uint32_t value) { return static_cast<uint8_t>(value) != 0; }

inline cIGZPersistResourceManager *ResourceManager()
{
    return CachedService<cIGZPersistResourceManager, ts2_rva_10f51a8, 0x056b906e, 0x656b8efc>();
}

inline cITSPersistSystem *PersistSystem()
{
    return CachedService<cITSPersistSystem, ts2_rva_10faf6c, 0x056b906e, 0x9af5e924>();
}

inline bool CreateBuffer(BufferRef &buffer)
{
    return Byte(GZCOM()->GetClassObject(cGZBuffer::kClassId, cIGZBuffer::kIid, buffer.AsPPVoid()));
}

inline bool InitLike(cIGZBuffer *buffer, uint32_t width, uint32_t height, cIGZBuffer *source)
{
    const cGZColorType type = source->GetNativeColorType();
    return buffer->Init(width, height, type.format, type.bits);
}

} // namespace thumbsvc
