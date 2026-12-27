// Differential tests for cTSPerson slice 8 (lane 261221q, src/ts/cTSPersonSlice8.cpp + src/simantics/cEdithObjectModule.cpp):
//   - 0x51e7e0 cTSPerson::SetFacing (primary slot 170)
//   - 0x520a90 cTSPerson::SetPosition (primary slot 171)
//   - 0x513170 cTSPerson::DecayNeedStep (primary slot 259)
//   - 0x51bfb0 cTSPersonITS::PassesMarker0xCBCheck (cITSPerson slot 53)
//   - 0x54b020 cTSPerson::HasMarker0xCB
//   - 0x51a7d0 cTSPersonITS::GetNextLinkedConstant (cITSPerson slot 62)
//   - 0x518e60 cTSPersonITS::GetAdjustedNextLinkedConstant1003 (cITSPerson slot 63)
//   - 0x5195a0 cTSPersonITS::GetLinkedFemaleTextOffset (cITSPerson slot 67)
//   - 0x519a40 cTSPersonITS::GetLinkedObjectInfo (cITSPerson slot 68)
//   - 0x519aa0 cTSPersonITS::GetLinkedText1 (cITSPerson slot 69)
//   - 0x5198e0 cTSPersonITS::GetLinkedText2 (cITSPerson slot 70)
//   - 0x51a980 cTSPersonITS::GetObjectBonus (cITSPerson slot 79)
//   - 0x519c70 cTSPersonITS::CopyMoodEntries (cITSPerson slot 143)
//   - 0x4281a0 cEdithObjectModule::FindObjectWithGuid (slot 42)
//
// Narrowing (docs/verification.md):
//   - 0x51e7e0 / 0x520a90: cTSObject::SetFacing (0x543600) and cTSObject::SetPosition (0x5457f0) are stood in on both
//     sides so the forwarding overrides are verified in isolation.
//   - 0x513170: cTSObject::DecayNeedStep (0x52ec10) and cTSPerson::UpdateMoodFromInventory (0x523970) are stood in on
//     both sides; GetGameStateController() and GetNeighborhoodInfo() are non-null (unchecked in original).
//   - 0x54b020 / 0x51bfb0: target and GetAttributeTable() are non-null (unchecked in original).
//   - 0x51a7d0 / 0x518e60 / 0x5195a0 / 0x519a40: mContext, GetObjectTable() (where unchecked), GetTreeOwner(), and
//     GetNeighborhood() are non-null when reached (unchecked in original); 16-bit constant getters compare ax only
//     (0x51a8a4 / 0x519185 / 0x519685 write only ax on the found path after Release()).
//   - 0x519aa0 / 0x5198e0: cTSString::Construct (0x1d0e90) is stood in on both sides; the original's magic-static
//     cRZString cells (0x10149a8 / 0x10149c8) and guards (0x10dacb4 / 0x10dacb8) are pre-initialised and restored via
//     RAII; CRT allocations are routed through GameNew so both short SSO and long heap strings are verified.
//   - 0x51a980: when stackObject != null, GetObjectKeyConst() and GetAttributeTable() are non-null (unchecked in original).
//   - 0x519c70: UpdateMoodFromInventory (0x523970) is stood in on both sides; out != null (unchecked in original).
//   - 0x4281a0: TSGlobals(), GetObjectDefTable(), and GetObjectsOfDefinition() are non-null when reached (unchecked).
#include "code_patch.h"
#include "difftest.h"
#include "ts_person_ours.h"
#include "shape.h"
#include "ts_services_fixture.h"
#include "vt_pairs.h"

#include "app/AppInit.h"
#include "rz/cRZString.h"
#include "simantics/cEdithObjectModule.h"
#include "simantics/cTSBehaviorConstants.h"
#include "ts/cTSAutonomyConstantsClient.h"
#include "ts/cTSInventory.h"
#include "ts/cTSInventoryToken.h"
#include "ts/cTSPerson.h"
#include "ts/cTSString.h"
#include "world/WorldTileMath.h"

#include <bit>
#include <climits>
#include <cstdint>
#include <cstring>
#include <new>
#include <random>
#include <string>
#include <vector>

namespace {

uint32_t Pick(std::mt19937 &rng, uint32_t n) { return (rng() >> 8) % n; }
bool Chance(std::mt19937 &rng, uint32_t oneIn) { return Pick(rng, oneIn) == 0; }
template <typename T, size_t N> T PickOf(std::mt19937 &rng, const T (&values)[N])
{
    return values[Pick(rng, static_cast<uint32_t>(N))];
}

void *__cdecl GameNew(size_t size) { return ::operator new(size); }

template <typename T> struct ImageValueScope {
    T *addr;
    T saved;
    explicit ImageValueScope(uint32_t rva, T value) : addr(GameAddress<T>(rva)), saved(*addr) { *addr = value; }
    explicit ImageValueScope(uint32_t rva) : addr(GameAddress<T>(rva)), saved(*addr) {}
    ~ImageValueScope() { *addr = saved; }
    ImageValueScope(const ImageValueScope &) = delete;
    ImageValueScope &operator=(const ImageValueScope &) = delete;
};

struct Box {
    void **vt;
    uint32_t tag;
};

// ============================================================================
// 1 & 2. cTSPerson::SetFacing (0x51e7e0) & cTSPerson::SetPosition (0x520a90)
// ============================================================================

struct ForwardTrace {
    std::vector<uint32_t> words;
    const void *expectedThis = nullptr;
};
ForwardTrace *gFwd = nullptr;

void __fastcall StandBaseSetFacing(cTSObject *self, void *, int32_t *facing, uint32_t flag)
{
    difftest::NotCounted nc;
    gFwd->words.push_back(0x170u);
    gFwd->words.push_back(self == gFwd->expectedThis ? 1u : 0u);
    gFwd->words.push_back(static_cast<uint32_t>(reinterpret_cast<uintptr_t>(facing)));
    gFwd->words.push_back(facing ? static_cast<uint32_t>(*facing) : 0u);
    gFwd->words.push_back(flag);
}

void __fastcall StandBaseSetPosition(cTSObject *self, void *, nTSWorld::WorldPoint *position, float height, uint32_t flags)
{
    difftest::NotCounted nc;
    gFwd->words.push_back(0x171u);
    gFwd->words.push_back(self == gFwd->expectedThis ? 1u : 0u);
    gFwd->words.push_back(static_cast<uint32_t>(reinterpret_cast<uintptr_t>(position)));
    gFwd->words.push_back(std::bit_cast<uint32_t>(height));
    gFwd->words.push_back(flags);
}

DIFF_TEST(TSPerson8_SetFacing, 0x51e7e0)
{
    void *const *const objVt = vtpair::OurTable(cTSObject::kVTablePrimary);
    shape::StandIn stand{0x543600, shape::VirtualMemberCode(&cTSObject::SetFacing, objVt), &StandBaseSetFacing};
    const auto orig = ctx.Original<void(__thiscall *)(void *, int32_t *, uint32_t)>(0x51e7e0);

    alignas(16) uint8_t bufA[sizeof(cTSPerson)]{};
    alignas(16) uint8_t bufB[sizeof(cTSPerson)]{};
    auto *const personB = reinterpret_cast<OurPerson *>(bufB);

    for (uint32_t seed = 0; seed < 200; ++seed) {
        std::mt19937 rng(seed ^ 0x51e7e0u);
        int32_t facing = static_cast<int32_t>(rng());
        const uint32_t flag = rng();
        int32_t *const facingPtr = Chance(rng, 8) ? nullptr : &facing;

        ForwardTrace tA, tB;
        tA.expectedThis = bufA;
        gFwd = &tA;
        orig(bufA, facingPtr, flag);

        tB.expectedThis = personB;
        gFwd = &tB;
        personB->cTSPerson::SetFacing(facingPtr, flag);
        gFwd = nullptr;

        ++ctx.cases;
        if (tA.words != tB.words) ctx.Fail("SetFacing seed %u: trace mismatch", seed);
    }
}

DIFF_TEST(TSPerson8_SetPosition, 0x520a90)
{
    void *const *const objVt = vtpair::OurTable(cTSObject::kVTablePrimary);
    shape::StandIn stand{0x5457f0, shape::VirtualMemberCode(&cTSObject::SetPosition, objVt), &StandBaseSetPosition};
    const auto orig = ctx.Original<void(__thiscall *)(void *, nTSWorld::WorldPoint *, float, uint32_t)>(0x520a90);

    alignas(16) uint8_t bufA[sizeof(cTSPerson)]{};
    alignas(16) uint8_t bufB[sizeof(cTSPerson)]{};
    auto *const personB = reinterpret_cast<OurPerson *>(bufB);

    static constexpr float kHeights[] = {0.0f, -0.0f, 1.0f, -3.5f, 12.25f, 1e-30f, 1e20f};
    for (uint32_t seed = 0; seed < 200; ++seed) {
        std::mt19937 rng(seed ^ 0x520a90u);
        nTSWorld::WorldPoint pt{};
        pt.x = static_cast<float>(Pick(rng, 100));
        pt.y = static_cast<float>(Pick(rng, 100));
        pt.level = static_cast<int32_t>(Pick(rng, 5));
        nTSWorld::WorldPoint *const ptPtr = Chance(rng, 8) ? nullptr : &pt;
        const float height = Chance(rng, 2) ? PickOf(rng, kHeights) : static_cast<float>(static_cast<int32_t>(rng())) * 0.01f;
        const uint32_t flags = rng();

        ForwardTrace tA, tB;
        tA.expectedThis = bufA;
        gFwd = &tA;
        orig(bufA, ptPtr, height, flags);

        tB.expectedThis = personB;
        gFwd = &tB;
        personB->cTSPerson::SetPosition(ptPtr, height, flags);
        gFwd = nullptr;

        ++ctx.cases;
        if (tA.words != tB.words) ctx.Fail("SetPosition seed %u: trace mismatch", seed);
    }
}

// ============================================================================
// 3. cTSPerson::DecayNeedStep (0x513170)
// ============================================================================

struct DecayWorld {
    alignas(16) uint8_t personBuf[sizeof(cTSPerson)]{};
    void *itsVt[16]{};
    void *gscVt[8]{};
    void *nbrInfoVt[34]{};
    Box gsc{gscVt, 0};
    Box nbrInfo{nbrInfoVt, 0};
    uint32_t isKind567Ret = 0;
    uint32_t personDataC8 = 0;
    std::vector<uint32_t> trace;

