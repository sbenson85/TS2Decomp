// Differential tests for cTSAttractionManager (src/ts/cTSAttractionManager.cpp, lane 261222zf), every function of the class:
//   0x458dc0 Create, 0x45a000 QueryInterface (thunk 0x45a027), 0x458d40 the deleting destructor (thunk 0x458d33),
//   0x4590d0 Init, 0x45a0d0 Shutdown, 0x458f30 GetTurnOns, 0x458e80 GetTurnOffs, 0x459040 GetFlaggedAttractions,
//   0x458fe0 GetAvailableAttractions, 0x458e60 GetAttraction, 0x45a030 SetFlag.
// Original side: a manager the game's factory built, through the game's vtables; ours: one ours built, through ours. The
// globals, the neighbour manager and the neighbour are fakes; the installed products are the cached option mask (never 0,
// so nothing is asked for it).
//
// SetFlag is tried with the 16 flags a word has (the catalogue's are 1 to 16): for a 17th, our compiler sets bit 0 with a
// 16-bit `bts` where the original's 32-bit one sets none.
//
// Not compared: the two padding bytes at +0x0e of an attraction, which the original leaves as the stack had them.
#include "sided_object.h"
#include "ts_services_fixture.h"

#include "ifaces/cITSGlobalsStub.h"
#include "ifaces/cITSNeighborManagerStub.h"
#include "ifaces/cITSNeighborStub.h"
#include "ts/cTSAttractionManager.h"

#include <cstdlib>
#include <random>

namespace {

using namespace sided;
using Manager = cTSAttractionManager;

constexpr Face kPrimary{0, Manager::kVTable}, kRefCount{4, Manager::kRefCountVTable};
constexpr size_t kAttractions = 34;

const vtpair::Entry kVtPairs[] = {
    {"cTSAttractionManager", Manager::kVTable, &Manager::OwnVTable},
    {"cTSAttractionManager+4", Manager::kRefCountVTable, &Manager::OwnRefCountVTable},
};
REGISTER_VT_PAIRS(kVtPairs);

void *Create(int side)
{
    return side == 0 ? Game<void *(__cdecl *)()>(0x458dc0)() : static_cast<void *>(Manager::Create());
}
void *CreateFilled(int side)
{
    void *const manager = Create(side);
    CallSlot<bool>(manager, 3);
    return manager;
}

void AddText(Blob &b, const char *text)
{
    b.push_back(uint32_t(std::strlen(text)));
    for (; *text; ++text) b.push_back(uint8_t(*text));
}

void State(Blob &b, const void *object)
{
    const auto *const manager = static_cast<const Manager *>(object);
    b.push_back(manager->mRefCount);
    b.push_back(uint32_t(manager->mAttractions.size()));
    b.push_back(uint32_t(manager->mAttractions.capacity()));
    for (const cTSAttraction &a : manager->mAttractions) {
        b.insert(b.end(), {a.mIndex, a.mFlag, uint16_t(a.mTurnOnData), uint16_t(a.mTurnOffData), a.mNameTable, a.mNameString,
                           a.mNameGroup, a.mIcon, a.mOptionMask});
        AddText(b, a.mDebugName);
    }
}

// The attractions of `out`, by their place in the catalogue.
void AddFound(Blob &b, const void *object, const cTSAttractionPtrVector &out)
{
    const cTSAttraction *const first = static_cast<const Manager *>(object)->mAttractions.data();
    b.push_back(uint32_t(out.size()));
    b.push_back(uint32_t(out.capacity()));
    for (const cTSAttraction *a : out) b.push_back(a ? uint32_t(a - first) : 0xffffu);
}

template <class T> struct CellScope {
    T *const cell;
    const T saved;
    CellScope(uint32_t rva, T value) : cell(GameAddress<T>(rva)), saved(*cell) { *cell = value; }
    ~CellScope() { *cell = saved; }
    CellScope(const CellScope &) = delete;
    CellScope &operator=(const CellScope &) = delete;
};

Blob *gLog; // what the fakes are asked

#define ATTRACTION_UNASKED [[noreturn]] void Unasked(const char *, const char *) const { std::abort(); }

struct FakeNeighbor : ifaces::cITSNeighborStub<FakeNeighbor> {
    uint16_t data[0x100];
    ATTRACTION_UNASKED
    uint16_t GetAttribute(int32_t index) override
    {
        gLog->push_back(0xa0000000u | uint32_t(index));
        return data[index & 0xff];
    }
};
struct FakeNeighborManager : ifaces::cITSNeighborManagerStub<FakeNeighborManager> {
    ifaces::cITSNeighbor *neighbor = nullptr;
    ATTRACTION_UNASKED
    ifaces::cITSNeighbor *GetNeighbor(int32_t id, uint8_t includeAll) override
    {
        gLog->insert(gLog->end(), {0xb0000000u, uint32_t(id), includeAll});
        return neighbor;
    }
};
struct FakeGlobals : ifaces::cITSGlobalsStub<FakeGlobals> {
    ifaces::cITSNeighborManager *neighbors = nullptr;
    ATTRACTION_UNASKED
    ifaces::cITSNeighborManager *GetNeighborManager() override
    {
        gLog->push_back(0xc0000000u);
        return neighbors;
    }
};

constexpr int32_t kDataWords[] = {kTurnOns1, kTurnOns2, kTurnOffs1, kTurnOffs2, kTurnOns3, kTurnOffs3};
int32_t PickData(std::mt19937 &rng)
{
    static constexpr int32_t kOthers[] = {0, 0xb5, 0xba, 0xc8, 0xcb, -5, 0xfffb, 0x100b6};
    return rng() % 5 ? kDataWords[rng() % 6] : kOthers[rng() % 8];
}
uint32_t PickFlags(std::mt19937 &rng)
{
    switch (rng() % 6) {
    case 0: return 0;
    case 1: return 0xffff;
    case 2: return 1u << rng() % 16;
    case 3: return rng();       // the high half is not looked at
    case 4: return 0x10000;
    default: return rng() & 0xffff;
    }
}

// Changes some of the catalogue, the same on both sides: products, bits (some shared) and data words.
void Shuffle(void *object, std::mt19937 &rng, uint32_t flags)
{
    for (cTSAttraction &a : static_cast<Manager *>(object)->mAttractions) {
        if (rng() % 3 == 0) a.mOptionMask = 1u << rng() % 4;
        if (rng() % 4 == 0) a.mFlag = uint16_t(1 + rng() % flags);
        if (rng() % 4 == 0) a.mTurnOnData = int16_t(PickData(rng));
        if (rng() % 4 == 0) a.mTurnOffData = int16_t(PickData(rng));
    }
}

} // namespace

