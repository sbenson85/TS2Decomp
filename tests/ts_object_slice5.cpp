// Differential tests for the fifth cTSObject slice (src/ts/cTSObjectSlice5.cpp): the material override map's lookups
// (slots 292, 293, 295), the questions and orders passed on to the object's scene-graph helpers (slots 184, 185,
// 318..323, 326, 327; slot 322 is lane 261219ad's) and the quarter-tile setting (slot 310). Each case builds the same random world twice
// (tests/ts_object_world.h).
//
// Material cases build a real std::map of subset names at +0x288 (short names: the game's string allocates past 15
// characters, through imports the harness traps), a recording name string and recording material entries and
// resources; after the call the map is destroyed and its cells restored, so the world's bytes compare without heap
// addresses. Helper cases give the object's +0x74 face a CollectHelpers (slot 10) that lists up to six of five
// recording helpers (or leaves the list without storage); each helper's QueryInterface answers by the case's odds with
// its own recording face; the allocator service the list frees its storage through is a recording fake in the world,
// put in the image's cache for the test's length.
// Narrowings (docs/verification.md): the faces' bool answers (spatial slots 3 and 7) are 0 or 1 in al (the callees
// return bool), under random high bytes; the faces' float answers are finite.
// The quarter-tile test's framework always hands out the settings (the original reads them without a null test).
#include "ts_object_world.h"
#include "vt_pairs.h"
#include "shape.h"

#include "gz/cIGZPersistResource.h"
#include "gz/cIGZPropertySet.h"
#include "hook/hooks.h"
#include "ts/cTSObjectHeld.h"

#include <bit>
#include <cstdint>
#include <cstring>
#include <new>
#include <random>