    OurPerson *Person() { return reinterpret_cast<OurPerson *>(personBuf); }
};
DecayWorld *gDecay = nullptr;

void *__fastcall DecayGetNbrInfo(void *, void *)
{
    difftest::NotCounted nc;
    gDecay->trace.push_back(0x1006u);
    return &gDecay->nbrInfo;
}
uint32_t __fastcall DecayIsKind567(void *, void *)
{
    difftest::NotCounted nc;
    gDecay->trace.push_back(0x201fu);
    return gDecay->isKind567Ret;
}
uint32_t __fastcall DecayGetPersonData(void *self, void *, uint32_t field, uint32_t flag)
{
    difftest::NotCounted nc;
    gDecay->trace.push_back(0x300au);
    gDecay->trace.push_back(self == &gDecay->Person()->mITS ? 1u : 0u);
    gDecay->trace.push_back(field);
    gDecay->trace.push_back(flag);
    return gDecay->personDataC8;
}
void __fastcall DecaySetPersonData(void *self, void *, uint32_t field, uint32_t value, uint32_t flag)
{
    difftest::NotCounted nc;
    gDecay->trace.push_back(0x300bu);
    gDecay->trace.push_back(self == &gDecay->Person()->mITS ? 1u : 0u);
    gDecay->trace.push_back(field);
    gDecay->trace.push_back(value);
    gDecay->trace.push_back(flag);
}
void __fastcall DecayStandBase(cTSObject *self, void *)
{
    difftest::NotCounted nc;
    gDecay->trace.push_back(0x4103u);
    gDecay->trace.push_back(self == gDecay->Person() ? 1u : 0u);
}
void __fastcall DecayStandUpdateMood(cTSPerson *self, void *, bool tickTokens, bool sendMessage)
{
    difftest::NotCounted nc;
    gDecay->trace.push_back(0x5000u);
    gDecay->trace.push_back(self == gDecay->Person() ? 1u : 0u);
    gDecay->trace.push_back(tickTokens ? 1u : 0u);
    gDecay->trace.push_back(sendMessage ? 1u : 0u);
}

DIFF_TEST(TSPerson8_DecayNeedStep, 0x513170)
{
    void *const *const objVt = vtpair::OurTable(cTSObject::kVTablePrimary);
    shape::StandIn standBase{0x52ec10, shape::VirtualMemberCode(&cTSObject::DecayNeedStep, objVt), &DecayStandBase};
    shape::StandIn standMood{0x523970, &cTSPerson::UpdateMoodFromInventory, &DecayStandUpdateMood};
    const auto orig = ctx.Original<void(__thiscall *)(void *)>(0x513170);

    static constexpr int16_t kEdges[] = {-32768, -100, -11, -10, -9, -1, 0, 1, 10, 32767};
    ImageValueScope<void *> gscScope(0x10cc2a8);

    for (uint32_t seed = 0; seed < 400; ++seed) {
        std::mt19937 rng(seed ^ 0x513170u);
        const bool kind567 = seed < 40 ? ((seed & 1u) != 0) : !Chance(rng, 3);
        const int16_t rawVal = seed < 40 ? kEdges[(seed >> 1) % std::size(kEdges)]
                                         : (Chance(rng, 2) ? PickOf(rng, kEdges) : static_cast<int16_t>(rng()));
        const uint32_t kindRet = (rng() & 0xffffff00u) | (kind567 ? (1u + Pick(rng, 255)) : 0u);
        const uint32_t dataRet = (rng() & 0xffff0000u) | static_cast<uint16_t>(rawVal);

        auto runSide = [&](DecayWorld &w, bool ours) {
            w.gscVt[6] = reinterpret_cast<void *>(&DecayGetNbrInfo);
            w.nbrInfoVt[31] = reinterpret_cast<void *>(&DecayIsKind567);
            w.itsVt[10] = reinterpret_cast<void *>(&DecayGetPersonData);
            w.itsVt[11] = reinterpret_cast<void *>(&DecaySetPersonData);
            void *const itsVtPtr = w.itsVt;
            std::memcpy(&w.Person()->mITS, &itsVtPtr, sizeof(itsVtPtr));
            w.isKind567Ret = kindRet;
            w.personDataC8 = dataRet;
            w.trace.reserve(32);

            *GameAddress<void *>(0x10cc2a8) = &w.gsc;
            gDecay = &w;
            if (ours) w.Person()->cTSPerson::DecayNeedStep();
            else orig(w.Person());
            gDecay = nullptr;
        };

        DecayWorld wA, wB;
        runSide(wA, false);
        runSide(wB, true);
        ++ctx.cases;
        if (wA.trace != wB.trace)
            ctx.Fail("DecayNeedStep seed %u (kind567=%d val=%d): trace mismatch (%zu vs %zu)", seed, kind567 ? 1 : 0,
                     rawVal, wA.trace.size(), wB.trace.size());
    }
}

// ============================================================================
// 4 & 5. cTSPerson::HasMarker0xCB (0x54b020) & PassesMarker0xCBCheck (0x51bfb0)
// ============================================================================

struct MarkerWorld {
    void *personVt[16]{};
    void *objVt[72]{};
    void *attrVt[8]{};
    Box person{personVt, 0};
    Box obj0{objVt, 0};
    Box obj1{objVt, 1};
    Box attr0{attrVt, 0};
    Box attr1{attrVt, 1};
    uint32_t flagVals[2]{};
    uint32_t personObjCalls = 0;
    std::vector<uint32_t> trace;
};
MarkerWorld *gMarker = nullptr;

void *__fastcall MarkerGetPersonObj(void *, void *)
{
    difftest::NotCounted nc;
    const uint32_t call = gMarker->personObjCalls++;
    gMarker->trace.push_back(0x1007u);
    gMarker->trace.push_back(call);
    return call == 0 ? &gMarker->obj0 : &gMarker->obj1;
}
void *__fastcall MarkerGetAttrTable(void *self, void *)
{
    difftest::NotCounted nc;
    const uint32_t tag = static_cast<Box *>(self)->tag;
    gMarker->trace.push_back(0x2040u);
    gMarker->trace.push_back(tag);
    return tag == 0 ? &gMarker->attr0 : &gMarker->attr1;
}
uint32_t __fastcall MarkerGetFlags(void *self, void *, uint32_t index)
{
    difftest::NotCounted nc;
    const uint32_t tag = static_cast<Box *>(self)->tag;
    gMarker->trace.push_back(0x3003u);
    gMarker->trace.push_back(tag);
    gMarker->trace.push_back(index);
    return gMarker->flagVals[tag];
}

DIFF_TEST(TSPerson8_HasMarker0xCB, 0x54b020)
{
    const auto orig = ctx.Original<bool(__cdecl *)(void *)>(0x54b020);
    static constexpr uint32_t kVals[] = {0xd07b9ce9u, 0xd07b9ce8u, 0xd07b9ceau, 0u, 0xffffffffu, 0x2f846317u};

    for (uint32_t seed = 0; seed < 200; ++seed) {
        std::mt19937 rng(seed ^ 0x54b020u);
        const uint32_t val = seed < std::size(kVals) ? kVals[seed] : (Chance(rng, 3) ? 0xd07b9ce9u : rng());

        auto runSide = [&](MarkerWorld &w, bool ours) {
            w.objVt[64] = reinterpret_cast<void *>(&MarkerGetAttrTable);
            w.attrVt[3] = reinterpret_cast<void *>(&MarkerGetFlags);
            w.flagVals[0] = val;
            w.trace.reserve(16);
            gMarker = &w;
            const bool r = ours ? cTSPerson::HasMarker0xCB(reinterpret_cast<ifaces::cTSObject *>(&w.obj0))
                                : orig(&w.obj0);
            gMarker = nullptr;
            return r;
        };

        MarkerWorld wA, wB;
        const bool rA = runSide(wA, false);
        const bool rB = runSide(wB, true);
        ++ctx.cases;
        if (rA != rB || wA.trace != wB.trace)
            ctx.Fail("HasMarker0xCB seed %u (val=0x%x): ret %d/%d", seed, val, rA ? 1 : 0, rB ? 1 : 0);
    }
}

DIFF_TEST(TSPerson8_PassesMarker0xCBCheck, 0x51bfb0)
{
    const auto orig = ctx.Original<uint8_t(__thiscall *)(void *)>(0x51bfb0);
    ImageValueScope<uint32_t> optScope(appinit::kOptionMaskRva);

    for (uint32_t seed = 0; seed < 300; ++seed) {
        std::mt19937 rng(seed ^ 0x51bfb0u);
        const bool firstMatch = seed < 16 ? ((seed & 1u) != 0) : Chance(rng, 2);
        const bool secondMatch = seed < 16 ? ((seed & 2u) != 0) : !Chance(rng, 4);
        const bool optBit3 = seed < 16 ? ((seed & 4u) != 0) : Chance(rng, 2);
        const uint32_t optMask = (rng() & ~8u) | (optBit3 ? 8u : 0u);
        const uint32_t v0 = firstMatch ? 0xd07b9ce9u : (rng() & ~1u);
        const uint32_t v1 = secondMatch ? 0xd07b9ce9u : (rng() & ~1u);

        auto runSide = [&](MarkerWorld &w, bool ours) {
            w.personVt[7] = reinterpret_cast<void *>(&MarkerGetPersonObj);
            w.objVt[64] = reinterpret_cast<void *>(&MarkerGetAttrTable);
            w.attrVt[3] = reinterpret_cast<void *>(&MarkerGetFlags);
            w.flagVals[0] = v0;
            w.flagVals[1] = v1;
            w.trace.reserve(32);
            *GameAddress<uint32_t>(appinit::kOptionMaskRva) = optMask;
            gMarker = &w;
            const uint8_t r = ours ? (reinterpret_cast<OurFace *>(&w.person)->PassesMarker0xCBCheck() ? 1u : 0u)
                                   : orig(&w.person);
            gMarker = nullptr;
            return r;
        };

        MarkerWorld wA, wB;
        const uint8_t rA = runSide(wA, false);
        const uint8_t rB = runSide(wB, true);
        ++ctx.cases;
        if (rA != rB || wA.trace != wB.trace)
            ctx.Fail("PassesMarker0xCBCheck seed %u (m0=%d m1=%d opt3=%d): ret %u/%u", seed, firstMatch ? 1 : 0,
                     secondMatch ? 1 : 0, optBit3 ? 1 : 0, rA, rB);
    }
}

// ============================================================================
// 6, 7, 8, 9. Linked-object constant & info slots (0x51a7d0, 0x518e60, 0x5195a0, 0x519a40)
// ============================================================================

struct FakeBcon {
    void **vt;
    int32_t refs = 0;
};

struct LinkedWorld {
    alignas(16) uint8_t personBuf[sizeof(cTSPerson)]{};
    void *itsVt[72]{};
    void *ctxVt[32]{};
    void *objTableVt[48]{};
    void *linkedObjVt[96]{};
    void *behaviorVt[36]{};
    void *bconVt[16]{};
    void *nbrVt[44]{};
    void *invVt[34]{};
    void *tokVt[32]{};

