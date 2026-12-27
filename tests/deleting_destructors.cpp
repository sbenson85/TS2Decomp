// Differential tests of the deleting destructors and destructors held by byte match alone (src/misc/
// DeletingDestructors.h, src/misc/SmallVirtuals.h, src/gz/cIEventHeader.h). Each side gets its own block of the class's
// size, filled with the same random bytes, and is run inside a shape::DeleteRecorder window with the flags 0..3 and
// random words; compared: the result (this), the destructor reached (the image's at its RVA, which ours also calls
// through OriginalFunction, so one CodePatch logging its receiver stands in on both sides), the delete (count, block,
// size) and the block's bytes afterwards (the recorder keeps a deleted block readable).
// Narrowed for cGZClipboardManagerClipboardData (0xc6d3dd, 0xc6d456; lane 261208c): word 0, the vtable pointer, is left
// out, as each side stores its own table there (pair 0xe9ed84, checked in gz_clipboard.cpp).
#include "difftest.h"
#include "vt_pairs.h"
#include "code_patch.h"
#include "slot_probe.h"

#include "game/game.h"
#include "gz/cIEventHeader.h"
#include "gz/cSLTokenField.h"
#include "rz/cRZFTPClientLowLevel.h"
#include "rz/cRZHTTPFtpClient.h"
#include "rz/cRZHTTPMessage.h"
#include "rz/cRZProcessMemoryInfo.h"
#include "rz/cRZString.h"
#include "misc/ClassesRound3.h"
#include "gz/cGZClipboardManagerClipboard.h"
#include "misc/ClassesRound4.h"
#include "misc/DeletingDestructors.h"
#include "misc/SmallVirtuals.h"
#include "sg/cCompositionTreeIterators.h"
#include "ts/cTSDirectoryCache.h"
#include "ui/cTSUIMode.h"
#include "ui/cTSWinNotification.h"

#include <algorithm>
#include <cstring>
#include <memory>
#include <new>
#include <random>
#include <string>
#include <tuple>
#include <type_traits>
#include <unordered_map>
#include <vector>