namespace {

using tsworld::Note;
using tsworld::Rel;
using tsworld::World;

// ---- Shared fakes ----

uint32_t gRandom = 0; // the fakes' answers, drawn in call order
uint32_t NextRandom()
{
    gRandom = gRandom * 1664525u + 1013904223u;
    return gRandom;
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

uint32_t Address(World &w, size_t at)
{
    return static_cast<uint32_t>(reinterpret_cast<uintptr_t>(w.At(at)));
}

// ---- The material overrides ----

using Overrides = MaterialOverrideMap;

constexpr size_t kOverrides = 0x288; // cTSObject::mMaterialOverrides
constexpr size_t kName = 0x1000;     // the subset name handed to GetMaterialOverride (a cIGZString)
constexpr size_t kText = 0x1020;     // its characters
constexpr size_t kEntries = 0x1100;  // four material entries, 0x10 apart
constexpr size_t kResources = 0x1180; // three resources, 0x10 apart
constexpr int kEntryCount = 4;
constexpr int kResourceCount = 3;

// Mixed case and "_" pin the order to the plain byte order a case-insensitive one would differ from.
constexpr const char *kSubsets[] = {"", "a", "ab", "b", "body", "hair", "top_a", "zzzzzzzzzzzzzzz",
                                    "A", "B", "Body", "Hair", "_b", "top_B"};
constexpr int kSubsetCount = static_cast<int>(sizeof(kSubsets) / sizeof(kSubsets[0]));

uint32_t gTextLength = 0;
uint32_t gEntryResource[kEntryCount]; // the resource each entry answers
cGZPersistResourceKey gKeys[kResourceCount];
uint8_t gSavedMap[sizeof(Overrides)];

const char *__fastcall NameDataFake(void *self, void *)
{
    Note(6, self);
    return reinterpret_cast<const char *>(tsworld::gWorld->At(kText));
}

uint32_t __fastcall NameStrlenFake(void *self, void *)
{
    Note(7, self);
    return gTextLength;
}

// The overrides count their entries (the map holds counted pointers).
uint32_t __fastcall EntryAddRefFake(void *self, void *) { return Note(1, self), 2u; }
uint32_t __fastcall EntryReleaseFake(void *self, void *) { return Note(2, self), 1u; }

void *__fastcall GetResourceFake(void *self, void *)
{
    Note(3, self);
    const auto entry = (Rel(self) - kEntries) / 0x10;
    return tsworld::gWorld->At(kResources + 0x10 * gEntryResource[entry]);
}

cGZPersistResourceKey *__fastcall GetKeyFake(void *self, void *, cGZPersistResourceKey *out)
{
    Note(103, self);
    *out = gKeys[(Rel(self) - kResources) / 0x10];
    return out;
}

void *gNameVt[10];
void *gEntryVt[4];
void *gResourceVt[4];

Overrides &OverridesOf(World &w)
{
    return *std::launder(reinterpret_cast<Overrides *>(w.At(kOverrides)));
}

uint32_t gPick = 0; // the case's argument choice

void BuildMaterials(World &w, uint32_t seed)
{
    std::mt19937 r = tsworld::Randomize(w, seed);
    tsworld::gPointerCells.clear();
    w.Put<void *>(kName, gNameVt);
    for (int i = 0; i < kEntryCount; ++i) w.Put<void *>(kEntries + 0x10 * i, gEntryVt);
    for (int i = 0; i < kResourceCount; ++i) w.Put<void *>(kResources + 0x10 * i, gResourceVt);

    Overrides &overrides = *::new (w.At(kOverrides)) Overrides;
    const uint32_t wanted = r() % 6 ? r() % 6 : r() % (kSubsetCount + 1);
    for (uint32_t i = 0; i < wanted; ++i) {
        const int subset = static_cast<int>(r() % kSubsetCount);
        void *const value = r() % 5 ? w.At(kEntries + 0x10 * (r() % kEntryCount)) : nullptr;
        overrides.emplace(cRZString(kSubsets[subset]), static_cast<cITSModelMaterialEntry *>(value));
    }
    std::memcpy(gSavedMap, w.At(kOverrides), sizeof(gSavedMap));

    // The name: one of the subsets (now and then cut short), its characters followed by random bytes.
    const char *const subset = kSubsets[r() % kSubsetCount];
    const uint32_t length = static_cast<uint32_t>(std::strlen(subset));
    std::memcpy(w.At(kText), subset, length);
    gTextLength = r() % 4 ? length : static_cast<uint32_t>(r() % 16);

    for (uint32_t &resource : gEntryResource) resource = r() % kResourceCount;
    for (cGZPersistResourceKey &key : gKeys) {
        uint32_t *const words[] = {&key.type, &key.group, &key.instance, &key.resource};
        for (uint32_t *word : words) *word = r() % 4 ? 0 : (r() % 3 ? 1 : r());
    }
    gPick = r();
    gRandom = r();
}

uint32_t FinishMaterials(World &w, uint32_t ret)
{
    tsworld::gTrace.push_back(static_cast<uint32_t>(OverridesOf(w).size()));
    OverridesOf(w).~Overrides();
    std::memcpy(w.At(kOverrides), gSavedMap, sizeof(gSavedMap));
    return ret;
}

struct MaterialSetup {
    MaterialSetup()
    {
        Set(gNameVt, 6, &NameDataFake);
        Set(gNameVt, 7, &NameStrlenFake);
        Set(gEntryVt, 1, &EntryAddRefFake);
        Set(gEntryVt, 2, &EntryReleaseFake);
        Set(gEntryVt, 3, &GetResourceFake);
        Set(gResourceVt, 3, &GetKeyFake);
    }
} const gMaterialSetup;

// ---- The helpers ----

constexpr size_t kEdithFace = 0x074;  // the object's cIEdithObject face (its vtable pointer)
constexpr size_t kStorage = 0x1200;   // the helper list's storage (room for eight)
constexpr size_t kHelpers = 0x1300;   // five helpers, 0x10 apart
constexpr size_t kFaces = 0x1380;     // each helper's face, 0x10 apart
constexpr size_t kAllocator = 0x1400; // the allocator service the list frees through
constexpr size_t kArgument = 0x1500;  // the buffer a pointer argument names
constexpr int kHelperCount = 5;

uint32_t gListed = 0;      // how many helpers the list holds
bool gListStorage = true;  // false: the list is left without storage
uint32_t gPicks[8] = {};   // which helper each place holds
uint32_t gQueryOdds = 0;   // in quarters: how often a helper has the face asked for
float gLuminance[kHelperCount];

void __fastcall CollectHelpersFake(void *self, void *, tsobject_held::HeldRefList *list)
{
    Note(10, self);
    if (!gListStorage) return;
    World &w = *tsworld::gWorld;
    void *const storageBytes = w.At(kStorage);
    auto *const storage = static_cast<void **>(storageBytes);
    for (uint32_t i = 0; i < gListed; ++i) storage[i] = w.At(kHelpers + 0x10 * (gPicks[i] % kHelperCount));
    list->mFirst = storage;
    list->mLast = storage + gListed;
    list->mEnd = storage + 8;
}

uint32_t __fastcall HelperQueryFake(void *self, void *, uint32_t iid, void **out)
{
    Note(0, self, iid);
    const uint32_t answer = NextRandom();
    const bool has = (answer >> 8) % 4 < gQueryOdds;
    if (has) *out = tsworld::gWorld->At(kFaces + (Rel(self) - kHelpers));
    return (answer & 0xffffff00u) | (has ? 1u : 0u);
}

uint32_t __fastcall ReleaseFake(void *self, void *)
{
    Note(2, self);
    return NextRandom();
}

void __fastcall AllocatorFreeFake(void *self, void *, void *mem)
{
    Note(4, self, Rel(mem));
}

uint32_t Helper(void *face) { return (Rel(face) - kFaces) / 0x10; }

// The illumination face.
float __fastcall GetLuminanceFake(void *self, void *, uint32_t key)
{
    Note(3, self, key);
    return gLuminance[Helper(self)];
}
float __fastcall GetSampleLuminanceFake(void *self, void *, uint32_t index)
{
    Note(4, self, index & 0xffffu);
    return -gLuminance[Helper(self)];
}

// The placeable face: each order recorded with its arguments; the answer in eax is noise (the orders return nothing).
uint32_t __fastcall SetFacingFake(void *self, void *, int32_t *facing, uint32_t unused)
{
    Note(3, self, Rel(facing), unused);
    return NextRandom();
}
uint32_t __fastcall MoveToFake(void *self, void *, float *point, float height, uint32_t unused)
{
    Note(4, self, Rel(point), std::bit_cast<uint32_t>(height), unused);
    return NextRandom();
}
uint32_t __fastcall PutInContainerSlotFake(void *self, void *, void *container, int32_t slot, uint32_t unused)
{
    Note(5, self, Rel(container), slot, unused);
    return NextRandom();
}
uint32_t __fastcall UnplaceFake(void *self, void *)
{
    Note(6, self);
    return NextRandom();
}
uint32_t __fastcall PlaceableSlot7Fake(void *self, void *)
{
    Note(7, self);
    return NextRandom();
}
// The spatial face.
uint32_t BoolAnswer()
{
    const uint32_t answer = NextRandom();
    return (answer & 0xffffff00u) | ((answer >> 8) & 1u);
}
uint32_t __fastcall GetFacingFake(void *self, void *, int32_t *out)
{
    Note(3, self, Rel(out));
    if (Rel(out) == kArgument) *out = static_cast<int32_t>(NextRandom());
    return BoolAnswer();
}
uint32_t __fastcall HasPostTransformFake(void *self, void *)
{
    Note(7, self);
    return BoolAnswer();
}
uint32_t __fastcall SpatialSlot8Fake(void *self, void *, uint32_t a1)
{
    Note(8, self, tsworld::RelWord(a1));
    const uint32_t answer = NextRandom();
    const uint32_t low = (answer >> 8) % 4 == 0 ? (answer >> 16) & 0xffu : (answer >> 8) & 1u;
    return (answer & 0xffffff00u) | low;
}

void *gEdithVt[12];
void *gHelperVt[4];
void *gFaceVt[10];
void *gAllocatorVt[6];

struct HelperSetup {
    HelperSetup()
    {
        Set(gEdithVt, 10, &CollectHelpersFake);
        Set(gHelperVt, 0, &HelperQueryFake);
        Set(gHelperVt, 2, &ReleaseFake);
        Set(gFaceVt, 2, &ReleaseFake);
        Set(gAllocatorVt, 4, &AllocatorFreeFake);
    }
} const gHelperSetup;

// The face's slots 3..8 for the case's face.
enum class FaceKind { kIllumination, kPlaceable, kSpatial };
void SetFace(FaceKind kind)
{
    for (size_t slot = 3; slot < 10; ++slot) gFaceVt[slot] = nullptr;
    switch (kind) {
    case FaceKind::kIllumination:
        Set(gFaceVt, 3, &GetLuminanceFake);
        Set(gFaceVt, 4, &GetSampleLuminanceFake);
        break;
    case FaceKind::kPlaceable:
        Set(gFaceVt, 3, &SetFacingFake);
        Set(gFaceVt, 4, &MoveToFake);
        Set(gFaceVt, 5, &PutInContainerSlotFake);
        Set(gFaceVt, 6, &UnplaceFake);
        Set(gFaceVt, 7, &PlaceableSlot7Fake);
        break;
    case FaceKind::kSpatial:
        Set(gFaceVt, 3, &GetFacingFake);
        Set(gFaceVt, 7, &HasPostTransformFake);
        Set(gFaceVt, 8, &SpatialSlot8Fake);
        break;
    }
}

// The arguments a case hands the call: a pointer (into the world, null or elsewhere) and words.
uint32_t gArgs[3];

void BuildHelpers(World &w, uint32_t seed)
{
    std::mt19937 r = tsworld::Randomize(w, seed);
    // The list's storage holds helper addresses: compared as offsets, and cleared first (a random word could fall inside
    // one copy's address range and not the other's).
    tsworld::gPointerCells.clear();
    for (size_t i = 0; i < 8; ++i) {
        tsworld::gPointerCells.push_back(kStorage + 4 * i);
        w.Put<void *>(kStorage + 4 * i, nullptr);
    }
    w.Put<void *>(kEdithFace, gEdithVt);
    for (int i = 0; i < kHelperCount; ++i) {
        w.Put<void *>(kHelpers + 0x10 * i, gHelperVt);
        w.Put<void *>(kFaces + 0x10 * i, gFaceVt);
        gLuminance[i] = static_cast<float>(static_cast<int32_t>(r() % 2001) - 1000) / 7.0f;
    }
    w.Put<void *>(kAllocator, gAllocatorVt);
    gListStorage = r() % 8 != 0;
    gListed = r() % 6 ? 1 + r() % 6 : 0;
    for (uint32_t &pick : gPicks) pick = r();
    gQueryOdds = r() % 5;
    const uint32_t pointer = r() % 6;
    // Non-world random pointers stay in the upper 2 GB so they can never land inside one copy of static World a/b
    // and make tsworld::RelWord relativise one side and not the other.
    gArgs[0] = pointer == 0 ? 0 : pointer == 1 ? r() | 0x80000000u : Address(w, kArgument);
    gArgs[1] = r() % 3 ? r() : r() % 4;
    gArgs[2] = r();
    gRandom = r();
}

// The image's allocator cache, pointed at the world's fake while a helper test runs (restored after).
struct AllocatorCache {
    void **cache;
    int *guard;
    void *cacheValue;
    int guardValue;
    AllocatorCache(difftest::Context &ctx)
        : cache(ctx.image.At<void *>(0x10c95d4)), guard(ctx.image.At<int>(0x10c95d8)), cacheValue(*cache),
          guardValue(*guard)
    {
    }
    ~AllocatorCache()
    {
        *cache = cacheValue;
        *guard = guardValue;
    }
    AllocatorCache(const AllocatorCache &) = delete;
    AllocatorCache &operator=(const AllocatorCache &) = delete;
};

AllocatorCache *gCache = nullptr;

template <FaceKind kKind> void BuildFor(World &w, uint32_t seed)
{
    SetFace(kKind);
    BuildHelpers(w, seed);
    *gCache->cache = w.At(kAllocator);
    *gCache->guard = INT32_MIN;
}

// Runs one helper slot: `call(fn, world)` makes the call and answers the comparable return value.
template <FaceKind kKind, typename Fn, typename Call>
void CompareHelpers(difftest::Context &ctx, const char *name, uint32_t rva, Fn ours, Call call)
{
    AllocatorCache cache(ctx);
    gCache = &cache;
    const Fn original = ctx.Original<Fn>(rva);
    tsworld::Compare(
        ctx, name, 3000, &BuildFor<kKind>, [&](World &w) { return call(original, w); },
        [&](World &w) { return call(ours, w); });
    gCache = nullptr;
    tsworld::gPointerCells.clear();
}

} // namespace

// 0x52fbf0: GetMaterialOverride, slot 292.
DIFF_TEST(TSObject_GetMaterialOverride, 0x52fbf0)
{
    using Fn = void *(__thiscall *)(void *, uint32_t);
    const Fn original = ctx.Original<Fn>(0x52fbf0);
    const Fn ours = Ours<Fn>(&cTSObject::GetMaterialOverride);
    auto run = [](Fn fn) {
        return [fn](World &w) { return FinishMaterials(w, Rel(fn(w.data, Address(w, kName)))); };
    };
    tsworld::Compare(ctx, "GetMaterialOverride", 3000, BuildMaterials, run(original), run(ours));
}

// 0x52fce0: GetMaterialOverrideAt, slot 293.
DIFF_TEST(TSObject_GetMaterialOverrideAt, 0x52fce0)
{
    using Fn = void *(__thiscall *)(void *, uint32_t);
    const Fn original = ctx.Original<Fn>(0x52fce0);
    const Fn ours = Ours<Fn>(&cTSObject::GetMaterialOverrideAt);
    auto run = [](Fn fn) {
        return [fn](World &w) {
            const uint32_t index = gPick % 4 ? (gPick >> 8) % (kSubsetCount + 2) : gPick;
            return FinishMaterials(w, Rel(fn(w.data, index)));
        };
    };
    tsworld::Compare(ctx, "GetMaterialOverrideAt", 3000, BuildMaterials, run(original), run(ours));
}

// 0x5311a0: HasMaterialOverrideFor, slot 295.
DIFF_TEST(TSObject_HasMaterialOverrideFor, 0x5311a0)
{
    using Fn = uint32_t(__thiscall *)(void *, uint32_t);
    const Fn original = ctx.Original<Fn>(0x5311a0);
    const Fn ours = Ours<Fn>(&cTSObject::HasMaterialOverrideFor);
    auto run = [](Fn fn) {
        return [fn](World &w) {
            const uint32_t entry = gPick % 6 ? Address(w, kEntries + 0x10 * (gPick % kEntryCount)) : 0;
            return FinishMaterials(w, fn(w.data, entry) & 0xffu);
        };
    };
    tsworld::Compare(ctx, "HasMaterialOverrideFor", 3000, BuildMaterials, run(original), run(ours));
}

// 0x540720: GetModelLuminance, slot 184.
DIFF_TEST(TSObject_GetModelLuminance, 0x540720)
{
    using Fn = float(__thiscall *)(void *, uint32_t);
    CompareHelpers<FaceKind::kIllumination>(ctx, "GetModelLuminance", 0x540720, Ours<Fn>(&cTSObject::GetModelLuminance),
                                            [](Fn fn, World &w) { return std::bit_cast<uint32_t>(fn(w.data, gArgs[1])); });
}

// 0x5400e0: GetModelSampleLuminance, slot 185.
DIFF_TEST(TSObject_GetModelSampleLuminance, 0x5400e0)
{
    using Fn = float(__thiscall *)(void *, uint32_t);
    CompareHelpers<FaceKind::kIllumination>(ctx, "GetModelSampleLuminance", 0x5400e0,
                                            Ours<Fn>(&cTSObject::GetModelSampleLuminance),
                                            [](Fn fn, World &w) { return std::bit_cast<uint32_t>(fn(w.data, gArgs[1])); });
}

// 0x5408a0: SetModelFacing, slot 318.
DIFF_TEST(TSObject_SetModelFacing, 0x5408a0)
{
    using Fn = void(__thiscall *)(void *, uint32_t, uint32_t);
    CompareHelpers<FaceKind::kPlaceable>(ctx, "SetModelFacing", 0x5408a0, Ours<Fn>(&cTSObject::SetModelFacing),
                                         [](Fn fn, World &w) { return fn(w.data, gArgs[0], gArgs[1]), 0u; });
}

// 0x540e40: MoveModelTo, slot 319.
DIFF_TEST(TSObject_MoveModelTo, 0x540e40)
{
    using Fn = void(__thiscall *)(void *, uint32_t, float, uint32_t);
    CompareHelpers<FaceKind::kPlaceable>(ctx, "MoveModelTo", 0x540e40, Ours<Fn>(&cTSObject::MoveModelTo),
                                         [](Fn fn, World &w) {
                                             const float height = static_cast<float>(static_cast<int32_t>(gArgs[2] % 801) - 400) / 3.0f;
                                             return fn(w.data, gArgs[0], height, gArgs[1]), 0u;
                                         });
}

// 0x540a10: PutModelInContainerSlot, slot 320.
DIFF_TEST(TSObject_PutModelInContainerSlot, 0x540a10)
{
    using Fn = void(__thiscall *)(void *, uint32_t, uint32_t, uint32_t);
    CompareHelpers<FaceKind::kPlaceable>(ctx, "PutModelInContainerSlot", 0x540a10,
                                         Ours<Fn>(&cTSObject::PutModelInContainerSlot),
                                         [](Fn fn, World &w) { return fn(w.data, gArgs[0], gArgs[1], gArgs[2]), 0u; });
}

// 0x540b80: UnplaceModel, slot 321.
DIFF_TEST(TSObject_UnplaceModel, 0x540b80)
{
    using Fn = void(__thiscall *)(void *);
    CompareHelpers<FaceKind::kPlaceable>(ctx, "UnplaceModel", 0x540b80, Ours<Fn>(&cTSObject::UnplaceModel),
                                         [](Fn fn, World &w) { return fn(w.data), 0u; });
}

// 0x540ce0: NotifyPlaceablesOwnerChanged, slot 322 (lane 261219ad).
DIFF_TEST(TSObject_NotifyPlaceablesOwnerChanged, 0x540ce0)
{
    using Fn = void(__thiscall *)(void *);
    CompareHelpers<FaceKind::kPlaceable>(ctx, "NotifyPlaceablesOwnerChanged", 0x540ce0,
                                         Ours<Fn>(&cTSObject::NotifyPlaceablesOwnerChanged),
                                         [](Fn fn, World &w) { return fn(w.data), 0u; });
}

// 0x5403e0: GetModelFacing, slot 323.
DIFF_TEST(TSObject_GetModelFacing, 0x5403e0)
{
    using Fn = uint32_t(__thiscall *)(void *, uint32_t);
    CompareHelpers<FaceKind::kSpatial>(ctx, "GetModelFacing", 0x5403e0, Ours<Fn>(&cTSObject::GetModelFacing),
                                       [](Fn fn, World &w) { return fn(w.data, gArgs[0]) & 0xffu; });
}

// 0x540260: ModelHasPostTransform, slot 326.
DIFF_TEST(TSObject_ModelHasPostTransform, 0x540260)
{
    using Fn = uint32_t(__thiscall *)(void *);
    CompareHelpers<FaceKind::kSpatial>(ctx, "ModelHasPostTransform", 0x540260,
                                       Ours<Fn>(&cTSObject::ModelHasPostTransform),
                                       [](Fn fn, World &w) { return fn(w.data) & 0xffu; });
}

// 0x5413b0: QuerySpatialPosition, slot 327.
DIFF_TEST(TSObject_QuerySpatialPosition, 0x5413b0)
{
    using Fn = uint32_t(__thiscall *)(void *, uint32_t);
    CompareHelpers<FaceKind::kSpatial>(ctx, "QuerySpatialPosition", 0x5413b0,
                                       Ours<Fn>(&cTSObject::QuerySpatialPosition),
                                       [](Fn fn, World &w) { return fn(w.data, gArgs[0]) & 0xffu; });
}

// ---- The quarter-tile setting (slot 310) ----
// The framework (the image's cell 0x10c9378) is a recording fake in the world that always hands out the settings: the
// original reads them without a null test. The setting's name allocates through the world's allocator fake (its slot 3
// hands out a buffer in the world, so the characters written there compare too).

namespace {

constexpr size_t kFramework = 0x1600; // the framework (slot 5: GetSystemService)
constexpr size_t kSettings = 0x1620;  // the settings (slot 9: GetPropertyValue, slot 2: Release)
constexpr size_t kTable = 0x1640;     // the object's attribute table (slot 3: GetFlags)
constexpr size_t kNameBuffer = 0x1660; // what the allocator hands the setting's name

uint32_t gSettingAnswer = 0; // 0: the setting is left as it is; 1..3: set to 0, 1 or a random byte
uint32_t gFlag = 0;
uint32_t gKinds[3] = {};
uint32_t gKindAt = 0;

uint32_t __fastcall GetSystemServiceFake(void *self, void *, uint32_t id, uint32_t iid, void **out)
{
    Note(5, self, id, iid);
    *out = tsworld::gWorld->At(kSettings);
    return NextRandom() | 1u;
}

uint32_t __fastcall GetPropertyValueFake(void *self, void *, const GZServiceString *key, void *out)
{
    uint32_t hash = 2166136261u;
    for (const char c : *key) hash = (hash ^ static_cast<uint8_t>(c)) * 16777619u;
    Note(9, self, hash, static_cast<uint32_t>(key->size()));
    auto *const value = static_cast<uint8_t *>(out) + 4; // the AnyBoolean's byte
    switch (gSettingAnswer) {
    case 1: *value = 0; break;
    case 2: *value = 1; break;
    case 3: *value = static_cast<uint8_t>(NextRandom()); break;
    default: break;
    }
    return NextRandom();
}

void *__fastcall AllocatorAllocateFake(void *self, void *, uint32_t size)
{
    Note(3, self, size);
    return tsworld::gWorld->At(kNameBuffer);
}

void *__fastcall GetAttributeTableFake(void *self, void *)
{
    Note(64, self);
    return tsworld::gWorld->At(kTable);
}

uint32_t __fastcall GetFlagsFake(void *self, void *, uint32_t index)
{
    Note(3, self, index);
    return gFlag;
}

uint32_t __fastcall QuarterTileKindFake(void *self, void *)
{
    Note(98, self);
    return gKinds[gKindAt++ % 3];
}

void *gSelfVt[100];
void *gFrameworkVt[6];
void *gSettingsVt[10];
void *gTableVt[4];

struct QuarterTileSetup {
    QuarterTileSetup()
    {
        Set(gSelfVt, 64, &GetAttributeTableFake);
        Set(gSelfVt, 98, &QuarterTileKindFake);
        Set(gFrameworkVt, 5, &GetSystemServiceFake);
        Set(gSettingsVt, 2, &ReleaseFake);
        Set(gSettingsVt, 9, &GetPropertyValueFake);
        Set(gTableVt, 3, &GetFlagsFake);
        Set(gAllocatorVt, 3, &AllocatorAllocateFake);
    }
} const gQuarterTileSetup;

// The image's framework cell, pointed at the world's fake for the test's length (restored after).
struct FrameworkCell {
    void **cell;
    void *saved;
    explicit FrameworkCell(difftest::Context &ctx) : cell(ctx.image.At<void *>(0x10c9378)), saved(*cell) {}
    ~FrameworkCell() { *cell = saved; }
    FrameworkCell(const FrameworkCell &) = delete;
    FrameworkCell &operator=(const FrameworkCell &) = delete;
};

FrameworkCell *gFrameworkCell = nullptr;

// A kind the slot tests for (8, 9, 0x13), one next to them, or any word.
uint32_t PickQuarterTileKind(std::mt19937 &r)
{
    static constexpr uint32_t kKinds[] = {8, 9, 0x13, 0, 2, 0x12, 0x14, 0x108};
    return r() % 5 ? kKinds[r() % 8] : r();
}

void BuildQuarterTile(World &w, uint32_t seed)
{
    std::mt19937 r = tsworld::Randomize(w, seed);
    w.Put<void *>(0, gSelfVt);
    w.Put<void *>(kFramework, gFrameworkVt);
    w.Put<void *>(kSettings, gSettingsVt);
    w.Put<void *>(kTable, gTableVt);
    w.Put<void *>(kAllocator, gAllocatorVt);
    gSettingAnswer = r() % 4;
    gFlag = r() % 3 ? 1 : r() % 2 ? 0 : r();
    for (uint32_t &kind : gKinds) kind = PickQuarterTileKind(r);
    gKindAt = 0;
    gRandom = r();
    *gFrameworkCell->cell = w.At(kFramework);
    *gCache->cache = w.At(kAllocator);
    *gCache->guard = INT32_MIN;
}

} // namespace

// 0x53af50: AllowsQuarterTilePlacement, slot 310.
DIFF_TEST(TSObject_AllowsQuarterTilePlacement, 0x53af50)
{
    using Fn = uint32_t(__thiscall *)(void *);
    AllocatorCache cache(ctx);
    FrameworkCell framework(ctx);
    gCache = &cache;
    gFrameworkCell = &framework;
    const Fn original = ctx.Original<Fn>(0x53af50);
    const Fn ours = Ours<Fn>(&cTSObject::AllowsQuarterTilePlacement);
    auto run = [](Fn fn) { return [fn](World &w) { return fn(w.data) & 0xffu; }; };
    tsworld::Compare(ctx, "AllowsQuarterTilePlacement", 3000, BuildQuarterTile, run(original), run(ours));
    gCache = nullptr;
    gFrameworkCell = nullptr;
}
