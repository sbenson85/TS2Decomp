// Differential tests for XPrimParam and the 61 concrete derived *Param classes (src/simantics/SimAnticsParams.*):
// construction (0xc0aa6a, 0xc0a9f5), the pool wrappers (0xc0aa89 alloc, 0xc0aa93 free-or-null, 0xc0aacf pool Free),
// the serialisation slots (Write 0xc0b0b7, Read 0xc0ac22 and its five wrappers 0xc0abf3, 0xc0ab29, 0xc0ab83,
// 0xc0ab4c, 0xc0ab08), the eleven conversion slots (0xc0afd2, 0xc0b072, 0xc0ae6e, 0xc0ad18, 0xc0ad32,
// 0xc0b02b, 0xc0accb, 0xc0ae3f, 0xc0ad87, 0xc0addb, 0xc0afe6), the node's operand builder 0x46a860, polymorphic
// vtable dispatch across all 62 classes, and trap-vtable verification of all 17 hook adapters.
//
// Pool tests: the global allocator object of the XPrimParam pool (image 0x10fd4c4) is pointed at a 16-page
// region of our own, with a vtable whose NewPage/FreePage slots are fakes. The pool is put into a random
// state by running random allocations and frees through the original, then a snapshot (region bytes,
// allocator words, fake-page counter, freed pages) is taken. Each side runs from the same snapshot, so
// the returned block, every byte of the region and the allocator compare cleanly (with compiler-emitted
// vtable words normalised via REGISTER_VT_PAIRS).
//
// Stream tests: a fake stream object whose slots 5, 6 and 18 record the call and (for reads) fill the
// destination from a generator reseeded for each side.
#include "difftest.h"
#include "game/game.h"
#include "game/vtable.h"
#include "ifaces/cIGZIStream.h"
#include "ifaces/cIGZOStream.h"
#include "simantics/SimAnticsParams.h"
#include "simantics_params_fixture.h"
#include "vt_pairs.h"

#include <Windows.h>

#include <cstring>
#include <random>
#include <unordered_set>
#include <vector>