namespace {

// The destructor stand-in: logs its receiver (no allocation, so it can run inside the recording window).
uint32_t gDtorSelf[8];
int gDtorCount;
void __fastcall RecordDtor(void *self, void *)
{
    if (gDtorCount < 8) gDtorSelf[gDtorCount] = uint32_t(uintptr_t(self));
    ++gDtorCount;
}

struct Side {
    uint32_t ret;        // 1: the block itself
    int dtors;           // destructor calls
    bool dtorOnBlock;    // each on the block
    int deletes;         // deletes recorded
    bool deletedBlock;   // the first of them was the block
    uint32_t size;       // its size (~0: none)
    std::vector<uint8_t> bytes;
    std::vector<uint32_t> log; // probe calls (the block's address as kBlockWord)
};

constexpr uint32_t kBlockWord = 0xb10cb10c;
// Bytes left out of the comparison (zeroed on both sides): memory a destructor leaves in a library-defined state.
size_t gIgnoreFrom = 0, gIgnoreTo = 0;
bool gIgnoreVTable = false; // word 0 left out: a real class stores our compiler's vtable there, or none
// Set while checking a destructor (a void member) through CheckDeletingWith: the original is called without the flags
// and its result is the block (eax after a void function is not a result).
bool gVoidCall = false;

const uint32_t kFlags[] = {0, 1, 2, 3, 0xfffffffe, 0xffffffff};

// Runs `call(block, flags)` on a fresh block of `size` bytes filled from `seed`; `prepare` may build fields first.
template <class Call, class Prepare>
Side RunSide(shape::DeleteRecorder &deletes, size_t size, uint32_t seed, uint32_t flags, Call call, Prepare prepare)
{
    Side s{};
    s.bytes.resize(size);
    auto *block = static_cast<uint8_t *>(::operator new(size));
    std::mt19937 rng(seed);
    for (size_t k = 0; k < size; ++k) block[k] = uint8_t(rng());
    prepare(block);
    gDtorCount = 0;
    probe::Reset(seed);
    deletes.Begin();
    void *r = call(block, flags);
    deletes.End();
    s.ret = r == block ? 1u : uint32_t(uintptr_t(r));
    s.dtors = gDtorCount;
    s.dtorOnBlock = true;
    for (int i = 0; i < (std::min)(gDtorCount, 8); ++i) s.dtorOnBlock &= gDtorSelf[i] == uint32_t(uintptr_t(block));
    s.deletes = deletes.Count();
    s.deletedBlock = s.deletes > 0 && deletes.At(s.deletes - 1).block == block;
    s.size = s.deletedBlock ? deletes.At(s.deletes - 1).size : ~0u;
    std::memcpy(s.bytes.data(), block, size);
    for (size_t k = gIgnoreFrom; k < gIgnoreTo && k < size; ++k) s.bytes[k] = 0;
    if (gIgnoreVTable) std::fill_n(s.bytes.begin(), 4, uint8_t(0));
    for (uint32_t w : probe::Log()) s.log.push_back(w == uint32_t(uintptr_t(block)) ? kBlockWord : w);
    bool freed = deletes.Deleted(block);
    deletes.Release();
    if (!freed) ::operator delete(block); // outside the window: freed as usual
    return s;
}

unsigned FirstDifference(const std::vector<uint8_t> &a, const std::vector<uint8_t> &b)
{
    for (size_t k = 0; k < a.size() && k < b.size(); ++k)
        if (a[k] != b[k]) return unsigned(k);
    return ~0u;
}

void CompareSides(difftest::Context &ctx, const char *name, uint32_t flags, const Side &a, const Side &b, size_t size)
{
    ++ctx.cases;
    bool deleteWanted = (flags & 1) && !gVoidCall;
    // Narrowing (docs/verification.md): vtpair::SameBytes compares paired vtables at word 0 instead of raw image vptr addresses.
    if (a.ret != b.ret || a.ret != 1 || a.dtors != b.dtors || a.dtorOnBlock != b.dtorOnBlock || a.deletes != b.deletes ||
        a.deletedBlock != b.deletedBlock || a.size != b.size || !vtpair::SameBytes(a.bytes.data(), b.bytes.data(), size) ||
        a.log != b.log || (deleteWanted && (!a.deletedBlock || a.size != size)))
        ctx.Fail("%s flags 0x%x: ret %x/%x, dtors %d/%d (on block %d/%d), deletes %d/%d (block %d/%d, size 0x%x/0x%x), "
                 "bytes %s (first at 0x%x, word 0 %02x%02x%02x%02x/%02x%02x%02x%02x), probe calls %zu/%zu",
                 name, flags, a.ret, b.ret, a.dtors, b.dtors, a.dtorOnBlock, b.dtorOnBlock, a.deletes, b.deletes,
                 a.deletedBlock, b.deletedBlock, a.size, b.size,
                 vtpair::SameBytes(a.bytes.data(), b.bytes.data(), size) ? "same" : "differ", // paired-vtable comparison
                 FirstDifference(a.bytes, b.bytes), a.bytes[3], a.bytes[2], a.bytes[1], a.bytes[0], b.bytes[3], b.bytes[2],
                 b.bytes[1], b.bytes[0], a.log.size(), b.log.size());
}

auto NoPrepare = [](uint8_t *) {};

// One deleting destructor: the original at `rva` against `ours(block, flags)` on blocks of `size` bytes.
template <class Ours, class Prepare = decltype(NoPrepare)>
void CheckDeletingWith(difftest::Context &ctx, const char *name, uint32_t rva, size_t size, Ours ours,
                       Prepare prepare = NoPrepare)
{
    ctx.Mark(name);
    auto orig = ctx.Original<void *(__thiscall *)(void *, uint32_t)>(rva);
    auto origVoid = ctx.Original<void(__thiscall *)(void *)>(rva);
    shape::DeleteRecorder deletes;
    std::mt19937 rng(rva);
    std::vector<uint32_t> flagsList(std::begin(kFlags), std::end(kFlags));
    for (int i = 0; i < 4; ++i) flagsList.push_back(rng());
    for (uint32_t flags : flagsList) {
        uint32_t seed = rng();
        auto original = [&](void *p, uint32_t f) -> void * {
            if (!gVoidCall) return orig(p, f);
            origVoid(p);
            return p;
        };
        Side a = RunSide(deletes, size, seed, flags, original, prepare);
        Side b = RunSide(deletes, size, seed, flags, ours, prepare);
        CompareSides(ctx, name, flags, a, b, size);
    }
}

// Narrowing (docs/verification.md): the classes checked with CheckDeleting and CheckDestruct have an empty destructor, so
// our compiler drops the store of the class's own table that the original makes again (0xa35078 in 0xa35070; 0x61aa4f in
// 0x61aa47; 0x1bab4e before the ret 0x1bab54, and 0x7d86ef before the ret 0x7d86f5: the destructors that 0x1babf3 and
// 0x7d86f6 run). An object that is destroyed holds that table already, so both sides start with it and must leave it.
void SeedTable(uint8_t *block, uint32_t tableRva)
{
    const void *const table = GameAddress<void>(tableRva);
    std::memcpy(block, &table, sizeof(table));
}
constexpr uint32_t kNoFilterTable = 0xe687c0;
constexpr uint32_t kProcessMemoryInfoTable = 0xda31e0;
constexpr uint32_t kRampTable = 0xe02c94;

// The deleting destructor of a real class, through its hook adapter. The block starts as an
// object does, with the class's own table at word 0 (SeedTable).
template <class Object>
void CheckDeleting(difftest::Context &ctx, const char *name, uint32_t rva,
                   Object *(__fastcall *ours)(Object *, void *, uint32_t), uint32_t tableRva)
{
    CheckDeletingWith(
        ctx, name, rva, sizeof(Object),
        [ours](void *p, uint32_t f) -> void * { return ours(static_cast<Object *>(p), nullptr, f); },
        [tableRva](uint8_t *block) { SeedTable(block, tableRva); });
}

// A destructor that only stores a vtable: the original at `rva` against ours, the bytes compared (word 0 seeded: SeedTable).
template <class T> void CheckDestruct(difftest::Context &ctx, const char *name, uint32_t rva, void(__fastcall *ours)(T *),
                                              uint32_t tableRva)
{
    auto orig = ctx.Original<void(__thiscall *)(void *)>(rva);
    std::mt19937 rng(rva);
    for (int i = 0; i < 8; ++i) {
        alignas(T) uint8_t theirs[sizeof(T)], own[sizeof(T)];
        for (size_t k = 0; k < sizeof(T); ++k) theirs[k] = own[k] = uint8_t(rng());
        SeedTable(theirs, tableRva);
        SeedTable(own, tableRva);
        orig(theirs);
        ours(reinterpret_cast<T *>(own));
        ++ctx.cases;
        if (!vtpair::SameBytes(theirs, own, sizeof(T))) ctx.Fail("%s: the objects differ", name);
    }
}

} // namespace

