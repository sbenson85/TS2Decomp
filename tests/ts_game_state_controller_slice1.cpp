// cTSGameStateController, slice 1: 25 functions (both faces' QueryInterface and Release, Shutdown, slots 11, 12, 14, 16,
// 18..21, 24, 25, 28..35, and the two destructors). Init is in slice 2; DoMessage, the constructor and the folded getters
// and setters (slots 5..10, 13, 15, 17, 22, 23, 26, 27) are in slice 4. Each case runs
// three sides on an object built from the same draw, in a world of recording fakes (tests/ts_services_fixture.h):
//   side 0: the original function on an object with the original vtables,
//   side 1: ours on an object with the original vtables (our virtual calls must land on the right slots),
//   side 2: ours on an object of our class (the game, whose constructor is hooked, and the standalone build).
// Ours is what our vtables have in the function's slot (the destructor body alone has none and is called by name).
// The object is our class (the layouts are the same), with the vtable words patched for sides 0 and 1. Compared: results,
// the fakes' call log, the object's members and containers, and (for the destructor tests) the blocks left live.
//
// Narrowed: in the hidden-lot and reset cases the lot's base-lot and type getters are left out of the call log
// (0xc393b0 reads the type before each comparison; ours reads it once). GetCurrentLotGroupId and GetCurrentLotNumber are
// drawn with a current lot (both originals call through the null pointer without one).

#include "code_patch.h"
#include "difftest.h"
#include "free_recorder.h"
#include "ts_game_state_controller_vtables.h"
#include "ts_services_fixture.h"
#include "vt_pairs.h"

#include "rz/cRZString.h"

#include <cstddef>
#include <cstdlib>
#include <cstring>
#include <iterator>
#include <new>
#include <random>

