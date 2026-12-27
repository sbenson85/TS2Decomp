// Differential tests for the eighth cTSObject slice (src/ts/cTSObjectSlice8.cpp): the data-table fields (slots 52 / 53),
// the footprint corner rectangles and edges (163-169 and QuadrantCornerRect 0x544700), IsAvailable (188), the owner
// events (207 / 209 and NotifyRoutingOwnerEvent 0x5aea60), AppendRoutingSlot (256), the tree stack dump (260) with
// the stream's text operators (0x57cb40 / 0x57cb60), ApplyMaterialOverride (290) and both destructors (0x52cef0 /
// 0x52d370). Each case builds the same random world twice (tests/ts_object_world.h); every object the fields lead to
// is a recording fake in the world.
//
// Fakes follow the game's own bodies where a case depends on their answers: GetObjectId gives the word at +0x1cc,
// GetTileBytes / GetDefinitionKey fill the buffer they are given and return it. Other answers are drawn; bool answers
// are 0 or 1 in al under random high bytes (the callees return bool).
//
// Narrowings (docs/verification.md):
// - Footprint slots: the facing notch is 0..7 and CountAttribute67LowBits 0..4 (what their game bodies return); the
//   position is a point within the lot.
// - Slots 52 / 53: the data tables answer kinds 0-3 only (float, int, uint, bool), floats within +-2^20.
// - IsAvailable: the world DB's IsInside is compared on the tile's x, y and level (its other fields are not read).
// - Byte and bool results compare by their low byte.
#include "rz/RZMemory.h"
#include "vt_pairs.h"
#include "rz/cRZString.h"
#include "gz/cIGZOStream.h"
#include "code_patch.h"
#include "shape.h"
#include "simantics/ServiceRefVector.h"
#include "ts_object_world.h"
#include "ts/DataTableValue.h"
#include "world/cWorldDB.h"

#include "hook/hooks.h"

#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <new>
#include <random>
#include <string>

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

constexpr size_t kData = 0x0a6;
constexpr size_t kInitialized = 0x086;
constexpr size_t kObjectId = 0x1cc;
constexpr size_t kAppliedOwnerId = 0x1dc;
constexpr size_t kRoutingSlots = 0x254;
constexpr size_t kDataTables = 0x2c4;

constexpr size_t kOut = 0x1000;        // the footprint slots' 24-byte result
constexpr size_t kTables = 0x1100;     // the data tables fake
constexpr size_t kWorldDb = 0x1110;
constexpr size_t kSlotObject = 0x1120; // the slot AppendRoutingSlot takes
constexpr size_t kSlotStorage = 0x1200;
constexpr size_t kHeap = 0x1400;       // the message allocator's blocks
constexpr size_t kHeapEnd = 0x2000;

void *gObjVt[400];
void *gTablesVt[27];
void *gWorldDbVt[72];
void *gCountedVt[3];

struct CaseState {
    float position[3] = {};
    uint8_t tileBytes[3] = {};
    uint32_t facing = 0;
    uint32_t attributeCount = 0;
    uint8_t valueKind = 0;
    uint32_t valuePayload = 0;
    uint16_t pairFirst = 0, pairSecond = 0;
    size_t heapNext = kHeap;
} gCase;

// ---- Object fakes (gObjVt) ----

uint32_t __fastcall AddRefFake(void *self, void *) { return Note(1, self), NextRandom(); }
uint32_t __fastcall ReleaseFake(void *self, void *) { return Note(2, self), NextRandom(); }
void *__fastcall GetDefinitionKeyFake(void *self, void *, float *out)
{
    Note(42, self);
    std::memcpy(out, gCase.position, sizeof(gCase.position));
    return out;
}
uint32_t __fastcall GetFacingNotchFake(void *self, void *) { return Note(43, self), gCase.facing; }
uint32_t __fastcall GetObjectIdFake(void *self, void *)
{
    Note(47, self);
    uint16_t id;
    std::memcpy(&id, static_cast<uint8_t *>(self) + kObjectId, 2);
    return (NextRandom() & 0xffff0000u) | id;
}
uint32_t __fastcall GetDefinitionField12Fake(void *self, void *) { return Note(51, self), NextRandom(); }
uint32_t __fastcall GetEntryTreeIdFake(void *self, void *, uint32_t entry)
{
    Note(93, self, entry);
    const uint32_t answer = NextRandom();
    return (answer >> 8) % 3 ? answer : answer & 0xffff0000u;
}
uint32_t __fastcall ObjectKindFake(void *self, void *)
{
    Note(98, self);
    const uint32_t answer = NextRandom();
    return (answer >> 8) % 2 ? 8u : answer % 16;
}
uint8_t *__fastcall GetTileBytesFake(void *self, void *, uint8_t *out)
{
    Note(101, self);
    std::memcpy(out, gCase.tileBytes, 3);
    return out;
}
uint32_t __fastcall GetPlacementFlagsFake(void *self, void *) { return Note(153, self), NextRandom(); }
uint32_t __fastcall GetAttribute67Fake(void *self, void *) { return Note(154, self), NextRandom(); }
uint32_t __fastcall CountAttribute67LowBitsFake(void *self, void *) { return Note(162, self), gCase.attributeCount; }
uint32_t __fastcall IsRoutingContainerFake(void *self, void *) { return Note(225, self), BoolAnswer(); }
uint32_t __fastcall RefreshRoutingOwnerPairFake(void *self, void *, uint16_t *first, uint16_t *second)
{
    Note(229, self);
    *first = gCase.pairFirst;
    *second = gCase.pairSecond;
    return BoolAnswer();
}
uint32_t __fastcall NotifyObjectEventFake(void *self, void *, uint32_t kind, uint32_t subject, const uint16_t *args,
                                          uint32_t a3, uint32_t a4)
{
    Note(238, self, kind, subject, args ? 1u : 0u, a3, a4);
    if (args) Note(2380, nullptr, args[0], args[1], args[2], args[3]);
    return NextRandom();
}
void __fastcall NotifyPlaceablesOwnerChangedFake(void *self, void *) { Note(322, self); }
uint32_t __fastcall HasPlacementWallFlagsFake(void *self, void *) { return Note(328, self), BoolAnswer(); }

// ---- Other fakes ----

uint32_t __fastcall GetValueFake(void *self, void *, int32_t table, const DataTableValue *key, DataTableValue *out)
{
    uint8_t kind;
    uint32_t payload;
    std::memcpy(&kind, key, 1);
    std::memcpy(&payload, reinterpret_cast<const uint8_t *>(key) + 4, 4);
    Note(1026, self, table, kind, payload);
    const uint32_t answer = BoolAnswer();
    if (answer & 1) {
        std::memcpy(out, &gCase.valueKind, 1);
        std::memcpy(reinterpret_cast<uint8_t *>(out) + 4, &gCase.valuePayload, 4);
    }
    return answer;
}

uint32_t __fastcall IsInsideFake(void *self, void *, const nTSWorld::WorldTile *tile)
{
    Note(2071, self, tile->x, tile->y, tile->level);
    return BoolAnswer();
}