// The interfaces whose destructor is only their own vtable store, real classes both (no destructor to stand in for).
DIFF_TEST(DeletingDestructors_VTableOnly, 0xa35070)
{
    CheckDeleting(ctx, "cBranchNodesNoFilter", 0xa35070,
                  &nGZSceneGraph::cBranchNodesNoFilterAdapters::DeletingDestructor, kNoFilterTable);
    CheckDeleting(ctx, "cITSUIModeObject", 0x61aa47, &DeletingDestructorAdapters::DeleteUIModeObject,
                  cITSUIModeObject::kVTable);
}

// Classes whose destructor is the image's (called through OriginalFunction on our side).
DIFF_TEST(DeletingDestructors_ImageDestructor, 0x9b9f20)
{
    // cSLTokenFieldBase is a real class since lane 261215d, its destructor (0x9b9bb0) ours: both sides run their own, on
    // a field with a short (in place) or long (heap) name at +0xc. The name's bytes afterwards are library state, left
    // out (its buffer's delete is counted); word 0 starts as the game's table, which the original's destructor stores
    // again and ours leaves (or stores its own, a vtable pair).
    gIgnoreFrom = 0xc, gIgnoreTo = 0x2c;
    for (int length : {3, 40})
        CheckDeletingWith(
            ctx, "cSLTokenFieldBase", 0x9b9f20, sizeof(cSLTokenFieldBase),
            [](void *p, uint32_t f) -> void * {
                return cSLTokenFieldBaseAdapters::DeletingDestructor(static_cast<cSLTokenFieldBase *>(p), nullptr, f);
            },
            [length](uint8_t *block) {
                const void *vt = GameAddress<void>(cSLTokenFieldBase::kVTable);
                std::memcpy(block, &vt, 4);
                new (block + 0xc) cRZString(std::string(size_t(length), 'n').c_str());
            });
    gIgnoreFrom = gIgnoreTo = 0;
    {
        shape::StandIn dtor(0x98d879, &cRZHTTPMessageAdapters::Destruct, &RecordDtor);
        CheckDeletingWith(ctx, "HTTPMessage", 0x98da4f, sizeof(cRZHTTPMessage), [](void *p, uint32_t f) -> void * {
            return DeletingDestructorAdapters::DeleteHTTPMessage(static_cast<cRZHTTPMessage *>(p), nullptr, f);
        });
    }
    // A real class: word 0 is seeded with the game's vtable, so the store of ours is checked against the registered pair.
    // It shows no Sim here; one that is held is let go in tests/ui_winproc_pet_widgets.cpp.
    CheckDeletingWith(
        ctx, "cTSUISimCtrl", 0x77f908, sizeof(cTSUISimCtrl),
        [](void *p, uint32_t f) -> void * {
            return cTSUISimCtrlAdapters::DeletingDestructor(static_cast<cTSUISimCtrl *>(p), nullptr, f);
        },
        [](uint8_t *block) {
            const void *vt = GameAddress<void>(cTSUISimCtrl::kVTable);
            std::memcpy(block, &vt, 4);
            std::memset(block + offsetof(cTSUISimCtrl, mSim), 0, sizeof(cTSUISimCtrl::mSim));
        });
    // cTSUserToolTerrainBrush (0x79bcea) has its whole destructor of ours: tests/ts_user_tool_terrain_brush.cpp.
}

