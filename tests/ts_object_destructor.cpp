// Differential tests for cTSObject's destructors (src/ts/cTSObjectSlice8.cpp): ~cTSObject 0x52cef0 and the deleting
// destructor 0x52d370. Kept apart from tests/ts_object_slice8.cpp because the object here is a real one on the heap
// (its standard containers, strings and tree sim built by our constructors) with the tree sim fixtures of
// simantics_treesim_services.h, not a byte world.
//
// Each case builds the same object twice (one seed), once for the original and once for ours, with counted fakes in
// its pointer members and slot vectors, its owner tables from malloc, its footprint caches, object arrays and slot
// vectors from an allocator service fake (the game's memory functions stood in for on the same heap), and random
// standard containers (string-keyed material map, named entries/pairs, alarms, effects, object array cursors, tree sim
// components). Compared: the fakes' calls in order (releases, the context's object definition table query, the
// selector's load reference, the allocator service's and the memory functions' frees by block), every block freed on
// the heap (sizes sorted, and the owner tables and the object by address), and the
// fakes' reference counts after.
// Narrowed (docs/verification.md): the destroyed object's own bytes are not compared. The original writes the image's
// cTSObject and cEdithObject tables into them on the way down, ours leaves them (novtable bases); nothing reads a
// destroyed object. The selector is never null when the context has an object definition table (the original and
// ours call through it unchecked; the game always has both).
#include "code_patch.h"
#include "free_recorder.h"
#include "shape.h"
#include "simantics_treesim_services.h"

#include "rz/RZMemory.h"
#include "rz/cGZAllocatorService.h"
#include "ts/cTSObject.h"
#include "ts/cTSRelationshipTable.h"

#include <cstdlib>
#include <cstring>
#include <random>
#include <string>
#include <vector>