DIFF_TEST(AttractionManager_Create, 0x458dc0)
{
    Blob runs[2];
    for (int side = 0; side < 2; ++side) {
        Blob &b = runs[side];
        difftest::AllocationCounter heap;
        void *const object = Create(side);
        b.push_back(uint32_t(heap.Allocations()));
        b.push_back(uint32_t(heap.Bytes()));
        TableWord(b, side, object, kPrimary);
        TableWord(b, side, object, kRefCount);
        State(b, object);
        CallSlot<uint32_t>(object, 2);
        b.push_back(uint32_t(heap.Blocks()));
    }
    ++ctx.cases;
    if (runs[0] != runs[1]) ctx.Fail("a new manager differs");
}

DIFF_TEST(AttractionManager_UnknownSlots, 0x45a000)
{
    UnknownSlots(ctx, {sizeof(Manager), offsetof(Manager, mRefCount), {kPrimary, kRefCount}, {4, cRZUnknown::kVTable}, 3,
                       {0, 1, Manager::kIid, Manager::kIid + 1, 0x6fa08aab}, &CreateFilled, 4});
}

// Init on an empty and on a filled manager, and Shutdown: the whole catalogue, the answers and what is allocated and freed.
DIFF_TEST(AttractionManager_Init, 0x4590d0)
{
    Blob runs[2];
    for (int side = 0; side < 2; ++side) {
        Blob &b = runs[side];
        void *const object = Create(side);
        for (const int slot : {3, 3, 4, 4, 3}) {
            difftest::AllocationCounter heap;
            const uint8_t answer = CallSlot<uint8_t>(object, slot);
            heap.Stop();
            b.insert(b.end(), {answer, uint32_t(heap.Allocations()), uint32_t(heap.Bytes())});
            State(b, object);
        }
        if (static_cast<Manager *>(object)->mAttractions.size() != kAttractions) ctx.Fail("not 34 attractions");
        CallSlot<uint32_t>(object, 2);
    }
    ++ctx.cases;
    if (runs[0] != runs[1]) ctx.Fail("the catalogue differs");
}