struct Setup {
    Setup()
    {
        Set(gObjVt, 1, &AddRefFake);
        Set(gObjVt, 2, &ReleaseFake);
        Set(gObjVt, 42, &GetDefinitionKeyFake);
        Set(gObjVt, 43, &GetFacingNotchFake);
        Set(gObjVt, 47, &GetObjectIdFake);
        Set(gObjVt, 51, &GetDefinitionField12Fake);
        Set(gObjVt, 93, &GetEntryTreeIdFake);
        Set(gObjVt, 98, &ObjectKindFake);
        Set(gObjVt, 101, &GetTileBytesFake);
        Set(gObjVt, 153, &GetPlacementFlagsFake);
        Set(gObjVt, 154, &GetAttribute67Fake);
        Set(gObjVt, 162, &CountAttribute67LowBitsFake);
        Set(gObjVt, 225, &IsRoutingContainerFake);
        Set(gObjVt, 229, &RefreshRoutingOwnerPairFake);
        Set(gObjVt, 238, &NotifyObjectEventFake);
        Set(gObjVt, 322, &NotifyPlaceablesOwnerChangedFake);
        Set(gObjVt, 328, &HasPlacementWallFlagsFake);
        Set(gTablesVt, 26, &GetValueFake);
        Set(gWorldDbVt, 71, &IsInsideFake);
        Set(gCountedVt, 1, &AddRefFake);
        Set(gCountedVt, 2, &ReleaseFake);
    }
} const gSetup;

// ---- Stand-ins: the message allocator hands out world blocks ----

void *__cdecl WorldMalloc(uint32_t size)
{
    Note(20000, nullptr, size);
    const size_t at = gCase.heapNext;
    gCase.heapNext += (size + 15) & ~15u;
    if (gCase.heapNext > kHeapEnd) return nullptr;
    return tsworld::gWorld->At(at);
}

// Blocks from outside the world (the fakes' returned strings, on the process heap) differ in address from side to side,
// so they are logged as one mark; world blocks by their offset.
void __cdecl WorldFree(void *block)
{
    const auto *const at = static_cast<const uint8_t *>(block);
    const bool inWorld = at >= tsworld::gWorld->data && at < tsworld::gWorld->data + tsworld::kBytes;
    Note(20001, nullptr, inWorld ? Rel(block) : 0xfffffffeu);
}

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

struct Harness {
    ImageCell worldDbCell;
    shape::StandIn mallocs{0x1be3b0, &RZMemory::Malloc, &WorldMalloc};
    shape::StandIn frees{0x1be3a1, &RZMemory::Free, &WorldFree};
    explicit Harness(difftest::Context &ctx) : worldDbCell(ctx, 0x10cc45c) { gWorldDbCell = &worldDbCell; }
    ~Harness() { gWorldDbCell = nullptr; }
};

// The allocator service for a test's length: an object with the game's cGZAllocatorService vtable (its slots forward to the
// memory functions, which the harness stands in), so the original's vector growth does not build the real service.
struct AllocatorServiceCell {
    ImageCell cell;
    int *guard;
    int savedGuard;
    alignas(8) uint8_t object[16] = {};
    explicit AllocatorServiceCell(difftest::Context &ctx)
        : cell(ctx, 0x10c95d4), guard(ctx.image.At<int>(0x10c95d8)), savedGuard(*guard)
    {
        const void *const vtable = ctx.image.At<void>(0xda3cd4);
        std::memcpy(object, &vtable, sizeof(vtable));
        *cell.cell = object;
        *guard = INT32_MIN;
    }
    ~AllocatorServiceCell() { *guard = savedGuard; }
    AllocatorServiceCell(const AllocatorServiceCell &) = delete;
    AllocatorServiceCell &operator=(const AllocatorServiceCell &) = delete;
};

// ---- Building ----

void PutWord(World &w, uint32_t index, uint16_t value) { w.Put<uint16_t>(kData + 2 * index, value); }

void Build(World &w, uint32_t seed)
{
    std::mt19937 r = tsworld::Randomize(w, seed);
    tsworld::gPointerCells.clear();
    gCase = CaseState{};

    w.Put<void *>(0, gObjVt);
    w.Put<void *>(kTables, gTablesVt);
    w.Put<void *>(kWorldDb, gWorldDbVt);
    w.Put<void *>(kSlotObject, gCountedVt);

    // A position within a lot (tiles of 1.0, levels of 3.0 above 0), the facing notch.
    for (int i = 0; i < 2; ++i) gCase.position[i] = static_cast<float>(r() % 2560) / 40.0f;
    gCase.position[2] = static_cast<float>(r() % 400) / 40.0f;
    for (uint8_t &b : gCase.tileBytes) b = static_cast<uint8_t>(r());
    gCase.facing = r() % 8;
    gCase.attributeCount = r() % 5;

    // Slots 52 / 53: the own-values flag, the tables, the value they answer.
    PutWord(w, 0x6a, static_cast<uint16_t>(r()));
    if (r() % 4) w.Link(kDataTables, kTables);
    else w.Put<void *>(kDataTables, nullptr);
    gCase.valueKind = static_cast<uint8_t>(r() % 4);
    if (gCase.valueKind == 0)
        gCase.valuePayload = FloatBits(static_cast<float>(static_cast<int32_t>(r() % 0x200000) - 0x100000) / 7.0f);
    else gCase.valuePayload = r();

    // Slot 169's tile bits, slot 188's flag.
    PutWord(w, 0x45, static_cast<uint16_t>(r()));
    w.Put<uint8_t>(kInitialized, static_cast<uint8_t>(r() % 2 ? 0 : r()));

    // Slots 207 / 209: the owner id against the one applied, the routing owner pair.
    const uint16_t owner = static_cast<uint16_t>(r() % 3 ? r() % 8 : r());
    PutWord(w, 0x1d, owner);
    w.Put<uint16_t>(kAppliedOwnerId, static_cast<uint16_t>(r() % 2 ? owner : r() % 8));
    w.Put<uint16_t>(kObjectId, static_cast<uint16_t>(r()));
    gCase.pairFirst = static_cast<uint16_t>(r());
    gCase.pairSecond = static_cast<uint16_t>(r());

    // Slot 256: the routing slots, room left or full (the message allocator grows them in the world). Clear the
    // storage and heap pointer cells before linking so random words never fall inside one World copy's address range
    // and not the other's (same guard as ts_object_slice5.cpp).
    const uint32_t count = r() % 4;
    const uint32_t capacity = count + (r() % 2 ? r() % 3 : 0);
    w.Link(kRoutingSlots, kSlotStorage);
    w.Link(kRoutingSlots + 4, kSlotStorage + 4 * count);
    w.Link(kRoutingSlots + 8, kSlotStorage + 4 * capacity);
    for (size_t i = 0; i < 3; ++i) tsworld::gPointerCells.push_back(kRoutingSlots + 4 * i);
    for (size_t at = kSlotStorage; at < kSlotStorage + 0x20; at += 4) {
        w.Put<void *>(at, nullptr);
        tsworld::gPointerCells.push_back(at);
    }
    for (size_t at = kHeap; at < kHeap + 0x40; at += 4) {
        w.Put<void *>(at, nullptr);
        tsworld::gPointerCells.push_back(at);
    }
    for (uint32_t i = 0; i < count; ++i) w.Link(kSlotStorage + 4 * i, kSlotObject);

    *gWorldDbCell->cell = w.At(kWorldDb);
    gRandom = r();
}