    Box context{ctxVt, 0};
    Box objTable{objTableVt, 0};
    Box linkedObj{linkedObjVt, 0};
    Box behavior{behaviorVt, 0};
    FakeBcon bcon{bconVt, 0};
    Box nbr{nbrVt, 0};
    Box objInfo{nullptr, 0};
    Box invBox{invVt, 0};

    // Real token & property storage so FindToken / TokensBegin / TokensEnd / PropertiesBegin / PropertiesEnd match ABI.
    struct FakeTok {
        void **vt;
        uint32_t guid = 0;
        InventoryPropertyList props;
    };
    static constexpr uint32_t kMaxTokens = 10;
    FakeTok toks[kMaxTokens];
    std::vector<void *> invTokens; // layout-identical to InventoryTokenList (4-byte elements)
    int32_t invRefs = 1;

    uint32_t data59 = 0;
    uint32_t data5A = 0;
    uint32_t data39 = 0;
    uint32_t simRow = 0;
    bool hasContext = true;
    bool hasObjTable = true;
    bool hasLinkedObj = true;
    bool hasObjInfo = true;
    bool hasBcon = true;
    uint32_t getConstantsRet = 1;
    uint32_t constantVal = 0;
    bool hasInventory = true;
    std::vector<uint32_t> trace;