namespace {

using namespace tsw;
using shape::P;

constexpr unsigned kCounted = 16;                 // counted fakes: the members, the slot vectors' elements, components

struct DestructorFx {
    LifeFx life;
    void *vtCounted[64];
    void *vtAllocator[6];
    Cell counted[kCounted];
    Cell allocator;
    uint32_t defTable; // what the context answers for its object definition table
    alignas(16) uint8_t object[sizeof(cTSObject)];
};
DestructorFx gFx; // one fixture for both sides: the traces hold offsets in it

// The allocator service's blocks, in the order the case built them: a freed block is recorded by its number.
std::vector<void *> gBlocks;

uint32_t BlockNumber(const void *block)
{
    for (size_t i = 0; i < gBlocks.size(); ++i)
        if (gBlocks[i] == block) return 0xb10c0000u + static_cast<uint32_t>(i);
    return block ? 0xb10cffffu : 0;
}

TSW_FN0(ObjectDefTableFake)
{
    Rec(self, 24, {}, false);
    return gFx.defTable;
}
TSW_FN0(ReleaseLoadRefFake)
{
    Rec(self, 61, {}, false);
    return 0;
}

uint32_t __fastcall AllocateFake(void *, void *, uint32_t bytes)
{
    void *const block = std::malloc(bytes ? bytes : 1);
    gBlocks.push_back(block);
    return P(block);
}
uint32_t __fastcall FreeFake(void *self, void *, void *block)
{
    Rec(self, 4, {BlockNumber(block)}, false);
    std::free(block);
    return 0;
}

void *AllocatorBlock(uint32_t bytes) { return reinterpret_cast<void *>(AllocateFake(nullptr, nullptr, bytes)); }

// The game's memory functions (RZMemory::Malloc 0x1be3b0 / Free 0x1be3a1), which our slot vectors' ReleaseAndFree frees
// through. The original's 0x38f140 / 0x1f1f70 free through the allocator service, whose slot 4 is RZMemory::Free in the
// game, so a free either way is recorded as the service's (the general allocator is not built here).
void *__cdecl GameMallocFake(uint32_t bytes) { return AllocatorBlock(bytes); }
void __cdecl GameFreeFake(void *block) { FreeFake(&gFx.allocator, nullptr, block); }

// The allocator service cache holds the fake for a test's length, and the game's memory functions their stand-ins.
struct AllocatorCell {
    shape::StandIn mallocs{0x1be3b0, &RZMemory::Malloc, &GameMallocFake};
    shape::StandIn frees{0x1be3a1, &RZMemory::Free, &GameFreeFake};
    void *savedCell = HelpersCachedAllocatorService();
    int savedGuard = HelpersCachedAllocatorServiceGuard();
    AllocatorCell()
    {
        HelpersCachedAllocatorService() = &gFx.allocator;
        HelpersCachedAllocatorServiceGuard() = INT32_MIN;
    }
    AllocatorCell(const AllocatorCell &) = delete;
    AllocatorCell &operator=(const AllocatorCell &) = delete;
    ~AllocatorCell()
    {
        HelpersCachedAllocatorService() = savedCell;
        HelpersCachedAllocatorServiceGuard() = savedGuard;
    }
};

template <class T> T *CountedOrNull(std::mt19937 &r, unsigned index, uint32_t nullOdds = 4)
{
    return r() % nullOdds == 0 ? nullptr : reinterpret_cast<T *>(&gFx.counted[index]);
}

std::string RandomText(std::mt19937 &r)
{
    std::string text(r() % 32, 'a'); // past 15 the text has a heap block of its own
    for (char &c : text) c = static_cast<char>('a' + r() % 26);
    return text;
}
cRZString RandomName(std::mt19937 &r) { return cRZString(RandomText(r)); }

void FillVector(std::mt19937 &r, ServiceRefVector &vector, unsigned firstFake)
{
    const uint32_t count = r() % 4;
    const uint32_t capacity = count + r() % 3;
    if (capacity == 0) return;
    vector.mFirst = static_cast<void **>(AllocatorBlock(capacity * 4));
    vector.mLast = vector.mFirst + count;
    vector.mEnd = vector.mFirst + capacity;
    for (uint32_t i = 0; i < count; ++i)
        vector.mFirst[i] = r() % 6 == 0 ? nullptr : &gFx.counted[firstFake + (r() % 3)];
}

void FillFootprint(std::mt19937 &r, FootprintCache &cache)
{
    if (r() % 3 == 0) return;
    const uint32_t count = 1 + r() % 3; // 16-byte rects
    cache.mBegin = static_cast<float *>(AllocatorBlock(count * 16));
    cache.mEnd = cache.mBegin + 4 * (r() % (count + 1));
    cache.mCapacity = cache.mBegin + 4 * count;
}

struct Built {
    cTSObject *object;
    void *ownerTables[2];
};

Built Build(uint32_t seed, void *memory)
{
    std::mt19937 r(seed * 2654435761u + 41);
    BuildLife(gFx.life, seed);
    gFx.life.vtContext[24] = reinterpret_cast<void *>(&ObjectDefTableFake);
    std::memset(gFx.vtCounted, 0, sizeof(gFx.vtCounted));
    gFx.vtCounted[1] = reinterpret_cast<void *>(&AddRefFake);
    gFx.vtCounted[2] = reinterpret_cast<void *>(&ReleaseFake);
    gFx.vtCounted[61] = reinterpret_cast<void *>(&ReleaseLoadRefFake);
    for (Cell &cell : gFx.counted) cell = {gFx.vtCounted, 3};
    std::memset(gFx.vtAllocator, 0, sizeof(gFx.vtAllocator));
    gFx.vtAllocator[3] = reinterpret_cast<void *>(&AllocateFake);
    gFx.vtAllocator[4] = reinterpret_cast<void *>(&FreeFake);
    gFx.allocator = {gFx.vtAllocator, 1};
    gBase = &gFx;
    gBaseSize = sizeof(gFx);
    gBlocks.clear();
    gTrace.reserve(4096); // FreeRecorder: no reallocation of the harness's own in a run
    gBlocks.reserve(64);

    std::memset(memory, 0, sizeof(cTSObject));
    auto *const object = ::new (memory) cTSObject;
    Built built{object, {}};

    gFx.defTable = r() % 3 == 0 ? 0 : static_cast<uint32_t>(r() | 1);
    object->mSelector = CountedOrNull<cITSObjectSelector>(r, 0, gFx.defTable ? 0x7fffffff : 4);
    object->mDefinition = CountedOrNull<ifaces::cITSObjectDefinition>(r, 1);
    object->mUnidentified23C = CountedOrNull<cIGZUnknown>(r, 2);
    object->mInteractionTable = CountedOrNull<ifaces::cITSTreeTable>(r, 3);
    object->mDataTables = CountedOrNull<cITSDataTables>(r, 4);
    object->mAttachment = CountedOrNull<cITSRelationshipTable>(r, 5);
    object->mInventoryCursor = CountedOrNull<cITSInventoryToken>(r, 6);
    object->mStringSet = CountedOrNull<cITSStringSet>(r, 7);
    for (int i = 0; i < 2; ++i) {
        if (r() % 3 == 0) continue;
        const int16_t count = static_cast<int16_t>(1 + r() % 8);
        auto *const table = static_cast<uint16_t *>(std::malloc(count * 2u));
        (i ? object->mOwnerTable2 : object->mOwnerTable1) = table;
        (i ? object->mOwnerTable2Count : object->mOwnerTable1Count) = count;
        built.ownerTables[i] = table;
    }

    FillVector(r, object->mSlots, 8);
    FillVector(r, object->mRoutingSlots, 10);
    FillVector(r, object->mModelSlots, 12);
    FillFootprint(r, object->mBaseFootprint);
    FillFootprint(r, object->mFootprint);

    const uint32_t arrays = r() % 4;
    for (uint32_t i = 0; i < arrays; ++i) object->mObjectArrays.emplace_back(r() % 5);
    object->mObjectArrayCursors.resize(r() % 2 ? arrays : 0);
    for (uint32_t i = 0, n = r() % 4; i < n; ++i)
        object->mMaterialOverrides[RandomName(r)] = CountedOrNull<cITSModelMaterialEntry>(r, 13);
    object->mNamedEntries.resize(r() % 3);
    for (TSObjectNamedEntry &entry : object->mNamedEntries) entry.mName = RandomText(r).c_str();
    object->mNamedPairs.resize(r() % 3);
    for (TSObjectNamedPair &pair : object->mNamedPairs) {
        pair.mFirst = RandomText(r).c_str();
        pair.mSecond = RandomText(r).c_str();
    }
    object->mAlarms.resize(r() % 4);
    for (uint32_t i = 0, n = r() % 3; i < n; ++i)
        object->mEffects.push({0, nullptr, static_cast<int32_t>(r() % 9), 0, 0, nullptr});
    for (uint32_t i = 0, n = r() % 3; i < n; ++i) {
        auto *const component = reinterpret_cast<cIEdithObjectAggregate *>(&gFx.counted[14 + (r() & 1)]);
        object->mComponents.push_back({r() % 8, cRZAutoRefCount<cIEdithObjectAggregate>(component)});
    }
    gTrace.clear();
    return built;
}

void Log(uint32_t word) { gTrace.push_back(word); }

void LogFrees(const difftest::FreeRecorder &frees, const Built &built)
{
    for (void *table : built.ownerTables) Log(table ? frees.Freed(table) : 2u);
    size_t sizes[256];
    const size_t count = frees.SortedSizes(sizes, std::size(sizes));
    Log(static_cast<uint32_t>(count));
    Log(frees.Overflowed());
    for (size_t i = 0; i < count; ++i) Log(static_cast<uint32_t>(sizes[i]));
}

void LogCounts()
{
    for (const Cell &cell : gFx.counted) Log(cell.refs);
    Log(gFx.life.context.refs);
    for (const Cell *cell : {&gFx.life.gate, &gFx.life.serviceC, &gFx.life.debug}) Log(cell->refs);
}

void ReportDifference(difftest::Context &ctx, const char *name, uint32_t seed, const std::vector<uint32_t> &want,
                      const std::vector<uint32_t> &got)
{
    size_t k = 0;
    while (k < want.size() && k < got.size() && want[k] == got[k]) ++k;
    ctx.Fail("%s seed %u: %zu/%zu words, first difference at %zu: 0x%x/0x%x", name, seed, want.size(), got.size(), k,
             k < want.size() ? want[k] : 0xdeadu, k < got.size() ? got[k] : 0xdeadu);
}

} // namespace