namespace {

using namespace simantics::params;

// ----- compiler-emitted vtable pair registration for all 62 *Param classes -------------------------------

template <typename T>
const void *OwnVTableOf()
{
    static const void *const vt = [] {
        T obj;
        const void *p = nullptr;
        std::memcpy(&p, &obj, sizeof(p));
        return p;
    }();
    return vt;
}

const vtpair::Entry kParamVtPairs[] = {
    {"XPrimParam", 0xe9199cu, &OwnVTableOf<XPrimParam>},
    {"RunPrivateTreeParam", 0xdc923cu, &OwnVTableOf<RunPrivateTreeParam>},
    {"IdleParam", 0xdc93f4u, &OwnVTableOf<IdleParam>},
    {"GenericSimCallParam", 0xdc9368u, &OwnVTableOf<GenericSimCallParam>},
    {"ExpressionParam", 0xdc941cu, &OwnVTableOf<ExpressionParam>},
    {"FindBestActionParam", 0xdc92dcu, &OwnVTableOf<FindBestActionParam>},
    {"UpdateParam", 0xdc94a8u, &OwnVTableOf<UpdateParam>},
    {"RandomParam", 0xdc94bcu, &OwnVTableOf<RandomParam>},
    {"TutorialParam", 0xdc92b4u, &OwnVTableOf<TutorialParam>},
    {"DistanceToParam", 0xdc946cu, &OwnVTableOf<DistanceToParam>},
    {"DirectionToParam", 0xdc9494u, &OwnVTableOf<DirectionToParam>},
    {"PushActionParam", 0xdc93e0u, &OwnVTableOf<PushActionParam>},
    {"FindFunctionalObjectParam", 0xdc94e4u, &OwnVTableOf<FindFunctionalObjectParam>},
    {"TreeBreakParam", 0xdc9444u, &OwnVTableOf<TreeBreakParam>},
    {"FindGoodLocationParam", 0xdc94f8u, &OwnVTableOf<FindGoodLocationParam>},
    {"IdleForInputParam", 0xdc9408u, &OwnVTableOf<IdleForInputParam>},
    {"KillObjectParam", 0xdc9318u, &OwnVTableOf<KillObjectParam>},
    {"MakeNewCharacterParam", 0xdc9548u, &OwnVTableOf<MakeNewCharacterParam>},
    {"CallFunctionalTreeParam", 0xdc950cu, &OwnVTableOf<CallFunctionalTreeParam>},
    {"TurnTowardsParam", 0xdc9390u, &OwnVTableOf<TurnTowardsParam>},
    {"PlaySoundParam", 0xdc93b8u, &OwnVTableOf<PlaySoundParam>},
    {"BudgetParam", 0xdc9304u, &OwnVTableOf<BudgetParam>},
    {"NewRelationshipParam", 0xdc94d0u, &OwnVTableOf<NewRelationshipParam>},
    {"GotoRelativeParam", 0xdc9480u, &OwnVTableOf<GotoRelativeParam>},
    {"CallNamedTreeParam", 0xdc932cu, &OwnVTableOf<CallNamedTreeParam>},
    {"SetMotiveDeltaParam", 0xdc92a0u, &OwnVTableOf<SetMotiveDeltaParam>},
    {"GosubActionParam", 0xdc92c8u, &OwnVTableOf<GosubActionParam>},
    {"SetToNextParam", 0xdc9354u, &OwnVTableOf<SetToNextParam>},
    {"TestObjectTypeParam", 0xdc928cu, &OwnVTableOf<TestObjectTypeParam>},
    {"Find5WorstMotivesParam", 0xdc93ccu, &OwnVTableOf<Find5WorstMotivesParam>},
    {"UIEffectParam", 0xdc9278u, &OwnVTableOf<UIEffectParam>},
    {"UserEventParam", 0xdc9264u, &OwnVTableOf<UserEventParam>},
    {"DialogParam", 0xdc937cu, &OwnVTableOf<DialogParam>},
    {"TestInteractingWithParam", 0xdc9250u, &OwnVTableOf<TestInteractingWithParam>},
    {"CreateObjectParam", 0xdc9458u, &OwnVTableOf<CreateObjectParam>},
    {"GotoRoutingSlotParam", 0xdc9520u, &OwnVTableOf<GotoRoutingSlotParam>},
    {"SnapParam", 0xdc9534u, &OwnVTableOf<SnapParam>},
    {"KillSoundsParam", 0xdc93a4u, &OwnVTableOf<KillSoundsParam>},
    {"NotifyStackObjectParam", 0xdc92f0u, &OwnVTableOf<NotifyStackObjectParam>},
    {"MakeActionStringParam", 0xdc9340u, &OwnVTableOf<MakeActionStringParam>},
    {"ManageInventoryParam", 0xdc9624u, &OwnVTableOf<ManageInventoryParam>},
    {"AnimateObjParam", 0xdc955cu, &OwnVTableOf<AnimateObjParam>},
    {"AnimateSimParam", 0xdc9570u, &OwnVTableOf<AnimateSimParam>},
    {"AnimateOverlayParam", 0xdc9584u, &OwnVTableOf<AnimateOverlayParam>},
    {"AnimateStopParam", 0xdc9598u, &OwnVTableOf<AnimateStopParam>},
    {"MaterialChangeParam", 0xdc95acu, &OwnVTableOf<MaterialChangeParam>},
    {"LookAtParam", 0xdc95c0u, &OwnVTableOf<LookAtParam>},
    {"ChangeLightParam", 0xdc95d4u, &OwnVTableOf<ChangeLightParam>},
    {"EffectParam", 0xdc95fcu, &OwnVTableOf<EffectParam>},
    {"SnapIntoParam", 0xdc95e8u, &OwnVTableOf<SnapIntoParam>},
    {"LocoParam", 0xdc9610u, &OwnVTableOf<LocoParam>},
    {"DebugParam", 0xdc9638u, &OwnVTableOf<DebugParam>},
    {"NewReachParam", 0xdc964cu, &OwnVTableOf<NewReachParam>},
    {"AgeParam", 0xdc9660u, &OwnVTableOf<AgeParam>},
    {"ArrayOperationParam", 0xdc9430u, &OwnVTableOf<ArrayOperationParam>},
    {"MessageParam", 0xdc9674u, &OwnVTableOf<MessageParam>},
    {"RayTraceParam", 0xdc9688u, &OwnVTableOf<RayTraceParam>},
    {"ChangeOutfitParam", 0xdc969cu, &OwnVTableOf<ChangeOutfitParam>},
    {"OnTimerParam", 0xdc96b0u, &OwnVTableOf<OnTimerParam>},
    {"CinematicParam", 0xdc96c4u, &OwnVTableOf<CinematicParam>},
    {"WantSatisfyParam", 0xdc96d8u, &OwnVTableOf<WantSatisfyParam>},
    {"FollowSimParam", 0xdc96ecu, &OwnVTableOf<FollowSimParam>},
};
REGISTER_VT_PAIRS(kParamVtPairs);

// Opcode -> expected game vtable RVA & expected GetVersion() for all 62 built *Param classes.
struct ParamSpec {
    const char *name;
    uint32_t opcode;
    uint32_t vtRva;
    uint8_t presetVersion;
    uint8_t getVersion;
};

constexpr ParamSpec kAllBuiltParams[62] = {
    {"XPrimParam", 0x04, 0xe9199cu, 0, 0},
    {"RunPrivateTreeParam", 0x100, 0xdc923cu, 0, 1},
    {"IdleParam", 0x00, 0xdc93f4u, 0, 0},
    {"GenericSimCallParam", 0x01, 0xdc9368u, 0, 0},
    {"ExpressionParam", 0x02, 0xdc941cu, 0, 0},
    {"FindBestActionParam", 0x03, 0xdc92dcu, 0, 0},
    {"UpdateParam", 0x07, 0xdc94a8u, 0, 0},
    {"RandomParam", 0x08, 0xdc94bcu, 0, 0},
    {"TutorialParam", 0x0a, 0xdc92b4u, 0, 0},
    {"DistanceToParam", 0x0b, 0xdc946cu, 0, 0},
    {"DirectionToParam", 0x0c, 0xdc9494u, 0, 0},
    {"PushActionParam", 0x0d, 0xdc93e0u, 0, 0},
    {"FindFunctionalObjectParam", 0x0e, 0xdc94e4u, 0, 0},
    {"TreeBreakParam", 0x0f, 0xdc9444u, 0, 0},
    {"FindGoodLocationParam", 0x10, 0xdc94f8u, 1, 1},
    {"IdleForInputParam", 0x11, 0xdc9408u, 0, 0},
    {"KillObjectParam", 0x12, 0xdc9318u, 0, 0},
    {"MakeNewCharacterParam", 0x13, 0xdc9548u, 0, 0},
    {"CallFunctionalTreeParam", 0x14, 0xdc950cu, 0, 0},
    {"TurnTowardsParam", 0x16, 0xdc9390u, 1, 1},
    {"PlaySoundParam", 0x17, 0xdc93b8u, 0, 0},
    {"BudgetParam", 0x19, 0xdc9304u, 0, 1},
    {"NewRelationshipParam", 0x1a, 0xdc94d0u, 1, 1},
    {"GotoRelativeParam", 0x1b, 0xdc9480u, 0, 0},
    {"CallNamedTreeParam", 0x1c, 0xdc932cu, 0, 0},
    {"SetMotiveDeltaParam", 0x1d, 0xdc92a0u, 0, 0},
    {"GosubActionParam", 0x1e, 0xdc92c8u, 0, 0},
    {"SetToNextParam", 0x1f, 0xdc9354u, 1, 1},
    {"TestObjectTypeParam", 0x20, 0xdc928cu, 0, 0},
    {"Find5WorstMotivesParam", 0x21, 0xdc93ccu, 0, 0},
    {"UIEffectParam", 0x22, 0xdc9278u, 0, 0},
    {"UserEventParam", 0x23, 0xdc9264u, 0, 0},
    {"DialogParam", 0x24, 0xdc937cu, 0, 1},
    {"TestInteractingWithParam", 0x25, 0xdc9250u, 0, 0},
    {"CreateObjectParam", 0x2a, 0xdc9458u, 0, 0},
    {"GotoRoutingSlotParam", 0x2d, 0xdc9520u, 1, 1},
    {"SnapParam", 0x2e, 0xdc9534u, 1, 1},
    {"KillSoundsParam", 0x30, 0xdc93a4u, 0, 0},
    {"NotifyStackObjectParam", 0x31, 0xdc92f0u, 0, 0},
    {"MakeActionStringParam", 0x32, 0xdc9340u, 0, 4},
    {"ManageInventoryParam", 0x33, 0xdc9624u, 0, 2},
    {"AnimateObjParam", 0x69, 0xdc955cu, 0, 0},
    {"AnimateSimParam", 0x6a, 0xdc9570u, 0, 0},
    {"AnimateOverlayParam", 0x6b, 0xdc9584u, 1, 1},
    {"AnimateStopParam", 0x6c, 0xdc9598u, 0, 0},
    {"MaterialChangeParam", 0x6d, 0xdc95acu, 3, 3},
    {"LookAtParam", 0x6e, 0xdc95c0u, 1, 1},
    {"ChangeLightParam", 0x6f, 0xdc95d4u, 0, 0},
    {"EffectParam", 0x70, 0xdc95fcu, 0, 0},
    {"SnapIntoParam", 0x71, 0xdc95e8u, 1, 1},
    {"LocoParam", 0x72, 0xdc9610u, 0, 0},
    {"DebugParam", 0x73, 0xdc9638u, 0, 0},
    {"NewReachParam", 0x74, 0xdc964cu, 0, 0},
    {"AgeParam", 0x75, 0xdc9660u, 0, 0},
    {"ArrayOperationParam", 0x76, 0xdc9430u, 0, 0},
    {"MessageParam", 0x77, 0xdc9674u, 0, 0},
    {"RayTraceParam", 0x78, 0xdc9688u, 0, 0},
    {"ChangeOutfitParam", 0x79, 0xdc969cu, 0, 0},
    {"OnTimerParam", 0x7a, 0xdc96b0u, 0, 0},
    {"CinematicParam", 0x7b, 0xdc96c4u, 0, 0},
    {"WantSatisfyParam", 0x7c, 0xdc96d8u, 0, 0},
    {"FollowSimParam", 0x7d, 0xdc96ecu, 0, 0},
};

// ----- the fake stream & vtable stubs --------------------------------------------------------------------

std::vector<uint32_t> gTrace;
uint32_t gRand = 1;
uint8_t gError = 0;
const uint8_t *gObjBase = nullptr;
uint8_t gVersionResult = 0;
int gTrapHits = 0;
void *gStreamVT[24];
void *gObjVT[4];
void *gTrapVT[4];

uint32_t NextRand()
{
    gRand ^= gRand << 13;
    gRand ^= gRand >> 17;
    gRand ^= gRand << 5;
    return gRand;
}

uint32_t Off(const void *p)
{
    return static_cast<uint32_t>(static_cast<const uint8_t *>(p) - gObjBase);
}

void __fastcall RdByte(void *, void *, void *out)
{
    gTrace.push_back(5);
    gTrace.push_back(Off(out));
    uint32_t r = NextRand();
    // Mostly small values: the version byte steers the conversions (0..5 matter), the rest is full range.
    *static_cast<uint8_t *>(out) = static_cast<uint8_t>(r % 4 == 0 ? (r >> 8) : (r >> 8) % 6);
}

void __fastcall RdWord(void *, void *, void *out)
{
    gTrace.push_back(6);
    gTrace.push_back(Off(out));
    uint32_t r = NextRand();
    uint16_t v = static_cast<uint16_t>(r % 5 == 0 ? 0 : r >> 8);
    std::memcpy(out, &v, sizeof(v));
}

void __fastcall WrByte(void *, void *, uint32_t v)
{
    gTrace.push_back(5);
    // Narrowing (docs/verification.md): original 0xc0b0b7 pushes its reused `push ecx` stack slot
    // (`(this & ~0xff) | version`), whereas cIGZOStream::SetUint8(uint8_t) only observes the low byte.
    gTrace.push_back(v & 0xffu);
}

void __fastcall WrWord(void *, void *, uint32_t v)
{
    gTrace.push_back(6);
    // Narrowing: cIGZOStream::SetSint16(int16_t) only observes the low 16 bits.
    gTrace.push_back(v & 0xffffu);
}

uint8_t __fastcall StreamErr(void *, void *)
{
    gTrace.push_back(18);
    return gError;
}

void __fastcall ObjConvert(void *self, void *)
{
    gTrace.push_back(2);
    gTrace.push_back(Off(self));
}

uint8_t __fastcall ObjVersion(void *, void *)
{
    return gVersionResult;
}

bool __fastcall TrapWrite(void *, void *, void *)
{
    ++gTrapHits;
    return false;
}

bool __fastcall TrapRead(void *, void *, void *, int32_t)
{
    ++gTrapHits;
    return false;
}

void __fastcall TrapConvert(void *, void *)
{
    ++gTrapHits;
}

uint8_t __fastcall TrapVersion(void *, void *)
{
    ++gTrapHits;
    return 0xff;
}

void SetStreamVT(bool reading)
{
    std::memset(gStreamVT, 0, sizeof(gStreamVT));
    gStreamVT[5] = reinterpret_cast<void *>(reading ? reinterpret_cast<void *>(&RdByte) : reinterpret_cast<void *>(&WrByte));
    gStreamVT[6] = reinterpret_cast<void *>(reading ? reinterpret_cast<void *>(&RdWord) : reinterpret_cast<void *>(&WrWord));
    gStreamVT[18] = reinterpret_cast<void *>(&StreamErr);
}

struct alignas(8) Obj {
    uint8_t b[0x20];
};

void FillObj(Obj &o, uint32_t seed)
{
    std::mt19937 rng(seed);
    for (auto &x : o.b) x = static_cast<uint8_t>(rng());
    uint32_t vt = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(gObjVT));
    std::memcpy(o.b, &vt, 4);
    static constexpr uint8_t kFlags[] = {0, 1, 2, 3, 4, 5, 0x80, 0xff};
    o.b[0x14] = rng() % 3 ? kFlags[rng() % 8] : static_cast<uint8_t>(rng());
}