    OurPerson *Person() { return reinterpret_cast<OurPerson *>(personBuf); }
    OurFace *Face() { return &Ours(Person()->mITS); }
};
LinkedWorld *gLW = nullptr;

uint32_t __fastcall LwGetPersonData(void *, void *, uint32_t field, uint32_t flag)
{
    difftest::NotCounted nc;
    gLW->trace.push_back(0x100au);
    gLW->trace.push_back(field);
    gLW->trace.push_back(flag);
    if (field == 0x59) return gLW->data59;
    if (field == 0x5a) return gLW->data5A;
    if (field == 0x39) return gLW->data39;
    return 0;
}
uint32_t __fastcall LwGetSimRow(void *, void *)
{
    difftest::NotCounted nc;
    gLW->trace.push_back(0x1039u);
    return gLW->simRow;
}
void *__fastcall LwCtxGetNeighborhood(void *, void *)
{
    difftest::NotCounted nc;
    gLW->trace.push_back(0x2006u);
    return &gLW->nbr;
}
void *__fastcall LwCtxGetObjectTable(void *, void *)
{
    difftest::NotCounted nc;
    gLW->trace.push_back(0x201au);
    return gLW->hasObjTable ? &gLW->objTable : nullptr;
}
void *__fastcall LwTableFindObjectWithGuid(void *, void *, uint32_t guid)
{
    difftest::NotCounted nc;
    gLW->trace.push_back(0x302au);
    gLW->trace.push_back(guid);
    return gLW->hasLinkedObj ? &gLW->linkedObj : nullptr;
}
void *__fastcall LwObjGetInfo(void *, void *)
{
    difftest::NotCounted nc;
    gLW->trace.push_back(0x403du);
    return gLW->hasObjInfo ? &gLW->objInfo : nullptr;
}
void *__fastcall LwObjGetTreeOwner(void *, void *)
{
    difftest::NotCounted nc;
    gLW->trace.push_back(0x4059u);
    return &gLW->behavior;
}
uint32_t __fastcall LwBehaviorGetConstants(void *, void *, uint32_t id, uint32_t iid, void **out)
{
    difftest::NotCounted nc;
    gLW->trace.push_back(0x501du);
    gLW->trace.push_back(id);
    gLW->trace.push_back(iid);
    if (gLW->hasBcon) {
        ++gLW->bcon.refs;
        *out = &gLW->bcon;
    } else {
        *out = nullptr;
    }
    return gLW->getConstantsRet;
}
uint32_t __fastcall LwBconRelease(void *, void *)
{
    difftest::NotCounted nc;
    gLW->trace.push_back(0x6002u);
    return static_cast<uint32_t>(--gLW->bcon.refs);
}
uint32_t __fastcall LwBconGetConstant(void *, void *, int32_t index)
{
    difftest::NotCounted nc;
    gLW->trace.push_back(0x600bu);
    gLW->trace.push_back(static_cast<uint32_t>(index));
    return gLW->constantVal;
}
void *__fastcall LwNbrGetSimInventory(void *, void *, uint32_t simRow)
{
    difftest::NotCounted nc;
    gLW->trace.push_back(0x7027u);
    gLW->trace.push_back(simRow);
    return gLW->hasInventory ? &gLW->invBox : nullptr;
}
uint32_t __fastcall LwInvAddRef(void *, void *)
{
    difftest::NotCounted nc;
    gLW->trace.push_back(0x8001u);
    return static_cast<uint32_t>(++gLW->invRefs);
}
uint32_t __fastcall LwInvRelease(void *, void *)
{
    difftest::NotCounted nc;
    gLW->trace.push_back(0x8002u);
    return static_cast<uint32_t>(--gLW->invRefs);
}
void ***__fastcall LwInvFindToken(void *, void *, void ***out, uint32_t guid, int16_t start, uint16_t val,
                                  uint16_t mask, bool backwards, int16_t cat)
{
    difftest::NotCounted nc;
    gLW->trace.push_back(0x8019u);
    gLW->trace.push_back(guid);
    gLW->trace.push_back(static_cast<uint16_t>(start));
    gLW->trace.push_back(val);
    gLW->trace.push_back(mask);
    gLW->trace.push_back(backwards ? 1u : 0u);
    gLW->trace.push_back(static_cast<uint16_t>(cat));
    void **const begin = gLW->invTokens.data();
    void **const end = begin + gLW->invTokens.size();
    void **res = end;
    if (start >= 0) {
        for (size_t i = static_cast<size_t>(start); i < gLW->invTokens.size(); ++i) {
            auto *const tok = static_cast<LinkedWorld::FakeTok *>(gLW->invTokens[i]);
            if (tok->guid == guid) {
                res = begin + i;
                break;
            }
        }
    }
    *out = res;
    return out;
}
void ***__fastcall LwInvTokensBegin(void *, void *, void ***out)
{
    difftest::NotCounted nc;
    gLW->trace.push_back(0x801cu);
    *out = gLW->invTokens.data();
    return out;
}
void ***__fastcall LwInvTokensEnd(void *, void *, void ***out)
{
    difftest::NotCounted nc;
    gLW->trace.push_back(0x801du);
    *out = gLW->invTokens.data() + gLW->invTokens.size();
    return out;
}
InventoryPropertyList::iterator *__fastcall LwTokPropsBegin(void *self, void *, InventoryPropertyList::iterator *out)
{
    difftest::NotCounted nc;
    auto *const tok = static_cast<LinkedWorld::FakeTok *>(self);
    gLW->trace.push_back(0x9019u);
    *out = tok->props.begin();
    return out;
}
InventoryPropertyList::iterator *__fastcall LwTokPropsEnd(void *self, void *, InventoryPropertyList::iterator *out)
{
    difftest::NotCounted nc;
    auto *const tok = static_cast<LinkedWorld::FakeTok *>(self);
    gLW->trace.push_back(0x901au);
    *out = tok->props.end();
    return out;
}

void WireLinkedWorld(LinkedWorld &w)
{
    w.itsVt[10] = reinterpret_cast<void *>(&LwGetPersonData);
    w.itsVt[57] = reinterpret_cast<void *>(&LwGetSimRow);
    w.ctxVt[6] = reinterpret_cast<void *>(&LwCtxGetNeighborhood);
    w.ctxVt[26] = reinterpret_cast<void *>(&LwCtxGetObjectTable);
    w.objTableVt[42] = reinterpret_cast<void *>(&LwTableFindObjectWithGuid);
    w.linkedObjVt[61] = reinterpret_cast<void *>(&LwObjGetInfo);
    w.linkedObjVt[89] = reinterpret_cast<void *>(&LwObjGetTreeOwner);
    w.behaviorVt[29] = reinterpret_cast<void *>(&LwBehaviorGetConstants);
    w.bconVt[2] = reinterpret_cast<void *>(&LwBconRelease);
    w.bconVt[11] = reinterpret_cast<void *>(&LwBconGetConstant);
    w.nbrVt[39] = reinterpret_cast<void *>(&LwNbrGetSimInventory);
    w.invVt[1] = reinterpret_cast<void *>(&LwInvAddRef);
    w.invVt[2] = reinterpret_cast<void *>(&LwInvRelease);
    w.invVt[25] = reinterpret_cast<void *>(&LwInvFindToken);
    w.invVt[28] = reinterpret_cast<void *>(&LwInvTokensBegin);
    w.invVt[29] = reinterpret_cast<void *>(&LwInvTokensEnd);
    w.tokVt[25] = reinterpret_cast<void *>(&LwTokPropsBegin);
    w.tokVt[26] = reinterpret_cast<void *>(&LwTokPropsEnd);

    void *const itsVtPtr = w.itsVt;
    std::memcpy(w.Face(), &itsVtPtr, sizeof(itsVtPtr));
    void *const ctxPtr = w.hasContext ? &w.context : nullptr;
    std::memcpy(w.personBuf + 0x40, &ctxPtr, sizeof(ctxPtr));
    for (auto &t : w.toks) t.vt = w.tokVt;
    w.trace.reserve(256);
}

DIFF_TEST(TSPerson8_GetNextLinkedConstant, 0x51a7d0)
{
    const auto orig = ctx.Original<uint32_t(__thiscall *)(void *, uint32_t)>(0x51a7d0);
    static constexpr int16_t kLevels[] = {-32768, -2, -1, 0, 1, 5, 10, 32766, 32767};
    static constexpr int16_t kConsts[] = {-32768, -1, 0, 1, 42, 32767};

    for (uint32_t seed = 0; seed < 400; ++seed) {
        std::mt19937 rng(seed ^ 0x51a7d0u);
        const uint32_t guidKind = seed < 16 ? (seed & 3u) : Pick(rng, 6);
        const uint16_t hi = (guidKind == 0 || guidKind == 1) ? 0u : static_cast<uint16_t>(1 + Pick(rng, 0xfffe));
        const uint16_t lo = (guidKind == 0 || guidKind == 2) ? 0u : static_cast<uint16_t>(1 + Pick(rng, 0xfffe));
        const bool hasObj = seed < 16 ? ((seed & 4u) != 0) : !Chance(rng, 5);
        const bool hasBcon = seed < 16 ? ((seed & 8u) != 0) : !Chance(rng, 5);
        const uint32_t id = rng();
        const uint32_t d59 = (rng() & 0xffff0000u) | lo;
        const uint32_t d5a = (rng() & 0xffff0000u) | hi;
        const uint32_t d39 = (rng() & 0xffff0000u) | static_cast<uint16_t>(PickOf(rng, kLevels));
        const uint32_t cval = (rng() & 0xffff0000u) | static_cast<uint16_t>(PickOf(rng, kConsts));

        auto runSide = [&](LinkedWorld &w, bool ours) {
            w.data59 = d59;
            w.data5A = d5a;
            w.data39 = d39;
            w.hasLinkedObj = hasObj;
            w.hasBcon = hasBcon;
            w.constantVal = cval;
            WireLinkedWorld(w);
            gLW = &w;
            const uint16_t r = ours ? static_cast<uint16_t>(w.Face()->GetNextLinkedConstant(id))
                                    : static_cast<uint16_t>(orig(w.Face(), id));
            gLW = nullptr;
            return r;
        };

        LinkedWorld wA, wB;
        const uint16_t rA = runSide(wA, false);
        const uint16_t rB = runSide(wB, true);
        ++ctx.cases;
        if (rA != rB || wA.trace != wB.trace || wA.bcon.refs != 0 || wB.bcon.refs != 0)
            ctx.Fail("GetNextLinkedConstant seed %u: ret 0x%x/0x%x refs %d/%d", seed, rA, rB, wA.bcon.refs,
                     wB.bcon.refs);
    }
}

DIFF_TEST(TSPerson8_GetAdjustedNextLinkedConstant1003, 0x518e60)
{
    const auto orig = ctx.Original<uint32_t(__thiscall *)(void *)>(0x518e60);
    static constexpr int16_t kBases[] = {-32768, -5, -1, 0, 1, 2, 3, 5, 10, 32767};
    static constexpr uint32_t kGuids[] = {0x74bf3b69u, 0x53fea775u, 0x11112222u};
    static constexpr int16_t kProp1s[] = {-1, 0, 1, 2, 3, 7};

    for (uint32_t seed = 0; seed < 800; ++seed) {
        std::mt19937 rng(seed ^ 0x518e60u);
        const bool zeroGuid = seed < 16 ? (seed == 0) : Chance(rng, 10);
        const uint16_t hi = zeroGuid ? 0u : static_cast<uint16_t>(1 + Pick(rng, 5));
        const uint16_t lo = zeroGuid ? 0u : static_cast<uint16_t>(1 + Pick(rng, 5));
        const bool hasObj = seed < 16 ? (seed != 1) : !Chance(rng, 10);
        const bool hasBcon = seed < 16 ? ((seed & 2u) != 0) : !Chance(rng, 6);
        const bool hasInv = seed < 16 ? ((seed & 4u) != 0) : !Chance(rng, 6);
        const uint32_t d59 = (rng() & 0xffff0000u) | lo;
        const uint32_t d5a = (rng() & 0xffff0000u) | hi;
        const uint32_t d39 = (rng() & 0xffff0000u) | static_cast<uint16_t>(Pick(rng, 12));
        const uint32_t simRow = (rng() & 0xffff0000u) | static_cast<uint16_t>(Pick(rng, 100));
        const uint32_t cval = (rng() & 0xffff0000u) | static_cast<uint16_t>(PickOf(rng, kBases));

        const uint32_t tokCount = Pick(rng, LinkedWorld::kMaxTokens + 1);
        uint32_t tokGuids[LinkedWorld::kMaxTokens]{};
        std::vector<int16_t> tokProps[LinkedWorld::kMaxTokens];
        for (uint32_t i = 0; i < tokCount; ++i) {
            tokGuids[i] = PickOf(rng, kGuids);
            const uint32_t pCount = Pick(rng, 6);
            tokProps[i].resize(pCount);
            for (uint32_t p = 0; p < pCount; ++p) {
                if (p == 0) tokProps[i][p] = PickOf(rng, kProp1s);
                else if (p == 1) tokProps[i][p] = Chance(rng, 2) ? static_cast<int16_t>(lo) : (Chance(rng, 2) ? 0 : static_cast<int16_t>(lo + 1));
                else if (p == 2) tokProps[i][p] = Chance(rng, 2) ? static_cast<int16_t>(hi) : (Chance(rng, 2) ? 0 : static_cast<int16_t>(hi + 1));
                else tokProps[i][p] = static_cast<int16_t>(rng());
            }
        }

        auto runSide = [&](LinkedWorld &w, bool ours) {
            w.data59 = d59;
            w.data5A = d5a;
            w.data39 = d39;
            w.simRow = simRow;
            w.hasLinkedObj = hasObj;
            w.hasBcon = hasBcon;
            w.hasInventory = hasInv;
            w.constantVal = cval;
            w.invTokens.clear();
            for (uint32_t i = 0; i < tokCount; ++i) {
                w.toks[i].guid = tokGuids[i];
                w.toks[i].props = tokProps[i];
                w.invTokens.push_back(&w.toks[i]);
            }
            WireLinkedWorld(w);
            gLW = &w;
            const uint16_t r = ours ? static_cast<uint16_t>(w.Face()->GetAdjustedNextLinkedConstant1003())
                                    : static_cast<uint16_t>(orig(w.Face()));
            gLW = nullptr;
            return r;
        };

        LinkedWorld wA, wB;
        const uint16_t rA = runSide(wA, false);
        const uint16_t rB = runSide(wB, true);
        ++ctx.cases;
        if (rA != rB || wA.trace != wB.trace || wA.bcon.refs != 0 || wB.bcon.refs != 0 || wA.invRefs != 1 ||
            wB.invRefs != 1) {
            ctx.Fail("GetAdjustedNextLinkedConstant1003 seed %u (toks=%u): ret 0x%x/0x%x trace %zu/%zu refs b=%d/%d i=%d/%d",
                     seed, tokCount, rA, rB, wA.trace.size(), wB.trace.size(), wA.bcon.refs, wB.bcon.refs, wA.invRefs,
                     wB.invRefs);
        }
    }
}

DIFF_TEST(TSPerson8_GetLinkedFemaleTextOffset, 0x5195a0)
{
    const auto orig = ctx.Original<uint32_t(__thiscall *)(void *)>(0x5195a0);
    static constexpr int16_t kOffsets[] = {-32768, -10, -1, 0, 1, 10, 32767};

    for (uint32_t seed = 0; seed < 400; ++seed) {
        std::mt19937 rng(seed ^ 0x5195a0u);
        const bool zeroGuid = seed < 32 ? ((seed & 1u) == 0) : Chance(rng, 7);
        const bool hasCtx = seed < 32 ? ((seed & 2u) != 0) : !Chance(rng, 6);
        const bool hasTable = seed < 32 ? ((seed & 4u) != 0) : !Chance(rng, 6);
        const bool hasObj = seed < 32 ? ((seed & 8u) != 0) : !Chance(rng, 6);
        const bool okByte = seed < 32 ? ((seed & 16u) != 0) : !Chance(rng, 4);
        // When okByte is true, bcon must be non-null (original calls constants->GetConstant(0) unchecked).
        const bool hasBcon = okByte ? true : Chance(rng, 2);

        const uint16_t hi = zeroGuid ? 0u : static_cast<uint16_t>(1 + Pick(rng, 0xfffe));
        const uint16_t lo = zeroGuid ? 0u : static_cast<uint16_t>(1 + Pick(rng, 0xfffe));
        const uint32_t d59 = (rng() & 0xffff0000u) | lo;
        const uint32_t d5a = (rng() & 0xffff0000u) | hi;
        const uint32_t getRet = (rng() & 0xffffff00u) | (okByte ? (1u + Pick(rng, 255)) : 0u);
        const uint32_t cval = (rng() & 0xffff0000u) | static_cast<uint16_t>(PickOf(rng, kOffsets));

        auto runSide = [&](LinkedWorld &w, bool ours) {
            w.data59 = d59;
            w.data5A = d5a;
            w.hasContext = hasCtx;
            w.hasObjTable = hasTable;
            w.hasLinkedObj = hasObj;
            w.hasBcon = hasBcon;
            w.getConstantsRet = getRet;
            w.constantVal = cval;
            WireLinkedWorld(w);
            gLW = &w;
            const uint16_t r = ours ? static_cast<uint16_t>(w.Face()->GetLinkedFemaleTextOffset())
                                    : static_cast<uint16_t>(orig(w.Face()));
            gLW = nullptr;
            return r;
        };

        LinkedWorld wA, wB;
        const uint16_t rA = runSide(wA, false);
        const uint16_t rB = runSide(wB, true);
        ++ctx.cases;
        if (rA != rB || wA.trace != wB.trace || wA.bcon.refs != 0 || wB.bcon.refs != 0)
            ctx.Fail("GetLinkedFemaleTextOffset seed %u: ret 0x%x/0x%x refs %d/%d", seed, rA, rB, wA.bcon.refs,
                     wB.bcon.refs);
    }
}

DIFF_TEST(TSPerson8_GetLinkedObjectInfo, 0x519a40)
{
    const auto orig = ctx.Original<void *(__thiscall *)(void *)>(0x519a40);

    for (uint32_t seed = 0; seed < 300; ++seed) {
        std::mt19937 rng(seed ^ 0x519a40u);
        const uint32_t guidKind = seed < 16 ? (seed & 3u) : Pick(rng, 6);
        const uint16_t hi = (guidKind == 0 || guidKind == 1) ? 0u : static_cast<uint16_t>(1 + Pick(rng, 0xfffe));
        const uint16_t lo = (guidKind == 0 || guidKind == 2) ? 0u : static_cast<uint16_t>(1 + Pick(rng, 0xfffe));
        const bool hasTable = seed < 16 ? ((seed & 4u) != 0) : !Chance(rng, 5);
        const bool hasObj = seed < 16 ? ((seed & 8u) != 0) : !Chance(rng, 5);
        const bool hasInfo = !Chance(rng, 5);
        const uint32_t d59 = (rng() & 0xffff0000u) | lo;
        const uint32_t d5a = (rng() & 0xffff0000u) | hi;

        auto runSide = [&](LinkedWorld &w, bool ours) {
            w.data59 = d59;
            w.data5A = d5a;
            w.hasObjTable = hasTable;
            w.hasLinkedObj = hasObj;
            w.hasObjInfo = hasInfo;
            WireLinkedWorld(w);
            gLW = &w;
            void *const r = ours ? static_cast<void *>(w.Face()->GetLinkedObjectInfo()) : orig(w.Face());
            gLW = nullptr;
            return r == &w.objInfo ? 1u : (r == nullptr ? 0u : 2u);
        };

        LinkedWorld wA, wB;
        const uint32_t rA = runSide(wA, false);
        const uint32_t rB = runSide(wB, true);
        ++ctx.cases;
        if (rA != rB || wA.trace != wB.trace)
            ctx.Fail("GetLinkedObjectInfo seed %u: ret %u/%u", seed, rA, rB);
    }
}

// ============================================================================
// 10 & 11. GetLinkedText1 (0x519aa0) & GetLinkedText2 (0x5198e0)
// ============================================================================

struct TextWorld {
    void *itsVt[72]{};
    void *infoVt[72]{};
    Box person{itsVt, 0};
    Box info{infoVt, 0};
    bool hasInfo = true;
    uint32_t data39 = 0;
    uint32_t isFemaleRet = 0;
    uint32_t femaleOffset = 0;
    uint32_t stringGroup = 0;
    std::string loadedText;
    std::vector<uint32_t> trace;
};
TextWorld *gTW = nullptr;

uint32_t __fastcall TwGetPersonData(void *, void *, uint32_t field, uint32_t flag)
{
    difftest::NotCounted nc;
    gTW->trace.push_back(0x100au);
    gTW->trace.push_back(field);
    gTW->trace.push_back(flag);
    return gTW->data39;
}
uint32_t __fastcall TwIsFemale(void *, void *)
{
    difftest::NotCounted nc;
    gTW->trace.push_back(0x1025u);
    return gTW->isFemaleRet;
}
uint32_t __fastcall TwGetFemaleOffset(void *, void *)
{
    difftest::NotCounted nc;
    gTW->trace.push_back(0x1043u);
    return gTW->femaleOffset;
}
void *__fastcall TwGetLinkedInfo(void *, void *)
{
    difftest::NotCounted nc;
    gTW->trace.push_back(0x1044u);
    return gTW->hasInfo ? &gTW->info : nullptr;
}
uint32_t __fastcall TwGetStringGroup(void *, void *)
{
    difftest::NotCounted nc;
    gTW->trace.push_back(0x2042u);
    return gTW->stringGroup;
}
cTSString *__fastcall StandTsStringCtor(cTSString *self, void *, uint16_t table, uint16_t entry, uint32_t group,
                                        uint32_t resourceType)
{
    {
        difftest::NotCounted nc;
        gTW->trace.push_back(0x3000u);
        gTW->trace.push_back(table);
        gTW->trace.push_back(entry);
        gTW->trace.push_back(group);
        gTW->trace.push_back(resourceType);
    }
    ::new (&self->mString) cRZString(gTW->loadedText);
    self->mResourceType = resourceType;
    self->mGroup = group;
    self->mEntry = entry;
    self->mTable = table;
    self->mKeyWord3 = 0;
    self->mLoaded = 1;
    self->mLoadFlags = 0;
    return self;
}

struct MagicStaticStringScope {
    uint32_t strRva;
    uint32_t guardRva;
    uint32_t savedTlsIdx;
    int32_t savedGuard;
    int *tlsSlot;
    int savedEpoch;
    uint8_t savedBytes[sizeof(cRZString)];

