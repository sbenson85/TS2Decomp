#pragma once
#include "game/owned.h"

#include <cstddef>
#include <cstdint>

// Game globals written by cTSNeighborhoodConstants::Load (0x47a630) and read by cTSNeighborhood / cTSNeighborhoodDebug.
TS2_OWNED_STATIC(int32_t, 10daa30); // new family start hour
TS2_OWNED_STATIC(float, 10daa34);   // perfect family friend count
TS2_OWNED_STATIC(float, 10daa38);   // weight of lot size in overall score
TS2_OWNED_STATIC(int32_t, 10daa3c); // fill value for layout history
TS2_OWNED_STATIC(float, 10daa40);   // yard score multiplier
TS2_OWNED_STATIC(int32_t, 10daa44); // upkeep penalty per dirty object
TS2_OWNED_STATIC(int32_t, 10daa48); // upkeep penalty per broken object

namespace ts_neighborhood_constants {
inline int32_t &NewFamilyStartHour() { return ts2_rva_10daa30; }
inline float &PerfectFamilyFriendCount() { return ts2_rva_10daa34; }
inline float &LotSizeWeight() { return ts2_rva_10daa38; }
inline int32_t &LayoutHistoryFillValue() { return ts2_rva_10daa3c; }
inline float &YardScoreMultiplier() { return ts2_rva_10daa40; }
inline int32_t &DirtyObjectUpkeepPenalty() { return ts2_rva_10daa44; }
inline int32_t &BrokenObjectUpkeepPenalty() { return ts2_rva_10daa48; }
} // namespace ts_neighborhood_constants

// cTSConstantsClient (vtable 0xdcd934, 0xc bytes), the base of the tuning-constant clients: +4 its table, +8 its table
// id (16 bits, slot 1), +0xa a byte (slot 2). cTSSimSystem builds the two game subclasses (src/ts/cTSSimSystem.cpp).
class cTSConstantsClient {
public:
    static constexpr uint32_t kVTable = 0xdcd934;

    cTSConstantsClient() = default;
    // Slot 0, 0x4df3d0 (19 bytes): the persist segment the table is read from: slot 24 of TSGlobals(), then slot 6 of
    // its object-def table.
    virtual void *GetSegment();
    // Slot 1: returns the 16-bit table id at +8.
    virtual uint16_t GetTableId();
    // Slot 2, 0x4df450 (4 bytes, not hookable): returns the byte at +0xa.
    virtual uint8_t GetFlag();
    // Slot 3: loads the constants table.
    virtual void Load();
    // Slot 4: deleting destructor.
    virtual ~cTSConstantsClient();

    // 0x4df1b0 (7 bytes), the destructor body the subclasses' deleting destructors call: restores the base vtable.
    void Destruct();

    void *mTable = nullptr; // +4
    uint16_t mTableId = 0;  // +8
    uint8_t mFlag = 0;      // +0xa
    uint8_t mPadB = 0;      // +0xb
};
static_assert(sizeof(cTSConstantsClient) == 0xc);
static_assert(offsetof(cTSConstantsClient, mTable) == 4);
static_assert(offsetof(cTSConstantsClient, mTableId) == 8);
static_assert(offsetof(cTSConstantsClient, mFlag) == 0xa);

// cTSNeighborhoodConstants (vtable 0xdc2ef8, 7 slots, 0x28 bytes), the neighbourhood's tuning constants. Fields: +0xc
// loaded (byte; slot 3, 0x47a630, loads them from the float-constants table), +0x10..+0x18 three money/grade values
// (ids 0..2), +0x1c..+0x24 three float factors (ids 3..5: rental deposit factor, business rank multiplier, employee
// wage multiplier).
class cTSNeighborhoodConstants : public cTSConstantsClient {
public:
    static constexpr uint32_t kVTable = 0xdc2ef8;
    static constexpr uint32_t kObjectSize = 0x28;

    cTSNeighborhoodConstants() = default;
    // Slot 3, 0x47a630: builds a cTSFloatConstants on the stack, loads it from the segment slot 0 gives (instance: slot 1's
    // 16 bit id), reads 13 named constants (defaults when missing, added to the table): the +0x10..+0x18 values and the
    // +0x1c..+0x24 factors, then seven game globals (0x10daa30..0x10daa48: start hour, friend count, lot size weight, layout
    // fill, yard multiplier, dirty and broken upkeep penalties), hands three to the cached singleton C (slots 48, 50, 52),
    // saves the table back when it changed and the segment says (its slot 9) it can be written, and sets the loaded byte.
    void Load() override;
    // Slot 4, 0x417060 (ret 4): destructor body (restores the vtable, runs the base destructor body) and frees when
    // flags & 1.
    ~cTSNeighborhoodConstants() override;
    // Slot 5, 0x474100 (ret 8): loads the constants first when not loaded (slot 3); ids 3, 4, 5 copy the float at
    // +0x1c, +0x20, +0x24 into *out and return true (al); other ids return false.
    virtual bool GetFloat(uint32_t id, float *out);
    // Slot 6, 0x4740a0 (ret 8): the same for ids 0, 1, 2 and the words at +0x10, +0x14, +0x18.
    virtual bool GetValue(uint32_t id, uint32_t *out);

    cTSNeighborhoodConstants *DeletingDestructor(uint32_t flags);

    uint8_t mLoaded = 0;   // +0x0c
    uint8_t mPadD[3] = {}; // +0x0d
    int32_t mValues[3] = {}; // +0x10 (ids 0..2)
    float mFloats[3] = {};   // +0x1c (ids 3..5)

private:
    void EnsureLoaded();
};
static_assert(sizeof(cTSNeighborhoodConstants) == cTSNeighborhoodConstants::kObjectSize);
static_assert(offsetof(cTSNeighborhoodConstants, mLoaded) == 0x0c);
static_assert(offsetof(cTSNeighborhoodConstants, mValues) == 0x10);
static_assert(offsetof(cTSNeighborhoodConstants, mFloats) == 0x1c);

// Non-virtual hook adapters so RVA hooks never re-dispatch through the slot they replace.
struct cTSConstantsClientAdapters {
    static void __fastcall Destruct(cTSConstantsClient *self, void *);
    static void *__fastcall GetSegment(cTSConstantsClient *self, void *);
};

struct cTSNeighborhoodConstantsAdapters {
    static void __fastcall Load(cTSNeighborhoodConstants *self, void *);
    static cTSNeighborhoodConstants *__fastcall DeletingDestructor(cTSNeighborhoodConstants *self, void *, uint32_t flags);
    static bool __fastcall GetFloat(cTSNeighborhoodConstants *self, void *, uint32_t id, float *out);
    static bool __fastcall GetValue(cTSNeighborhoodConstants *self, void *, uint32_t id, uint32_t *out);
};