DIFF_TEST(AttractionManager_GetAttraction, 0x458e60)
{
    Blob runs[2];
    for (int side = 0; side < 2; ++side) {
        Blob &b = runs[side];
        for (void *const object : {Create(side), CreateFilled(side)}) {
            const auto *const first = static_cast<Manager *>(object)->mAttractions.data();
            for (const uint32_t index : {0u, 1u, 20u, 33u, 34u, 35u, 0x7fffffffu, 0x80000000u, 0x08000000u, 0xffffffffu}) {
                const auto *const found = CallSlot<const cTSAttraction *>(object, 9, index);
                b.push_back(found ? uint32_t(found - first) : 0xffffu);
            }
            CallSlot<uint32_t>(object, 2);
        }
    }
    ++ctx.cases;
    if (runs[0] != runs[1]) ctx.Fail("GetAttraction differs");
}

// Slots 7 and 8 on the game's catalogue and on changed ones, into empty and used vectors.
DIFF_TEST(AttractionManager_FindAttractions, 0x459040)
{
    svcfx::AllocatorScope allocator;
    for (uint32_t seed = 1; seed <= 600; ++seed) {
        Blob runs[2];
        for (int side = 0; side < 2; ++side) {
            std::mt19937 rng(seed);
            Blob &b = runs[side];
            void *const object = CreateFilled(side);
            if (seed % 3) Shuffle(object, rng, 20); // past 16 none is found
            const CellScope<uint32_t> installed(0x10faf94, rng() % 2 ? 0x1001u : 1u << rng() % 4);
            cTSAttractionPtrVector out;
            if (rng() % 2) out.assign(rng() % 4, nullptr);
            for (int call = 0; call < 4; ++call) {
                if (rng() % 4 == 0) {
                    CallSlot<void>(object, 8, &out);
                } else {
                    const int32_t data = PickData(rng);
                    const uint32_t flags = PickFlags(rng);
                    CallSlot<void>(object, 7, data, flags, &out);
                }
                AddFound(b, object, out);
            }
            CallSlot<uint32_t>(object, 2);
        }
        ++ctx.cases;
        if (runs[0] != runs[1]) ctx.Fail("seed %u differs", seed);
    }
}

// Slots 5 and 6: with and without a neighbour manager and the neighbour.
DIFF_TEST(AttractionManager_GetTurnOns, 0x458f30)
{
    svcfx::AllocatorScope allocator;
    FakeGlobals globals;
    FakeNeighborManager neighbors;
    FakeNeighbor neighbor;
    const CellScope<void *> globalsCell(0x10cc288, static_cast<ifaces::cITSGlobals *>(&globals));
    const CellScope<uint32_t> installed(0x10faf94, 0x1001);
    for (uint32_t seed = 1; seed <= 300; ++seed) {
        Blob runs[2];
        for (int side = 0; side < 2; ++side) {
            std::mt19937 rng(seed);
            Blob &b = runs[side];
            gLog = &b;
            for (uint16_t &word : neighbor.data) word = uint16_t(PickFlags(rng));
            globals.neighbors = rng() % 8 ? &neighbors : nullptr;
            neighbors.neighbor = rng() % 8 ? &neighbor : nullptr;
            void *const object = CreateFilled(side);
            cTSAttractionPtrVector out;
            const int32_t id = int32_t(rng() % 3 ? rng() % 100 : rng());
            for (const int slot : {5, 6}) {
                b.push_back(CallSlot<uint8_t>(object, slot, id, &out));
                AddFound(b, object, out);
            }
            CallSlot<uint32_t>(object, 2);
        }
        ++ctx.cases;
        if (runs[0] != runs[1]) ctx.Fail("seed %u differs", seed);
    }
}

DIFF_TEST(AttractionManager_SetFlag, 0x45a030)
{
    for (uint32_t seed = 1; seed <= 400; ++seed) {
        Blob runs[2];
        for (int side = 0; side < 2; ++side) {
            std::mt19937 rng(seed);
            Blob &b = runs[side];
            void *const object = CreateFilled(side);
            if (seed % 2) Shuffle(object, rng, 16);
            uint16_t flags[3];
            for (uint16_t &word : flags) word = uint16_t(rng() & rng());
            for (int call = 0; call < 12; ++call) {
                const uint32_t index = rng() % (kAttractions + 2);
                const bool turnOn = rng() % 2 != 0;
                CallSlot<void>(object, 10, CallSlot<const cTSAttraction *>(object, 9, index), turnOn, &flags[0], &flags[1],
                               &flags[2]);
                b.insert(b.end(), {flags[0], flags[1], flags[2]});
            }
            CallSlot<uint32_t>(object, 2);
        }
        ++ctx.cases;
        if (runs[0] != runs[1]) ctx.Fail("seed %u differs", seed);
    }
}