    MagicStaticStringScope(uint32_t sRva, uint32_t gRva) : strRva(sRva), guardRva(gRva)
    {
        savedTlsIdx = *GameAddress<uint32_t>(0x10df814);
        savedGuard = *GameAddress<int32_t>(guardRva);
        std::memcpy(savedBytes, GameAddress<uint8_t>(strRva), sizeof(savedBytes));
        // Read our thread's TLS slot 0 so original's magic-static guard check (`guard <= tls[1]`) skips _Init_thread_header.
        const uintptr_t tlsArrayAddr = static_cast<uintptr_t>(__readfsdword(0x2c));
        std::memcpy(&tlsSlot, reinterpret_cast<const void *>(tlsArrayAddr), sizeof(tlsSlot));
        savedEpoch = tlsSlot[1];
        *GameAddress<uint32_t>(0x10df814) = 0;
        *GameAddress<int32_t>(guardRva) = INT_MIN;
        tlsSlot[1] = 0;
        ::new (GameAddress<uint8_t>(strRva)) cRZString();
        *GameAddress<const void *>(strRva) = cRZString::GameVTable();
    }
    ~MagicStaticStringScope()
    {
        reinterpret_cast<cRZString *>(GameAddress<uint8_t>(strRva))->~cRZString();
        std::memcpy(GameAddress<uint8_t>(strRva), savedBytes, sizeof(savedBytes));
        *GameAddress<int32_t>(guardRva) = savedGuard;
        *GameAddress<uint32_t>(0x10df814) = savedTlsIdx;
        tlsSlot[1] = savedEpoch;
    }
    MagicStaticStringScope(const MagicStaticStringScope &) = delete;
    MagicStaticStringScope &operator=(const MagicStaticStringScope &) = delete;
};

void RunLinkedTextTest(difftest::Context &ctx, const char *name, uint32_t rva, uint32_t staticRva, uint32_t guardRva,
                       const char *(*oursFn)(OurFace *))
{
    shape::CodePatch gameNew(0x824632, shape::CodeOf(&GameNew));
    shape::StandIn ctorStand{
        0x1d0e90,
        static_cast<cTSString *(cTSString::*)(uint16_t, uint16_t, uint32_t, uint32_t)>(&cTSString::Construct),
        &StandTsStringCtor};
    MagicStaticStringScope staticScope(staticRva, guardRva);

    const auto orig = ctx.Original<const char *(__thiscall *)(void *)>(rva);
    static constexpr const char *kTexts[] = {
        "", "X", "Executive", "FifteenChars123", "SixteenChars1234",
        "A longer career title or description that forces heap allocation in cRZString"};
    static constexpr int16_t kLevels[] = {-32768, -5, -1, 0, 1, 2, 10, 32767};
    static constexpr int16_t kFemOffsets[] = {-10, -1, 0, 1, 12, 100};

    // Warm our function-local static string once so AllocationCounter sees steady-state heap usage.
    {
        TextWorld warm;
        warm.itsVt[10] = reinterpret_cast<void *>(&TwGetPersonData);
        warm.itsVt[37] = reinterpret_cast<void *>(&TwIsFemale);
        warm.itsVt[67] = reinterpret_cast<void *>(&TwGetFemaleOffset);
        warm.itsVt[68] = reinterpret_cast<void *>(&TwGetLinkedInfo);
        warm.infoVt[66] = reinterpret_cast<void *>(&TwGetStringGroup);
        warm.data39 = 1;
        warm.loadedText = "warm";
        gTW = &warm;
        oursFn(reinterpret_cast<OurFace *>(&warm.person));
        gTW = nullptr;
    }

    for (uint32_t seed = 0; seed < 400; ++seed) {
        std::mt19937 rng(seed ^ rva);
        const bool hasInfo = seed < 16 ? ((seed & 1u) != 0) : !Chance(rng, 5);
        const int16_t level = seed < 16 ? ((seed & 2u) ? kLevels[(seed >> 2) % std::size(kLevels)] : 0)
                                        : (Chance(rng, 5) ? 0 : PickOf(rng, kLevels));
        const bool female = seed < 16 ? ((seed & 4u) != 0) : Chance(rng, 2);
        const int16_t femOff = PickOf(rng, kFemOffsets);
        const uint32_t d39 = (rng() & 0xffff0000u) | static_cast<uint16_t>(level);
        const uint32_t femRet = (rng() & 0xffffff00u) | (female ? (1u + Pick(rng, 255)) : 0u);
        const uint32_t femOffWord = (rng() & 0xffff0000u) | static_cast<uint16_t>(femOff);
        const uint32_t group = rng();
        const std::string text = PickOf(rng, kTexts);

        auto runSide = [&](TextWorld &w, bool ours) {
            w.itsVt[10] = reinterpret_cast<void *>(&TwGetPersonData);
            w.itsVt[37] = reinterpret_cast<void *>(&TwIsFemale);
            w.itsVt[67] = reinterpret_cast<void *>(&TwGetFemaleOffset);
            w.itsVt[68] = reinterpret_cast<void *>(&TwGetLinkedInfo);
            w.infoVt[66] = reinterpret_cast<void *>(&TwGetStringGroup);
            w.hasInfo = hasInfo;
            w.data39 = d39;
            w.isFemaleRet = femRet;
            w.femaleOffset = femOffWord;
            w.stringGroup = group;
            w.loadedText = text;
            w.trace.reserve(32);
            gTW = &w;
            const char *const res = ours ? oursFn(reinterpret_cast<OurFace *>(&w.person)) : orig(&w.person);
            gTW = nullptr;
            return res;
        };

        TextWorld wA, wB;
        const char *const rA = runSide(wA, false);
        const char *const rB = runSide(wB, true);
        ++ctx.cases;
        const bool nullMatch = (rA == nullptr) == (rB == nullptr);
        const bool strMatch = !nullMatch ? false : (rA == nullptr || std::strcmp(rA, rB) == 0);
        if (!nullMatch || !strMatch || wA.trace != wB.trace)
            ctx.Fail("%s seed %u: nullMatch=%d strMatch=%d trace %zu/%zu", name, seed, nullMatch ? 1 : 0,
                     strMatch ? 1 : 0, wA.trace.size(), wB.trace.size());
    }
}

DIFF_TEST(TSPerson8_GetLinkedText1, 0x519aa0)
{
    RunLinkedTextTest(ctx, "GetLinkedText1", 0x519aa0, 0x10149a8, 0x10dacb4,
                      [](OurFace *self) { return self->GetLinkedText1(); });
}

DIFF_TEST(TSPerson8_GetLinkedText2, 0x5198e0)
{
    RunLinkedTextTest(ctx, "GetLinkedText2", 0x5198e0, 0x10149c8, 0x10dacb8,
                      [](OurFace *self) { return self->GetLinkedText2(); });
}

// ============================================================================
// 12. cTSPersonITS::GetObjectBonus (0x51a980)
// ============================================================================

struct BonusWorld {
    void *itsVt[64]{};
    void *stackObjVt[112]{};
    void *keyObjVt[112]{};
    void *attrVt[8]{};
    void *countersVt[16]{};
    Box person{itsVt, 0};
    Box stackObj{stackObjVt, 0};
    Box keyObj{keyObjVt, 1};
    Box attr{attrVt, 0};
    Box counters{countersVt, 0};