void InitObjVT(const difftest::Context &ctx)
{
    std::memcpy(gObjVT, ctx.image.At(0xdc93f4), sizeof(gObjVT));
    gObjVT[2] = reinterpret_cast<void *>(&ObjConvert);
    gObjVT[3] = reinterpret_cast<void *>(&ObjVersion);
}

void InitTrapVT(bool allowVersionSlot)
{
    gTrapVT[0] = reinterpret_cast<void *>(&TrapWrite);
    gTrapVT[1] = reinterpret_cast<void *>(&TrapRead);
    gTrapVT[2] = reinterpret_cast<void *>(&TrapConvert);
    gTrapVT[3] = reinterpret_cast<void *>(allowVersionSlot ? reinterpret_cast<void *>(&ObjVersion) : reinterpret_cast<void *>(&TrapVersion));
}

XPrimParam *P(Obj &o)
{
    return reinterpret_cast<XPrimParam *>(o.b);
}

} // namespace

// ===== construction ==========================================================================================

DIFF_TEST(XPrimParam_Construct, 0xc0aa6a)
{
    auto orig = ctx.Original<XPrimParam *(__thiscall *)(void *)>(0xc0aa6a);
    for (uint32_t seed = 0; seed < 100; ++seed) {
        Obj a, b;
        FillObj(a, seed);
        std::memcpy(&b, &a, sizeof(a));
        XPrimParam *ra = orig(a.b);
        XPrimParam *rb = P(b)->Construct();
        ++ctx.cases;
        if (ra != P(a) || rb != P(b)) ctx.Fail("Construct returned wrong pointer (%p, %p)", ra, rb);
        if (!vtpair::SameBytes(&a, &b, sizeof(a))) ctx.Fail("Construct seed %u: bytes differ", seed);
        if (!vtpair::IsTableOf(vtpair::WordAt(b.b), vtpair::Side::Ours, XPrimParam::kBaseVTable) || P(b)->mVersion != 0)
            ctx.Fail("Construct: unexpected vtable or version");
    }
}

