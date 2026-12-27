// Differential tests for the ninth cTSObject slice (src/ts/cTSObjectSlice9.cpp): the routing container's named entries
// and pairs. IsRoutingContainer (slot 225, 0x5aacf0), RefreshRoutingOwnerPair (slot 229, 0x5aea00), RebuildNamedLinks
// (0x5aec30), ResolveNamedPairs (0x5ac760), FindNamedPairRooms (0x5ac4d0) and GetNamedEntryWorldPosition (0x5ae240).
// Each case builds the same random world twice (tests/ts_object_world.h): the object at 0 with its two vectors' storage
// and well-formed elements in the world, its tree sim context (+0x40) a globals fake whose object table hands out
// recording object fakes, and the cached world DB a fake whose partitions answer rooms.
//
// CollectNamedLinks (slot 347; its body 0x5ac9f0 is not ported) is a fake that writes the case's collected entries and
// pairs into the vectors' storage, as the game's body appends them (within capacity, so nothing grows).
//
// Narrowings (docs/verification.md):
// - Names are short (at most 15 characters, the strings' inline buffer), so no string allocates or frees; the game's
//   names (entry and pair labels in object definitions) are short tokens.
// - Storage past a vector's end after the call is not compared: destroyed elements keep whatever their string
//   destructor left (the game's and our cRZString vtable words differ), and no caller reads past the end.
// - Facing notches are 0..7 and levels 1..5, what GetAttribute(1) and GetCategory give for placed objects.
// - Bool results compare by their low byte.
// FixedToPosition (0x7dcc00, which reads terrain heights) is stood in on both sides (Harness).
#include "code_patch.h"
#include "vt_pairs.h"
#include "shape.h"
#include "ts_object_world.h"
#include "world/WorldTileMath.h"

#include "hook/hooks.h"

#include <cstdint>
#include <cstring>
#include <random>