// cTSUIModeCAS, cTSUIModeCinematic, cTSUIModeLive and cTSUIModeNone moved to src/ui/cTSUIMode.* (lane 261221am);
// their deleting destructors are covered in tests/ui_ts_modes.cpp (UIModes_ExtCycle, UIModes_ExtDeletingFlags).

// Real classes whose destructor is a function of its own that only stores the class's table: the deleting destructors, and
// the destructors alone.
DIFF_TEST(DeletingDestructors_OwnDestruct, 0x1babf3)
{
    CheckDeleting(ctx, "cRZProcessMemoryInfo", 0x1babf3, &DeletingDestructorAdapters::DeleteProcessMemoryInfo,
                  kProcessMemoryInfoTable);
    CheckDeleting(ctx, "cTSRampGenerator", 0x7d86f6, &DeletingDestructorAdapters::DeleteNotificationRamp, kRampTable);
    CheckDestruct(ctx, "cRZProcessMemoryInfo::Destruct", 0x1bab4e,
                  &DeletingDestructorAdapters::DestroyProcessMemoryInfo, kProcessMemoryInfoTable);
    CheckDestruct(ctx, "cTSRampGenerator::Destruct", 0x7d86ef, &DeletingDestructorAdapters::DestroyNotificationRamp,
                  kRampTable);
}

// The branch filters are real classes (lane 261210d): the hooked slots run ours' destructor, which stores no vtable
// word (the original's store of the base table 0xe7cf54 / 0xe7cf60 into the dying object is dead, and the compiler drops it;
// the block's word 0 afterwards is whatever the heap left). Word 0 is therefore left out (gIgnoreVTable); every other byte,
// the call counts and the frees are compared.
DIFF_TEST(DeletingDestructors_BranchFilters, 0xaea800)
{
    using namespace nRZSceneGraph;
    gIgnoreVTable = true;
    CheckDeletingWith(ctx, "cBranchNodesIIDFilter", 0xaea800, sizeof(cBranchNodesIIDFilter), [](void *p, uint32_t f) -> void * {
        return cBranchNodesIIDFilterAdapters::DeletingDestructor(static_cast<cBranchNodesIIDFilter *>(p), nullptr, f);
    });
    CheckDeletingWith(ctx, "cBranchNodesMaskBitAndIIDFilter", 0xaea820, sizeof(cBranchNodesMaskBitAndIIDFilter),
                      [](void *p, uint32_t f) -> void * {
                          return cBranchNodesMaskBitAndIIDFilterAdapters::DeletingDestructor(
                              static_cast<cBranchNodesMaskBitAndIIDFilter *>(p), nullptr, f);
                      });
    gVoidCall = true;
    CheckDeletingWith(ctx, "cBranchNodesIIDFilter::Destruct", 0xaea7e0, sizeof(cBranchNodesIIDFilter),
                      [](void *p, uint32_t) -> void * {
                          cBranchNodesIIDFilterAdapters::Destruct(static_cast<cBranchNodesIIDFilter *>(p));
                          return p;
                      });
    CheckDeletingWith(ctx, "cBranchNodesMaskBitAndIIDFilter::Destruct", 0xaea7f0, sizeof(cBranchNodesMaskBitAndIIDFilter),
                      [](void *p, uint32_t) -> void * {
                          cBranchNodesMaskBitAndIIDFilterAdapters::Destruct(static_cast<cBranchNodesMaskBitAndIIDFilter *>(p));
                          return p;
                      });
    gVoidCall = false;
    gIgnoreVTable = false;
}