DIFF_TEST(TSObject_Destructor, 0x52cef0)
{
    using Destroy = void(__thiscall *)(void *);
    const auto original = ctx.Original<Destroy>(0x52cef0);
    AllocatorCell allocator;
    for (uint32_t seed = 0; seed < 3000; ++seed) {
        std::vector<uint32_t> traces[2];
        for (int side = 0; side < 2; ++side) {
            const InstalledServices services(gFx.life, seed % 3 != 0);
            const Built built = Build(seed, gFx.object);
            {
                difftest::FreeRecorder frees;
                if (side == 0) original(built.object);
                else cTSObjectAdapters::Destruct(built.object, nullptr);
                frees.Stop();
                LogFrees(frees, built);
            }
            LogCounts();
            traces[side] = gTrace;
        }
        ++ctx.cases;
        if (traces[0] != traces[1]) ReportDifference(ctx, "Destructor", seed, traces[0], traces[1]);
    }
    gBase = nullptr;
    gBaseSize = 0;
}

// The deleting destructor: the object on the heap when the flags free it (bit 0), else in the fixture.
DIFF_TEST(TSObject_DeletingDestructor, 0x52d370)
{
    using Delete = void *(__thiscall *)(void *, uint32_t);
    const auto original = ctx.Original<Delete>(0x52d370);
    AllocatorCell allocator;
    for (uint32_t seed = 0; seed < 3000; ++seed) {
        const uint32_t flags = seed & 3;
        std::vector<uint32_t> traces[2];
        for (int side = 0; side < 2; ++side) {
            const InstalledServices services(gFx.life, seed % 3 != 0);
            void *const memory = flags & 1 ? ::operator new(sizeof(cTSObject)) : gFx.object;
            const Built built = Build(seed, memory);
            {
                difftest::FreeRecorder frees;
                void *const returned =
                    side == 0 ? original(built.object, flags) : cTSObjectAdapters::DeletingDestructor(built.object, nullptr, flags);
                frees.Stop();
                Log(returned == memory);
                Log(frees.Freed(memory));
                LogFrees(frees, built);
            }
            LogCounts();
            traces[side] = gTrace;
        }
        ++ctx.cases;
        if (traces[0] != traces[1]) ReportDifference(ctx, "DeletingDestructor", seed, traces[0], traces[1]);
    }
    gBase = nullptr;
    gBaseSize = 0;
}