namespace gsc_test {

using svcfx::Blob;
using svcfx::Ev;
using svcfx::F;
using svcfx::Obj;
using svcfx::P;

enum : unsigned {
    kFramework,
    kServer,
    kReflector,
    kStartup,
    kLoadLot,
    kSaveLot,
    kSaveNbh,
    kLoadNbh,
    kLot,
    kBaseLot,
    kNbh,
    kGlobals,
    kFamilies,
    kFamily,
    kPersist,
    kListener,
    kItem,
    kLinked,
    kDefaultNbh,
    kContext,
    kOtherContext,
    kOtherLot,
    kCount,
};
static_assert(kCount <= svcfx::kFakes);

constexpr int kSides = 3;
constexpr const char *kSideNames[] = {"original", "ours (game vtables)", "ours (our vtables)"};

using TestController = cTSGameStateController;

// What the fakes answer, drawn per case.
struct Draw {
    bool hasBase = true;
    bool hasServer = true;
    bool hasGlobals = true;
    bool hasFamilies = true;
    bool hasFamily = true;
    bool matches = false;
    bool quietLotGetters = false;
    uint32_t lotType = 0;
    int32_t lotNumber = 7;
} gDraw;

const uint8_t *gObject; // the object under test, for the target checks

cRZString gLotName("a lot file name that does not fit the small buffer");
cRZString gBaseName("");
cRZString gFamilyName("");

void WriteOut(uint32_t where, Obj &object)
{
    ++object.refs;
    void *const pointer = &object;
    std::memcpy(reinterpret_cast<void *>(uintptr_t(where)), &pointer, sizeof(pointer));
}

// The member of the object a message target is: 0x100 the object's own +4 face.
uint32_t WhichTarget(uint32_t target) { return target == P(gObject) + 4 ? 0x100 : 0xbad; }

uint32_t ServerRemove(Obj *, uint32_t *a)
{
    Ev(0x52454d00);
    Ev(WhichTarget(a[0]));
    Ev(a[1]);
    return 1;
}

uint32_t Service(Obj *, uint32_t *a)
{
    Ev(a[0]);
    Ev(a[1]);
    if (a[1] == 0x7a3e566d || !gDraw.hasServer) return 0; // the globals are only asked for when the cell is empty
    WriteOut(a[2], F(kServer));
    return 1;
}

uint32_t Matches(Obj *, uint32_t *a)
{
    for (const char *c = reinterpret_cast<const char *>(uintptr_t(a[0])); *c; ++c) Ev(uint8_t(*c));
    return gDraw.matches;
}

// Takes a getter's own entry (marker, object, slot, argument count) out of the call log, for the narrowed cases.
void Quiet()
{
    if (gDraw.quietLotGetters) svcfx::gEv.resize(svcfx::gEv.size() - 4);
}
uint32_t BaseLotOf(Obj *, uint32_t *)
{
    Quiet();
    return gDraw.hasBase ? P(&F(kBaseLot)) : 0;
}
uint32_t LotType(Obj *, uint32_t *)
{
    Quiet();
    return gDraw.lotType;
}
uint32_t LotNumber(Obj *, uint32_t *) { return uint32_t(gDraw.lotNumber); }
uint32_t FamiliesOf(Obj *, uint32_t *) { return gDraw.hasFamilies ? P(&F(kFamilies)) : 0; }
uint32_t FamilyByLot(Obj *, uint32_t *) { return gDraw.hasFamily ? P(&F(kFamily)) : 0; }

void ConfigureFakes()
{
    svcfx::ResetAll();
    F(kFramework).Set(5, "ddx", 0, &Service);
    F(kServer).Set(6, "xd", 0, &ServerRemove);
    F(kReflector).Set(4, "", 0u);
    for (unsigned i : {kStartup, kLoadLot, kSaveLot, kSaveNbh, kLoadNbh}) {
        F(i).Set(6, "", 1u);
    }
    for (unsigned i : {kLot, kOtherLot}) {
        F(i).Set(4, "", 0, &BaseLotOf);
        F(i).Set(8, "", &gLotName);
        F(i).Set(18, "", 0, &LotNumber);
        F(i).Set(19, "", &gBaseName);
    }
    F(kBaseLot).Set(8, "", 0, &LotType);
    for (unsigned i : {kNbh, kDefaultNbh}) {
        F(i).Set(16, "x", 0, &Matches);
    }
    F(kGlobals).Set(9, "", 0, &FamiliesOf);
    F(kFamilies).Set(10, "d", 0, &FamilyByLot);
    F(kFamily).Set(37, "", &gFamilyName);
    F(kPersist).Set(11, "p", 0x1234abcdu);
    F(kPersist).Set(63, "dp", 0u);
    F(kPersist).Set(64, "d", P(&F(kContext)));
    F(kListener).Set(23, "d", 0u);
    F(kItem).Set(19, "", &F(kLinked));
    svcfx::AddRange(&gLotName, sizeof(gLotName), 0x11000000);
}

void *__cdecl GameNew(size_t size)
{
    void *const block = ::operator new(size);
    std::memset(block, 0, size);
    return block;
}
void __cdecl GameDelete(void *block, size_t) { ::operator delete(block); }

struct Image {
    svcfx::AllocatorScope allocator;
    svcfx::Globals globals;
    shape::CodePatch gameNew{0x824632, reinterpret_cast<const void *>(&GameNew)};
    shape::CodePatch gameDelete{0x824624, reinterpret_cast<const void *>(&GameDelete)};
    Image()
    {
        svcfx::gFrameworkIndex = kFramework;
        globals.Set(svcfx::kAppCell, &F(kGlobals));
        globals.Set(svcfx::kPersistCell, &F(kPersist));
        globals.Set(svcfx::kMessageServerCell, &F(kServer));
        globals.Set(0x10c9378, &F(kFramework));
    }
    void SetGlobals(bool present) { *GameAddress<uint32_t>(svcfx::kAppCell) = present ? P(&F(kGlobals)) : 0; }
};

template <class T> T *As(unsigned fake) { return reinterpret_cast<T *>(&F(fake)); }

// A counted member holding a fake: the fake's count goes up with it.
template <class T> void Hold(cRZAutoRefCount<T> &member, unsigned fake)
{
    member = As<T>(fake);
}

struct Box {
    alignas(8) uint8_t bytes[sizeof(TestController)];
};

// Builds the object in `storage`: our class with its defaults; sides 0 and 1 get the game's vtables.
TestController *Make(void *storage, int side)
{
    std::memset(storage, 0, sizeof(TestController));
    auto *const object = ::new (storage) TestController;
    if (side < 2) {
        void *const primary = GameAddress<void>(gsc_tables::kOriginalVTable);
        void *const target = GameAddress<void>(gsc_tables::kOriginalTargetVTable);
        std::memcpy(storage, &primary, 4);
        std::memcpy(static_cast<uint8_t *>(storage) + 4, &target, 4);
    }
    gObject = static_cast<uint8_t *>(storage);
    return object;
}

uint32_t Tag(uint32_t word)
{
    if (!word) return 0;
    for (unsigned i = 0; i < svcfx::kFakes; ++i)
        if (word == P(&F(i))) return 0x200 + i;
    return 0xfffffffe; // a pointer that is not a fake (a constructed controller, compared apart)
}

void CaptureVector(Blob &b, const ServiceRefVector &v)
{
    b.push_back(v.Size());
    b.push_back(uint32_t(v.mEnd - v.mFirst));
    for (void **p = v.mFirst; p != v.mLast; ++p) b.push_back(Tag(P(*p)));
}

void CaptureObject(Blob &b, const TestController &c)
{
    b.push_back(c.mRefCount);
    b.push_back(uint32_t(c.mMessageIds.size()));
    for (uint32_t id : c.mMessageIds) b.push_back(id);
    const auto *const bytes = reinterpret_cast<const uint8_t *>(&c);
    auto word = [&](uint32_t offset) {
        uint32_t w;
        std::memcpy(&w, bytes + offset, 4);
        return w;
    };
    b.push_back(c.mModeId);
    for (uint32_t offset : {0x18, 0x1c, 0x20, 0x24, 0x28, 0x30, 0x34, 0x38, 0x3c, 0x40, 0x44, 0x4c, 0x54, 0x58, 0x84})
        b.push_back(Tag(word(offset)));
    b.push_back(c.mMakingLotTemplate);
    b.push_back(c.mInstallingTemplates);
    b.push_back(word(0x50));
    b.push_back(uint32_t(c.mRequestedApartment));
    b.push_back(c.mNeighborhoodPanelMode);
    for (uint32_t offset = 0x64; offset < 0x78; offset += 4) b.push_back(word(offset));
    for (uint32_t offset = 0x78; offset < 0x7b; ++offset) b.push_back(bytes[offset]);
    b.push_back(uint32_t(c.mPendingSaveTransitionCount));
    b.push_back(uint32_t(c.mResetNeighborhoodAllowCount));
    CaptureVector(b, c.mImportPackages);
    b.push_back(uint32_t(c.mNewCharacterGuids.size()));
    for (const auto &[key, value] : c.mNewCharacterGuids) b.push_back(uint32_t(key)), b.push_back(value);
    CaptureVector(b, c.mLinkedObjects);
    CaptureVector(b, c.mItems);
}

void CaptureEffects(Blob &b)
{
    b.push_back(uint32_t(svcfx::gEv.size()));
    b.insert(b.end(), svcfx::gEv.begin(), svcfx::gEv.end());
    svcfx::gEv.clear();
    for (unsigned i = 0; i < kCount; ++i) b.push_back(uint32_t(F(i).refs));
}

void Compare(difftest::Context &ctx, const Blob (&sides)[kSides], const char *what, uint32_t seed)
{
    for (int side = 1; side < kSides; ++side) {
        ++ctx.cases;
        if (sides[side] != sides[0]) svcfx::Same(ctx, sides[0], sides[side], what, seed * 10 + uint32_t(side));
    }
}

// Draws the members the queries read.
void DrawMembers(TestController &c, std::mt19937 &rng)
{
    constexpr uint32_t kLotTypes[] = {0, 1, 2, 4, 5, 6, 7, 8, 0xa, 0xb, 0x101};
    constexpr const char *kBaseNames[] = {"CAS!", "YACAS!", "cas!", "yaCas!", "CAS", "CAS!!", "", "Pleasantview"};
    constexpr int32_t kCounts[] = {INT32_MIN, -1, 0, 1, 2, INT32_MAX};
    gDraw = Draw{};
    gDraw.hasBase = rng() % 5 != 0;
    gDraw.hasGlobals = rng() % 6 != 0;
    gDraw.hasFamilies = rng() % 6 != 0;
    gDraw.hasFamily = rng() % 4 != 0;
    gDraw.matches = rng() % 4 == 0;
    gDraw.lotType = kLotTypes[rng() % std::size(kLotTypes)];
    gDraw.lotNumber = int32_t(rng());
    gBaseName.mString = kBaseNames[rng() % std::size(kBaseNames)];
    gFamilyName.mString = rng() % 2 ? "a family name too long for the string's own buffer" : "Goth";

    if (rng() % 5) Hold(c.mCurrentLot, rng() % 2 ? kLot : kOtherLot);
    if (rng() % 2) Hold(c.mNeighborhoodInfo, kNbh);
    c.mLotTransition.mActive = rng() % 2 != 0;
    c.mLotTransition.mUnidentified01 = rng() % 2 != 0;
    c.mLotTransition.mLotNumber = int32_t(rng());
    c.mPendingSaveTransitionCount = kCounts[rng() % std::size(kCounts)];
    c.mResetNeighborhoodAllowCount = kCounts[rng() % std::size(kCounts)];
}

// Fills every member that owns something.
void Populate(TestController &c, std::mt19937 &rng)
{
    for (uint32_t i = 0, n = rng() % 4; i < n; ++i) c.mMessageIds.insert(uint32_t(rng() % 100));
    auto maybe = [&](auto &member, unsigned fake) {
        if (rng() % 4) Hold(member, fake);
    };
    maybe(c.mCurrentLot, kLot);
    maybe(c.mDestinationLotInfo, kOtherLot);
    maybe(c.mNeighborhoodInfo, kNbh);
    maybe(c.mPreviousNeighborhoodInfo, kDefaultNbh);
    maybe(c.mDestinationNeighborhoodInfo, kNbh);
    maybe(c.mStartupController, kStartup);
    maybe(c.mLoadLotController, kLoadLot);
    maybe(c.mSaveLotController, kSaveLot);
    maybe(c.mSaveNeighborhoodController, kSaveNbh);
    maybe(c.mLoadNeighborhoodController, kLoadNbh);
    maybe(c.mEventReflector, kReflector);
    maybe(c.mLotBefore, kItem);
    maybe(c.mDefaultNeighborhoodInfo, kDefaultNbh);
    maybe(c.mDefaultLotInfo, kLot);
    maybe(c.mImportContext, kListener);
    for (auto *vector : {&c.mImportPackages, &c.mLinkedObjects, &c.mItems}) {
        const uint32_t count = rng() % 6; // 0..5: past a few growths
        for (uint32_t i = 0; i < count; ++i) {
            const unsigned fake = rng() % 3 == 0 ? kItem : rng() % 2 ? kLinked : kFamily;
            void *element = rng() % 7 ? static_cast<void *>(&F(fake)) : nullptr;
            vector->PushBack(element);
        }
    }
    for (uint32_t i = 0, n = rng() % 5; i < n; ++i) c.mNewCharacterGuids[int32_t(rng() % 50) - 25] = uint32_t(rng());
}

void Destroy(TestController *c) { c->cTSGameStateController::~cTSGameStateController(); }

// The common shape: draw, run `act` on each side, compare results, effects and members.
template <class Prepare, class Act>
void Run(difftest::Context &ctx, const char *what, uint32_t cases, Prepare prepare, Act act)
{
    Image image;
    for (uint32_t seed = 0; seed < cases; ++seed) {
        Blob blobs[kSides];
        for (int side = 0; side < kSides; ++side) {
            ConfigureFakes();
            std::mt19937 rng(seed * 2654435761u + 17);
            Box box;
            TestController *const c = Make(box.bytes, side);
            prepare(*c, rng, image);
            svcfx::gEv.clear();
            Blob &b = blobs[side];
            act(ctx, *c, side, rng, b);
            CaptureEffects(b);
            CaptureObject(b, *c);
            Destroy(c);
        }
        Compare(ctx, blobs, what, seed);
    }
}

// The slot a hooked function fills, on the +0 face or (the two thunks) on the +4 face.
struct Slot {
    uint32_t rva, face, index;
};
constexpr Slot kSlots[] = {
    {0xc398aa, 0, 0},  {0xc399db, 0, 2},  {0xc3a6a1, 0, 4},  {0xc37538, 0, 11}, {0xc37572, 0, 12},
    {0xc31912, 0, 14}, {0xc31964, 0, 16}, {0xc39331, 0, 18}, {0xc392e1, 0, 19}, {0xc393b0, 0, 20}, {0xc39371, 0, 21},
    {0xc3c264, 0, 24}, {0xc3a3cd, 0, 25}, {0xc3759b, 0, 28}, {0xc3a68e, 0, 29}, {0xc360f7, 0, 30}, {0xc3a58f, 0, 31},
    {0xc3a63a, 0, 32}, {0xc3a67f, 0, 33}, {0xc3758c, 0, 34}, {0xc3757a, 0, 35}, {0xc2ee1d, 0, 36}, {0xc398dc, 4, 0},
    {0xc399f3, 4, 2},
};

// The original on side 0; what our vtable has in the function's slot on the others.
template <class Fn> Fn Target(difftest::Context &ctx, int side, uint32_t rva)
{
    if (side == 0) return ctx.Original<Fn>(rva);
    for (const Slot &slot : kSlots)
        if (slot.rva == rva) return reinterpret_cast<Fn>(const_cast<void *>(gsc_tables::OwnSlot(slot.face, slot.index)));
    std::abort();
}
#define GSC_TARGET(Type, rva) gsc_test::Target<Type>(ctx, side, rva)

// A getter returning a word: the whole of eax, or al for the bool ones.
template <class Result>
void Getter(difftest::Context &ctx, const char *what, uint32_t rva, bool quietLotGetters)
{
    Run(
        ctx, what, 600, [quietLotGetters](TestController &c, std::mt19937 &rng, Image &image) {
            DrawMembers(c, rng);
            gDraw.quietLotGetters = quietLotGetters;
            image.SetGlobals(gDraw.hasGlobals);
        },
        [rva](difftest::Context &ctx, TestController &c, int side, std::mt19937 &, Blob &b) {
            using Fn = Result(__thiscall *)(void *);
            const Result result = Target<Fn>(ctx, side, rva)(&c);
            if constexpr (sizeof(Result) == 1) b.push_back(uint8_t(result));
            else b.push_back(Tag(uint32_t(uintptr_t(result))));
        });
}

} // namespace gsc_test