    bool keyIsSeparate = false;
    uint32_t attr19 = 0;
    bool hasCounters = true;
    uint32_t simRow = 0;
    uint32_t colCount = 0;
    uint32_t useVal = 0;
    std::vector<uint32_t> trace;
};
BonusWorld *gBW = nullptr;

uint32_t __fastcall BwGetSimRow(void *, void *)
{
    difftest::NotCounted nc;
    gBW->trace.push_back(0x1039u);
    return gBW->simRow;
}
void *__fastcall BwGetObjectKey(void *self, void *)
{
    difftest::NotCounted nc;
    gBW->trace.push_back(0x205fu);
    return gBW->keyIsSeparate ? &gBW->keyObj : self;
}
void *__fastcall BwGetAttrTable(void *self, void *)
{
    difftest::NotCounted nc;
    gBW->trace.push_back(0x2040u);
    gBW->trace.push_back(static_cast<Box *>(self)->tag);
    return &gBW->attr;
}
void *__fastcall BwGetUseCounters(void *self, void *)
{
    difftest::NotCounted nc;
    gBW->trace.push_back(0x206du);
    gBW->trace.push_back(static_cast<Box *>(self)->tag);
    return gBW->hasCounters ? &gBW->counters : nullptr;
}
uint32_t __fastcall BwGetFlags(void *, void *, uint32_t index)
{
    difftest::NotCounted nc;
    gBW->trace.push_back(0x3003u);
    gBW->trace.push_back(index);
    return gBW->attr19;
}
uint32_t __fastcall BwGetColCount(void *, void *, int32_t row)
{
    difftest::NotCounted nc;
    gBW->trace.push_back(0x4005u);
    gBW->trace.push_back(static_cast<uint32_t>(row));
    return gBW->colCount;
}
uint32_t __fastcall BwGetCell(void *, void *, int32_t row, uint32_t col)
{
    difftest::NotCounted nc;
    gBW->trace.push_back(0x4009u);
    gBW->trace.push_back(static_cast<uint32_t>(row));
    gBW->trace.push_back(col);
    return gBW->useVal;
}

DIFF_TEST(TSPerson8_GetObjectBonus, 0x51a980)
{
    const auto orig = ctx.Original<float(__thiscall *)(void *, void *)>(0x51a980);
    ImageValueScope<int32_t> deactScope(0x10dac48);
    ImageValueScope<float> biasScope(0x101452c);

    static constexpr uint32_t kColCounts[] = {0u, 1u, 2u, 3u, 0x80000000u, 0xffffffffu};
    static constexpr uint32_t kUses[] = {0u, 1u, 7u, 100u, 0x7fffffffu, 0x80000000u, 0x80000001u, 0xffffffffu};
    static constexpr float kBiases[] = {0.0f, 0.1f, -0.25f, 1.5f, 10.0f};
    static constexpr int16_t kSimRows[] = {-32768, -1, 0, 1, 42, 32767};

    for (uint32_t seed = 0; seed < 500; ++seed) {
        std::mt19937 rng(seed ^ 0x51a980u);
        const int32_t deact = seed < 32 ? ((seed & 1u) ? 1 : 0) : (Chance(rng, 6) ? (Chance(rng, 2) ? 1 : -1) : 0);
        const bool hasObj = seed < 32 ? ((seed & 2u) != 0) : !Chance(rng, 6);
        const bool keySep = seed < 32 ? ((seed & 4u) != 0) : Chance(rng, 2);
        const bool bit0 = seed < 32 ? ((seed & 8u) != 0) : !Chance(rng, 4);
        const bool hasCounters = seed < 32 ? ((seed & 16u) != 0) : !Chance(rng, 5);

        const uint32_t attr19 = (rng() & ~1u) | (bit0 ? 1u : 0u);
        const uint32_t simRow = (rng() & 0xffff0000u) | static_cast<uint16_t>(PickOf(rng, kSimRows));
        const uint32_t colCount = PickOf(rng, kColCounts);
        const uint32_t useVal = Chance(rng, 2) ? PickOf(rng, kUses) : rng();
        const float bias = PickOf(rng, kBiases);

        auto runSide = [&](BonusWorld &w, bool ours) {
            w.itsVt[57] = reinterpret_cast<void *>(&BwGetSimRow);
            w.stackObjVt[95] = reinterpret_cast<void *>(&BwGetObjectKey);
            w.stackObjVt[64] = reinterpret_cast<void *>(&BwGetAttrTable);
            w.stackObjVt[109] = reinterpret_cast<void *>(&BwGetUseCounters);
            w.keyObjVt[64] = reinterpret_cast<void *>(&BwGetAttrTable);
            w.keyObjVt[109] = reinterpret_cast<void *>(&BwGetUseCounters);
            w.attrVt[3] = reinterpret_cast<void *>(&BwGetFlags);
            w.countersVt[5] = reinterpret_cast<void *>(&BwGetColCount);
            w.countersVt[9] = reinterpret_cast<void *>(&BwGetCell);
            w.keyIsSeparate = keySep;
            w.attr19 = attr19;
            w.hasCounters = hasCounters;
            w.simRow = simRow;
            w.colCount = colCount;
            w.useVal = useVal;
            w.trace.reserve(32);

            *GameAddress<int32_t>(0x10dac48) = deact;
            *GameAddress<float>(0x101452c) = bias;
            gBW = &w;
            void *const arg = hasObj ? static_cast<void *>(&w.stackObj) : nullptr;
            const float r = ours ? reinterpret_cast<OurFace *>(&w.person)->GetObjectBonus(
                                       reinterpret_cast<cTSObject *>(arg))
                                 : orig(&w.person, arg);
            gBW = nullptr;
            return std::bit_cast<uint32_t>(r);
        };

        BonusWorld wA, wB;
        const uint32_t rA = runSide(wA, false);
        const uint32_t rB = runSide(wB, true);
        ++ctx.cases;
        if (rA != rB || wA.trace != wB.trace)
            ctx.Fail("GetObjectBonus seed %u: bits 0x%08x/0x%08x trace %zu/%zu", seed, rA, rB, wA.trace.size(),
                     wB.trace.size());
    }
}

// ============================================================================
// 13. cTSPersonITS::CopyMoodEntries (0x519c70)
// ============================================================================

struct CopyMoodState {
    std::vector<uint32_t> trace;
    cTSPerson *expectedPerson = nullptr;
    std::vector<MoodEntry> entriesToInstall;
};
CopyMoodState *gCopyMood = nullptr;

void __fastcall StandCopyMoodUpdate(cTSPerson *self, void *, bool tickTokens, bool sendMessage)
{
    {
        difftest::NotCounted nc;
        gCopyMood->trace.push_back(0x523970u);
        gCopyMood->trace.push_back(self == gCopyMood->expectedPerson ? 1u : 0u);
        gCopyMood->trace.push_back(tickTokens ? 1u : 0u);
        gCopyMood->trace.push_back(sendMessage ? 1u : 0u);
    }
    self->mITS.mUnidentified5BC.assign(gCopyMood->entriesToInstall.begin(), gCopyMood->entriesToInstall.end());
}

DIFF_TEST(TSPerson8_CopyMoodEntries, 0x519c70)
{
    svcfx::AllocatorScope allocator;
    shape::StandIn standUpdate{0x523970, &cTSPerson::UpdateMoodFromInventory, &StandCopyMoodUpdate};
    shape::DeleteRecorder crtDeletes;
    const auto orig = ctx.Original<void(__thiscall *)(void *, MoodEntryVector *)>(0x519c70);

    // Warm GZServiceAllocator once before block counting.
    {
        MoodEntryVector warm(4);
    }

    for (uint32_t seed = 0; seed < 300; ++seed) {
        std::mt19937 rng(seed ^ 0x519c70u);
        const uint32_t srcCount = seed < 20 ? (seed % 6) : Pick(rng, 16);
        const uint32_t dstInitCount = seed < 20 ? ((seed / 6) * 3) : Pick(rng, 12);

        std::vector<MoodEntry> src(srcCount), dstInit(dstInitCount);
        for (auto &e : src) {
            e.mUnidentified00 = rng();
            e.mUnidentified04 = rng();
            e.mUnidentified08 = rng();
            e.mScore = static_cast<int32_t>(rng());
            e.mBonus = static_cast<int32_t>(rng());
            e.mUnidentified14 = rng();
            e.mMask = rng();
        }
        for (auto &e : dstInit) {
            e.mUnidentified00 = rng();
            e.mUnidentified04 = rng();
            e.mUnidentified08 = rng();
            e.mScore = static_cast<int32_t>(rng());
            e.mBonus = static_cast<int32_t>(rng());
            e.mUnidentified14 = rng();
            e.mMask = rng();
        }

        auto runSide = [&](bool ours, std::vector<MoodEntry> &outCopy, size_t &outCap, std::vector<uint32_t> &trace) {
            alignas(16) uint8_t personBuf[sizeof(cTSPerson)]{};
            auto *const person = reinterpret_cast<OurPerson *>(personBuf);
            CopyMoodState st;
            st.trace.reserve(16);
            st.entriesToInstall = src;
            st.expectedPerson = person;
            difftest::AllocationCounter allocs;
            {
                ::new (&person->mITS.mUnidentified5BC) MoodEntryVector();
                MoodEntryVector out;
                out.assign(dstInit.begin(), dstInit.end());

                gCopyMood = &st;

                crtDeletes.Begin();
                if (ours) Ours(person->mITS).CopyMoodEntries(&out);
                else orig(&person->mITS, &out);
                crtDeletes.End();
                gCopyMood = nullptr;

                if (crtDeletes.Count() != 0)
                    ctx.Fail("CopyMoodEntries seed %u (ours=%d): unexpected %d CRT deletes", seed, ours ? 1 : 0,
                             crtDeletes.Count());
                crtDeletes.Release();

                {
                    difftest::NotCounted nc;
                    outCopy.assign(out.begin(), out.end());
                    outCap = out.capacity();
                    trace = st.trace;
                }
                person->mITS.mUnidentified5BC.~MoodEntryVector();
            }
            if (allocs.Blocks() != 0)
                ctx.Fail("CopyMoodEntries seed %u (ours=%d): leaked %lld blocks", seed, ours ? 1 : 0,
                         static_cast<long long>(allocs.Blocks()));
        };

        std::vector<MoodEntry> outA, outB;
        size_t capA = 0, capB = 0;
        std::vector<uint32_t> traceA, traceB;
        runSide(false, outA, capA, traceA);
        runSide(true, outB, capB, traceB);

        ++ctx.cases;
        if (traceA != traceB || outA.size() != outB.size() || capA != capB ||
            (!outA.empty() && std::memcmp(outA.data(), outB.data(), outA.size() * sizeof(MoodEntry)) != 0)) {
            ctx.Fail("CopyMoodEntries seed %u (src=%u dstInit=%u): size %zu/%zu cap %zu/%zu", seed, srcCount,
                     dstInitCount, outA.size(), outB.size(), capA, capB);
        }
    }
}

// ============================================================================
// 14. cEdithObjectModule::FindObjectWithGuid (0x4281a0)
// ============================================================================

struct ObjModWorld {
    void *globalsVt[32]{};
    void *defTableVt[20]{};
    void *modVt[48]{};
    Box globals{globalsVt, 0};
    Box defTable{defTableVt, 0};
    Box defRecord{nullptr, 0};
    Box modBox{modVt, 0};
    Box liveObjs[4]{};
    ifaces::cTSObject *ptrArray[4]{};
    struct PtrRange {
        ifaces::cTSObject **begin;
        ifaces::cTSObject **end;
    } range{};