namespace {

using tsworld::Note;
using tsworld::Rel;
using tsworld::World;

uint32_t gRandom = 0; // the fakes' drawn answers, in call order
uint32_t NextRandom()
{
    gRandom = gRandom * 1664525u + 1013904223u;
    return gRandom;
}

uint32_t BoolAnswer()
{
    const uint32_t answer = NextRandom();
    return (answer & 0xffffff00u) | ((answer >> 8) & 1u);
}

template <typename Fn> void Set(void **vtable, size_t slot, Fn fn)
{
    vtable[slot] = reinterpret_cast<void *>(fn);
}

template <typename Fn, typename Member> Fn Ours(Member member)
{
    void *code = shape::MemberCodeWord(member);
    uint32_t offset = 0;
    if (shape::VcallThunkOffset(code, &offset)) {
        auto *const vt = vtpair::OurTable(cTSObject::kVTablePrimary);
        return reinterpret_cast<Fn>(vt[offset / 4]);
    }
    return reinterpret_cast<Fn>(code);
}

uint32_t FloatBits(float f)
{
    uint32_t bits;
    std::memcpy(&bits, &f, 4);
    return bits;
}

// ---- The world ----

constexpr size_t kContext = 0x040;
constexpr size_t kInitialized = 0x086;
constexpr size_t kPlacementUpdated = 0x2a6;
constexpr size_t kEntriesVector = 0x2a8;
constexpr size_t kPairsVector = 0x2b4;
constexpr size_t kOwnerPair = 0x2c0;

constexpr size_t kGlobals = 0x1000;
constexpr size_t kTable = 0x1010;
constexpr size_t kWorldDb = 0x1020;
constexpr size_t kPartitions = 0x1030;
constexpr size_t kTargets = 0x1100; // the objects the table finds, kTargetSize apart
constexpr size_t kTargetSize = 0x20;
constexpr uint32_t kTargetCount = 4;
constexpr size_t kFixed = 0x1200;   // their 16.16 positions, 12 bytes each
constexpr size_t kOut = 0x1300;     // the out arguments
constexpr size_t kLoneEntry = 0x1400;
constexpr size_t kEntries = 0x1800;
constexpr uint32_t kEntryCapacity = 6;
constexpr size_t kPairs = 0x1a00;
constexpr uint32_t kPairCapacity = 5;

constexpr size_t kEntrySize = sizeof(TSObjectNamedEntry);
constexpr size_t kPairSize = sizeof(TSObjectNamedPair);

void *gObjVt[400];
void *gGlobalsVt[40];
void *gTableVt[40];
void *gWorldDbVt[72];
void *gPartitionsVt[90];
void *gStringVt[8]; // the elements' string vtable word: never called

struct CaseState {
    uint8_t entries[kEntryCapacity * kEntrySize] = {};
    uint32_t entryCount = 0;
    uint8_t pairs[kPairCapacity * kPairSize] = {};
    uint32_t pairCount = 0;
    uint8_t facing[kTargetCount] = {};
    uint8_t level[kTargetCount] = {};
    uint32_t found[8] = {}; // FindObject's answer for ids 0..7: a target offset, or 0 for none
    uint16_t rooms[4] = {};
} gCase;

// ---- Object fakes (gObjVt) ----

int TargetIndex(const void *self)
{
    return static_cast<int>((static_cast<const uint8_t *>(self) - tsworld::gWorld->At(kTargets)) / kTargetSize);
}

uint32_t __fastcall AddRefFake(void *self, void *) { return Note(1, self), NextRandom(); }
uint32_t __fastcall ReleaseFake(void *self, void *) { return Note(2, self), NextRandom(); }
uint32_t __fastcall GetAttributeFake(void *self, void *, uint32_t index)
{
    Note(13, self, index);
    return (NextRandom() & 0xffff0000u) | gCase.facing[TargetIndex(self)];
}
void *__fastcall GetFixedPositionFake(void *self, void *)
{
    Note(33, self);
    return tsworld::gWorld->At(kFixed + 12 * TargetIndex(self));
}
uint32_t __fastcall GetCategoryFake(void *self, void *)
{
    Note(36, self);
    return (NextRandom() & 0xffff0000u) | gCase.level[TargetIndex(self)];
}
uint32_t __fastcall IsAvailableFake(void *self, void *) { return Note(188, self), BoolAnswer(); }
uint32_t __fastcall HasCleanupTreeFake(void *self, void *) { return Note(346, self), BoolAnswer(); }

// Appends the case's collected entries and pairs, as the game's body (0x5ac9f0) does.
void __fastcall CollectNamedLinksFake(void *self, void *, void *target)
{
    Note(347, self, Rel(target));
    auto *const object = static_cast<uint8_t *>(self);
    uint8_t *entries;
    uint8_t *pairs;
    std::memcpy(&entries, object + kEntriesVector + 4, 4);
    std::memcpy(&pairs, object + kPairsVector + 4, 4);
    std::memcpy(entries, gCase.entries, gCase.entryCount * kEntrySize);
    std::memcpy(pairs, gCase.pairs, gCase.pairCount * kPairSize);
    entries += gCase.entryCount * kEntrySize;
    pairs += gCase.pairCount * kPairSize;
    std::memcpy(object + kEntriesVector + 4, &entries, 4);
    std::memcpy(object + kPairsVector + 4, &pairs, 4);
}

// ---- Other fakes ----

void *__fastcall GetObjectTableFake(void *self, void *)
{
    Note(1026, self);
    return tsworld::gWorld->At(kTable);
}

void *__fastcall FindObjectFake(void *self, void *, int32_t id)
{
    Note(2029, self, id);
    if (id < 0 || id >= 8 || !gCase.found[id]) return nullptr;
    return tsworld::gWorld->At(gCase.found[id]);
}

void *__fastcall GetPartitionsFake(void *self, void *)
{
    Note(3039, self);
    return tsworld::gWorld->At(kPartitions);
}

uint32_t __fastcall GetRoomAtPositionFake(void *self, void *, const float *position, int32_t kind, uint32_t exact)
{
    int32_t level;
    std::memcpy(&level, position + 2, 4);
    Note(4080, self, FloatBits(position[0]), FloatBits(position[1]), level, kind, exact & 0xffu);
    const uint32_t answer = NextRandom();
    return (answer & 0xffff0000u) | gCase.rooms[(answer >> 8) % 4];
}

struct Setup {
    Setup()
    {
        Set(gObjVt, 1, &AddRefFake);
        Set(gObjVt, 2, &ReleaseFake);
        Set(gObjVt, 13, &GetAttributeFake);
        Set(gObjVt, 33, &GetFixedPositionFake);
        Set(gObjVt, 36, &GetCategoryFake);
        Set(gObjVt, 188, &IsAvailableFake);
        Set(gObjVt, 346, &HasCleanupTreeFake);
        Set(gObjVt, 347, &CollectNamedLinksFake);
        Set(gGlobalsVt, 26, &GetObjectTableFake);
        Set(gTableVt, 29, &FindObjectFake);
        Set(gWorldDbVt, 39, &GetPartitionsFake);
        Set(gPartitionsVt, 80, &GetRoomAtPositionFake);
    }
} const gSetup;

// One image cell pointed at a world fake for a test's length (restored after).
struct ImageCell {
    void **cell;
    void *saved;
    ImageCell(difftest::Context &ctx, uint32_t rva) : cell(ctx.image.At<void *>(rva)), saved(*cell) {}
    ~ImageCell() { *cell = saved; }
    ImageCell(const ImageCell &) = delete;
    ImageCell &operator=(const ImageCell &) = delete;
};
ImageCell *gWorldDbCell = nullptr;

// 0x7dcc00 (FixedToPosition) reads the terrain height through the world: a stand-in records the call and converts the
// 16.16 words, with a height from the level.
float *__cdecl FixedToPositionStandIn(float *out, const int32_t *fixed, int32_t level)
{
    Note(5000, nullptr, Rel(fixed), level);
    out[0] = static_cast<float>(fixed[0]) / 65536.0f;
    out[1] = static_cast<float>(fixed[1]) / 65536.0f;
    out[2] = static_cast<float>(level) * 3.0f;
    return out;
}

struct Harness {
    ImageCell worldDbCell;
    shape::StandIn fixedToPosition{0x7dcc00, &worldmath::FixedToPosition, &FixedToPositionStandIn};
    explicit Harness(difftest::Context &ctx) : worldDbCell(ctx, 0x10cc45c) { gWorldDbCell = &worldDbCell; }
    ~Harness() { gWorldDbCell = nullptr; }
};

// ---- Building ----

// A cRZString at `at` holding `name` in its inline buffer (the rest of the buffer and the count left random).
void PutString(uint8_t *at, const char *name)
{
    const void *const vtable = gStringVt;
    std::memcpy(at, &vtable, 4);
    const uint32_t size = static_cast<uint32_t>(std::strlen(name));
    std::memcpy(at + 4, name, size + 1);
    std::memcpy(at + 0x14, &size, 4);
    const uint32_t capacity = 15;
    std::memcpy(at + 0x18, &capacity, 4);
}

constexpr const char *kNames[] = {"", "door", "wall", "a", "b", "fifteen_chars__"};
const char *PickName(std::mt19937 &r) { return kNames[r() % std::size(kNames)]; }

// An entry: an id (mostly one the table may know), a name, an offset of a few tiles.
void PutEntry(uint8_t *at, std::mt19937 &r)
{
    const int16_t id = static_cast<int16_t>(r() % 6 ? r() % 8 : r());
    std::memcpy(at, &id, 2);
    PutString(at + 8, PickName(r));
    for (int i = 0; i < 3; ++i) {
        const float offset = static_cast<float>(static_cast<int32_t>(r() % 400) - 200) / 64.0f;
        std::memcpy(at + 0x28 + 4 * i, &offset, 4);
    }
}

// A pair: each index unresolved (-1 or another negative), in range, or past the entries; two names.
void PutPair(uint8_t *at, std::mt19937 &r, uint32_t entries)
{
    for (int i = 0; i < 2; ++i) {
        const uint32_t pick = r() % 8;
        const int32_t index = pick < 4   ? -1
                              : pick < 7 ? static_cast<int32_t>(r() % (entries + 1))
                                         : static_cast<int32_t>(r() % 2 ? r() | 0x80000000u : r());
        std::memcpy(at + 4 * i, &index, 4);
    }
    PutString(at + 8, PickName(r));
    PutString(at + 0x28, PickName(r));
}

void Build(World &w, uint32_t seed)
{
    std::mt19937 r = tsworld::Randomize(w, seed);
    tsworld::gPointerCells.clear();
    gCase = CaseState{};

    w.Put<void *>(0, gObjVt);
    w.Link(kContext, kGlobals);
    w.Put<void *>(kGlobals, gGlobalsVt);
    w.Put<void *>(kTable, gTableVt);
    w.Put<void *>(kWorldDb, gWorldDbVt);
    w.Put<void *>(kPartitions, gPartitionsVt);

    w.Put<uint8_t>(kInitialized, static_cast<uint8_t>(r() % 4 ? r() | 1 : 0));
    w.Put<uint8_t>(kPlacementUpdated, static_cast<uint8_t>(r() % 3 ? r() | 1 : 0));

    // The objects the table finds: ids 0..7 map to a target or to none; each target's facing, level and position.
    for (uint32_t i = 0; i < kTargetCount; ++i) {
        w.Put<void *>(kTargets + kTargetSize * i, gObjVt);
        gCase.facing[i] = static_cast<uint8_t>(r() % 8);
        gCase.level[i] = static_cast<uint8_t>(1 + r() % 5);
        for (int k = 0; k < 2; ++k) w.Put<uint32_t>(kFixed + 12 * i + 4 * k, (r() % 64) << 16 | (r() & 0xffff));
        w.Put<uint32_t>(kFixed + 12 * i + 8, (r() % 16) << 16);
    }
    for (uint32_t &found : gCase.found) found = r() % 4 ? static_cast<uint32_t>(kTargets + kTargetSize * (r() % 4)) : 0;

    // The rooms the partitions answer: none, or one of three (two cases with only one room, so no second is met).
    gCase.rooms[0] = 0xffff;
    for (int i = 1; i < 4; ++i) gCase.rooms[i] = static_cast<uint16_t>(r() % 4 ? i : 1);
    const uint16_t pairChoices[] = {0xffff, 1, 2, 3};
    for (int i = 0; i < 2; ++i) w.Put<uint16_t>(kOwnerPair + 2 * i, pairChoices[r() % 4]);

    // The vectors as they stand: well-formed elements up to their end, room left up to capacity.
    const uint32_t entryCount = r() % (kEntryCapacity + 1);
    const uint32_t pairCount = r() % (kPairCapacity + 1);
    for (uint32_t i = 0; i < entryCount; ++i) PutEntry(w.At(kEntries + kEntrySize * i), r);
    for (uint32_t i = 0; i < pairCount; ++i) PutPair(w.At(kPairs + kPairSize * i), r, entryCount);
    w.Link(kEntriesVector, kEntries);
    w.Link(kEntriesVector + 4, kEntries + kEntrySize * entryCount);
    w.Link(kEntriesVector + 8, kEntries + kEntrySize * kEntryCapacity);
    w.Link(kPairsVector, kPairs);
    w.Link(kPairsVector + 4, kPairs + kPairSize * pairCount);
    w.Link(kPairsVector + 8, kPairs + kPairSize * kPairCapacity);

    // What CollectNamedLinks appends after a rebuild clears them.
    gCase.entryCount = r() % (kEntryCapacity + 1);
    gCase.pairCount = r() % (kPairCapacity + 1);
    for (uint8_t &b : gCase.entries) b = static_cast<uint8_t>(r());
    for (uint8_t &b : gCase.pairs) b = static_cast<uint8_t>(r());
    for (uint32_t i = 0; i < gCase.entryCount; ++i) PutEntry(gCase.entries + kEntrySize * i, r);
    for (uint32_t i = 0; i < gCase.pairCount; ++i) PutPair(gCase.pairs + kPairSize * i, r, gCase.entryCount);

    // A lone entry for GetNamedEntryWorldPosition.
    PutEntry(w.At(kLoneEntry), r);

    *gWorldDbCell->cell = w.At(kWorldDb);
    gRandom = r();
}

// Zeroes each vector's storage past its end (destroyed elements; see the narrowings).
void ClearDeadStorage(World &w)
{
    for (const size_t vector : {kEntriesVector, kPairsVector}) {
        uint8_t *const end = w.Get<uint8_t *>(vector + 4);
        uint8_t *const capacity = w.Get<uint8_t *>(vector + 8);
        if (end >= w.data && capacity <= w.data + tsworld::kBytes && end < capacity)
            std::memset(end, 0, static_cast<size_t>(capacity - end));
    }
}

using Fn0 = uint32_t(__thiscall *)(void *);
using PairFn = uint32_t(__thiscall *)(void *, uint16_t *, uint16_t *);

// Compares a no-argument function; `mask` keeps the return bits it defines (0 for void).
void CompareNoArgs(difftest::Context &ctx, const char *name, uint32_t rva, Fn0 ours, uint32_t mask, uint32_t cases)
{
    Harness harness(ctx);
    const Fn0 original = ctx.Original<Fn0>(rva);
    auto run = [mask](Fn0 fn) {
        return [fn, mask](World &w) {
            const uint32_t ret = fn(w.data) & mask;
            ClearDeadStorage(w);
            return ret;
        };
    };
    tsworld::Compare(ctx, name, cases, Build, run(original), run(ours));
}

// Compares a (first room out, second room out) -> bool function.
void ComparePair(difftest::Context &ctx, const char *name, uint32_t rva, PairFn ours, uint32_t cases)
{
    Harness harness(ctx);
    const PairFn original = ctx.Original<PairFn>(rva);
    auto run = [](PairFn fn) {
        return [fn](World &w) {
            const uint32_t ret =
                fn(w.data, reinterpret_cast<uint16_t *>(w.At(kOut)), reinterpret_cast<uint16_t *>(w.At(kOut + 2))) &
                0xffu;
            ClearDeadStorage(w);
            return ret;
        };
    };
    tsworld::Compare(ctx, name, cases, Build, run(original), run(ours));
}

} // namespace