DIFF_TEST(XPrimParam_CopyConstruct, 0xc0a9f5)
{
    auto orig = ctx.Original<XPrimParam *(__thiscall *)(void *, const void *)>(0xc0a9f5);
    for (uint32_t seed = 0; seed < 100; ++seed) {
        Obj src, a, b;
        FillObj(src, seed);
        FillObj(a, seed + 1000);
        std::memcpy(&b, &a, sizeof(a));
        XPrimParam *ra = orig(a.b, src.b);
        XPrimParam *rb = P(b)->CopyConstruct(*P(src));
        ++ctx.cases;
        if (ra != P(a) || rb != P(b)) ctx.Fail("CopyConstruct returned wrong pointer");
        if (!vtpair::SameBytes(&a, &b, sizeof(a))) ctx.Fail("CopyConstruct seed %u: bytes differ", seed);
        if (!vtpair::IsTableOf(vtpair::WordAt(b.b), vtpair::Side::Ours, XPrimParam::kBaseVTable))
            ctx.Fail("CopyConstruct: unexpected vtable");
        if (std::memcmp(a.b + 4, src.b + 4, 0x11) != 0) ctx.Fail("CopyConstruct: bytes +4..+0x14 were not copied");
    }
}

// ===== the pool wrappers =====================================================================================

DIFF_TEST(XPrimParam_AllocateBlock, 0xc0aa89)
{
    simfix::PoolFixture pool(ctx);
    auto orig = ctx.Original<void *(__cdecl *)(uint32_t)>(0xc0aa89);
    for (const simfix::PoolCase &c : simfix::PoolCases(300)) {
        pool.Randomize(c.seed, c.steps, c.allocOnly, c.postFrees);
        simfix::Snapshot start = simfix::Take();
        // The size argument is ignored: vary it.
        uint32_t size = c.seed % 3 == 0 ? 0x18 : c.seed;
        void *a = orig(size);
        simfix::Snapshot afterA = simfix::Take();
        simfix::Restore(start);
        void *b = XPrimParam::AllocateBlock(size);
        simfix::Snapshot afterB = simfix::Take();
        ++ctx.cases;
        if (a != b) ctx.Fail("AllocateBlock seed %u steps %d: blocks differ (%p, %p)", c.seed, c.steps, a, b);
        if (!(afterA == afterB)) ctx.Fail("AllocateBlock seed %u steps %d: pool state differs", c.seed, c.steps);
    }
}

namespace {

// Frees through `which`: 0 = pool Free 0xc0aacf (this = the allocator), 1 = FreeBlock 0xc0aa93 (cdecl).
void RunFree(difftest::Context &ctx, int which, bool original, void *block)
{
    if (which == 0) {
        if (original) ctx.Original<void(__thiscall *)(void *, void *)>(0xc0aacf)(ctx.image.At(XPrimParam::kPoolAllocator), block);
        else reinterpret_cast<RZFastFixed0x18 *>(ctx.image.At(XPrimParam::kPoolAllocator))->Free(block);
    } else {
        if (original) ctx.Original<void(__cdecl *)(void *)>(0xc0aa93)(block);
        else XPrimParam::FreeBlock(block);
    }
}

void FreeTest(difftest::Context &ctx, int which)
{
    simfix::PoolFixture pool(ctx);
    std::mt19937 rng(0x77 + which);
    int n = 0;
    for (const simfix::PoolCase &c : simfix::PoolCases(500)) {
        pool.Randomize(c.seed, c.steps, c.allocOnly, c.postFrees);
        if (pool.held.empty() && which == 0) continue;
        // Several frees in a row (emptying pages, returning full pages to the ring), each compared.
        int rounds = 1 + static_cast<int>(rng() % 6);
        for (int r = 0; r < rounds && !pool.held.empty(); ++r) {
            size_t k = rng() % pool.held.size();
            void *block = pool.held[k];
            pool.held.erase(pool.held.begin() + static_cast<long>(k));
            simfix::Snapshot start = simfix::Take();
            RunFree(ctx, which, true, block);
            simfix::Snapshot afterA = simfix::Take();
            simfix::Restore(start);
            RunFree(ctx, which, false, block);
            simfix::Snapshot afterB = simfix::Take();
            ++ctx.cases;
            if (!(afterA == afterB)) ctx.Fail("Free(%d) seed %u steps %d round %d: pool state differs", which, c.seed, c.steps, r);
            // Carry the original's result forward.
            simfix::Restore(afterA);
            ++n;
        }
        if (which == 1) {
            // The null pointer releases nothing.
            simfix::Snapshot start = simfix::Take();
            RunFree(ctx, which, true, nullptr);
            simfix::Snapshot afterA = simfix::Take();
            simfix::Restore(start);
            RunFree(ctx, which, false, nullptr);
            simfix::Snapshot afterB = simfix::Take();
            ++ctx.cases;
            if (!(afterA == afterB) || !(start == afterA)) ctx.Fail("FreeBlock(null) changed the pool");
        }
    }
    if (n == 0) ctx.Fail("no frees ran");
}

} // namespace

DIFF_TEST(XPrimParam_PoolFree, 0xc0aacf)
{
    FreeTest(ctx, 0);
}

DIFF_TEST(XPrimParam_FreeBlock, 0xc0aa93)
{
    FreeTest(ctx, 1);
}

// ===== the operand builder ===================================================================================

DIFF_TEST(XPrimParam_BuildForOpcode, 0x46a860)
{
    simfix::PoolFixture pool(ctx);
    auto orig = ctx.Original<XPrimParam *(__stdcall *)(uint32_t)>(0x46a860);
    std::mt19937 rng(0xb1d);
    std::vector<uint32_t> ops;
    for (uint32_t op = 0; op < 0x200; ++op) ops.push_back(op);
    for (uint32_t op : {0x7ffeu, 0x7fffu, 0x8000u, 0x8001u, 0xfe00u, 0xff00u, 0xfffeu, 0xffffu})
        ops.push_back(op);
    // Upper bits of the argument are ignored (only the low word is used).
    for (int i = 0; i < 200; ++i) ops.push_back(static_cast<uint32_t>(rng()));
    const std::vector<simfix::PoolCase> cases = simfix::PoolCases(0);
    int cell = 0;
    for (uint32_t op : ops) {
        const simfix::PoolCase &pc = cases[static_cast<size_t>(cell++) % cases.size()];
        pool.Randomize(pc.seed + op, pc.steps + static_cast<int>(op % 5), op % 2 == 0, pc.postFrees);
        simfix::Snapshot start = simfix::Take();
        XPrimParam *a = orig(op);
        uint8_t bytesA[0x18] = {};
        if (a) std::memcpy(bytesA, a, sizeof(bytesA));
        simfix::Snapshot afterA = simfix::Take();
        simfix::Restore(start);
        XPrimParam *b = XPrimParam::BuildForOpcode(op);
        uint8_t bytesB[0x18] = {};
        if (b) std::memcpy(bytesB, b, sizeof(bytesB));
        simfix::Snapshot afterB = simfix::Take();
        ++ctx.cases;
        if (a != b) {
            ctx.Fail("BuildForOpcode(0x%x): objects at different blocks (%p, %p)", op, a, b);
            continue;
        }
        if (!(afterA == afterB)) ctx.Fail("BuildForOpcode(0x%x): pool or object bytes differ", op);
        if (a && !vtpair::SameBytes(bytesA, bytesB, sizeof(bytesA)))
            ctx.Fail("BuildForOpcode(0x%x): object bytes differ", op);
    }
}