    bool hasDef = true;
    uint32_t liveCount = 0;
    std::vector<uint32_t> trace;
};
ObjModWorld *gOMW = nullptr;

void *__fastcall OmwGetDefTable(void *, void *)
{
    difftest::NotCounted nc;
    gOMW->trace.push_back(0x1018u);
    return &gOMW->defTable;
}
void *__fastcall OmwFindRecord(void *, void *, uint32_t guid)
{
    difftest::NotCounted nc;
    gOMW->trace.push_back(0x200eu);
    gOMW->trace.push_back(guid);
    return gOMW->hasDef ? &gOMW->defRecord : nullptr;
}
void *__fastcall OmwGetObjectsOfDef(void *, void *, void *def)
{
    difftest::NotCounted nc;
    gOMW->trace.push_back(0x3022u);
    gOMW->trace.push_back(def == &gOMW->defRecord ? 1u : 0u);
    return &gOMW->range;
}

DIFF_TEST(TSPerson8_EdithObjectModuleFindObjectWithGuid, 0x4281a0)
{
    const auto orig = ctx.Original<ifaces::cTSObject *(__thiscall *)(void *, uint32_t)>(0x4281a0);
    ImageValueScope<void *> globalsScope(0x10cc288);

    for (uint32_t seed = 0; seed < 200; ++seed) {
        std::mt19937 rng(seed ^ 0x4281a0u);
        const bool hasDef = seed < 12 ? ((seed & 1u) != 0) : !Chance(rng, 4);
        const uint32_t count = seed < 12 ? ((seed >> 1) % 4) : Pick(rng, 5);
        const uint32_t guid = rng();

        auto runSide = [&](ObjModWorld &w, bool ours) {
            w.globalsVt[24] = reinterpret_cast<void *>(&OmwGetDefTable);
            w.defTableVt[14] = reinterpret_cast<void *>(&OmwFindRecord);
            w.modVt[34] = reinterpret_cast<void *>(&OmwGetObjectsOfDef);
            w.hasDef = hasDef;
            w.liveCount = count;
            for (uint32_t i = 0; i < count; ++i)
                w.ptrArray[i] = reinterpret_cast<ifaces::cTSObject *>(&w.liveObjs[i]);
            w.range.begin = w.ptrArray;
            w.range.end = w.ptrArray + count;
            w.trace.reserve(16);

            *GameAddress<void *>(0x10cc288) = &w.globals;
            gOMW = &w;
            ifaces::cTSObject *const r =
                ours ? reinterpret_cast<cEdithObjectModule *>(&w.modBox)->cEdithObjectModule::FindObjectWithGuid(guid)
                     : orig(&w.modBox, guid);
            gOMW = nullptr;
            if (!r) return 0u;
            for (uint32_t i = 0; i < count; ++i) {
                if (r == w.ptrArray[i]) return i + 1u;
            }
            return 0xffu;
        };

        ObjModWorld wA, wB;
        const uint32_t rA = runSide(wA, false);
        const uint32_t rB = runSide(wB, true);
        ++ctx.cases;
        if (rA != rB || wA.trace != wB.trace)
            ctx.Fail("FindObjectWithGuid seed %u (hasDef=%d count=%u): ret %u/%u", seed, hasDef ? 1 : 0, count, rA,
                     rB);
    }
}

} // namespace