#define GSC_GETTER_(TestName, rva, Result, quiet)                          \
    DIFF_TEST(TestName, rva)                                               \
    {                                                                      \
        gsc_test::Getter<Result>(ctx, #TestName, rva, quiet);              \
    }
#define GSC_GETTER(TestName, rva, Result) GSC_GETTER_(TestName, rva, Result, false)
// The same with the lot's base-lot and type getters left out of the call log.
#define GSC_GETTER_QUIET(TestName, rva, Result) GSC_GETTER_(TestName, rva, Result, true)

GSC_GETTER(GameStateController_CommunityLot, 0xc39331, bool)
GSC_GETTER(GameStateController_CasLot, 0xc392e1, bool)
GSC_GETTER_QUIET(GameStateController_HiddenLot, 0xc393b0, bool)
GSC_GETTER(GameStateController_HotelLot, 0xc39371, bool)
GSC_GETTER_QUIET(GameStateController_CanReset, 0xc3a3cd, bool)
GSC_GETTER(GameStateController_PendingSave, 0xc3c264, bool)
GSC_GETTER(GameStateController_ActiveFamily, 0xc31912, void *)
GSC_GETTER(GameStateController_CurrentFamily, 0xc31964, void *)

DIFF_TEST(GameStateController_LotGroupId, 0xc37538)
{
    using namespace gsc_test;
    Run(
        ctx, "GameStateController_LotGroupId", 40,
        [](TestController &c, std::mt19937 &rng, Image &) { Hold(c.mCurrentLot, rng() % 2 ? kLot : kOtherLot); },
        [](difftest::Context &ctx, TestController &c, int side, std::mt19937 &, Blob &b) {
            b.push_back(GSC_TARGET(uint32_t(__thiscall *)(void *), 0xc37538)(&c));
        });
}

DIFF_TEST(GameStateController_LotNumber, 0xc37572)
{
    using namespace gsc_test;
    Run(
        ctx, "GameStateController_LotNumber", 40,
        [](TestController &c, std::mt19937 &rng, Image &) {
            gDraw.lotNumber = int32_t(rng());
            Hold(c.mCurrentLot, rng() % 2 ? kLot : kOtherLot);
        },
        [](difftest::Context &ctx, TestController &c, int side, std::mt19937 &, Blob &b) {
            b.push_back(uint32_t(GSC_TARGET(int32_t(__thiscall *)(void *), 0xc37572)(&c)));
        });
}

DIFF_TEST(GameStateController_Transition, 0xc3759b, 0xc3a68e)
{
    using namespace gsc_test;
    Run(
        ctx, "GameStateController_Transition", 200,
        [](TestController &c, std::mt19937 &rng, Image &) {
            auto *const words = reinterpret_cast<uint8_t *>(&c.mLotTransition);
            for (size_t i = 0; i < sizeof(LotTransitionInfo); ++i) words[i] = uint8_t(rng());
        },
        [](difftest::Context &ctx, TestController &c, int side, std::mt19937 &rng, Blob &b) {
            uint32_t out[7], in[7];
            for (uint32_t &w : out) w = rng();
            for (uint32_t &w : in) w = rng();
            using Get = void(__thiscall *)(void *, void *);
            GSC_TARGET(Get, 0xc3759b)(&c, out + 1);
            b.insert(b.end(), out, out + 7); // the words around the 20 bytes stay
            GSC_TARGET(Get, 0xc3a68e)(&c, in + 1);
        });
}

DIFF_TEST(GameStateController_FamilyName, 0xc360f7)
{
    using namespace gsc_test;
    Run(
        ctx, "GameStateController_FamilyName", 200,
        [](TestController &c, std::mt19937 &rng, Image &image) {
            DrawMembers(c, rng);
            image.SetGlobals(gDraw.hasGlobals);
        },
        [](difftest::Context &ctx, TestController &c, int side, std::mt19937 &, Blob &b) {
            difftest::AllocationCounter allocations;
            GSC_TARGET(void(__thiscall *)(void *), 0xc360f7)(&c);
            b.push_back(uint32_t(allocations.Blocks()));
        });
}

DIFF_TEST(GameStateController_KeepItem, 0xc3a58f)
{
    using namespace gsc_test;
    Run(
        ctx, "GameStateController_KeepItem", 200,
        [](TestController &, std::mt19937 &rng, Image &) {
            if (rng() % 4 == 0) F(kItem).Set(19, "", 0u); // no linked object
        },
        [](difftest::Context &ctx, TestController &c, int side, std::mt19937 &rng, Blob &b) {
            const uint32_t calls = rng() % 9; // across several growths
            for (uint32_t i = 0; i < calls; ++i) {
                ++F(kItem).refs; // the caller's reference, which the callee takes over
                GSC_TARGET(void(__thiscall *)(void *, void *), 0xc3a58f)(&c, &F(kItem));
                b.push_back(uint32_t(F(kItem).refs));
            }
        });
}

DIFF_TEST(GameStateController_SetNeighborhoodInfo, 0xc3a63a)
{
    using namespace gsc_test;
    Run(
        ctx, "GameStateController_SetNeighborhoodInfo", 300,
        [](TestController &c, std::mt19937 &rng, Image &) {
            const unsigned choices[] = {kNbh, kDefaultNbh, kItem};
            if (rng() % 4) Hold(c.mNeighborhoodInfo, choices[rng() % 3]);
            if (rng() % 4) Hold(c.mPreviousNeighborhoodInfo, choices[rng() % 3]);
            if (rng() % 4) Hold(c.mDestinationNeighborhoodInfo, choices[rng() % 3]);
            if (rng() % 4) Hold(c.mDefaultNeighborhoodInfo, choices[rng() % 3]);
        },
        [](difftest::Context &ctx, TestController &c, int side, std::mt19937 &rng, Blob &) {
            const unsigned choices[] = {kNbh, kDefaultNbh, kItem};
            void *const info = rng() % 3 ? static_cast<void *>(&F(choices[rng() % 3])) : nullptr;
            GSC_TARGET(void(__thiscall *)(void *, void *), 0xc3a63a)(&c, info);
        });
}

DIFF_TEST(GameStateController_PersistContext, 0xc3a67f, 0xc3758c)
{
    using namespace gsc_test;
    Run(
        ctx, "GameStateController_PersistContext", 40, [](TestController &, std::mt19937 &, Image &) {},
        [](difftest::Context &ctx, TestController &c, int side, std::mt19937 &rng, Blob &b) {
            const uint32_t id = rng();
            void *const context = rng() % 3 ? static_cast<void *>(&F(kOtherContext)) : nullptr;
            GSC_TARGET(void(__thiscall *)(void *, uint32_t, void *), 0xc3a67f)(&c, id, context);
            b.push_back(Tag(GSC_TARGET(uint32_t(__thiscall *)(void *, uint32_t), 0xc3758c)(&c, ~id)));
        });
}

DIFF_TEST(GameStateController_Listener, 0xc3757a)
{
    using namespace gsc_test;
    Run(
        ctx, "GameStateController_Listener", 40,
        [](TestController &c, std::mt19937 &rng, Image &) {
            if (rng() % 2) Hold(c.mImportContext, kListener);
        },
        [](difftest::Context &ctx, TestController &c, int side, std::mt19937 &rng, Blob &) {
            GSC_TARGET(void(__thiscall *)(void *, uint32_t), 0xc3757a)(&c, rng());
        });
}

DIFF_TEST(GameStateController_QueryInterface, 0xc398aa, 0xc398dc)
{
    using namespace gsc_test;
    Run(
        ctx, "GameStateController_QueryInterface", 4,
        [](TestController &c, std::mt19937 &rng, Image &) { c.mRefCount = rng() % 3; },
        [](difftest::Context &ctx, TestController &c, int side, std::mt19937 &, Blob &b) {
            using Fn = bool(__thiscall *)(void *, uint32_t, void **);
            void *const face = static_cast<cIGZMessageTarget2 *>(&c);
            for (uint32_t riid : {0u, 1u, 0xabea1c19u, 0x452294aau, 0xabea1c18u, 0xdeadbeefu}) {
                for (bool target : {false, true}) {
                    for (bool null : {false, true}) {
                        void *out = &c.mModeId;
                        const Fn fn = target ? GSC_TARGET(Fn, 0xc398dc)
                                             : GSC_TARGET(Fn, 0xc398aa);
                        b.push_back(fn(target ? face : &c, riid, null ? nullptr : &out));
                        b.push_back(out == &c ? 1u : out == &c.mModeId ? 2u : 3u);
                        b.push_back(c.mRefCount);
                    }
                }
            }
        });
}

DIFF_TEST(GameStateController_Release, 0xc399db, 0xc399f3, 0x145260)
{
    using namespace gsc_test;
    Image image;
    for (uint32_t seed = 0; seed < 120; ++seed) {
        Blob blobs[kSides];
        for (int side = 0; side < kSides; ++side) {
            ConfigureFakes();
            std::mt19937 rng(seed * 2654435761u + 5);
            Blob &b = blobs[side];
            b.reserve(1024);
            difftest::AllocationCounter allocations;
            void *const storage = ::operator new(sizeof(TestController));
            TestController *const c = Make(storage, side);
            Populate(*c, rng);
            c->mRefCount = seed % 4; // 0 (a release past the end), 1 (deletes), 2, 3
            const bool target = seed / 4 % 2 != 0;
            svcfx::gEv.clear();
            using Fn = uint32_t(__thiscall *)(void *);
            void *const self = target ? static_cast<void *>(static_cast<cIGZMessageTarget2 *>(c)) : c;
            const Fn fn = target ? GSC_TARGET(Fn, 0xc399f3) : GSC_TARGET(Fn, 0xc399db);
            const uint32_t left = fn(self);
            b.push_back(left);
            CaptureEffects(b);
            if (seed % 4 != 1) {
                CaptureObject(b, *c);
                b.push_back(c->AddRef());
                Destroy(c);
                ::operator delete(storage);
            }
            b.push_back(uint32_t(allocations.Blocks()));
        }
        Compare(ctx, blobs, "GameStateController_Release", seed);
    }
}

DIFF_TEST(GameStateController_Destructor, 0xc2ee1d, 0xc2ec71)
{
    using namespace gsc_test;
    Image image;
    for (uint32_t seed = 0; seed < 200; ++seed) {
        Blob blobs[kSides];
        for (int side = 0; side < kSides; ++side) {
            ConfigureFakes();
            std::mt19937 rng(seed * 2654435761u + 29);
            Blob &b = blobs[side];
            b.reserve(1024);
            difftest::AllocationCounter allocations;
            void *const storage = ::operator new(sizeof(TestController));
            TestController *const c = Make(storage, side);
            Populate(*c, rng);
            svcfx::gEv.clear();
            const uint32_t mode = seed % 3; // deleting, destroying only, the base destructor
            // Only bit 0 of the flags asks for the free.
            const uint32_t flags = (seed / 3 % 2 ? 2u : 0u) | (mode == 0 ? 1u : 0u);
            if (mode == 2) {
                if (side == 0) ctx.Original<void(__thiscall *)(void *)>(0xc2ec71)(c);
                else c->cTSGameStateController::~cTSGameStateController();
            } else {
                void *const result = GSC_TARGET(void *(__thiscall *)(void *, uint32_t), 0xc2ee1d)(
                    c, flags);
                b.push_back(result == storage);
            }
            CaptureEffects(b);
            if (mode != 0) ::operator delete(storage);
            b.push_back(uint32_t(allocations.Blocks()));
        }
        Compare(ctx, blobs, "GameStateController_Destructor", seed);
    }
}

DIFF_TEST(GameStateController_Shutdown, 0xc3a6a1)
{
    using namespace gsc_test;
    Run(
        ctx, "GameStateController_Shutdown", 300,
        [](TestController &c, std::mt19937 &rng, Image &image) {
            Populate(c, rng);
            gDraw.hasServer = rng() % 5 != 0;
            *GameAddress<uint32_t>(svcfx::kMessageServerCell) = P(&F(kServer));
            image.SetGlobals(true);
        },
        [](difftest::Context &ctx, TestController &c, int side, std::mt19937 &, Blob &b) {
            b.push_back(GSC_TARGET(bool(__thiscall *)(void *), 0xc3a6a1)(&c));
        });
}