// nGZEvent::cIEventHeader slot 0 (0x154e80, the hooked adapter): the interface's own vtable stored, 4 bytes freed. Ours
// stores our compiler's table for the interface where the original stores the image's (0xd9ca58): the word is
// normalised to the image's before the bytes are compared (docs/lane/test/normalised-words.md).
DIFF_TEST(IEventHeader_DeletingDestructor, 0x154e80)
{
    auto orig = ctx.Original<void *(__thiscall *)(void *, uint32_t)>(0x154e80);
    const uint32_t image = uint32_t(uintptr_t(GameAddress<void>(nGZEvent::cIEventHeader::kOriginalVTable)));
    const uint32_t own = uint32_t(uintptr_t(nGZEvent::cIEventHeader::OwnVTable()));
    shape::DeleteRecorder deletes;
    std::mt19937 rng(0x154e80);
    for (uint32_t flags : {0u, 1u, 2u, 3u, 0xfffffffeu, 0xffffffffu, uint32_t(rng()), uint32_t(rng())}) {
        uint32_t seed = rng();
        Side a = RunSide(deletes, 4, seed, flags, [&](void *p, uint32_t f) { return orig(p, f); }, NoPrepare);
        Side b = RunSide(deletes, 4, seed, flags,
                         [&](void *p, uint32_t f) -> void * {
                             return nGZEvent::cIEventHeaderAdapters::DeletingDestructor(
                                 static_cast<nGZEvent::cIEventHeader *>(p), nullptr, f);
                         },
                         NoPrepare);
        uint32_t word;
        std::memcpy(&word, b.bytes.data(), 4);
        if (word == own) std::memcpy(b.bytes.data(), &image, 4);
        CompareSides(ctx, "cIEventHeader", flags, a, b, 4);
    }
}

// cTSDirectoryCache slot 0 (0x1f20a0): its vtable stored, the map of listings at +4 emptied (the original by its own
// 0x1f4aa0, ours by the map's clear) and destroyed (the original by the game's copy of the library destructor, ours
// by our own: both delete through the recorder), then 0x24 bytes freed. Maps with 8 to 2048 buckets (the bucket vector
// below and above the 0x1000-byte aligned allocation), empty or with 1-3 listings, each holding one pooled name whose
// entry count is 1, 2 or 3: the last handle is handed back to the pool (ReleaseString, slot 7), the others count down.
// The deletes (bucket vector, head node, object, inner nodes) are compared in order with their sizes, then the release
// log and the counts. Fuller listings are tests/ts_object_file_ref.cpp's (DirectoryCache_*).
// The compiler's deleting destructor of ours, as the image's slot 0 is called: bit 0 frees.
static void *OurDeletingDestructor(cTSDirectoryCache *self, uint32_t flags)
{
    if (flags & 1) delete self;
    else self->~cTSDirectoryCache();
    return self;
}