// 0x5aacf0: IsRoutingContainer, slot 225.
DIFF_TEST(TSObject_IsRoutingContainer, 0x5aacf0)
{
    CompareNoArgs(ctx, "IsRoutingContainer", 0x5aacf0, Ours<Fn0>(&cTSObject::IsRoutingContainer), 0xffu, 3000);
}

// 0x5aea00: RefreshRoutingOwnerPair, slot 229.
DIFF_TEST(TSObject_RefreshRoutingOwnerPair, 0x5aea00)
{
    ComparePair(ctx, "RefreshRoutingOwnerPair", 0x5aea00, Ours<PairFn>(&cTSObject::RefreshRoutingOwnerPair), 4000);
}

// 0x5aec30: RebuildNamedLinks (slots 225 / 229 rebuild through it).
DIFF_TEST(TSObject_RebuildNamedLinks, 0x5aec30)
{
    CompareNoArgs(ctx, "RebuildNamedLinks", 0x5aec30, Ours<Fn0>(&cTSObject::RebuildNamedLinks), 0, 3000);
}

// 0x5ac760: ResolveNamedPairs (RebuildNamedLinks's pairing step).
DIFF_TEST(TSObject_ResolveNamedPairs, 0x5ac760)
{
    CompareNoArgs(ctx, "ResolveNamedPairs", 0x5ac760, Ours<Fn0>(&cTSObject::ResolveNamedPairs), 0, 4000);
}