using Fn0 = uint32_t(__thiscall *)(void *);

// Compares a no-argument slot; `mask` keeps the return bits the slot defines (0 for void).
void CompareNoArgs(difftest::Context &ctx, const char *name, uint32_t rva, Fn0 ours, uint32_t mask, uint32_t cases)
{
    Harness harness(ctx);
    const Fn0 original = ctx.Original<Fn0>(rva);
    auto run = [mask](Fn0 fn) { return [fn, mask](World &w) { return fn(w.data) & mask; }; };
    tsworld::Compare(ctx, name, cases, Build, run(original), run(ours));
}

// The footprint slots: (out, index) -> out, `index` mostly among the first few.
using FootprintFn = float *(__thiscall *)(void *, float *, int32_t);
int32_t gIndex = 0;

void BuildFootprint(World &w, uint32_t seed)
{
    Build(w, seed);
    std::mt19937 r(seed + 81);
    gIndex = r() % 6 ? static_cast<int32_t>(r() % 8) - 1 : static_cast<int32_t>(r());
}

void CompareFootprint(difftest::Context &ctx, const char *name, uint32_t rva, FootprintFn ours, uint32_t cases)
{
    Harness harness(ctx);
    const FootprintFn original = ctx.Original<FootprintFn>(rva);
    auto run = [](FootprintFn fn) {
        return [fn](World &w) { return Rel(fn(w.data, reinterpret_cast<float *>(w.At(kOut)), gIndex)); };
    };
    tsworld::Compare(ctx, name, cases, BuildFootprint, run(original), run(ours));
}

} // namespace

// 0x52f9d0: GetTableEntry1OrField12, slot 52.
DIFF_TEST(TSObject_GetTableEntry1OrField12, 0x52f9d0)
{
    CompareNoArgs(ctx, "GetTableEntry1OrField12", 0x52f9d0, Ours<Fn0>(&cTSObject::GetTableEntry1OrField12), ~0u, 3000);
}

// 0x52faa0: GetTableEntry2OrField12, slot 53.
DIFF_TEST(TSObject_GetTableEntry2OrField12, 0x52faa0)
{
    CompareNoArgs(ctx, "GetTableEntry2OrField12", 0x52faa0, Ours<Fn0>(&cTSObject::GetTableEntry2OrField12), ~0u, 3000);
}

// 0x5469b0: GetPlacementSegmentA, slot 163.
DIFF_TEST(TSObject_GetPlacementSegmentA, 0x5469b0)
{
    CompareFootprint(ctx, "GetPlacementSegmentA", 0x5469b0, Ours<FootprintFn>(&cTSObject::GetPlacementSegmentA), 3000);
}

// 0x544960: GetPlacementCornerRect, slot 164.
DIFF_TEST(TSObject_GetPlacementCornerRect, 0x544960)
{
    CompareFootprint(ctx, "GetPlacementCornerRect", 0x544960, Ours<FootprintFn>(&cTSObject::GetPlacementCornerRect),
                     3000);
}

// 0x5468d0: GetPlacementSegmentB, slot 165.
DIFF_TEST(TSObject_GetPlacementSegmentB, 0x5468d0)
{
    CompareFootprint(ctx, "GetPlacementSegmentB", 0x5468d0, Ours<FootprintFn>(&cTSObject::GetPlacementSegmentB), 3000);
}

// 0x542ed0: GetAttribute67SegmentA, slot 166.
DIFF_TEST(TSObject_GetAttribute67SegmentA, 0x542ed0)
{
    CompareFootprint(ctx, "GetAttribute67SegmentA", 0x542ed0, Ours<FootprintFn>(&cTSObject::GetAttribute67SegmentA),
                     3000);
}

// 0x5443c0: GetAttribute67CornerRect, slot 167.
DIFF_TEST(TSObject_GetAttribute67CornerRect, 0x5443c0)
{
    CompareFootprint(ctx, "GetAttribute67CornerRect", 0x5443c0,
                     Ours<FootprintFn>(&cTSObject::GetAttribute67CornerRect), 3000);
}

// 0x5448c0: GetPlacementCornerRectB, slot 168.
DIFF_TEST(TSObject_GetPlacementCornerRectB, 0x5448c0)
{
    CompareFootprint(ctx, "GetPlacementCornerRectB", 0x5448c0, Ours<FootprintFn>(&cTSObject::GetPlacementCornerRectB),
                     3000);
}

// 0x544450: GetFootprintTileRect, slot 169.
DIFF_TEST(TSObject_GetFootprintTileRect, 0x544450)
{
    CompareFootprint(ctx, "GetFootprintTileRect", 0x544450, Ours<FootprintFn>(&cTSObject::GetFootprintTileRect), 3000);
}

// 0x544700: QuadrantCornerRect (the corner bit's half-tile rectangle; called by slots 164 / 167 / 168).
DIFF_TEST(TSObject_QuadrantCornerRect, 0x544700)
{
    using Fn = float *(__thiscall *)(void *, float *, uint32_t);
    Harness harness(ctx);
    const Fn original = ctx.Original<Fn>(0x544700);
    const Fn ours = Ours<Fn>(&cTSObject::QuadrantCornerRect);
    auto run = [](Fn fn) {
        return [fn](World &w) {
            // Every corner bit, as a short under random high bits, and some other values.
            static constexpr uint32_t kBits[] = {0x1, 0x2, 0x4, 0x8, 0x10, 0x20, 0x40, 0x80,
                                                 0x100, 0x200, 0x400, 0x800, 0, 0x3, 0x1000};
            const uint32_t pick = static_cast<uint32_t>(gIndex) % (std::size(kBits) + 1);
            const uint32_t bit = pick < std::size(kBits) ? kBits[pick] | (static_cast<uint32_t>(gIndex) & 0xffff0000u)
                                                         : static_cast<uint32_t>(gIndex);
            return Rel(fn(w.data, reinterpret_cast<float *>(w.At(kOut)), bit));
        };
    };
    tsworld::Compare(ctx, "QuadrantCornerRect", 2000,
                     [](World &w, uint32_t seed) {
                         Build(w, seed);
                         std::mt19937 r(seed + 82);
                         gIndex = static_cast<int32_t>(r());
                     },
                     run(original), run(ours));
}

// 0x542fc0: IsAvailable, slot 188.
DIFF_TEST(TSObject_IsAvailable, 0x542fc0)
{
    CompareNoArgs(ctx, "IsAvailable", 0x542fc0, Ours<Fn0>(&cTSObject::IsAvailable), 0xffu, 2000);
}

