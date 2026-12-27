#pragma once
// The float parameter events (lane 261128d): nGZEvent::cScalarEvent<float, 0xbb22dd17> (vtable 0xdb07f4, 8 bytes),
// cVectorEvent<cVector<2, float>, 0x9b5b3300> (0xdb2bc8, 0xc bytes) and cVectorEvent<cVector<3, float>, 0x7b5b330c>
// (0xdb5e70, 0x10 bytes), the float, float2 and float3 the materials' parameter queries fill (the float4 one is
// gz/cVector4fEvent.h). Event bodies on nGZEvent::cIEventHeader, seven slots as cVector4fEvent's: the deleting
// destructor, the copy (slots 1 and 2, one body), the event type, the size and the size past the vtable, and a copy
// built in caller memory.
//
// Our code builds them with our compiler's tables (vtable pairs, tests/vt_pairs.cpp). The game's tables are still stored
// by game code and by our hand-built callers through ts2_rva_db07f4 and the others (an image-free program: aliased to
// our tables, standalone/owned_statics.cpp). The slots only one of these classes has are hooked to the adapters below
// (src/hook/tables/cFloatEvents.cpp); the folded ones (each listed below) stay game code on the game's objects.
#include "game/owned.h"
#include "gz/cIEventHeader.h"

#include <cstddef>
#include <cstdint>

TS2_OWNED_STATIC(const OwnedVTable, db07f4); // cScalarEvent<float>, for hand-built events
TS2_OWNED_STATIC(const OwnedVTable, db2bc8); // cVectorEvent<cVector<2, float>>
TS2_OWNED_STATIC(const OwnedVTable, db5e70); // cVectorEvent<cVector<3, float>>

namespace nGZEvent {

// cScalarEvent<float>: slots 0 folded 0x154ce0 (frees 8), 1/2 folded 0x155080, 3 0x269b90, 4 folded 0x1559c0 (8),
// 5 folded 0x155a00 (4), 6 0x25b110.
class cFloatEvent : public cIEventHeader {
public:
    static constexpr uint32_t kGameVTable = 0xdb07f4;
    static constexpr uint32_t kType = 0xbb22dd17;
    static const void *OwnVTable(); // ours (a vtable pair, tests/vt_pairs.cpp)

    explicit cFloatEvent(float value) : mValue(value) {}
    // For a query that fills the value (zero where the original leaves it unset).
    cFloatEvent() : mValue(0.0f) {}
    ~cFloatEvent() override {}
    cIEventHeader *Assign(const cIEventHeader *other) override; // the original is void
    cIEventHeader *CopyFrom(const cIEventHeader *other) override;
    uint32_t GetEventType() const override;
    uint32_t GetSize() const override;
    uint32_t GetBodySize() const override;
    cIEventHeader *CloneInto(void *memory) const override; // memory is never null; the original is void

    float mValue; // +4
};
static_assert(sizeof(cFloatEvent) == 8, "cFloatEvent layout");
static_assert(offsetof(cFloatEvent, mValue) == 4, "cFloatEvent layout");

// cVectorEvent<cVector<2, float>>: slots 0 folded 0x291930 (frees 0xc), 1/2 folded 0x1a8cf0, 3 0x293f50, 4 folded
// 0x2919e0 (0xc), 5 folded 0x1559c0 (8), 6 0x2919c0.
class cVector2fEvent : public cIEventHeader {
public:
    static constexpr uint32_t kGameVTable = 0xdb2bc8;
    static constexpr uint32_t kType = 0x9b5b3300;
    static const void *OwnVTable();

    cVector2fEvent(float x, float y) : mValue{x, y} {}
    ~cVector2fEvent() override {}
    cIEventHeader *Assign(const cIEventHeader *other) override;
    cIEventHeader *CopyFrom(const cIEventHeader *other) override;
    uint32_t GetEventType() const override;
    uint32_t GetSize() const override;
    uint32_t GetBodySize() const override;
    cIEventHeader *CloneInto(void *memory) const override;

    float mValue[2]; // +4
};
static_assert(sizeof(cVector2fEvent) == 0xc, "cVector2fEvent layout");
static_assert(offsetof(cVector2fEvent, mValue) == 4, "cVector2fEvent layout");

// cVectorEvent<cVector<3, float>>: slots 0 0x2cbc10 (frees 0x10), 1/2 0x2d1090, 3 0x2e3680, 4 folded 0x1561d0 (0x10),
// 5 folded 0x2919e0 (0xc), 6 0x2d2a50.
class cVector3fEvent : public cIEventHeader {
public:
    static constexpr uint32_t kGameVTable = 0xdb5e70;
    static constexpr uint32_t kType = 0x7b5b330c;
    static const void *OwnVTable();

    cVector3fEvent(float x, float y, float z) : mValue{x, y, z} {}
    ~cVector3fEvent() override {}
    cIEventHeader *Assign(const cIEventHeader *other) override;
    cIEventHeader *CopyFrom(const cIEventHeader *other) override;
    uint32_t GetEventType() const override;
    uint32_t GetSize() const override;
    uint32_t GetBodySize() const override;
    cIEventHeader *CloneInto(void *memory) const override;

    float mValue[3]; // +4
};
static_assert(sizeof(cVector3fEvent) == 0x10, "cVector3fEvent layout");
static_assert(offsetof(cVector3fEvent, mValue) == 4, "cVector3fEvent layout");

// The hooked slots of the game's tables (the bodies only one of these classes has).
struct cFloatEventsAdapters {
    static uint32_t __fastcall FloatEventType(const cFloatEvent *self, void *);
    static cIEventHeader *__fastcall FloatCloneInto(const cFloatEvent *self, void *, void *memory);
    static uint32_t __fastcall Vector2EventType(const cVector2fEvent *self, void *);
    static cIEventHeader *__fastcall Vector2CloneInto(const cVector2fEvent *self, void *, void *memory);
    static cVector3fEvent *__fastcall Vector3DeletingDestructor(cVector3fEvent *self, void *, uint32_t flags);
    static cIEventHeader *__fastcall Vector3Assign(cVector3fEvent *self, void *, const cIEventHeader *other);
    static uint32_t __fastcall Vector3EventType(const cVector3fEvent *self, void *);
    static cIEventHeader *__fastcall Vector3CloneInto(const cVector3fEvent *self, void *, void *memory);
};

} // namespace nGZEvent

extern "C" const OwnedVTable ts2_cFloatEvent_vftable, ts2_cVector2fEvent_vftable, ts2_cVector3fEvent_vftable;
inline const void *nGZEvent::cFloatEvent::OwnVTable() { return &ts2_cFloatEvent_vftable; }
inline const void *nGZEvent::cVector2fEvent::OwnVTable() { return &ts2_cVector2fEvent_vftable; }
inline const void *nGZEvent::cVector3fEvent::OwnVTable() { return &ts2_cVector3fEvent_vftable; }