DIFF_TEST(TSDirectoryCache_DeletingDestructor, 0x1f20a0)
{
    using Map = decltype(cTSDirectoryCache::mListings);
    // A string pool with only ReleaseString (slot 7, thiscall): logs the text handed back (cTSStringPool, 0xcd9250).
    struct FakePool {
        void **vtable;
        std::vector<uint32_t> *log;
        static void __fastcall ReleaseString(FakePool *self, void *, const char *text)
        {
            self->log->push_back(0x90000000u | uint32_t(uintptr_t(text)));
        }
    };
    static void *kPoolVt[8] = {nullptr, nullptr, nullptr, nullptr,
                               nullptr, nullptr, nullptr, reinterpret_cast<void *>(&FakePool::ReleaseString)};
    auto orig = ctx.Original<void *(__thiscall *)(void *, uint32_t)>(0x1f20a0);
    shape::DeleteRecorder deletes;
    std::mt19937 rng(0x1f20a0);
    static const size_t kBuckets[] = {0, 16, 64, 511, 512, 2048};
    for (uint32_t i = 0; i < 24; ++i) {
        uint32_t flags = i < 6 ? kFlags[i] : rng();
        size_t buckets = kBuckets[i % 6];
        const uint32_t entries = i % 4;
        std::vector<uint32_t> record[2];
        for (int side = 0; side < 2; ++side) {
            record[side].reserve(128);
            FakePool pool{kPoolVt, &record[side]};
            int32_t refCounts[3] = {1, 2, 3};
            auto *block = static_cast<uint8_t *>(::operator new(sizeof(cTSDirectoryCache)));
            std::memset(block, 0xcd, sizeof(cTSDirectoryCache));
            Map *map = &(new (block) cTSDirectoryCache)->mListings; // ours through our vtable; the original's stores its own
            if (buckets) map->rehash(buckets);
            for (uint32_t e = 0; e < entries; ++e) {
                cTSDirectoryCache::TypeEntry &type = (*map)[e + 1][e + 10u];
                // The handle adopts the entry's count as the pool's Acquire hands it over (no count up).
                type.mNameByInstance.emplace(std::piecewise_construct, std::forward_as_tuple(uint16_t(e + 100)),
                                             std::forward_as_tuple(reinterpret_cast<const char *>(uintptr_t(0x10u + e)),
                                                                   reinterpret_cast<cITSStringPool *>(&pool),
                                                                   &refCounts[e]));
            }
            const uint32_t vector = *reinterpret_cast<uint32_t *>(block + 4 + 0xc);
            const uint32_t vectorEnd = *reinterpret_cast<uint32_t *>(block + 4 + 0x10);
            const uint32_t vectorBytes = vectorEnd - vector;
            // MSVC STL's _Allocate_manually_vector_aligned (>= 4096 bytes) stores the raw allocation pointer at
            // (vector - 4) and passes that raw pointer to ::operator delete(raw, bytes + 35). Read it while live
            // so big bucket vectors normalize to a stable tag instead of leaking raw heap addresses across sides.
            const uint32_t vectorRaw =
                (vector && vectorBytes >= 0x1000u) ? *reinterpret_cast<const uint32_t *>(uintptr_t(vector) - 4) : 0u;
            const uint32_t head = *reinterpret_cast<uint32_t *>(block + 4 + 4);
            deletes.Begin();
            void *r = side == 0 ? orig(block, flags) : OurDeletingDestructor(reinterpret_cast<cTSDirectoryCache *>(block), flags);
            deletes.End();
            for (int k = 0; k < deletes.Count(); ++k) {
                uint32_t at = uint32_t(uintptr_t(deletes.At(k).block));
                uint32_t tag = at == uint32_t(uintptr_t(block)) ? 1u
                               : at == head                     ? 2u
                               : at == vector                   ? 3u
                               : (vectorRaw && at == vectorRaw) ? 4u
                                                                : 5u;
                record[side].push_back(tag);
                record[side].push_back(deletes.At(k).size);
            }
            for (int32_t rc : refCounts) record[side].push_back(static_cast<uint32_t>(rc));
            record[side].push_back(r == block ? 1u : 0u);
            uint32_t vt;
            std::memcpy(&vt, block, 4);
            record[side].push_back(side == 1 ? vtpair::ToGame(vt) : vt);
            bool freed = deletes.Deleted(block);
            deletes.Release();
            if (!freed) ::operator delete(block);
        }
        ++ctx.cases;
        if (record[0] != record[1]) {
            std::string dump;
            for (int side = 0; side < 2; ++side) {
                for (uint32_t v : record[side]) dump += std::to_string(v) + ",";
                dump += side ? "" : " / ";
            }
            ctx.Fail("flags 0x%x, %zu buckets, %u entries: %s", flags, buckets, entries, dump.c_str());
        }
    }
}