// ===== serialisation =========================================================================================

DIFF_TEST(XPrimParam_Write, 0xc0b0b7)
{
    InitObjVT(ctx);
    SetStreamVT(false);
    auto orig = ctx.Original<uint8_t(__thiscall *)(void *, void *)>(0xc0b0b7);
    struct Stream {
        const void *vt;
    } stream{gStreamVT};
    for (uint32_t seed = 0; seed < 300; ++seed) {
        Obj o;
        FillObj(o, seed);
        std::mt19937 rng(seed);
        gVersionResult = seed % 4 == 0 ? 0 : static_cast<uint8_t>(rng());
        gError = seed % 3 == 0 ? 0 : static_cast<uint8_t>(rng());
        Obj copy = o;
        gTrace.clear();
        uint8_t ra = orig(o.b, &stream);
        std::vector<uint32_t> ta = gTrace;
        gTrace.clear();
        uint8_t rb = XPrimParamAdapters::Write(P(o), nullptr, reinterpret_cast<ifaces::cIGZOStream *>(&stream));
        std::vector<uint32_t> tb = gTrace;
        ++ctx.cases;
        if (ra != rb) ctx.Fail("Write seed %u: returned %u, ours %u", seed, ra, rb);
        if (ta != tb) ctx.Fail("Write seed %u: stream calls differ (%zu vs %zu values)", seed, ta.size(), tb.size());
        if (ta.size() != 2 * 9 + 1) ctx.Fail("Write: expected 9 puts and the error probe, got %zu words", ta.size());
        if (std::memcmp(&copy, &o, sizeof(o)) != 0) ctx.Fail("Write changed the object");
    }
}

namespace {

using ReadFn = uint8_t(__thiscall *)(void *, void *, int32_t);

std::vector<int32_t> Versions()
{
    std::vector<int32_t> v;
    for (int32_t x = -32770; x <= -32755; ++x) v.push_back(x);
    for (int32_t x : {0, 1, -1, 2, 0x8003, 0x8005, 0x7fffffff, static_cast<int32_t>(0x80000000), -100000, 100000}) v.push_back(x);
    return v;
}

template <typename OursFn>
void ReadTest(difftest::Context &ctx, uint32_t rva, OursFn ours)
{
    InitObjVT(ctx);
    SetStreamVT(true);
    auto orig = ctx.Original<ReadFn>(rva);
    struct Stream {
        const void *vt;
    } stream{gStreamVT};
    uint32_t seed = 0;
    for (int32_t version : Versions()) {
        for (int rep = 0; rep < 24; ++rep, ++seed) {
            Obj a, b;
            FillObj(a, seed);
            b = a;
            gError = seed % 3 == 0 ? 0 : static_cast<uint8_t>(seed * 37);
            gTrace.clear();
            gRand = seed * 2654435761u + 1;
            gObjBase = a.b;
            uint8_t ra = orig(a.b, &stream, version);
            std::vector<uint32_t> ta = gTrace;
            gTrace.clear();
            gRand = seed * 2654435761u + 1;
            gObjBase = b.b;
            uint8_t rb = static_cast<uint8_t>(ours(P(b), reinterpret_cast<ifaces::cIGZIStream *>(&stream), version));
            std::vector<uint32_t> tb = gTrace;
            ++ctx.cases;
            if (ra != rb) ctx.Fail("Read(0x%x) version %d seed %u: returned %u, ours %u", rva, version, seed, ra, rb);
            if (ta != tb) ctx.Fail("Read(0x%x) version %d seed %u: stream/slot calls differ", rva, version, seed);
            if (std::memcmp(&a, &b, sizeof(a)) != 0) ctx.Fail("Read(0x%x) version %d seed %u: object bytes differ", rva, version, seed);
        }
    }
}

} // namespace

DIFF_TEST(XPrimParam_Read, 0xc0ac22)
{
    ReadTest(ctx, 0xc0ac22, [](XPrimParam *p, ifaces::cIGZIStream *s, int32_t v) { return XPrimParamAdapters::Read(p, nullptr, s, v); });
}

DIFF_TEST(RunPrivateTreeParam_Read, 0xc0abf3)
{
    ReadTest(ctx, 0xc0abf3, [](XPrimParam *p, ifaces::cIGZIStream *s, int32_t v) {
        return XPrimParamAdapters::ReadRunPrivateTree(static_cast<simantics::params::RunPrivateTreeParam *>(p), nullptr, s, v);
    });
}

DIFF_TEST(BudgetParam_Read, 0xc0ab29)
{
    ReadTest(ctx, 0xc0ab29, [](XPrimParam *p, ifaces::cIGZIStream *s, int32_t v) {
        return XPrimParamAdapters::ReadBudget(static_cast<simantics::params::BudgetParam *>(p), nullptr, s, v);
    });
}

DIFF_TEST(MakeActionStringParam_Read, 0xc0ab83)
{
    ReadTest(ctx, 0xc0ab83, [](XPrimParam *p, ifaces::cIGZIStream *s, int32_t v) {
        return XPrimParamAdapters::ReadMakeActionString(static_cast<simantics::params::MakeActionStringParam *>(p), nullptr, s, v);
    });
}

DIFF_TEST(DialogParam_Read, 0xc0ab4c)
{
    ReadTest(ctx, 0xc0ab4c, [](XPrimParam *p, ifaces::cIGZIStream *s, int32_t v) {
        return XPrimParamAdapters::ReadDialog(static_cast<simantics::params::DialogParam *>(p), nullptr, s, v);
    });
}

DIFF_TEST(XPrimParam_ReadThenConvert, 0xc0ab08)
{
    ReadTest(ctx, 0xc0ab08, [](XPrimParam *p, ifaces::cIGZIStream *s, int32_t v) { return p->ReadThenConvert(s, v); });
}