// 0x5344d0: NotifyEvent9AndRoutingOwner, slot 207.
DIFF_TEST(TSObject_NotifyEvent9AndRoutingOwner, 0x5344d0)
{
    CompareNoArgs(ctx, "NotifyEvent9AndRoutingOwner", 0x5344d0, Ours<Fn0>(&cTSObject::NotifyEvent9AndRoutingOwner), 0,
                  3000);
}

// 0x534540: ApplyOwnerIdChange, slot 209.
DIFF_TEST(TSObject_ApplyOwnerIdChange, 0x534540)
{
    CompareNoArgs(ctx, "ApplyOwnerIdChange", 0x534540, Ours<Fn0>(&cTSObject::ApplyOwnerIdChange), 0, 4000);
}

// 0x5aea60: NotifyRoutingOwnerEvent (slots 207 / 209 call it for routing containers).
DIFF_TEST(TSObject_NotifyRoutingOwnerEvent, 0x5aea60)
{
    CompareNoArgs(ctx, "NotifyRoutingOwnerEvent", 0x5aea60, Ours<Fn0>(&cTSObject::NotifyRoutingOwnerEvent), 0, 3000);
}

// 0x52dc60: AppendRoutingSlot, slot 256.
DIFF_TEST(TSObject_AppendRoutingSlot, 0x52dc60)
{
    using Fn = void(__thiscall *)(void *, void *);
    Harness harness(ctx);
    AllocatorServiceCell service(ctx);
    const Fn original = ctx.Original<Fn>(0x52dc60);
    const Fn ours = Ours<Fn>(&cTSObject::AppendRoutingSlot);
    static bool nullSlot = false;
    auto run = [](Fn fn) {
        return [fn](World &w) { return fn(w.data, nullSlot ? nullptr : w.At(kSlotObject)), 0u; };
    };
    tsworld::Compare(ctx, "AppendRoutingSlot", 2000,
                     [](World &w, uint32_t seed) {
                         Build(w, seed);
                         nullSlot = seed % 9 == 0;
                     },
                     run(original), run(ours));
}


// ---- The tree stack dump (slot 260) and the stream's text operators ----
//
// The dump's fakes: the tree sim face at +4 (its stack, error code, step count), the stack and up to four frames, the
// object module and the object it finds, each frame's tree owner (its tree and the tree's file reference), the debug
// service at +0x44 and the sink. Texts the fakes hand back are names from a short table (empty, short, past the
// string's inline buffer); every text that reaches the sink, and every Sprintf (stood in on both sides: the image's
// reaches the CRT's formatter), is logged as a hash of its characters.