namespace nTSSG {
class DynamicStrategyState;
void __fastcall DestroyDynamicStrategyState(DynamicStrategyState *state); // src/sg/cDisplayListDynamicRenderStrategy.cpp (0x36f5c0)
} // namespace nTSSG

namespace {
probe::Table gProbe; // slot 2 (Release) logged: the objects the destructors release
probe::Object gReleased = {&gProbe, {}};
} // namespace

// The lane IC / IG classes (src/misc/ClassesRound3.h, ClassesRound4.h): deleting destructors and destructors.
// cTSTriple<short> (0x4311c0): ours runs the real class's destructor, which stores our compiler's vtable where the
// original stores the game's: word 0 is left out (its value is the destructor's own; the fields and delete are
// compared). cHitSem: a real cRZString name at +8, short (in place) or long (heap); the string's own bytes after its
// destructor are library state, left out (its buffer's delete is still counted). The clipboard entry: its data object
// null or a probe (slot 2, Release, logged). The drag-and-drop filter: a real handler map of 0 to 9 entries.
DIFF_TEST(ClassesRound3_DeletingDestructors, 0x4311c0)
{
    gProbe.Set<2, 0>();
    gIgnoreFrom = 0, gIgnoreTo = 4;
    CheckDeletingWith(ctx, "cTSTriple<short>", 0x4311c0, sizeof(cTSTriple<int16_t>), [](void *p, uint32_t f) -> void * {
        return cTSTripleAdapters::DeletingDestructor(static_cast<cTSTriple<int16_t> *>(p), nullptr, f);
    });
    // cHitSem, the FTP clients and the display list state are real classes: a destructor stores our vtable (or none)
    // where the original stores the game's, and cHitSem's name likewise at +8, so those words are left out (nothing
    // reads a destroyed object's tables).
    gIgnoreVTable = true;
    gIgnoreFrom = 8, gIgnoreTo = 0x24;
    for (int length : {3, 40}) {
        auto prepare = [length](uint8_t *block) { new (block + 8) cRZString(std::string(size_t(length), 'h').c_str()); };
        CheckDeletingWith(
            ctx, "cHitSem", 0xb2d2ba, sizeof(cHitSem),
            [](void *p, uint32_t f) -> void * {
                return ClassesRound3Adapters::HitSem(static_cast<cHitSem *>(p), nullptr, f);
            },
            prepare);
        gVoidCall = true;
        CheckDeletingWith(
            ctx, "cHitSem::~cHitSem", 0xb2d191, sizeof(cHitSem),
            [](void *p, uint32_t) -> void * {
                static_cast<cHitSem *>(p)->cHitSem::~cHitSem();
                return p;
            },
            prepare);
        gVoidCall = false;
    }
    gIgnoreFrom = gIgnoreTo = 0;
    {
        shape::StandIn dtor(0x994ad5, &cRZFTPClientLowLevelAdapters::Destruct, &RecordDtor);
        CheckDeletingWith(ctx, "cRZFTPClientLowLevel", 0x994c3e, sizeof(cRZFTPClientLowLevel),
                          [](void *p, uint32_t f) -> void * {
                              return ClassesRound3Adapters::LowLevel(static_cast<cRZFTPClientLowLevel *>(p), nullptr, f);
                          });
    }
    {
        shape::StandIn dtor(0x994a69, &cRZFTPClientAdapters::Destruct, &RecordDtor);
        CheckDeletingWith(ctx, "cRZFTPClient", 0x994c1f, sizeof(cRZFTPClient), [](void *p, uint32_t f) -> void * {
            return ClassesRound3Adapters::Client(static_cast<cRZFTPClient *>(p), nullptr, f);
        });
    }
    {
        shape::StandIn dtor(0x36f5c0, &nTSSG::DestroyDynamicStrategyState, &RecordDtor);
        CheckDeletingWith(ctx, "cDisplayListDynamicRenderStrategyState", 0x36fbb0,
                          sizeof(nTSSG::cDisplayListDynamicRenderStrategyState), [](void *p, uint32_t f) -> void * {
                              return ClassesRound3Adapters::State(
                                  static_cast<nTSSG::cDisplayListDynamicRenderStrategyState *>(p), nullptr, f);
                          });
    }
    gIgnoreVTable = false;
}