// ===== conversions ===========================================================================================

namespace {

template <typename OursFn>
void ConvertTest(difftest::Context &ctx, uint32_t rva, OursFn ours)
{
    InitObjVT(ctx);
    auto orig = ctx.Original<void(__thiscall *)(void *)>(rva);
    for (uint32_t seed = 0; seed < 1200; ++seed) {
        Obj a, b;
        FillObj(a, seed);
        // Byte 5 steers the NewRelationship switch: cover 0..5 and beyond evenly.
        if (seed % 2) a.b[5] = static_cast<uint8_t>(seed % 7);
        b = a;
        orig(a.b);
        ours(P(b));
        ++ctx.cases;
        if (std::memcmp(&a, &b, sizeof(a)) != 0) {
            int at = 0;
            while (a.b[at] == b.b[at]) ++at;
            ctx.Fail("Convert(0x%x) seed %u: first difference at +0x%x (original %02x, ours %02x)", rva, seed, at, a.b[at], b.b[at]);
        }
    }
}

} // namespace

DIFF_TEST(SetToNextParam_Convert, 0xc0afd2)
{
    ConvertTest(ctx, 0xc0afd2, [](XPrimParam *p) { XPrimParamAdapters::ConvertSetToNext(static_cast<simantics::params::SetToNextParam *>(p), nullptr); });
}

DIFF_TEST(TurnTowardsParam_Convert, 0xc0b072)
{
    ConvertTest(ctx, 0xc0b072, [](XPrimParam *p) { XPrimParamAdapters::ConvertTurnTowards(static_cast<simantics::params::TurnTowardsParam *>(p), nullptr); });
}

DIFF_TEST(NewRelationshipParam_Convert, 0xc0ae6e)
{
    ConvertTest(ctx, 0xc0ae6e, [](XPrimParam *p) { XPrimParamAdapters::ConvertNewRelationship(static_cast<simantics::params::NewRelationshipParam *>(p), nullptr); });
}

DIFF_TEST(FindGoodLocationParam_Convert, 0xc0ad18)
{
    ConvertTest(ctx, 0xc0ad18, [](XPrimParam *p) { XPrimParamAdapters::ConvertFindGoodLocation(static_cast<simantics::params::FindGoodLocationParam *>(p), nullptr); });
}

DIFF_TEST(GotoRoutingSlotParam_Convert, 0xc0ad32)
{
    ConvertTest(ctx, 0xc0ad32, [](XPrimParam *p) { XPrimParamAdapters::ConvertGotoRoutingSlot(static_cast<simantics::params::GotoRoutingSlotParam *>(p), nullptr); });
}

DIFF_TEST(SnapParam_Convert, 0xc0b02b)
{
    ConvertTest(ctx, 0xc0b02b, [](XPrimParam *p) { XPrimParamAdapters::ConvertSnap(static_cast<simantics::params::SnapParam *>(p), nullptr); });
}

DIFF_TEST(AnimateOverlayParam_Convert, 0xc0accb)
{
    ConvertTest(ctx, 0xc0accb, [](XPrimParam *p) { XPrimParamAdapters::ConvertAnimateOverlay(static_cast<simantics::params::AnimateOverlayParam *>(p), nullptr); });
}

DIFF_TEST(MaterialChangeParam_Convert, 0xc0ae3f)
{
    ConvertTest(ctx, 0xc0ae3f, [](XPrimParam *p) { XPrimParamAdapters::ConvertMaterialChange(static_cast<simantics::params::MaterialChangeParam *>(p), nullptr); });
}

DIFF_TEST(LookAtParam_Convert, 0xc0ad87)
{
    ConvertTest(ctx, 0xc0ad87, [](XPrimParam *p) { XPrimParamAdapters::ConvertLookAt(static_cast<simantics::params::LookAtParam *>(p), nullptr); });
}

DIFF_TEST(ManageInventoryParam_Convert, 0xc0addb)
{
    ConvertTest(ctx, 0xc0addb, [](XPrimParam *p) { XPrimParamAdapters::ConvertManageInventory(static_cast<simantics::params::ManageInventoryParam *>(p), nullptr); });
}

DIFF_TEST(SnapIntoParam_Convert, 0xc0afe6)
{
    ConvertTest(ctx, 0xc0afe6, [](XPrimParam *p) { XPrimParamAdapters::ConvertSnapInto(static_cast<simantics::params::SnapIntoParam *>(p), nullptr); });
}

// ===== standalone-shape polymorphic dispatch across all 62 classes ===========================================