namespace {

constexpr size_t kTreeSimFace = 0x004;
constexpr size_t kDebugService = 0x044; // the tree sim's mDebugService
constexpr size_t kStack = 0x2000;
constexpr size_t kModule = 0x2010;
constexpr size_t kFound = 0x2020;      // the object the module finds
constexpr size_t kOwner = 0x2030;
constexpr size_t kTree = 0x2040;
constexpr size_t kDebug = 0x2050;
constexpr size_t kFileRef = 0x2060;
constexpr size_t kSink = 0x2070;
constexpr size_t kFrames = 0x2100;     // four frames of 0x40 bytes
constexpr size_t kFrameBytes = 0x40;

// A frame's fields (the fakes' own layout).
constexpr size_t kFrameOwner = 0x04, kFrameStackObject = 0x08, kFrameTreeId = 0x0c, kFrameNode = 0x10,
                 kFrameResume = 0x14, kFrameArgCount = 0x18, kFrameLocalCount = 0x19, kFrameName = 0x1a,
                 kFrameArgs = 0x1c, kFrameLocals = 0x2c;

void *gTreeSimVt[26];
void *gStackVt[32];
void *gFrameVt[38];
void *gModuleVt[30];
void *gOwnerVt[24];
void *gTreeVt[9];
void *gDebugVt[5];
void *gFileRefVt[15];
void *gSinkVt[16];

const char *const kNames[] = {"", "Counter", "Chair - Living - Pine Wood Deluxe", "x"};

uint32_t Hash(const char *text)
{
    if (!text) return 0xffffffffu;
    uint32_t h = 2166136261u;
    for (; *text; ++text) h = (h ^ static_cast<uint8_t>(*text)) * 16777619u;
    return h;
}

const char *NameAt(const void *self, size_t at)
{
    return kNames[static_cast<const uint8_t *>(self)[at] % std::size(kNames)];
}

template <typename T> T FieldOf(const void *self, size_t at)
{
    T value;
    std::memcpy(&value, static_cast<const uint8_t *>(self) + at, sizeof(value));
    return value;
}

// Narrow answers come back under random high bits.
uint32_t Narrow(uint32_t value, uint32_t mask) { return (NextRandom() & ~mask) | (value & mask); }

cRZString *__cdecl StandSprintf(cRZString *self, const char *format, ...)
{
    char text[512];
    va_list args;
    va_start(args, format);
    std::vsnprintf(text, sizeof(text), format, args);
    va_end(args);
    Note(31, nullptr, Hash(format), Hash(text));
    self->mString = text;
    return self;
}

void SetText(void *string, const char *text) { static_cast<cRZString *>(string)->mString = text; }

// The object (gObjVt): its name, its tree error text, its object module.
uint32_t __fastcall GetObjectModuleFake(void *self, void *) { return Note(63, self), reinterpret_cast<uint32_t>(tsworld::gWorld->At(kModule)); }
const char *__fastcall GetNameFake(void *self, void *) { return Note(92, self), NameAt(self, 0x1ce); }
void __fastcall GetTreeErrorTextFake(void *self, void *, void *out)
{
    Note(261, self);
    SetText(out, NameAt(self, 0x1cf));
}

// The tree sim face.
uint32_t __fastcall GetStackFake(void *self, void *) { return Note(3003, self), reinterpret_cast<uint32_t>(tsworld::gWorld->At(kStack)); }
uint32_t __fastcall GetErrorCodeFake(void *self, void *)
{
    Note(3017, self);
    const uint32_t answer = NextRandom();
    return (answer >> 8) % 2 ? answer : answer & 0xffff0000u;
}
uint32_t __fastcall GetStepCountFake(void *self, void *) { return Note(3025, self), NextRandom(); }

// The stack.
int32_t gFrameCount = 0;
uint32_t __fastcall GetAtFake(void *self, void *, int32_t index)
{
    Note(4029, self, index);
    return reinterpret_cast<uint32_t>(tsworld::gWorld->At(kFrames + kFrameBytes * (static_cast<uint32_t>(index) & 3)));
}
uint32_t __fastcall CountFake(void *self, void *) { return Note(4031, self), static_cast<uint32_t>(gFrameCount); }

// A frame.
uint32_t __fastcall FrameTreeIdFake(void *self, void *) { return Note(5009, self), FieldOf<uint32_t>(self, kFrameTreeId); }
uint32_t __fastcall FrameStackObjectFake(void *self, void *)
{
    return Note(5012, self), Narrow(FieldOf<uint16_t>(self, kFrameStackObject), 0xffff);
}
uint32_t __fastcall FrameNodeFake(void *self, void *) { return Note(5014, self), Narrow(FieldOf<uint16_t>(self, kFrameNode), 0xffff); }
uint32_t __fastcall FrameResumeFake(void *self, void *) { return Note(5018, self), FieldOf<uint32_t>(self, kFrameResume); }
uint32_t __fastcall FrameOwnerFake(void *self, void *) { return Note(5020, self), FieldOf<uint32_t>(self, kFrameOwner); }
uint32_t __fastcall FrameArgCountFake(void *self, void *) { return Note(5026, self), Narrow(FieldOf<uint8_t>(self, kFrameArgCount), 0xff); }
uint32_t __fastcall FrameLocalCountFake(void *self, void *)
{
    return Note(5027, self), Narrow(FieldOf<uint8_t>(self, kFrameLocalCount), 0xff);
}
uint32_t __fastcall FrameArgFake(void *self, void *, int32_t index)
{
    Note(5030, self, index);
    return Narrow(FieldOf<uint16_t>(self, kFrameArgs + 2 * (static_cast<uint32_t>(index) & 7)), 0xffff);
}
uint32_t __fastcall FrameLocalFake(void *self, void *, int32_t index)
{
    Note(5031, self, index);
    return Narrow(FieldOf<uint16_t>(self, kFrameLocals + 2 * (static_cast<uint32_t>(index) & 7)), 0xffff);
}
void __fastcall FrameTreeNameFake(void *self, void *, void *name)
{
    Note(5037, self);
    SetText(name, NameAt(self, kFrameName));
}

// The object module, the owner, its tree, the file reference, the debug service.
uint32_t __fastcall FindObjectFake(void *self, void *, int32_t number)
{
    Note(6029, self, number);
    return (NextRandom() >> 8) % 3 ? reinterpret_cast<uint32_t>(tsworld::gWorld->At(kFound)) : 0;
}
uint32_t __fastcall GetSourceForIdFake(void *self, void *, int32_t id)
{
    Note(7017, self, id);
    return (NextRandom() >> 8) % 3 ? reinterpret_cast<uint32_t>(tsworld::gWorld->At(kFileRef)) : 0;
}
uint32_t __fastcall GetTreeFake(void *self, void *, uint32_t id)
{
    Note(7023, self, id);
    return (NextRandom() >> 8) % 4 ? reinterpret_cast<uint32_t>(tsworld::gWorld->At(kTree)) : 0;
}
uint32_t __fastcall GetTreeVersionFake(void *self, void *) { return Note(8008, self), NextRandom(); }
const char *__fastcall GetNodeTextFake(void *self, void *, void *owner, int32_t treeId, uint32_t node)
{
    Note(9004, self, Rel(owner), treeId, node);
    return kNames[(NextRandom() >> 8) % std::size(kNames)];
}
uint32_t __fastcall GetDisplayNameFake(void *self, void *, void *out)
{
    Note(10014, self);
    SetText(out, kNames[(NextRandom() >> 8) % std::size(kNames)]);
    return NextRandom();
}

// The sink.
uint32_t __fastcall SetRZCharStrFake(void *self, void *, const char *text) { return Note(11014, self, Hash(text)), NextRandom(); }
uint32_t __fastcall SetGZStrFake(void *self, void *, const cIGZString *text)
{
    Note(11015, self, Hash(reinterpret_cast<const cRZString *>(text)->mString.c_str()));
    return NextRandom();
}

struct DumpSetup {
    DumpSetup()
    {
        Set(gObjVt, 63, &GetObjectModuleFake);
        Set(gObjVt, 92, &GetNameFake);
        Set(gObjVt, 261, &GetTreeErrorTextFake);
        // GetStack: the original calls slot 4, ours the const twin, slot 3; both are the one body (0x158f90).
        Set(gTreeSimVt, 3, &GetStackFake);
        Set(gTreeSimVt, 4, &GetStackFake);
        Set(gTreeSimVt, 17, &GetErrorCodeFake);
        Set(gTreeSimVt, 25, &GetStepCountFake);
        Set(gStackVt, 9, &GetAtFake);
        Set(gStackVt, 10, &CountFake);
        Set(gFrameVt, 9, &FrameTreeIdFake);
        Set(gFrameVt, 12, &FrameStackObjectFake);
        Set(gFrameVt, 14, &FrameNodeFake);
        Set(gFrameVt, 18, &FrameResumeFake);
        Set(gFrameVt, 20, &FrameOwnerFake);
        Set(gFrameVt, 26, &FrameArgCountFake);
        Set(gFrameVt, 27, &FrameLocalCountFake);
        Set(gFrameVt, 30, &FrameArgFake);
        Set(gFrameVt, 31, &FrameLocalFake);
        Set(gFrameVt, 37, &FrameTreeNameFake);
        Set(gModuleVt, 29, &FindObjectFake);
        for (void **vt : {gOwnerVt, gTreeVt}) {
            Set(vt, 1, &AddRefFake);
            Set(vt, 2, &ReleaseFake);
        }
        Set(gOwnerVt, 17, &GetSourceForIdFake);
        Set(gOwnerVt, 23, &GetTreeFake);
        Set(gTreeVt, 8, &GetTreeVersionFake);
        Set(gDebugVt, 4, &GetNodeTextFake);
        Set(gFileRefVt, 14, &GetDisplayNameFake);
        Set(gSinkVt, 14, &SetRZCharStrFake);
        Set(gSinkVt, 15, &SetGZStrFake);
    }
} const gDumpSetup;

bool gNullSink = false;

void BuildDump(World &w, uint32_t seed)
{
    Build(w, seed);
    std::mt19937 r(seed + 260);
    w.Put<void *>(kTreeSimFace, gTreeSimVt);
    if (r() % 3) w.Link(kDebugService, kDebug);
    else w.Put<void *>(kDebugService, nullptr);
    w.Put<void *>(kStack, gStackVt);
    w.Put<void *>(kModule, gModuleVt);
    w.Put<void *>(kFound, gObjVt);
    w.Put<void *>(kOwner, gOwnerVt);
    w.Put<void *>(kTree, gTreeVt);
    w.Put<void *>(kDebug, gDebugVt);
    w.Put<void *>(kFileRef, gFileRefVt);
    w.Put<void *>(kSink, gSinkVt);
    gFrameCount = static_cast<int32_t>(r() % 5);
    for (size_t i = 0; i < 4; ++i) {
        const size_t frame = kFrames + kFrameBytes * i;
        w.Put<void *>(frame, gFrameVt);
        if (r() % 4) w.Link(frame + kFrameOwner, kOwner);
        else w.Put<void *>(frame + kFrameOwner, nullptr);
        w.Put<uint8_t>(frame + kFrameArgCount, static_cast<uint8_t>(r() % 9));
        w.Put<uint8_t>(frame + kFrameLocalCount, static_cast<uint8_t>(r() % 9));
    }
    gNullSink = r() % 6 == 0;
}

struct DumpHarness {
    Harness world;
    shape::StandIn sprintfStand{0x1ad6f7, shape::OurVirtualBody<cRZString>(&cRZString::Sprintf), &StandSprintf};
    explicit DumpHarness(difftest::Context &ctx) : world(ctx) {}
};

} // namespace