DIFF_TEST(ClassesRound4_DeletingDestructors, 0x9a7ca0)
{
    gProbe.Set<2, 0>();
    // Real classes since lane 261213x: word 0 is compared via vtpair::SameBytes against the pairs registered in
    // tests/classes_round4.cpp (no gIgnoreVTable needed here).
    CheckDeletingWith(
        ctx, "cIGZDBPFIndex", 0x9a7ca0, sizeof(cIGZDBPFIndex),
        [](void *p, uint32_t f) -> void * {
            return ClassesRound4Adapters::DBPFIndexDeletingDestructor(static_cast<cIGZDBPFIndex *>(p), nullptr, f);
        },
        [](uint8_t *) {});
    CheckDeletingWith(
        ctx, "cTSUIService", 0x75f321, sizeof(cTSUIService),
        [](void *p, uint32_t f) -> void * {
            return ClassesRound4Adapters::TSUIServiceDeletingDestructor(static_cast<cTSUIService *>(p), nullptr, f);
        },
        [](uint8_t *) {});
    gVoidCall = true;
    CheckDeletingWith(
        ctx, "cTSUIService::Destruct", 0x75f31a, sizeof(cTSUIService),
        [](void *p, uint32_t) -> void * {
            ClassesRound4Adapters::TSUIServiceDestruct(static_cast<cTSUIService *>(p), nullptr);
            return p;
        },
        [](uint8_t *) {});
    gVoidCall = false;
    for (bool data : {false, true}) {
        auto prepare = [data](uint8_t *block) {
            reinterpret_cast<cGZClipboardManagerClipboardData *>(block)->mObject =
                data ? reinterpret_cast<cIGZUnknown *>(&gReleased) : nullptr;
        };
        // A real class since lane 261208c: word 0 is our compiler's table (vt pair 0xe9ed84, checked in
        // gz_clipboard.cpp), the image's on the original side.
        gIgnoreVTable = true;
        CheckDeletingWith(
            ctx, "cGZClipboardManagerClipboardData", 0xc6d456, sizeof(cGZClipboardManagerClipboardData),
            [](void *p, uint32_t f) -> void * {
                return cGZClipboardManagerClipboardAdapters::DataDeletingDestructor(
                    static_cast<cGZClipboardManagerClipboardData *>(p), nullptr, f);
            },
            prepare);
        gVoidCall = true;
        CheckDeletingWith(
            ctx, "cGZClipboardManagerClipboardData::Destruct", 0xc6d3dd, sizeof(cGZClipboardManagerClipboardData),
            [](void *p, uint32_t) -> void * {
                cGZClipboardManagerClipboardAdapters::DataDestructor(static_cast<cGZClipboardManagerClipboardData *>(p));
                return p;
            },
            prepare);
        gVoidCall = false;
        gIgnoreVTable = false;
    }
    // The handler map's nodes and buckets are deleted inside the window: their count is compared, and the bytes the
    // map's destructor leaves (library state) are left out.
    gIgnoreFrom = 8, gIgnoreTo = 0x28;
    for (uint32_t entries : {0u, 1u, 9u}) {
        auto prepare = [entries](uint8_t *block) {
            auto *f = new (block) cTSWinDragAndDropMessageFilter;
            for (uint32_t k = 0; k < entries; ++k) f->mHandlers[0x100 + k * 7] = {nullptr, nullptr};
        };
        CheckDeletingWith(
            ctx, "cTSWinDragAndDropMessageFilter", 0x745287, sizeof(cTSWinDragAndDropMessageFilter),
            [](void *p, uint32_t f) -> void * {
                return ClassesRound4Adapters::DragFilterDeletingDestructor(
                    static_cast<cTSWinDragAndDropMessageFilter *>(p), nullptr, f);
            },
            prepare);
    }
    gIgnoreFrom = gIgnoreTo = 0;
}