// Registered at XPrimParam's base vtable RVA 0xe9199c (data, not a function): pairs all 62 compiler-emitted
// vtables against the original image's vtables and exercises every class's four virtual slots polymorphically.
DIFF_TEST(XPrimParam_PolymorphicVTables, 0xe9199c)
{
    // 1. Every one of the 62 classes must have its own distinct compiler-emitted vtable address.
    std::unordered_set<uintptr_t> seenOurVTables;
    for (const vtpair::Entry &e : kParamVtPairs) {
        const void *vt = e.ours();
        ++ctx.cases;
        if (!vt || !seenOurVTables.insert(reinterpret_cast<uintptr_t>(vt)).second)
            ctx.Fail("vtable for %s is null or collided with another class", e.name);
    }

    // 2. For every one of the 62 classes built via BuildForOpcode, exercise all 4 virtual slots polymorphically
    //    (slot 3 GetVersion, slot 0 Write, slot 1 Read, slot 2 Convert) through both the game's vtable and ours.
    simfix::PoolFixture pool(ctx);
    auto origBuild = ctx.Original<XPrimParam *(__stdcall *)(uint32_t)>(0x46a860);
    struct Stream {
        const void *vt;
    } stream{gStreamVT};

    using SlotWriteFn = uint8_t(__thiscall *)(void *, void *);
    using SlotReadFn = uint8_t(__thiscall *)(void *, void *, int32_t);
    using SlotConvertFn = void(__thiscall *)(void *);
    using SlotGetVersionFn = uint8_t(__thiscall *)(void *);

    for (uint32_t idx = 0; idx < 62; ++idx) {
        const ParamSpec &spec = kAllBuiltParams[idx];
        pool.Randomize(0x5000u + idx, 10 + static_cast<int>(idx % 17), false, 0);
        simfix::Snapshot start = simfix::Take();

        XPrimParam *origObj = origBuild(spec.opcode);
        uint8_t origBuilt[0x18];
        std::memcpy(origBuilt, origObj, sizeof(origBuilt));
        simfix::Restore(start);

        XPrimParam *ourObj = XPrimParam::BuildForOpcode(spec.opcode);
        uint8_t ourBuilt[0x18];
        std::memcpy(ourBuilt, ourObj, sizeof(ourBuilt));

        ++ctx.cases;
        if (!vtpair::IsTableOf(vtpair::WordAt(origBuilt), vtpair::Side::Original, spec.vtRva))
            ctx.Fail("%s: original built unexpected vtable %08x (expected 0x%x)", spec.name, vtpair::WordAt(origBuilt), spec.vtRva);
        if (!vtpair::IsTableOf(vtpair::WordAt(ourBuilt), vtpair::Side::Ours, spec.vtRva))
            ctx.Fail("%s: ours built unexpected vtable %08x (expected pair for 0x%x)", spec.name, vtpair::WordAt(ourBuilt), spec.vtRva);
        if (!vtpair::SameBytes(origBuilt, ourBuilt, sizeof(origBuilt)))
            ctx.Fail("%s: BuildForOpcode bytes differ", spec.name);
        if (ourBuilt[0x14] != spec.presetVersion)
            ctx.Fail("%s: preset mVersion=%u, expected %u", spec.name, ourBuilt[0x14], spec.presetVersion);

        // Two aligned 0x18-byte copies holding the game's vtable vs ours.
        alignas(8) uint8_t bufA[0x18], bufB[0x18];
        std::memcpy(bufA, origBuilt, sizeof(bufA));
        std::memcpy(bufB, ourBuilt, sizeof(bufB));
        void *const *origVt = nullptr;
        std::memcpy(&origVt, bufA, sizeof(origVt));

        // Slot 3: GetVersion()
        uint8_t verA = reinterpret_cast<SlotGetVersionFn>(origVt[3])(bufA);
        uint8_t verB = reinterpret_cast<XPrimParam *>(bufB)->GetVersion();
        ++ctx.cases;
        if (verA != verB || verB != spec.getVersion)
            ctx.Fail("%s: GetVersion orig=%u ours=%u expected=%u", spec.name, verA, verB, spec.getVersion);

        // Slot 0: Write(stream) — dispatches slot 3 GetVersion() polymorphically on each side.
        // Run both sides at the same buffer address because Write puts (this & ~0xff) | version.
        SetStreamVT(false);
        std::mt19937 rng(0x9000u + idx);
        alignas(8) uint8_t writeBuf[0x18];
        for (int k = 4; k < 0x18; ++k) writeBuf[k] = static_cast<uint8_t>(rng());
        gError = idx % 3 == 0 ? 0 : static_cast<uint8_t>(idx + 1);

        std::memcpy(writeBuf, origBuilt, 4);
        gTrace.clear();
        uint8_t wrA = reinterpret_cast<SlotWriteFn>(origVt[0])(writeBuf, &stream);
        std::vector<uint32_t> wtA = gTrace;

        std::memcpy(writeBuf, ourBuilt, 4);
        gTrace.clear();
        uint8_t wrB = static_cast<uint8_t>(reinterpret_cast<XPrimParam *>(writeBuf)->Write(reinterpret_cast<ifaces::cIGZOStream *>(&stream)));
        std::vector<uint32_t> wtB = gTrace;

        ++ctx.cases;
        if (wrA != wrB || wtA != wtB)
            ctx.Fail("%s: polymorphic Write differs (ret %u vs %u, trace %zu vs %zu)", spec.name, wrA, wrB, wtA.size(), wtB.size());

        // Slot 1: Read(stream, version) — exercises plain Read, custom Read overrides, and ReadThenConvert -> Convert.
        SetStreamVT(true);
        for (int32_t fileVer : {static_cast<int32_t>(0xffff8005), static_cast<int32_t>(0xffff8002)}) {
            alignas(8) uint8_t rA[0x18], rB[0x18];
            for (int k = 4; k < 0x18; ++k) rA[k] = rB[k] = static_cast<uint8_t>(rng());
            std::memcpy(rA, origBuilt, 4);
            std::memcpy(rB, ourBuilt, 4);
            gError = idx % 4 == 0 ? 1 : 0;

            const uint32_t seed = (idx + 1) * 2654435761u + static_cast<uint32_t>(fileVer);
            gTrace.clear();
            gRand = seed;
            gObjBase = rA;
            uint8_t rrA = reinterpret_cast<SlotReadFn>(origVt[1])(rA, &stream, fileVer);
            std::vector<uint32_t> rtA = gTrace;

            gTrace.clear();
            gRand = seed;
            gObjBase = rB;
            uint8_t rrB = static_cast<uint8_t>(reinterpret_cast<XPrimParam *>(rB)->Read(reinterpret_cast<ifaces::cIGZIStream *>(&stream), fileVer));
            std::vector<uint32_t> rtB = gTrace;

            ++ctx.cases;
            if (rrA != rrB || rtA != rtB || !vtpair::SameBytes(rA, rB, sizeof(rA)))
                ctx.Fail("%s: polymorphic Read(0x%x) differs", spec.name, static_cast<uint32_t>(fileVer));
        }

        // Slot 2: Convert() — exercises base no-op on 51 classes and overrides on 11 classes across versions & switch arms.
        const int convertRounds = (spec.getVersion > 0) ? 20 : 1;
        for (int round = 0; round < convertRounds; ++round) {
            alignas(8) uint8_t cA[0x18], cB[0x18];
            for (int k = 4; k < 0x18; ++k) cA[k] = cB[k] = static_cast<uint8_t>(rng());
            cA[5] = cB[5] = static_cast<uint8_t>(round % 7);
            cA[6] = cB[6] = static_cast<uint8_t>(round);
            cA[0x14] = cB[0x14] = static_cast<uint8_t>(round < 14 ? 0 : (round - 13));
            std::memcpy(cA, origBuilt, 4);
            std::memcpy(cB, ourBuilt, 4);
            reinterpret_cast<SlotConvertFn>(origVt[2])(cA);
            reinterpret_cast<XPrimParam *>(cB)->Convert();
            ++ctx.cases;
            if (!vtpair::SameBytes(cA, cB, sizeof(cA)))
                ctx.Fail("%s: polymorphic Convert() round %d differs", spec.name, round);
        }
    }
}

// ===== trap-vtable verification of all 17 hook adapters ======================================================