// 0x57cfb0: DumpTreeStack, slot 260.
DIFF_TEST(TSObject_DumpTreeStack, 0x57cfb0)
{
    using Fn = void(__thiscall *)(void *, void *);
    DumpHarness harness(ctx);
    const Fn original = ctx.Original<Fn>(0x57cfb0);
    const Fn ours = Ours<Fn>(&cTSObject::DumpTreeStack);
    auto run = [](Fn fn) {
        return [fn](World &w) { return fn(w.data, gNullSink ? nullptr : w.At(kSink)), 0u; };
    };
    tsworld::Compare(ctx, "DumpTreeStack", 3000, BuildDump, run(original), run(ours));
}

// 0x57cb40 / 0x57cb60: the stream's text operators (the cIGZString one calls SetGZStr, the C string one SetRZCharStr);
// both return the stream.
template <typename Fn, typename Text> void CompareStreamOperator(difftest::Context &ctx, const char *name, uint32_t rva,
                                                                 Fn ours, Text text)
{
    Harness harness(ctx);
    const Fn original = ctx.Original<Fn>(rva);
    auto run = [text](Fn fn) {
        return [fn, text](World &w) { return Rel(&fn(*reinterpret_cast<cIGZOStream *>(w.At(kSink)), text(w))); };
    };
    tsworld::Compare(ctx, name, 500, BuildDump, run(original), run(ours));
}

DIFF_TEST(TSObject_StreamWriteGZString, 0x57cb40)
{
    using Fn = cIGZOStream &(__cdecl *)(cIGZOStream &, const cIGZString &);
    static cRZString text;
    CompareStreamOperator(ctx, "StreamWriteGZString", 0x57cb40, static_cast<Fn>(&operator<<),
                          [](World &w) -> const cIGZString & {
                              text.mString = NameAt(w.data, 0x1d0);
                              return text;
                          });
}

DIFF_TEST(TSObject_StreamWriteCString, 0x57cb60)
{
    using Fn = cIGZOStream &(__cdecl *)(cIGZOStream &, const char *);
    CompareStreamOperator(ctx, "StreamWriteCString", 0x57cb60, static_cast<Fn>(&operator<<),
                          [](World &w) { return NameAt(w.data, 0x1d1); });
}