// 0x5ac4d0: FindNamedPairRooms (slot 229's room search).
DIFF_TEST(TSObject_FindNamedPairRooms, 0x5ac4d0)
{
    ComparePair(ctx, "FindNamedPairRooms", 0x5ac4d0, Ours<PairFn>(&cTSObject::FindNamedPairRooms), 4000);
}

// 0x5ae240: GetNamedEntryWorldPosition (FindNamedPairRooms's position of one entry).
DIFF_TEST(TSObject_GetNamedEntryWorldPosition, 0x5ae240)
{
    using Fn = uint32_t(__thiscall *)(void *, const void *, void *);
    Harness harness(ctx);
    const Fn original = ctx.Original<Fn>(0x5ae240);
    const Fn ours = Ours<Fn>(&cTSObject::GetNamedEntryWorldPosition);
    static uint32_t pick = 0;
    auto run = [](Fn fn) {
        return [fn](World &w) {
            // The lone entry or one in the vector's storage; the out point, or none.
            const size_t entry = pick % 3 ? kLoneEntry : kEntries + kEntrySize * (pick / 3 % kEntryCapacity);
            void *const out = pick / 32 % 4 ? w.At(kOut) : nullptr;
            return fn(w.data, w.At(entry), out) & 0xffu;
        };
    };
    tsworld::Compare(ctx, "GetNamedEntryWorldPosition", 4000,
                     [](World &w, uint32_t seed) {
                         Build(w, seed);
                         std::mt19937 r(seed + 91);
                         pick = r();
                         // A vector entry the pick names may be past the end: make every slot well formed.
                         for (uint32_t i = 0; i < kEntryCapacity; ++i) PutEntry(w.At(kEntries + kEntrySize * i), r);
                     },
                     run(original), run(ours));
}