DIFF_TEST(XPrimParam_Adapters, 0xc0b0b7)
{
    struct Stream {
        const void *vt;
    } stream{gStreamVT};

    // 1. Write adapter: slot 0 trapped, slot 3 allowed (Write calls GetVersion() virtually).
    InitTrapVT(true);
    SetStreamVT(false);
    {
        auto orig = ctx.Original<uint8_t(__thiscall *)(void *, void *)>(0xc0b0b7);
        Obj o;
        FillObj(o, 42);
        uint32_t vt = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(gTrapVT));
        std::memcpy(o.b, &vt, 4);
        gVersionResult = 3;
        gError = 0;
        gTrapHits = 0;
        gTrace.clear();
        uint8_t ra = orig(o.b, &stream);
        std::vector<uint32_t> ta = gTrace;
        gTrace.clear();
        uint8_t rb = static_cast<uint8_t>(XPrimParamAdapters::Write(P(o), nullptr, reinterpret_cast<ifaces::cIGZOStream *>(&stream)));
        ++ctx.cases;
        if (gTrapHits != 0 || ra != rb || ta != gTrace)
            ctx.Fail("Adapter Write trapped (%d) or differed", gTrapHits);
    }

    // 2. All 5 hooked Read adapters: all 4 slots trapped so any virtual dispatch increments gTrapHits.
    InitTrapVT(false);
    SetStreamVT(true);
    auto checkReadAdapter = [&](const char *name, uint32_t rva, auto fn) {
        auto orig = ctx.Original<ReadFn>(rva);
        Obj a, b;
        FillObj(a, rva);
        uint32_t vt = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(gTrapVT));
        std::memcpy(a.b, &vt, 4);
        b = a;
        gError = 0;
        gTrapHits = 0;
        gTrace.clear();
        gRand = 0x12345u;
        gObjBase = a.b;
        uint8_t ra = orig(a.b, &stream, static_cast<int32_t>(0xffff8005));
        std::vector<uint32_t> ta = gTrace;
        gTrace.clear();
        gRand = 0x12345u;
        gObjBase = b.b;
        uint8_t rb = static_cast<uint8_t>(fn(P(b), reinterpret_cast<ifaces::cIGZIStream *>(&stream), static_cast<int32_t>(0xffff8005)));
        ++ctx.cases;
        if (gTrapHits != 0 || ra != rb || ta != gTrace || std::memcmp(&a, &b, sizeof(a)) != 0)
            ctx.Fail("Adapter %s trapped (%d) or differed", name, gTrapHits);
    };
    checkReadAdapter("Read", 0xc0ac22, [](XPrimParam *p, ifaces::cIGZIStream *s, int32_t v) { return XPrimParamAdapters::Read(p, nullptr, s, v); });
    checkReadAdapter("ReadRunPrivateTree", 0xc0abf3, [](XPrimParam *p, ifaces::cIGZIStream *s, int32_t v) {
        return XPrimParamAdapters::ReadRunPrivateTree(static_cast<simantics::params::RunPrivateTreeParam *>(p), nullptr, s, v);
    });
    checkReadAdapter("ReadBudget", 0xc0ab29, [](XPrimParam *p, ifaces::cIGZIStream *s, int32_t v) {
        return XPrimParamAdapters::ReadBudget(static_cast<simantics::params::BudgetParam *>(p), nullptr, s, v);
    });
    checkReadAdapter("ReadMakeActionString", 0xc0ab83, [](XPrimParam *p, ifaces::cIGZIStream *s, int32_t v) {
        return XPrimParamAdapters::ReadMakeActionString(static_cast<simantics::params::MakeActionStringParam *>(p), nullptr, s, v);
    });
    checkReadAdapter("ReadDialog", 0xc0ab4c, [](XPrimParam *p, ifaces::cIGZIStream *s, int32_t v) {
        return XPrimParamAdapters::ReadDialog(static_cast<simantics::params::DialogParam *>(p), nullptr, s, v);
    });

    // 3. All 11 hooked Convert adapters: all 4 slots trapped so any virtual dispatch increments gTrapHits.
    auto checkConvertAdapter = [&](const char *name, uint32_t rva, auto fn) {
        auto orig = ctx.Original<void(__thiscall *)(void *)>(rva);
        Obj a, b;
        FillObj(a, rva);
        uint32_t vt = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(gTrapVT));
        std::memcpy(a.b, &vt, 4);
        a.b[0x14] = 0; // ensure conversion path executes
        b = a;
        gTrapHits = 0;
        orig(a.b);
        fn(P(b));
        ++ctx.cases;
        if (gTrapHits != 0 || std::memcmp(&a, &b, sizeof(a)) != 0)
            ctx.Fail("Adapter %s trapped (%d) or differed", name, gTrapHits);
    };
    checkConvertAdapter("ConvertSetToNext", 0xc0afd2, [](XPrimParam *p) { XPrimParamAdapters::ConvertSetToNext(static_cast<simantics::params::SetToNextParam *>(p), nullptr); });
    checkConvertAdapter("ConvertTurnTowards", 0xc0b072, [](XPrimParam *p) { XPrimParamAdapters::ConvertTurnTowards(static_cast<simantics::params::TurnTowardsParam *>(p), nullptr); });
    checkConvertAdapter("ConvertNewRelationship", 0xc0ae6e, [](XPrimParam *p) { XPrimParamAdapters::ConvertNewRelationship(static_cast<simantics::params::NewRelationshipParam *>(p), nullptr); });
    checkConvertAdapter("ConvertFindGoodLocation", 0xc0ad18, [](XPrimParam *p) { XPrimParamAdapters::ConvertFindGoodLocation(static_cast<simantics::params::FindGoodLocationParam *>(p), nullptr); });
    checkConvertAdapter("ConvertGotoRoutingSlot", 0xc0ad32, [](XPrimParam *p) { XPrimParamAdapters::ConvertGotoRoutingSlot(static_cast<simantics::params::GotoRoutingSlotParam *>(p), nullptr); });
    checkConvertAdapter("ConvertSnap", 0xc0b02b, [](XPrimParam *p) { XPrimParamAdapters::ConvertSnap(static_cast<simantics::params::SnapParam *>(p), nullptr); });
    checkConvertAdapter("ConvertAnimateOverlay", 0xc0accb, [](XPrimParam *p) { XPrimParamAdapters::ConvertAnimateOverlay(static_cast<simantics::params::AnimateOverlayParam *>(p), nullptr); });
    checkConvertAdapter("ConvertMaterialChange", 0xc0ae3f, [](XPrimParam *p) { XPrimParamAdapters::ConvertMaterialChange(static_cast<simantics::params::MaterialChangeParam *>(p), nullptr); });
    checkConvertAdapter("ConvertLookAt", 0xc0ad87, [](XPrimParam *p) { XPrimParamAdapters::ConvertLookAt(static_cast<simantics::params::LookAtParam *>(p), nullptr); });
    checkConvertAdapter("ConvertManageInventory", 0xc0addb, [](XPrimParam *p) { XPrimParamAdapters::ConvertManageInventory(static_cast<simantics::params::ManageInventoryParam *>(p), nullptr); });
    checkConvertAdapter("ConvertSnapInto", 0xc0afe6, [](XPrimParam *p) { XPrimParamAdapters::ConvertSnapInto(static_cast<simantics::params::SnapIntoParam *>(p), nullptr); });
}