// ---- Slot 290: ApplyMaterialOverride ----
//
// The object's +0x288 map is a real std::map of subset names, built before the call and destroyed after it (its
// contents logged, its cells restored), as slice 5's material cases do; the image's new / delete (0x824632 / 0x824624)
// are ours for the test's length, so the nodes and long strings either side allocates are freed by our code. The model
// is a recording cIObject with a virtual cIGZUnknown base (released through its vbtable); material entries, their
// materials, the string set, the catalog and its list storage, the tree sim, the function table and the display list's
// render strategy are recording fakes in the world. The allocator service the catalog list frees its storage through is
// a recording fake put in the image's cache.
// Narrowings (docs/verification.md): there is no framework, so the catalog is there only when its cache cell is set; the
// display list (cell 0x10f9028) is always there (its getter asks the framework otherwise); the catalog lists non-null
// entries.
namespace {

constexpr size_t kStringSet = 0x18c;     // cTSObject::mStringSet
constexpr size_t kOverrides = 0x288;     // cTSObject::mMaterialOverrides
constexpr size_t kModel = 0x1000;        // the cIObject (vtable, vbtable pointer) ...
constexpr size_t kModelBase = 0x100c;    // ... and its cIGZUnknown base
constexpr size_t kEntries = 0x1100;      // six material entries, 0x20 apart
constexpr size_t kEntryBytes = 0x20;
constexpr int kEntryCount = 6;
constexpr size_t kBases = 0x1200;        // four materials, 0x10 apart
constexpr int kBaseCount = 4;
constexpr size_t kStrings = 0x1300;
constexpr size_t kCatalog = 0x1310;
constexpr size_t kMatTreeSim = 0x1320;
constexpr size_t kFnTable = 0x1330;
constexpr size_t kFunction = 0x1340;
constexpr size_t kTreeOwnerAt = 0x1350;
constexpr size_t kDisplayList = 0x1360;
constexpr size_t kStrategy = 0x1370;
constexpr size_t kRefresher = 0x1380;
constexpr size_t kMatAllocator = 0x1390;
constexpr size_t kListStorage = 0x1400;  // the catalog list's storage (room for eight)
constexpr uint32_t kListRoom = 8;

// An entry's fields (the fakes' own layout).
constexpr size_t kEntrySubset = 0x04, kEntryMaterial = 0x05, kEntryModelName = 0x06, kEntryFamily = 0x08,
                 kEntryGuid = 0x14;

// Mixed case and "_" pin the map's order; the long names make both sides' strings allocate.
constexpr const char *kSubsets[] = {"", "a", "body", "hair", "Body", "top_a", "zzzzzzzzzzzzzzz",
                                    "a subset name past fifteen"};
constexpr const char *kMaterials[] = {"", "wood", "pine_wood_deluxe_material", "Metal"};

using Overrides = MaterialOverrideMap;

struct MaterialCase {
    bool treeSim, function, strategy;
    uint32_t listed;     // how many entries the catalog lists (0: none)
    bool listStorage;    // false: the list is left without storage
    uint8_t picks[kListRoom];
    int16_t treeId;
    uint32_t argument;   // the entry passed (kEntryCount: null)
};
MaterialCase gMat{};
uint8_t gSavedOverrides[sizeof(Overrides)];

void *gMatObjVt[400];
void *gModelVt[108];
void *gModelBaseVt[3];
const int32_t gModelVbtable[2] = {-4, 8}; // the base sits 8 bytes past the vbtable pointer
void *gEntryVt[11];
void *gBaseVt[14];
void *gStringsVt[11];
void *gCatalogVt[10];
void *gMatTreeSimVt[16];
void *gFnTableVt[12];
void *gFunctionVt[7];
void *gDisplayListVt[43];
void *gStrategyVt[3];
void *gRefresherVt[7];
void *gMatAllocatorVt[5];

void *W(size_t at) { return tsworld::gWorld->At(at); }
const char *Text(const void *string) { return static_cast<const cRZString *>(string)->mString.c_str(); }
uint8_t ByteOf(const void *self, size_t at) { return static_cast<const uint8_t *>(self)[at]; }

// The object.
uint32_t __fastcall FindModelInterfaceFake(void *self, void *, uint32_t classId, uint32_t iid, void **out)
{
    Note(9, self, classId, iid);
    const uint32_t answer = NextRandom();
    // A lookup that succeeds always hands back the interface (a query never answers yes with nothing).
    const bool found = (answer >> 8) % 8 != 0;
    if (found) *out = W(kModel);
    return (answer & 0xffffff00u) | (found && (answer >> 12) % 8 != 0 ? 1u : 0u);
}
int32_t __fastcall FindMaterialAnimIndexFake(void *self, void *, void *model, void *subset, void *material)
{
    Note(351, self, Hash(Text(model)), Hash(Text(subset)), Hash(Text(material)));
    const uint32_t answer = NextRandom() >> 8;
    return answer % 3 == 0 ? -1 - static_cast<int32_t>((answer >> 4) % 3) : static_cast<int32_t>((answer >> 4) % 4);
}
void *__fastcall MatGetTreeSimFake(void *self, void *) { return Note(6, self), gMat.treeSim ? W(kMatTreeSim) : nullptr; }
void *__fastcall GetFunctionTableFake(void *self, void *) { return Note(91, self), W(kFnTable); }
void *__fastcall GetTreeOwnerFake(void *self, void *) { return Note(89, self), W(kTreeOwnerAt); }

// The model and its base.
void __fastcall ForEachSkinExtensionFake(void *self, void *, uint32_t material, uint32_t subset, uint32_t flags)
{
    Note(104, self, Hash(reinterpret_cast<const char *>(material)), Hash(reinterpret_cast<const char *>(subset)), flags);
}
void __fastcall SetUnidentified117Fake(void *self, void *, uint32_t flag) { Note(107, self, flag); }

// The material entries and their materials.
uint32_t Entry(const void *self) { return (Rel(self) - kEntries) / kEntryBytes; }
void *__fastcall GetMaterialBaseFake(void *self, void *)
{
    Note(3, self);
    return W(kBases + 0x10 * (ByteOf(self, kEntryMaterial) % kBaseCount));
}
uint32_t __fastcall GetObjectGuidFake(void *self, void *) { return Note(4, self), FieldOf<uint32_t>(self, kEntryGuid); }
std::string *__fastcall GetModelNameFake(void *self, void *, std::string *out)
{
    Note(5, self);
    return ::new (out) std::string(kMaterials[(ByteOf(self, kEntryModelName) + 1) % std::size(kMaterials)]);
}
std::string *__fastcall GetSubsetNameFake(void *self, void *, std::string *out)
{
    Note(6, self);
    return ::new (out) std::string(kSubsets[ByteOf(self, kEntrySubset) % std::size(kSubsets)]);
}
const void *__fastcall GetFamilyFake(void *self, void *)
{
    Note(10, self);
    return static_cast<const uint8_t *>(self) + kEntryFamily;
}
const char *__fastcall GetBaseNameFake(void *self, void *)
{
    Note(13, self);
    return kMaterials[ByteOf(self, 4) % std::size(kMaterials)];
}

// The string set, the catalog and the allocator its list frees through.
uint32_t __fastcall SetStringFake(void *self, void *, const void *name, int32_t index, uint32_t flags)
{
    Note(10, self, Hash(Text(name)), static_cast<uint32_t>(index), flags);
    return NextRandom();
}
void __fastcall GetByGroupFake(void *self, void *, ServiceRefVector *out, uint32_t group, const void *name,
                               const void *nameFilter, const void *keyFilter)
{
    // The list is a local of the caller (its address differs by side), so only that it arrives empty is logged.
    Note(9, self, out->mFirst == nullptr && out->mLast == nullptr, group, Rel(name), Rel(nameFilter), Rel(keyFilter));
    if (!gMat.listStorage) return;
    auto *const storage = static_cast<void **>(W(kListStorage));
    for (uint32_t i = 0; i < gMat.listed; ++i) storage[i] = W(kEntries + kEntryBytes * (gMat.picks[i] % kEntryCount));
    out->mFirst = storage;
    out->mLast = storage + gMat.listed;
    out->mEnd = storage + kListRoom;
}
// The allocator service frees through the memory functions (its slot 4 forwards to RZMemory::Free), so both sides log
// the same free: the original through the service, ours through RZMemory::Free (stood in by WorldFree).
void __fastcall MatAllocatorFreeFake(void *, void *, void *mem) { WorldFree(mem); }

// The tree run afterwards.
uint32_t __fastcall CallTreeFake(void *self, void *, void *owner, uint32_t word1a, uint32_t treeId, uint32_t word18,
                                 uint32_t word1c, const uint16_t *args, uint32_t result, uint32_t flag)
{
    Note(15, self, Rel(owner), word1a, treeId, word18, word1c, args[0], args[1], args[2], args[3], result, flag);
    return NextRandom();
}
void *__fastcall GetFunctionFake(void *self, void *, uint32_t index)
{
    Note(11, self, index);
    return gMat.function ? W(kFunction) : nullptr;
}
uint32_t __fastcall GetFunctionTreeIdFake(void *self, void *)
{
    Note(6, self);
    return Narrow(static_cast<uint16_t>(gMat.treeId), 0xffffu);
}

// The display list's render strategy.
void *__fastcall GetRenderStrategyFake(void *self, void *) { return Note(42, self), gMat.strategy ? W(kStrategy) : nullptr; }
uint32_t __fastcall StrategyQueryFake(void *self, void *, uint32_t iid, void **out)
{
    Note(0, self, iid);
    const uint32_t answer = NextRandom();
    const bool found = (answer >> 8) % 4 != 0; // a yes always comes with the interface
    if (found) *out = W(kRefresher);
    return (answer & 0xffffff00u) | (found && (answer >> 12) % 4 != 0 ? 1u : 0u);
}
void __fastcall InvalidateFake(void *self, void *) { Note(6, self); }

struct MaterialSetup {
    MaterialSetup()
    {
        Set(gMatObjVt, 6, &MatGetTreeSimFake);
        Set(gMatObjVt, 9, &FindModelInterfaceFake);
        Set(gMatObjVt, 89, &GetTreeOwnerFake);
        Set(gMatObjVt, 91, &GetFunctionTableFake);
        Set(gMatObjVt, 351, &FindMaterialAnimIndexFake);
        Set(gModelVt, 104, &ForEachSkinExtensionFake);
        Set(gModelVt, 107, &SetUnidentified117Fake);
        Set(gModelBaseVt, 1, &AddRefFake);
        Set(gModelBaseVt, 2, &ReleaseFake);
        Set(gEntryVt, 1, &AddRefFake);
        Set(gEntryVt, 2, &ReleaseFake);
        Set(gEntryVt, 3, &GetMaterialBaseFake);
        Set(gEntryVt, 4, &GetObjectGuidFake);
        Set(gEntryVt, 5, &GetModelNameFake);
        Set(gEntryVt, 6, &GetSubsetNameFake);
        Set(gEntryVt, 10, &GetFamilyFake);
        Set(gBaseVt, 13, &GetBaseNameFake);
        Set(gStringsVt, 10, &SetStringFake);
        Set(gCatalogVt, 9, &GetByGroupFake);
        Set(gMatAllocatorVt, 4, &MatAllocatorFreeFake);
        Set(gMatTreeSimVt, 15, &CallTreeFake);
        Set(gFnTableVt, 11, &GetFunctionFake);
        Set(gFunctionVt, 6, &GetFunctionTreeIdFake);
        Set(gDisplayListVt, 42, &GetRenderStrategyFake);
        Set(gStrategyVt, 0, &StrategyQueryFake);
        Set(gStrategyVt, 2, &ReleaseFake);
        Set(gRefresherVt, 2, &ReleaseFake);
        Set(gRefresherVt, 6, &InvalidateFake);
    }
} const gMaterialSetup;

void *__cdecl GameNew(size_t size) { return ::operator new(size); }
void __cdecl GameDelete(void *block, size_t) { ::operator delete(block); }

// The image cells the test points at world fakes (restored after).
struct MaterialHarness {
    ImageCell framework, catalog, display, allocator;
    int *guard;
    int savedGuard;
    shape::CodePatch gameNew{0x824632, reinterpret_cast<const void *>(&GameNew)};
    shape::CodePatch gameDelete{0x824624, reinterpret_cast<const void *>(&GameDelete)};
    shape::StandIn frees{0x1be3a1, &RZMemory::Free, &WorldFree};
    explicit MaterialHarness(difftest::Context &ctx)
        : framework(ctx, 0x10c9378), catalog(ctx, 0x10faf7c), display(ctx, 0x10f9028), allocator(ctx, 0x10c95d4),
          guard(ctx.image.At<int>(0x10c95d8)), savedGuard(*guard)
    {
    }
    ~MaterialHarness() { *guard = savedGuard; }
    MaterialHarness(const MaterialHarness &) = delete;
    MaterialHarness &operator=(const MaterialHarness &) = delete;
};
MaterialHarness *gMaterialHarness = nullptr;

Overrides &OverridesOf(World &w) { return *std::launder(reinterpret_cast<Overrides *>(w.At(kOverrides))); }

void BuildMaterial(World &w, uint32_t seed)
{
    std::mt19937 r = tsworld::Randomize(w, seed);
    tsworld::gPointerCells.clear();
    gMat = MaterialCase{};

    w.Put<void *>(0, gMatObjVt);
    w.Put<void *>(kModel, gModelVt);
    w.Put<const void *>(kModel + 4, gModelVbtable);
    w.Put<void *>(kModelBase, gModelBaseVt);
    for (int i = 0; i < kEntryCount; ++i) {
        const size_t at = kEntries + kEntryBytes * i;
        w.Put<void *>(at, gEntryVt);
        // Families of 0 / 1 words, so entries share one often.
        for (size_t word = 0; word < 3; ++word)
            w.Put<uint32_t>(at + kEntryFamily + 4 * word, r() % 4 ? 0 : (r() % 2 ? 1 : r()));
    }
    for (int i = 0; i < kBaseCount; ++i) w.Put<void *>(kBases + 0x10 * i, gBaseVt);
    w.Put<void *>(kStrings, gStringsVt);
    w.Link(kStringSet, kStrings);
    w.Put<void *>(kCatalog, gCatalogVt);
    w.Put<void *>(kMatTreeSim, gMatTreeSimVt);
    w.Put<void *>(kFnTable, gFnTableVt);
    w.Put<void *>(kFunction, gFunctionVt);
    w.Put<void *>(kDisplayList, gDisplayListVt);
    w.Put<void *>(kStrategy, gStrategyVt);
    w.Put<void *>(kRefresher, gRefresherVt);
    w.Put<void *>(kMatAllocator, gMatAllocatorVt);
    for (uint32_t i = 0; i < kListRoom; ++i) {
        tsworld::gPointerCells.push_back(kListStorage + 4 * i);
        w.Put<void *>(kListStorage + 4 * i, nullptr);
    }

    // The overrides already kept: some subsets, each with an entry or none.
    Overrides &overrides = *::new (w.At(kOverrides)) Overrides;
    const uint32_t wanted = r() % 5;
    for (uint32_t i = 0; i < wanted; ++i) {
        void *const value = r() % 5 ? w.At(kEntries + kEntryBytes * (r() % kEntryCount)) : nullptr;
        overrides.emplace(cRZString(kSubsets[r() % std::size(kSubsets)]), static_cast<cITSModelMaterialEntry *>(value));
    }
    std::memcpy(gSavedOverrides, w.At(kOverrides), sizeof(gSavedOverrides));

    gMat.argument = r() % 16 ? r() % kEntryCount : kEntryCount;
    gMat.treeSim = r() % 4 != 0;
    gMat.function = r() % 4 != 0;
    gMat.treeId = static_cast<int16_t>(r() % 3 ? r() % 3 : r());
    gMat.strategy = r() % 4 != 0;
    gMat.listStorage = r() % 8 != 0;
    gMat.listed = r() % 5 ? 1 + r() % 6 : 0;
    for (uint8_t &pick : gMat.picks) pick = static_cast<uint8_t>(r());

    *gMaterialHarness->framework.cell = nullptr;
    *gMaterialHarness->catalog.cell = r() % 5 ? w.At(kCatalog) : nullptr;
    *gMaterialHarness->display.cell = w.At(kDisplayList);
    *gMaterialHarness->allocator.cell = w.At(kMatAllocator);
    *gMaterialHarness->guard = INT32_MIN;
    gRandom = r();
}

// Logs the overrides (subset, entry) in order, then destroys them and restores the object's cells.
void FinishMaterial(World &w)
{
    Overrides &overrides = OverridesOf(w);
    tsworld::gTrace.push_back(static_cast<uint32_t>(overrides.size()));
    for (const auto &[subset, entry] : overrides) {
        tsworld::gTrace.push_back(Hash(subset.mString.c_str()));
        tsworld::gTrace.push_back(Rel(entry.Get()));
    }
    overrides.~Overrides();
    std::memcpy(w.At(kOverrides), gSavedOverrides, sizeof(gSavedOverrides));
}

} // namespace

// 0x52d490: ApplyMaterialOverride, slot 290.
DIFF_TEST(TSObject_ApplyMaterialOverride, 0x52d490)
{
    using Fn = uint32_t(__thiscall *)(void *, void *);
    MaterialHarness harness(ctx);
    gMaterialHarness = &harness;
    const Fn original = ctx.Original<Fn>(0x52d490);
    const Fn ours = Ours<Fn>(&cTSObject::ApplyMaterialOverride);
    auto run = [](Fn fn) {
        return [fn](World &w) {
            void *const entry = gMat.argument < kEntryCount ? w.At(kEntries + kEntryBytes * gMat.argument) : nullptr;
            const uint32_t result = fn(w.data, entry) & 0xffu;
            FinishMaterial(w);
            return result;
        };
    };
    tsworld::Compare(ctx, "ApplyMaterialOverride", 3000, BuildMaterial, run(original), run(ours));
    gMaterialHarness = nullptr;
    tsworld::gPointerCells.clear();
}
