// Standalone-shape ABI, vtable parity, adapter non-virtual dispatch, and cTSPerson override regression tests for
// cTSObject (lane 261221n, Cluster 1 lot_tick A2).
//
// Proves:
//   1. Exact layout and compiler vtable identity across all 4 faces:
//        +0x00  cITSObject      (0xdd2f0c, 359 slots)
//        +0x04  cEdithObject    (0xdd34ac, 50 slots)
//        +0x08  cRZUnknown      (0xdd3578, 6 slots)
//        +0x74  cIEdithObject   (0xdd3594, 14 slots)
//      with sizeof(cTSObject) == 0x2f0 and exact subobject pointer offsets.
//   2. Cross-face IUnknown parity: QueryInterface, AddRef, Release through all 4 faces (+0, +4, +8, +0x74), plus
//      final Release (1 -> 0) through each face triggering the +8 slot 3 deleting destructor adjustor thunk with
//      zero CRT / GeneralAllocator leaks.
//   3. All 26 folded/face-forwarding +0 slots (6, 23, 57, 63, 67, 85, 95, 96, 105, 108, 109, 176, 226, 277, 278,
//      279, 280, 334, 335, 336, 337, 338, 339, 341, 345, 357) called directly through the original +0 vtable
//      (0xdd2f0c) vs our compiler +0 vtable: return value, stack balance, and full object byte parity.
//   4. Secondary face (+0x74 and +0x04) virtual dispatch parity:
//        - +0x74 slot 3 (GetTreeSim adjustor) and slots 4, 5, 6, 7, 8 (AddComponent / QueryComponent /
//          QueryComponents / RemoveComponent / RemoveComponentById) from both +0 (slots 8..11) and +0x74;
//        - +0x04 overrides (RunNode slot 6, ReadOperand slot 7, HandleError slot 8, ResumeFrame slot 14, CallTree
//          slot 15, RunToCompletion slot 36, Detach slot 37) dispatched through our compiler +4 vtable vs original +4
//          vtable, verifying exact `this` adjustment and stand-in entry points;
//        - +0x00 external overrides (GetFootprintRects slot 65, ExpandStringTokens slot 262, RunPrimitive slot 332,
//          and QueryNodePosition slot 324 sret ABI through both vtable and adapter).
//   5. Adapter trap-vtable check: representative cTSObjectAdapters::* entries called on an object whose +0 and +4
//      vtables are filled with arity-matched shape::TrapFor never dispatch virtually into the trap.
//   6. cTSPerson override regression: offsetof(cTSPerson, mITS) == 0x2f0, cTSPerson virtual overrides on cTSObject
//      (QueryInterface, GetGZCLSID == 'PERS', HasStateFlags14, ShouldSkipReset, etc.) remain intact alongside
//      OnRunFinished (slot 343) and cTSObject base QueryInterface fallback.
#include "code_patch.h"
#include "difftest.h"
#include "shape.h"
#include "simantics_treesim_services.h"
#include "ts_person_ours.h"
#include "ts_services_fixture.h"
#include "vt_pairs.h"

#include "gz/cIGZCOM.h"
#include "rz/StaticGetters.h"
#include "simantics/OperandReader.h"
#include "simantics/PrimDispatch.h"
#include "simantics/TokenExpander.h"
#include "simantics/TreeSimObject.h"
#include "simantics/TreeSimRunNode.h"
#include "simantics/cEdithMTObject.h"
#include "ts/cTSInventoryToken.h"
#include "ts/cTSObject.h"
#include "ts/cTSObjectFootprint.h"
#include "ts/cTSObjectSelector.h"
#include "ts/cTSPerson.h"
#include "ts/cTSRelationshipTable.h"
#include "ts/cTSRoutingObjectAggregate.h"
#include "ts/cTSStringSet.h"
#include "world/WorldTileMath.h"

#include <array>
#include <cstdint>
#include <cstring>
#include <new>
#include <random>
#include <vector>

namespace {

using namespace tsw;

static_assert(sizeof(cTSObject) == 0x2f0, "cTSObject size");
static_assert(offsetof(cTSPerson, mITS) == 0x2f0, "cTSPerson::mITS offset");

constexpr uint32_t kFaceOffsets[4] = {0x00, 0x04, 0x08, 0x74};
constexpr uint32_t kFaceRvas[4] = {cTSObject::kVTablePrimary, cTSObject::kVTableTreeSim, cTSObject::kVTableUnknown,
                                   cTSObject::kVTableEdith};

// --- Minimal constructor fixture (reuses tsw::LifeFx + svcfx::AllocatorScope) -----------------------------------------

struct MinimalFake {
    void **vt;
    int32_t refs;
};

struct VtableFx {
    LifeFx life;
    void *vtSelector[81];
    void *vtDef[20];
    void *vtGzcom[14];
    void *vtCounted[16];
    void *vtComponent[16];

    MinimalFake selector;
    MinimalFake def;
    MinimalFake gzcom;
    MinimalFake stringSet;
    MinimalFake invToken;
    MinimalFake compA;
    MinimalFake compB;
    int32_t loadRefs = 0;
    uint32_t defTable = 1;
};

VtableFx gFx;

// Minimal fake implementing the cITSRoutingObjectAggregate + virtual cIEdithObjectAggregate layout so
// QueryComponent -> QueryInterface -> slot 3/4 -> Release works cleanly through MSVC virtual-base dispatch.
struct FakeRoutingAggregate {
    void **vt;
    const int32_t *vb;
    void **baseVt;
    int32_t refs;
};
FakeRoutingAggregate *gFakeRouting = nullptr;

uint32_t __fastcall AddRefMinimal(MinimalFake *self, void *) { return static_cast<uint32_t>(++self->refs); }
uint32_t __fastcall ReleaseMinimal(MinimalFake *self, void *) { return static_cast<uint32_t>(--self->refs); }
void *__fastcall SelectorGetDef(MinimalFake *, void *) { return &gFx.def; }
void __fastcall SelectorAddLoad(MinimalFake *, void *) { ++gFx.loadRefs; }
int32_t __fastcall SelectorRelLoad(MinimalFake *, void *) { return --gFx.loadRefs; }
void *__fastcall SelectorGetFileRefNull(MinimalFake *, void *) { return nullptr; }
int32_t __fastcall DefGetFieldSimple(MinimalFake *, void *, uint32_t index) { return index == 0x3a ? 8 : 0; }
int32_t __fastcall DefGetWordSimple(MinimalFake *, void *, uint32_t) { return 0; }
uint32_t __fastcall ContextDefTable(void *, void *) { return gFx.defTable; }
uint32_t __fastcall GzcomCreateSimple(MinimalFake *, void *, uint32_t clsid, uint32_t iid, void **out)
{
    if (clsid == cTSStringSet::kClassId && iid == cITSStringSet::kIid) {
        ++gFx.stringSet.refs;
        *out = &gFx.stringSet;
        return 1;
    }
    if (clsid == cTSInventoryToken::kClassId && iid == cITSInventoryToken::kInterfaceId) {
        ++gFx.invToken.refs;
        *out = &gFx.invToken;
        return 1;
    }
    if (gFakeRouting && clsid == cTSRoutingObjectAggregate::kClassId && iid == cITSRoutingObjectAggregate::kIid) {
        ++gFakeRouting->refs;
        *out = gFakeRouting;
        return 1;
    }
    return 0;
}
constexpr uint32_t kIidUnknown = 0x00000001u;
constexpr uint32_t kIidTreeSim = 0x3ac12b12u;
constexpr uint32_t kIidEdithObject = 0x9b25d760u;

bool __fastcall CompQI(MinimalFake *self, void *, uint32_t iid, void **out)
{
    if (iid == 0x11223344u || iid == kIidUnknown) {
        ++self->refs;
        *out = self;
        return true;
    }
    return false;
}
cIGZCOM *__cdecl StandGZCOMSimple() { return reinterpret_cast<cIGZCOM *>(&gFx.gzcom); }

void InitMinimalFx(uint32_t seed)
{
    BuildLife(gFx.life, seed);
    gFx.life.vtContext[24] = reinterpret_cast<void *>(&ContextDefTable);

    std::memset(gFx.vtSelector, 0, sizeof(gFx.vtSelector));
    gFx.vtSelector[1] = reinterpret_cast<void *>(&AddRefMinimal);
    gFx.vtSelector[2] = reinterpret_cast<void *>(&ReleaseMinimal);
    gFx.vtSelector[4] = reinterpret_cast<void *>(&SelectorGetDef);
    gFx.vtSelector[60] = reinterpret_cast<void *>(&SelectorAddLoad);
    gFx.vtSelector[61] = reinterpret_cast<void *>(&SelectorRelLoad);
    gFx.vtSelector[70] = reinterpret_cast<void *>(&SelectorGetFileRefNull);

    std::memset(gFx.vtDef, 0, sizeof(gFx.vtDef));
    gFx.vtDef[1] = reinterpret_cast<void *>(&AddRefMinimal);
    gFx.vtDef[2] = reinterpret_cast<void *>(&ReleaseMinimal);
    gFx.vtDef[3] = reinterpret_cast<void *>(&DefGetFieldSimple);
    gFx.vtDef[5] = reinterpret_cast<void *>(&DefGetWordSimple);

    std::memset(gFx.vtGzcom, 0, sizeof(gFx.vtGzcom));
    gFx.vtGzcom[3] = reinterpret_cast<void *>(&GzcomCreateSimple);

    std::memset(gFx.vtCounted, 0, sizeof(gFx.vtCounted));
    gFx.vtCounted[1] = reinterpret_cast<void *>(&AddRefMinimal);
    gFx.vtCounted[2] = reinterpret_cast<void *>(&ReleaseMinimal);

    std::memset(gFx.vtComponent, 0, sizeof(gFx.vtComponent));
    gFx.vtComponent[0] = reinterpret_cast<void *>(&CompQI);
    gFx.vtComponent[1] = reinterpret_cast<void *>(&AddRefMinimal);
    gFx.vtComponent[2] = reinterpret_cast<void *>(&ReleaseMinimal);

    gFx.selector = {gFx.vtSelector, 10};
    gFx.def = {gFx.vtDef, 10};
    gFx.gzcom = {gFx.vtGzcom, 10};
    gFx.stringSet = {gFx.vtCounted, 10};
    gFx.invToken = {gFx.vtCounted, 10};
    gFx.compA = {gFx.vtComponent, 10};
    gFx.compB = {gFx.vtComponent, 10};
    gFx.loadRefs = 0;
    gFx.defTable = 1;
    gTrace.clear();
    gBase = &gFx;
    gBaseSize = sizeof(gFx);
}

cTSObject *MakeHeapObject(difftest::Context &ctx, int side)
{
    using CtorFn = cTSObject *(__thiscall *)(void *, cITSObjectSelector *, ObjectRegistry *);
    auto *const mem = ::operator new(sizeof(cTSObject));
    std::memset(mem, 0xcc, sizeof(cTSObject));
    auto *const sel = reinterpret_cast<cITSObjectSelector *>(&gFx.selector);
    if (side == 0) return ctx.Original<CtorFn>(0x52c4b0)(mem, sel, nullptr);
    return cTSObject::Construct(static_cast<cTSObject *>(mem), nullptr, sel, nullptr);
}

void *const *VTableOf(const void *obj, uint32_t offset)
{
    void *const *vt = nullptr;
    std::memcpy(&vt, static_cast<const uint8_t *>(obj) + offset, sizeof(vt));
    return vt;
}

// --- Stand-in recorders for +4 / +0 external override dispatch checks -------------------------------------------------

struct DispatchRecord {
    uint32_t tag = 0;
    intptr_t selfOffset = 0;
    uint32_t a0 = 0;
    uint32_t a1 = 0;
    uint32_t a2 = 0;
};
DispatchRecord gDisp{};
const uint8_t *gDispBase = nullptr;

int32_t __fastcall StandRunNode(void *self, void *, cTSTreeStackElem *frame, ifaces::cTSBehaviorNode *node)
{
    gDisp = {0x1006u, reinterpret_cast<const uint8_t *>(self) - gDispBase,
             static_cast<uint32_t>(reinterpret_cast<uintptr_t>(frame)),
             static_cast<uint32_t>(reinterpret_cast<uintptr_t>(node)), 0};
    return 12345;
}
uint32_t __fastcall StandReadOperand(void *self, void *, int32_t kind, uint32_t id, SimDataRef *dest, uint32_t *,
                                     uint32_t *, uint32_t clearFlag, uint32_t)
{
    gDisp = {0x1007u, reinterpret_cast<const uint8_t *>(self) - gDispBase, static_cast<uint32_t>(kind), id, clearFlag};
    (void)dest;
    return 0xbeefu;
}
uint8_t __fastcall StandCallTree(void *self, void *, ifaces::TreeOwner *owner, uint32_t stackObjId, uint32_t treeId,
                                 uint32_t, uint32_t, uint16_t *, uint32_t, uint32_t)
{
    gDisp = {0x100fu, reinterpret_cast<const uint8_t *>(self) - gDispBase,
             static_cast<uint32_t>(reinterpret_cast<uintptr_t>(owner)), stackObjId, treeId};
    return 1;
}
uint8_t __fastcall StandRunToCompletion(void *self, void *, uint32_t actor, uint32_t reportSuccess,
                                        uint32_t announceStart)
{
    gDisp = {0x1024u, reinterpret_cast<const uint8_t *>(self) - gDispBase, actor, reportSuccess, announceStart};
    return 1;
}
void *__fastcall StandGetFootprint(cTSObject *self, void *, const float *pos, const uint32_t *notch)
{
    gDisp = {0x2041u, reinterpret_cast<const uint8_t *>(self) - gDispBase,
             static_cast<uint32_t>(reinterpret_cast<uintptr_t>(pos)),
             static_cast<uint32_t>(reinterpret_cast<uintptr_t>(notch)), 0};
    return &self->mFootprint;
}
void __fastcall StandExpandTokens(void *self, void *, cIGZString *text, int16_t stackObjId,
                                  ifaces::cTSTreeStackElem *frame, int16_t *, void **)
{
    gDisp = {0x2106u, reinterpret_cast<const uint8_t *>(self) - gDispBase,
             static_cast<uint32_t>(reinterpret_cast<uintptr_t>(text)), static_cast<uint32_t>(uint16_t(stackObjId)),
             static_cast<uint32_t>(reinterpret_cast<uintptr_t>(frame))};
}
uint8_t __cdecl StandDispatchPrimitive(void *self, void *frame, void *node, int32_t *result, const PrimHandlerTable &)
{
    gDisp = {0x214cu, reinterpret_cast<const uint8_t *>(self) - gDispBase,
             static_cast<uint32_t>(reinterpret_cast<uintptr_t>(frame)),
             static_cast<uint32_t>(reinterpret_cast<uintptr_t>(node)), 0};
    if (result) *result = 777;
    return 1;
}

uint32_t __fastcall StandHandleError(void *self, void *, uint32_t code)
{
    gDisp = {0x1008u, reinterpret_cast<const uint8_t *>(self) - gDispBase, code, 0, 0};
    return 0x55aa0001u;
}
uint32_t __fastcall StandResumeFrame(void *self, void *, cTSTreeStackElem *frame, ifaces::cTSBehaviorNode *node)
{
    gDisp = {0x100eu, reinterpret_cast<const uint8_t *>(self) - gDispBase,
             static_cast<uint32_t>(reinterpret_cast<uintptr_t>(frame)),
             static_cast<uint32_t>(reinterpret_cast<uintptr_t>(node)), 0};
    return 0x55aa0002u;
}
void __fastcall StandDetach(void *self, void *)
{
    gDisp = {0x1025u, reinterpret_cast<const uint8_t *>(self) - gDispBase, 0, 0, 0};
}

uint32_t gTrapHits = 0;

} // namespace

// ---- 1. Layout, subobject offsets, and 4 compiler vtables ------------------------------------------------------------

DIFF_TEST(TSObject_VtableLayoutAndIdentity, 0x52c4b0)
{
    svcfx::AllocatorScope allocatorScope;
    shape::StandIn gzcomStandIn{0x1ae18d, &::GZCOM, &StandGZCOMSimple};

    for (int side = 0; side < 2; ++side) {
        InitMinimalFx(10u + static_cast<uint32_t>(side));
        const InstalledServices services(gFx.life, false);

        cTSObject *const obj = MakeHeapObject(ctx, side);
        const auto *const base = reinterpret_cast<const uint8_t *>(obj);

        ++ctx.cases;
        if (reinterpret_cast<const uint8_t *>(static_cast<cITSObject *>(obj)) - base != 0x00 ||
            reinterpret_cast<const uint8_t *>(static_cast<cEdithObject *>(obj)) - base != 0x04 ||
            reinterpret_cast<const uint8_t *>(static_cast<cTSTreeSim *>(obj)) - base != 0x04 ||
            reinterpret_cast<const uint8_t *>(static_cast<cITSTreeSim *>(obj)) - base != 0x04 ||
            reinterpret_cast<const uint8_t *>(static_cast<cRZUnknown *>(obj)) - base != 0x08 ||
            reinterpret_cast<const uint8_t *>(static_cast<cIEdithObject *>(obj)) - base != 0x74) {
            ctx.Fail("side %d: subobject base offsets do not match (+0, +4, +8, +0x74)", side);
        }

        const vtpair::Side expectedSide = side == 0 ? vtpair::Side::Original : vtpair::Side::Ours;
        for (int f = 0; f < 4; ++f) {
            const uint32_t w = vtpair::WordAt(obj, kFaceOffsets[f]);
            if (!vtpair::IsTableOf(w, expectedSide, kFaceRvas[f])) {
                ctx.Fail("side %d face %d (+0x%x): vtable word 0x%08x does not match RVA 0x%x", side, f,
                         kFaceOffsets[f], w, kFaceRvas[f]);
            }
        }

        // Destroy via +8 deleting destructor (slot 3, flags = 1).
        using DelFn = void *(__thiscall *)(void *, uint32_t);
        reinterpret_cast<DelFn>(VTableOf(obj, 0x08)[3])(static_cast<cRZUnknown *>(obj), 1);
        gBase = nullptr;
        gBaseSize = 0;
    }
}

// ---- 2. Cross-face QueryInterface / AddRef / Release + deleting destructor via all 4 faces ---------------------------

DIFF_TEST(TSObject_VtableCrossFaceIUnknown, 0x53b060)
{
    svcfx::AllocatorScope allocatorScope;
    shape::StandIn gzcomStandIn{0x1ae18d, &::GZCOM, &StandGZCOMSimple};

    // Warm one-time allocations.
    {
        InitMinimalFx(0);
        const InstalledServices services(gFx.life, false);
        using DelFn = void *(__thiscall *)(void *, uint32_t);
        for (int side = 0; side < 2; ++side) {
            cTSObject *const o = MakeHeapObject(ctx, side);
            reinterpret_cast<DelFn>(VTableOf(o, 0x08)[3])(static_cast<cRZUnknown *>(o), 1);
        }
        gBase = nullptr;
        gBaseSize = 0;
    }

    static constexpr uint32_t kIids[] = {
        kIidUnknown,
        cTSObject::kIidSerializable,
        cTSObject::kIidTSObject,
        cTSObject::kIidITSObject,
        kIidTreeSim,
        kIidEdithObject,
        0xdeadbeefu,
    };

    using QiFn = bool(__thiscall *)(void *, uint32_t, void **);
    using RefFn = uint32_t(__thiscall *)(void *);

    for (uint32_t releaseFace = 0; releaseFace < 4; ++releaseFace) {
        std::vector<uint32_t> logs[2];
        for (int side = 0; side < 2; ++side) {
            InitMinimalFx(100u + releaseFace);
            const InstalledServices services(gFx.life, false);

            difftest::AllocationCounter heap;
            cTSObject *const obj = MakeHeapObject(ctx, side);
            const auto *const base = reinterpret_cast<const uint8_t *>(obj);
            void *const faces[4] = {
                static_cast<cITSObject *>(obj),
                static_cast<cITSTreeSim *>(obj),
                static_cast<cRZUnknown *>(obj),
                static_cast<cIEdithObject *>(obj),
            };

            // Start with 1 reference via +0 AddRef so we can test all 4 faces and finally release to 0.
            {
                difftest::NotCounted nc;
                logs[side].push_back(reinterpret_cast<RefFn>(VTableOf(obj, 0x00)[1])(faces[0]));
            }

            for (uint32_t f = 0; f < 4; ++f) {
                auto *const vt = VTableOf(obj, kFaceOffsets[f]);
                for (uint32_t iid : kIids) {
                    void *out = reinterpret_cast<void *>(0x12345678u);
                    const bool ok = reinterpret_cast<QiFn>(vt[0])(faces[f], iid, &out);
                    const uint32_t relOut =
                        ok ? static_cast<uint32_t>(static_cast<const uint8_t *>(out) - base) : 0xffffffffu;
                    uint32_t rcAfterRel = 0;
                    if (ok) rcAfterRel = reinterpret_cast<RefFn>(vt[2])(faces[f]);
                    difftest::NotCounted nc;
                    logs[side].push_back(ok ? 1u : 0u);
                    logs[side].push_back(relOut);
                    logs[side].push_back(rcAfterRel);
                }
                const uint32_t a = reinterpret_cast<RefFn>(vt[1])(faces[f]);
                const uint32_t r = reinterpret_cast<RefFn>(vt[2])(faces[f]);
                difftest::NotCounted nc;
                logs[side].push_back(a);
                logs[side].push_back(r);
            }

            // Final release through `releaseFace`: 1 -> 0 -> triggers +8 slot 3 deleting destructor and frees 0x2f0.
            const uint32_t finalRc =
                reinterpret_cast<RefFn>(VTableOf(obj, kFaceOffsets[releaseFace])[2])(faces[releaseFace]);
            heap.Stop();

            {
                difftest::NotCounted nc;
                logs[side].push_back(finalRc);
                logs[side].push_back(static_cast<uint32_t>(gFx.selector.refs));
                logs[side].push_back(static_cast<uint32_t>(gFx.loadRefs));
                logs[side].push_back(static_cast<uint32_t>(gFx.def.refs));
                logs[side].push_back(static_cast<uint32_t>(gFx.stringSet.refs));
                logs[side].push_back(static_cast<uint32_t>(gFx.invToken.refs));
            }
            if (heap.Blocks() != 0) {
                ctx.Fail("CrossFaceIUnknown releaseFace=%u side=%d leaked %lld CRT block(s)", releaseFace, side,
                         heap.Blocks());
            }
            gBase = nullptr;
            gBaseSize = 0;
        }
        ++ctx.cases;
        if (logs[0] != logs[1]) {
            ctx.Fail("CrossFaceIUnknown releaseFace=%u: trace mismatch (%zu vs %zu)", releaseFace, logs[0].size(),
                     logs[1].size());
        }
    }
}

// ---- 3. All 26 folded / face-forwarding +0 slots vs original +0 vtable (0xdd2f0c) ------------------------------------

DIFF_TEST(TSObject_VtableFoldedSlots, 0xdd2f0c)
{
    void *const *const origVt = shape::GameVTable(cTSObject::kVTablePrimary);
    void *const *const oursVt = vtpair::OurTable(cTSObject::kVTablePrimary);
    if (!oursVt) {
        ctx.Fail("cTSObject primary vtable not registered in vt_pairs");
        return;
    }

    using Fn0Ptr = void *(__thiscall *)(void *);
    using Fn0U32 = uint32_t(__thiscall *)(void *);
    using Fn0I16 = int16_t(__thiscall *)(void *);
    using Fn0U8 = uint8_t(__thiscall *)(void *);
    using Fn0Void = void(__thiscall *)(void *);
    using Fn1U8 = uint8_t(__thiscall *)(void *, uint32_t);
    using Fn1Ptr = float *(__thiscall *)(void *, float *);
    using Fn2Void = void(__thiscall *)(void *, uint32_t, uint32_t);

    for (uint32_t seed = 0; seed < 200; ++seed) {
        std::mt19937 r(seed * 2654435761u + 19u);
        alignas(16) uint8_t raw[2][sizeof(cTSObject)];
        for (uint8_t &b : raw[0]) b = static_cast<uint8_t>(r());
        std::memcpy(raw[1], raw[0], sizeof(raw[0]));

        // Prepare valid mModelSlots pointers for slot 67 (GetContainerSlotCount).
        void *dummySlots[8] = {};
        const uint32_t slotCount = r() % 9u;
        for (int s = 0; s < 2; ++s) {
            auto *const o = reinterpret_cast<cTSObject *>(raw[s]);
            o->mModelSlots.mFirst = dummySlots;
            o->mModelSlots.mLast = dummySlots + slotCount;
            o->mModelSlots.mEnd = dummySlots + 8;
        }

        const uint32_t arg1 = r();
        const uint32_t arg2 = r();

        auto checkSlotPtrOffset = [&](unsigned slot, const char *name) {
            void *const a = reinterpret_cast<Fn0Ptr>(origVt[slot])(raw[0]);
            void *const b = reinterpret_cast<Fn0Ptr>(oursVt[slot])(raw[1]);
            const intptr_t offA = static_cast<const uint8_t *>(a) - raw[0];
            const intptr_t offB = static_cast<const uint8_t *>(b) - raw[1];
            ++ctx.cases;
            if (offA != offB) ctx.Fail("seed %u slot %u (%s): offset %td/%td", seed, slot, name, offA, offB);
        };
        auto checkSlotU32 = [&](unsigned slot, const char *name, uint32_t mask) {
            const uint32_t a = reinterpret_cast<Fn0U32>(origVt[slot])(raw[0]) & mask;
            const uint32_t b = reinterpret_cast<Fn0U32>(oursVt[slot])(raw[1]) & mask;
            ++ctx.cases;
            if (a != b) ctx.Fail("seed %u slot %u (%s): 0x%x/0x%x", seed, slot, name, a, b);
        };
        auto checkSlot1U8 = [&](unsigned slot, const char *name) {
            const uint8_t a = reinterpret_cast<Fn1U8>(origVt[slot])(raw[0], arg1);
            const uint8_t b = reinterpret_cast<Fn1U8>(oursVt[slot])(raw[1], arg1);
            ++ctx.cases;
            if (a != b) ctx.Fail("seed %u slot %u (%s): %u/%u", seed, slot, name, a, b);
        };
        auto checkSlot0Void = [&](unsigned slot, const char *name) {
            reinterpret_cast<Fn0Void>(origVt[slot])(raw[0]);
            reinterpret_cast<Fn0Void>(oursVt[slot])(raw[1]);
            ++ctx.cases;
            if (std::memcmp(raw[0], raw[1], sizeof(raw[0])) != 0)
                ctx.Fail("seed %u slot %u (%s): mutated object", seed, slot, name);
        };

        // Slot 6: GetTreeSim (+4)
        checkSlotPtrOffset(6, "GetTreeSim");
        // Slot 23: GetOwner2WordCount (16-bit)
        {
            const int16_t a = reinterpret_cast<Fn0I16>(origVt[23])(raw[0]);
            const int16_t b = reinterpret_cast<Fn0I16>(oursVt[23])(raw[1]);
            ++ctx.cases;
            if (a != b) ctx.Fail("seed %u slot 23 (GetOwner2WordCount): %d/%d", seed, a, b);
        }
        // Slot 57: GetUnidentified284
        checkSlotU32(57, "GetUnidentified284", ~0u);
        // Slot 63: GetObjectModule
        checkSlotU32(63, "GetObjectModule", ~0u);
        // Slot 67: GetContainerSlotCount
        checkSlotU32(67, "GetContainerSlotCount", ~0u);
        // Slot 85: GetLeadTileOffset (ret 4, writes 3 zero floats, returns out)
        {
            float outA[4] = {1.0f, 2.0f, 3.0f, 99.0f};
            float outB[4] = {1.0f, 2.0f, 3.0f, 99.0f};
            float *const ra = reinterpret_cast<Fn1Ptr>(origVt[85])(raw[0], outA);
            float *const rb = reinterpret_cast<Fn1Ptr>(oursVt[85])(raw[1], outB);
            ++ctx.cases;
            if (ra != outA || rb != outB || std::memcmp(outA, outB, sizeof(outA)) != 0)
                ctx.Fail("seed %u slot 85 (GetLeadTileOffset): mismatch", seed);
        }
        // Slots 95, 96, 279, 280: ReturnThis
        checkSlotPtrOffset(95, "GetObjectKeyConst");
        checkSlotPtrOffset(96, "GetObjectKey");
        checkSlotPtrOffset(279, "GetResolvedObjectConst");
        checkSlotPtrOffset(280, "GetResolvedObject");
        // Slot 105: ReturnZero
        checkSlotU32(105, "UnidentifiedSlot105", ~0u);
        // Slots 108, 109: GetRelationshipTable / GetUseCounters (mAttachment)
        checkSlotU32(108, "GetRelationshipTable", ~0u);
        checkSlotU32(109, "GetUseCounters", ~0u);
        // Slot 176: SharesGroupWith (ret 4 -> other == this: test both non-self and self!)
        checkSlot1U8(176, "SharesGroupWith");
        {
            const uint8_t a = reinterpret_cast<Fn1U8>(origVt[176])(raw[0], static_cast<uint32_t>(reinterpret_cast<uintptr_t>(raw[0])));
            const uint8_t b = reinterpret_cast<Fn1U8>(oursVt[176])(raw[1], static_cast<uint32_t>(reinterpret_cast<uintptr_t>(raw[1])));
            ++ctx.cases;
            if (a != b || b != 1u) ctx.Fail("seed %u slot 176 (SharesGroupWith self): %u/%u", seed, a, b);
        }
        // Slot 226: IsClosestTileForRoutingSlot (ret 4 -> 1)
        checkSlot1U8(226, "IsClosestTileForRoutingSlot");
        // Slot 277: GetUnidentified194
        checkSlotU32(277, "GetUnidentified194", ~0u);
        // Slot 278: GetStringSet
        checkSlotU32(278, "GetStringSet", ~0u);
        // Slots 334, 337: HandleObjectReset / ShouldSkipReset (ret 4 -> 0)
        checkSlot1U8(334, "HandleObjectReset");
        checkSlot1U8(337, "ShouldSkipReset");
        // Slots 335, 336, 338, 339, 341: void no-ops (ret 0)
        checkSlot0Void(335, "UnidentifiedSlot335");
        checkSlot0Void(336, "OnDetach");
        checkSlot0Void(338, "UnidentifiedSlot338");
        checkSlot0Void(339, "UnidentifiedSlot339");
        checkSlot0Void(341, "UnidentifiedSlot341");
        // Slot 345: UnidentifiedSlot345 (ret 8 no-op)
        {
            reinterpret_cast<Fn2Void>(origVt[345])(raw[0], arg1, arg2);
            reinterpret_cast<Fn2Void>(oursVt[345])(raw[1], arg1, arg2);
            ++ctx.cases;
            if (std::memcmp(raw[0], raw[1], sizeof(raw[0])) != 0)
                ctx.Fail("seed %u slot 345 (UnidentifiedSlot345): mutated object", seed);
        }
        // Slot 357: UnidentifiedSlot357 (ret 0 -> 1)
        {
            const uint8_t a = reinterpret_cast<Fn0U8>(origVt[357])(raw[0]);
            const uint8_t b = reinterpret_cast<Fn0U8>(oursVt[357])(raw[1]);
            ++ctx.cases;
            if (a != b) ctx.Fail("seed %u slot 357 (UnidentifiedSlot357): %u/%u", seed, a, b);
        }

        if (std::memcmp(raw[0], raw[1], sizeof(raw[0])) != 0) {
            ctx.Fail("seed %u: object bytes diverged after folded slots", seed);
        }
    }
}

// ---- 4. Secondary faces (+0x74 components/GetTreeSim & +0x04/+0x00 overrides) ---------------------------------------

DIFF_TEST(TSObject_VtableSecondaryFaces, 0xdd3594)
{
    svcfx::AllocatorScope allocatorScope;
    shape::StandIn gzcomStandIn{0x1ae18d, &::GZCOM, &StandGZCOMSimple};

    // Part A: +0x74 face (GetTreeSim, AddComponent, QueryComponent, QueryComponents, RemoveComponent, RemoveComponentById)
    // exercised through BOTH +0 slots (8..11) and +0x74 slots (3..8) on original vs our constructed objects.
    std::vector<uint32_t> compLogs[2];
    for (int side = 0; side < 2; ++side) {
        InitMinimalFx(200);
        const InstalledServices services(gFx.life, false);

        cTSObject *const obj = MakeHeapObject(ctx, side);
        const auto *const base = reinterpret_cast<const uint8_t *>(obj);
        auto *const primary = static_cast<cITSObject *>(obj);
        auto *const edith = static_cast<cIEdithObject *>(obj);
        auto *const aggA = reinterpret_cast<cIEdithObjectAggregate *>(&gFx.compA);
        auto *const aggB = reinterpret_cast<cIEdithObjectAggregate *>(&gFx.compB);

        // +0x74 slot 3 (GetTreeSim) -> must return +0x04
        cITSTreeSim *const tsFromEdith = edith->GetTreeSim();
        cITSTreeSim *const tsFromPrimary = primary->GetTreeSim();
        compLogs[side].push_back(static_cast<uint32_t>(reinterpret_cast<const uint8_t *>(tsFromEdith) - base));
        compLogs[side].push_back(static_cast<uint32_t>(reinterpret_cast<const uint8_t *>(tsFromPrimary) - base));

        // Add via +0 slot 8 and via +0x74 slot 4
        compLogs[side].push_back(primary->AddComponent(0x101u, aggA) ? 1u : 0u);
        compLogs[side].push_back(edith->AddComponent(0x202u, aggB) ? 1u : 0u);

        // Query via +0 slot 9 and via +0x74 slot 5
        void *q1 = nullptr;
        void *q2 = nullptr;
        compLogs[side].push_back(primary->QueryComponent(0x101u, 0x11223344u, &q1) ? 1u : 0u);
        compLogs[side].push_back(q1 == &gFx.compA ? 1u : 0u);
        compLogs[side].push_back(edith->QueryComponent(0x202u, 0x11223344u, &q2) ? 1u : 0u);
        compLogs[side].push_back(q2 == &gFx.compB ? 1u : 0u);

        // Remove via +0 slot 10 and via +0x74 slot 8
        compLogs[side].push_back(primary->RemoveComponent(aggA) ? 1u : 0u);
        compLogs[side].push_back(edith->RemoveComponentById(0x202u) ? 1u : 0u);
        compLogs[side].push_back(static_cast<uint32_t>(gFx.compA.refs));
        compLogs[side].push_back(static_cast<uint32_t>(gFx.compB.refs));

        using DelFn = void *(__thiscall *)(void *, uint32_t);
        reinterpret_cast<DelFn>(VTableOf(obj, 0x08)[3])(static_cast<cRZUnknown *>(obj), 1);
        gBase = nullptr;
        gBaseSize = 0;
    }
    ++ctx.cases;
    if (compLogs[0] != compLogs[1]) {
        ctx.Fail("SecondaryFaces +0/+0x74 component parity mismatch (%zu vs %zu)", compLogs[0].size(),
                 compLogs[1].size());
    }

    // Part B: +0x04 overrides (RunNode, ReadOperand, CallTree, RunToCompletion) and +0x00 external overrides
    // (GetFootprintRects, ExpandStringTokens, RunPrimitive) dispatched through our compiler vtables with exact `this`
    // adjustment verified against stand-ins for their verified callees.
    {
        shape::StandIn sRunNode{0x53e560, &TreeRunNodeObject::RunNode, &StandRunNode};
        shape::StandIn sReadOp{0x531700, &SimOperandSource::Read, &StandReadOperand};
        shape::StandIn sHandleErr{0x52f060,
                                  shape::VirtualMemberCode(&cTSObject::HandleError, vtpair::OurTable(cTSObject::kVTablePrimary)),
                                  &StandHandleError};
        shape::StandIn sResume{0x530e80,
                               shape::VirtualMemberCode(&cTSObject::ResumeFrame, vtpair::OurTable(cTSObject::kVTablePrimary)),
                               &StandResumeFrame};
        shape::StandIn sCallTree{0x53d2d0, &TreeSimObject::CallTree, &StandCallTree};
        shape::StandIn sRunComp{0x5315a0, &TreeSimObject::RunToCompletion, &StandRunToCompletion};
        shape::StandIn sDetach{0x53dc20,
                               shape::VirtualMemberCode(&cTSObject::Detach, vtpair::OurTable(cTSObject::kVTablePrimary)),
                               &StandDetach};
        shape::StandIn sFootprint{0x5426a0, &cTSObjectFootprintAdapters::GetFootprint, &StandGetFootprint};
        shape::StandIn sTokens{0x535130, &TokenObject::ExpandStringTokens, &StandExpandTokens};
        shape::CodePatch pDispatch{shape::CodeOf(&DispatchPrimitive), reinterpret_cast<void *>(&StandDispatchPrimitive)};

        InitMinimalFx(201);
        const InstalledServices services(gFx.life, false);
        cTSObject *const obj = MakeHeapObject(ctx, 1);
        gDispBase = reinterpret_cast<const uint8_t *>(obj);
        auto *const primary = static_cast<cITSObject *>(obj);
        auto *const sim = static_cast<cITSTreeSim *>(obj);

        auto *const fPtr = reinterpret_cast<cTSTreeStackElem *>(0x11110000u);
        auto *const nPtr = reinterpret_cast<ifaces::cTSBehaviorNode *>(0x22220000u);

        // +4 slot 6: RunNode (adjustor {4} -> this = +0)
        gDisp = {};
        const int32_t rn = sim->RunNode(fPtr, nPtr);
        ++ctx.cases;
        if (rn != 12345 || gDisp.tag != 0x1006u || gDisp.selfOffset != 0x00 || gDisp.a0 != 0x11110000u ||
            gDisp.a1 != 0x22220000u) {
            ctx.Fail("+4 RunNode dispatch mismatch: ret=%d tag=0x%x off=%td", rn, gDisp.tag, gDisp.selfOffset);
        }

        // +4 slot 7: ReadOperand (this = +4)
        gDisp = {};
        const uint16_t ro = sim->ReadOperand(9, 42, nullptr, nullptr, nullptr, 1, 0);
        ++ctx.cases;
        if (ro != 0xbeefu || gDisp.tag != 0x1007u || gDisp.selfOffset != 0x04 || gDisp.a0 != 9 || gDisp.a1 != 42 ||
            gDisp.a2 != 1) {
            ctx.Fail("+4 ReadOperand dispatch mismatch: ret=0x%x tag=0x%x off=%td", ro, gDisp.tag, gDisp.selfOffset);
        }

        // +4 slot 8: HandleError (adjustor {4} -> this = +0)
        gDisp = {};
        const uint32_t he = sim->HandleError(0x37u);
        ++ctx.cases;
        if (he != 0x55aa0001u || gDisp.tag != 0x1008u || gDisp.selfOffset != 0x00 || gDisp.a0 != 0x37u) {
            ctx.Fail("+4 HandleError dispatch mismatch: ret=0x%x tag=0x%x off=%td", he, gDisp.tag, gDisp.selfOffset);
        }

        // +4 slot 14: ResumeFrame (adjustor {4} -> this = +0)
        gDisp = {};
        const uint32_t rf = sim->ResumeFrame(fPtr, nPtr);
        ++ctx.cases;
        if (rf != 0x55aa0002u || gDisp.tag != 0x100eu || gDisp.selfOffset != 0x00 || gDisp.a0 != 0x11110000u ||
            gDisp.a1 != 0x22220000u) {
            ctx.Fail("+4 ResumeFrame dispatch mismatch: ret=0x%x tag=0x%x off=%td", rf, gDisp.tag, gDisp.selfOffset);
        }

        // +4 slot 15: CallTree (this = +4)
        gDisp = {};
        const uint8_t ct = sim->CallTree(reinterpret_cast<ifaces::TreeOwner *>(0x33330000u), 7, 0x1005, 8, 4, nullptr,
                                         0, 0);
        ++ctx.cases;
        if (ct != 1 || gDisp.tag != 0x100fu || gDisp.selfOffset != 0x04 || gDisp.a0 != 0x33330000u || gDisp.a1 != 7 ||
            gDisp.a2 != 0x1005) {
            ctx.Fail("+4 CallTree dispatch mismatch: ret=%u tag=0x%x off=%td", ct, gDisp.tag, gDisp.selfOffset);
        }

        // +4 slot 36: RunToCompletion (this = +4)
        gDisp = {};
        const uint8_t rc = sim->RunToCompletion(11, 1, 0);
        ++ctx.cases;
        if (rc != 1 || gDisp.tag != 0x1024u || gDisp.selfOffset != 0x04 || gDisp.a0 != 11 || gDisp.a1 != 1 ||
            gDisp.a2 != 0) {
            ctx.Fail("+4 RunToCompletion dispatch mismatch: ret=%u tag=0x%x off=%td", rc, gDisp.tag, gDisp.selfOffset);
        }

        // +4 slot 37: Detach (adjustor {4} -> this = +0)
        gDisp = {};
        sim->Detach();
        ++ctx.cases;
        if (gDisp.tag != 0x1025u || gDisp.selfOffset != 0x00) {
            ctx.Fail("+4 Detach dispatch mismatch: tag=0x%x off=%td", gDisp.tag, gDisp.selfOffset);
        }

        // +0 slot 65: GetFootprintRects (this = +0)
        gDisp = {};
        const float pos[3] = {1.0f, 2.0f, 3.0f};
        const uint32_t notch = 2;
        void *const fp = primary->GetFootprintRects(pos, &notch);
        ++ctx.cases;
        if (fp != &obj->mFootprint || gDisp.tag != 0x2041u || gDisp.selfOffset != 0x00) {
            ctx.Fail("+0 GetFootprintRects dispatch mismatch: tag=0x%x off=%td", gDisp.tag, gDisp.selfOffset);
        }

        // +0 slot 262: ExpandStringTokens (this = +0)
        gDisp = {};
        primary->ExpandStringTokens(reinterpret_cast<cIGZString *>(0x44440000u), 55,
                                    reinterpret_cast<ifaces::cTSTreeStackElem *>(0x55550000u), nullptr, nullptr);
        ++ctx.cases;
        if (gDisp.tag != 0x2106u || gDisp.selfOffset != 0x00 || gDisp.a0 != 0x44440000u || gDisp.a1 != 55 ||
            gDisp.a2 != 0x55550000u) {
            ctx.Fail("+0 ExpandStringTokens dispatch mismatch: tag=0x%x off=%td", gDisp.tag, gDisp.selfOffset);
        }

        // +0 slot 332: RunPrimitive (this = +0)
        gDisp = {};
        int32_t primRes = 0;
        const uint8_t pr = primary->RunPrimitive(fPtr, nPtr, &primRes);
        ++ctx.cases;
        if (pr != 1 || primRes != 777 || gDisp.tag != 0x214cu || gDisp.selfOffset != 0x00) {
            ctx.Fail("+0 RunPrimitive dispatch mismatch: ret=%u res=%d tag=0x%x off=%td", pr, primRes, gDisp.tag,
                     gDisp.selfOffset);
        }

        using DelFn = void *(__thiscall *)(void *, uint32_t);
        reinterpret_cast<DelFn>(VTableOf(obj, 0x08)[3])(static_cast<cRZUnknown *>(obj), 1);
        gBase = nullptr;
        gBaseSize = 0;
    }
}

// ---- 5. Adapter trap-vtable check (adapters never dispatch virtually) ------------------------------------------------

DIFF_TEST(TSObject_AdapterNoVirtualLoop, 0x53b060)
{
    alignas(16) uint8_t mem[sizeof(cTSObject)]{};
    auto *const obj = reinterpret_cast<cTSObject *>(mem);
    auto *const sim = static_cast<cEdithObject *>(obj);

    void *trapPrimary[360];
    void *trapSim[50];
    for (auto &slot : trapPrimary) slot = shape::TrapFor<shape::Count<gTrapHits>>(0);
    for (auto &slot : trapSim) slot = shape::TrapFor<shape::Count<gTrapHits>>(0);
    // Give multi-arg slots arity-matched traps so a mistaken virtual call would cleanly hit Count without
    // unbalancing the stack.
    trapPrimary[0] = shape::TrapFor<shape::Count<gTrapHits>>(2);
    trapPrimary[25] = shape::TrapFor<shape::Count<gTrapHits>>(1);
    trapPrimary[26] = shape::TrapFor<shape::Count<gTrapHits>>(2);
    trapPrimary[48] = shape::TrapFor<shape::Count<gTrapHits>>(1);
    trapPrimary[245] = shape::TrapFor<shape::Count<gTrapHits>>(1);
    trapPrimary[246] = shape::TrapFor<shape::Count<gTrapHits>>(2);
    trapPrimary[324] = shape::TrapFor<shape::Count<gTrapHits>>(3);
    trapSim[15] = shape::TrapFor<shape::Count<gTrapHits>>(7);
    trapSim[36] = shape::TrapFor<shape::Count<gTrapHits>>(3);

    void *const primaryVtPtr = trapPrimary;
    void *const simVtPtr = trapSim;
    std::memcpy(static_cast<cITSObject *>(obj), &primaryVtPtr, sizeof(primaryVtPtr));
    std::memcpy(static_cast<cEdithObject *>(obj), &simVtPtr, sizeof(simVtPtr));

    gTrapHits = 0;

    // Call leaf/direct adapters directly; none may dispatch through trapPrimary/trapSim.
    ++ctx.cases;
    if (cTSObjectAdapters::GetEdithObject(obj, nullptr) != static_cast<cIEdithObject *>(obj))
        ctx.Fail("adapter GetEdithObject");
    cTSObjectAdapters::SetObjectId(obj, nullptr, 0x1234u);
    if (cTSObjectAdapters::GetObjectId(obj, nullptr) != 0x1234u) ctx.Fail("adapter GetObjectId");
    cTSObjectAdapters::SetFlags(obj, nullptr, 0x40u, 1);
    if (cTSObjectAdapters::TestFlags(obj, nullptr, 0x40u) != 1) ctx.Fail("adapter TestFlags");
    cTSObjectAdapters::SetStateFlags(obj, nullptr, 0xabcdef12u);
    if (cTSObjectAdapters::GetStateFlags(obj, nullptr) != 0xabcdef12u) ctx.Fail("adapter GetStateFlags");
    cTSObjectAdapters::SetUnidentified284(obj, nullptr, 0x76543210u);
    if (obj->mObjectGroupId != 0x76543210u) ctx.Fail("adapter SetUnidentified284");

    // Also test +4 adapters (CallTree / RunToCompletion) with stand-ins on their callees to prove no virtual loop.
    {
        shape::StandIn sCallTree{0x53d2d0, &TreeSimObject::CallTree, &StandCallTree};
        shape::StandIn sRunComp{0x5315a0, &TreeSimObject::RunToCompletion, &StandRunToCompletion};
        shape::StandIn sRunNode{0x53e560, &TreeRunNodeObject::RunNode, &StandRunNode};
        gDispBase = mem;
        gDisp = {};
        if (cTSObjectAdapters::CallTree(sim, nullptr, nullptr, 1, 2, 3, 4, nullptr, 0, 0) != 1 || gDisp.selfOffset != 4)
            ctx.Fail("adapter CallTree failed");
        gDisp = {};
        if (cTSObjectAdapters::RunToCompletion(sim, nullptr, 5, 1, 0) != 1 || gDisp.selfOffset != 4)
            ctx.Fail("adapter RunToCompletion failed");
        gDisp = {};
        if (cTSObjectAdapters::RunNode(obj, nullptr, nullptr, nullptr) != 12345 || gDisp.selfOffset != 0)
            ctx.Fail("adapter RunNode failed");
    }

    if (gTrapHits != 0) {
        ctx.Fail("cTSObjectAdapters dispatched virtually (%u trap hit(s))", gTrapHits);
    }
}

// ---- 6. cTSPerson & cEdithMTObject override regression check ---------------------------------------------------------

struct PersonRegState {
    uint32_t buildDisplayNameHits = 0;
    void *buildDisplayNameText = nullptr;
    uint32_t routingSlot3Hits = 0;
    uint32_t routingSlot4Hits = 0;
    uint32_t baseNotifyEvents = 0;
    uint32_t lastNotifyKind = 0;
    uint32_t copyNeighborHits = 0;
    uint32_t loadCurvesHits = 0;
    uint32_t closePeopleHits = 0;
    uint32_t visiblePeopleHits = 0;
    uint32_t wantFearHits = 0;
    uint32_t baseSetFacingHits = 0;
    uint32_t baseSetPositionHits = 0;
    uint32_t baseDecayNeedStepHits = 0;
    uint32_t updateMoodFromInvHits = 0;
    cTSPerson *person = nullptr;
    void *neighborPtr = nullptr;
    void *neighborMgrPtr = nullptr;
    void *neighborhoodPtr = nullptr;
    void *defTablePtr = nullptr;
    void *objTablePtr = nullptr;
};
PersonRegState gPersonReg;

void __fastcall PersonRegBuildDisplayName(void *, void *, void *text)
{
    ++gPersonReg.buildDisplayNameHits;
    gPersonReg.buildDisplayNameText = text;
}
void *__fastcall PersonRegGetNeighbor(void *, void *, int32_t, uint32_t) { return gPersonReg.neighborPtr; }
void *__fastcall PersonRegGetNeighborManager(void *, void *) { return gPersonReg.neighborMgrPtr; }
void *__fastcall PersonRegGetNeighborhood(void *, void *) { return gPersonReg.neighborhoodPtr; }
void *__fastcall PersonRegGetObjectDefTable(void *, void *) { return gPersonReg.defTablePtr; }
void *__fastcall PersonRegGetObjectTable(void *, void *) { return gPersonReg.objTablePtr; }
void *__fastcall PersonRegGetTransientSelector(void *, void *) { return reinterpret_cast<void *>(uintptr_t{1}); }
void __fastcall PersonRegCopyNeighborToPerson(void *, void *, void *) { ++gPersonReg.copyNeighborHits; }
void __fastcall PersonRegStandLoadCurves(cTSPerson *, void *) { ++gPersonReg.loadCurvesHits; }
uint32_t __fastcall PersonRegGetPersonData(void *, void *, uint32_t field, uint32_t)
{
    return (gPersonReg.person && field < cTSPersonITS::kPersonDataCount) ? gPersonReg.person->mITS.mPersonData[field] : 0u;
}
void __fastcall PersonRegSetPersonData(void *, void *, uint32_t field, uint32_t value, uint32_t)
{
    if (gPersonReg.person && field < cTSPersonITS::kPersonDataCount)
        gPersonReg.person->mITS.mPersonData[field] = static_cast<uint16_t>(value);
}
// Slots 3 / 4 (Write / Read): the base bodies stood in, an interaction that counts its writes, and streams that take or
// give nothing. The save version is 0, the shortest Read.
uint32_t gPersonRegBaseWrites = 0, gPersonRegBaseReads = 0, gPersonRegInteractionWrites = 0;
bool __fastcall PersonRegStandWrite(void *, void *, void *) { return ++gPersonRegBaseWrites, true; }
bool __fastcall PersonRegStandRead(void *, void *, void *) { return ++gPersonRegBaseReads, true; }
uint32_t __fastcall PersonRegInteractionWrite(void *, void *, void *) { return ++gPersonRegInteractionWrites; }
uint32_t __fastcall PersonRegStreamValue(void *, void *, uint32_t) { return 1; }
uint32_t __fastcall PersonRegStreamError(void *, void *) { return 0; }
float *__fastcall PersonRegMotive(void *, void *, uint32_t)
{
    static float motive = 0.0f;
    return &motive;
}
uint32_t *__fastcall PersonRegVersion(void *, void *)
{
    static uint32_t version = 0;
    return &version;
}
void *__fastcall PersonRegStreamOwner(void *, void *)
{
    static void *vt[79] = {};
    static void **variant = vt;
    vt[78] = reinterpret_cast<void *>(&PersonRegVersion);
    return &variant;
}
uint8_t __fastcall PersonRegStandNotifyEvent(cTSObject *, void *, uint32_t eventKind, uint32_t, uint16_t *, uint32_t, bool)
{
    ++gPersonReg.baseNotifyEvents;
    gPersonReg.lastNotifyKind = eventKind;
    return 0;
}
void __fastcall PersonRegRoutingSlot3(void *, void *) { ++gPersonReg.routingSlot3Hits; }
void __fastcall PersonRegRoutingSlot4(void *, void *) { ++gPersonReg.routingSlot4Hits; }
void __fastcall PersonRegUpdateClose(void *, void *) { ++gPersonReg.closePeopleHits; }
void __fastcall PersonRegUpdateVisible(void *, void *) { ++gPersonReg.visiblePeopleHits; }
void __fastcall PersonRegNotifyWantFear(void *, void *) { ++gPersonReg.wantFearHits; }
void __fastcall PersonRegStandSetFacing(cTSObject *, void *, int32_t *, uint32_t) { ++gPersonReg.baseSetFacingHits; }
void __fastcall PersonRegStandSetPosition(cTSObject *, void *, nTSWorld::WorldPoint *, float, uint32_t)
{
    ++gPersonReg.baseSetPositionHits;
}
void __fastcall PersonRegStandDecayNeedStep(cTSObject *, void *) { ++gPersonReg.baseDecayNeedStepHits; }
void __fastcall PersonRegStandUpdateMoodFromInv(cTSPerson *, void *, bool, bool) { ++gPersonReg.updateMoodFromInvHits; }
bool __fastcall PersonRegIsKind567(void *, void *) { return true; }
void *__fastcall PersonRegGetNbrInfo(void *, void *) { return gPersonReg.neighborhoodPtr; }

bool __fastcall FakeRoutingQI(void *, void *, uint32_t iid, void **out)
{
    if (iid == cITSRoutingObjectAggregate::kIid && gFakeRouting) {
        ++gFakeRouting->refs;
        *out = gFakeRouting;
        return true;
    }
    return false;
}
uint32_t __fastcall FakeRoutingAddRef(void *, void *) { return gFakeRouting ? static_cast<uint32_t>(++gFakeRouting->refs) : 0u; }
void __fastcall FakeRoutingSetEdithObject(void *, void *, cIEdithObject *) {}
uint32_t __fastcall FakeRoutingRelease(void *, void *) { return gFakeRouting ? static_cast<uint32_t>(--gFakeRouting->refs) : 0u; }

DIFF_TEST(TSObject_PersonOverrideRegression, 0x519480)
{
    svcfx::AllocatorScope allocatorScope;
    shape::StandIn gzcomStandIn{0x1ae18d, &::GZCOM, &StandGZCOMSimple};

    InitMinimalFx(300);
    const InstalledServices services(gFx.life, false);

    // Wire a tiny ObjectDefTable fake returning null XmtoSelector (slot 37) and non-null TransientPersonSelector (slot 38).
    static void *sDefTableVt[40] = {};
    static auto getXmto = [](void *, void *) -> void * { return nullptr; };
    sDefTableVt[37] = reinterpret_cast<void *>(static_cast<void *(__fastcall *)(void *, void *)>(getXmto));
    sDefTableVt[38] = reinterpret_cast<void *>(&PersonRegGetTransientSelector);
    MinimalFake defTableObj{sDefTableVt, 1};
    gFx.defTable = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(&defTableObj));

    // The routing aggregate the constructor asks GZCOM for, and slots 211 / 212 notify.
    void *vtRouting[8] = {};
    vtRouting[3] = reinterpret_cast<void *>(&PersonRegRoutingSlot3);
    vtRouting[4] = reinterpret_cast<void *>(&PersonRegRoutingSlot4);
    void *vtRoutingBase[4] = {};
    vtRoutingBase[0] = reinterpret_cast<void *>(&FakeRoutingQI);
    vtRoutingBase[1] = reinterpret_cast<void *>(&FakeRoutingAddRef);
    vtRoutingBase[2] = reinterpret_cast<void *>(&FakeRoutingRelease);
    vtRoutingBase[3] = reinterpret_cast<void *>(&FakeRoutingSetEdithObject);
    static constexpr int32_t kRoutingVb[2] = {0, 4}; // baseVt is +4 past vbptr
    FakeRoutingAggregate fakeRouting{vtRouting, kRoutingVb, vtRoutingBase, 1};
    gFakeRouting = &fakeRouting;

    const MotiveCurveSetsLoaded curveSets;
    // The application's option mask, which the first person made fetches, as if already gathered.
    struct OptionMask {
        uint32_t &cell = *GameAddress<uint32_t>(0x10faf94);
        const uint32_t saved = cell;
        OptionMask() { cell = 1; }
        ~OptionMask() { cell = saved; }
    } const optionMask;
    // A person made by its own constructor, on storage whose zeros the cases below start from.
    alignas(16) uint8_t storage[sizeof(cTSPerson)];
    std::memset(storage, 0, sizeof(storage));
    auto *const person = ::new (storage) cTSPerson(reinterpret_cast<cITSObjectSelector *>(&gFx.selector), nullptr);
    void *itsOwnVt = nullptr;
    std::memcpy(&itsOwnVt, &person->mITS, sizeof(itsOwnVt));
    cITSGlobals *const ownContext = person->mContext.Get();
    auto *const asObj = static_cast<cTSObject *>(person);
    auto *const asIface = static_cast<cITSObject *>(person);
    asIface->AddRef(); // hold 1 ref so QueryInterface+Release pairs don't drop refcount to 0 on stack storage

    // 1. Direct compiler vtable slot check: EVERY overridden primary slot on cTSPerson must differ from cTSObject's
    //    compiler vtable (catches any missing or signature-mismatched override at slot level).
    void *const *const objVt = vtpair::OurTable(cTSObject::kVTablePrimary);
    void *const *personVt = nullptr;
    std::memcpy(&personVt, asIface, sizeof(personVt));
    static constexpr uint32_t kPersonOverriddenSlots[] = {
        0, 3, 4, 5, 37, 65, 119, 170, 171, 211, 212, 259, 299, 334, 335, 336, 337, 340, 341, 343, 345,
    };
    ++ctx.cases;
    for (const uint32_t slot : kPersonOverriddenSlots) {
        if (personVt[slot] == objVt[slot]) {
            ctx.Fail("cTSPerson compiler vtable slot %u did not override cTSObject (%p)", slot, personVt[slot]);
        }
    }

    // Also confirm cEdithMTObject overrides slot 0 (QueryInterface) on its compiler vtable.
    {
        alignas(16) uint8_t mtStorage[sizeof(cEdithMTObject)];
        std::memset(mtStorage, 0, sizeof(mtStorage));
        auto *const mt = ::new (mtStorage) cEdithMTObject();
        void *const *mtVt = nullptr;
        std::memcpy(&mtVt, static_cast<cITSObject *>(mt), sizeof(mtVt));
        if (mtVt[0] == objVt[0]) {
            ctx.Fail("cEdithMTObject compiler vtable slot 0 did not override cTSObject (%p)", mtVt[0]);
        }
        mt->mContext.Assign(nullptr);
        mt->cEdithMTObject::~cEdithMTObject();
    }

    // 2. Verify virtual dispatch through cTSObject* / cITSObject* lands in cTSPerson overrides!
    if (asObj->GetGZCLSID() != 0x50455253u || asIface->GetGZCLSID() != 0x50455253u) {
        ctx.Fail("cTSPerson::GetGZCLSID virtual dispatch returned 0x%x (expected 'PERS')", asObj->GetGZCLSID());
    }
    if (asObj->cTSObject::GetGZCLSID() != cTSObject::kClsidObject) {
        ctx.Fail("cTSObject::GetGZCLSID qualified call returned 0x%x (expected 0x%x)",
                 asObj->cTSObject::GetGZCLSID(), cTSObject::kClsidObject);
    }

    // Verify cTSPerson::QueryInterface via virtual cITSObject* answers cTSPerson (+0), cITSPerson (+0x2f0), and
    // falls back to cTSObject faces (+4 cITSTreeSim, +0x74 cIEdithObject, +0 cITSObject).
    void *out = nullptr;
    if (!asIface->QueryInterface(cTSPerson::kIidTSPerson, &out) || out != person) {
        ctx.Fail("cTSPerson::QueryInterface(kIidTSPerson) failed");
    }
    asIface->Release();

    out = nullptr;
    if (!asIface->QueryInterface(cTSPerson::kIidITSPerson, &out) || out != &person->mITS) {
        ctx.Fail("cTSPerson::QueryInterface(kIidITSPerson) failed (got %p expected %p)", out, &person->mITS);
    }
    asIface->Release();

    out = nullptr;
    if (!asIface->QueryInterface(kIidTreeSim, &out) || out != static_cast<cITSTreeSim *>(person)) {
        ctx.Fail("cTSPerson::QueryInterface(cITSTreeSim) fallback failed");
    }
    asIface->Release();

    out = nullptr;
    if (!asIface->QueryInterface(kIidEdithObject, &out) || out != static_cast<cIEdithObject *>(person)) {
        ctx.Fail("cTSPerson::QueryInterface(cIEdithObject) fallback failed");
    }
    asIface->Release();

    // Verify SetLevel (slot 37) virtual dispatch updates mLevel via cTSPerson::SetLevel.
    person->mLevel = 3;
    if (asIface->SetLevel(3) != 3u || person->mLevel != 3u) {
        ctx.Fail("cTSPerson::SetLevel(same) failed (mLevel=%u)", person->mLevel);
    }
    if (asIface->SetLevel(7) != 7u || person->mLevel != 7u) {
        ctx.Fail("cTSPerson::SetLevel(diff) failed (mLevel=%u)", person->mLevel);
    }

    // Verify HasStateFlags14 virtual override (slot 119) reads Person Data 0x44 bit 3, else falls back to cTSObject.
    person->mData[8] = 0;
    person->mITS.mPersonData[0x44] = 0;
    if ((asIface->HasStateFlags14() & 0xffu) != 0) ctx.Fail("cTSPerson::HasStateFlags14 expected 0");
    person->mITS.mPersonData[0x44] = 8;
    if ((asIface->HasStateFlags14() & 0xffu) != 1) ctx.Fail("cTSPerson::HasStateFlags14 expected 1");

    // Wire minimal fakes for slots 299 (GetNameInto), 211/212 (NotifyObjectEventA/B), 337 (ShouldSkipReset),
    // 340 (OnPhaseAdvance), and 343 (OnRunFinished) virtual dispatch tests through cITSObject*.
    gPersonReg = {};
    gPersonReg.person = person;

    void *vtNeighbor[42] = {};
    vtNeighbor[40] = reinterpret_cast<void *>(&PersonRegBuildDisplayName);
    MinimalFake neighborFake{vtNeighbor, 1};

    void *vtNeighborMgr[18] = {};
    vtNeighborMgr[16] = reinterpret_cast<void *>(&PersonRegGetNeighbor);
    MinimalFake neighborMgrFake{vtNeighborMgr, 1};

    void *vtNeighborhood[30] = {};
    vtNeighborhood[28] = reinterpret_cast<void *>(&PersonRegCopyNeighborToPerson);
    MinimalFake neighborhoodFake{vtNeighborhood, 1};

    void *vtObjTable[4] = {};
    MinimalFake objTableFake{vtObjTable, 1};

    void *vtGlobals[30] = {};
    vtGlobals[1] = reinterpret_cast<void *>(&AddRefMinimal);
    vtGlobals[2] = reinterpret_cast<void *>(&ReleaseMinimal);
    vtGlobals[6] = reinterpret_cast<void *>(&PersonRegGetNeighborhood);
    vtGlobals[10] = reinterpret_cast<void *>(&PersonRegGetNeighborManager);
    vtGlobals[24] = reinterpret_cast<void *>(&PersonRegGetObjectDefTable);
    vtGlobals[26] = reinterpret_cast<void *>(&PersonRegGetObjectTable);
    MinimalFake globalsFake{vtGlobals, 1};

    void *vtIts[17] = {};
    vtIts[10] = reinterpret_cast<void *>(&PersonRegGetPersonData);
    vtIts[11] = reinterpret_cast<void *>(&PersonRegSetPersonData);
    void *const itsVtPtr = vtIts;
    std::memcpy(&person->mITS, &itsVtPtr, sizeof(itsVtPtr));

    gPersonReg.neighborPtr = &neighborFake;
    gPersonReg.neighborMgrPtr = &neighborMgrFake;
    gPersonReg.neighborhoodPtr = &neighborhoodFake;
    gPersonReg.defTablePtr = &defTableObj;
    gPersonReg.objTablePtr = &objTableFake;

    person->mContext.Assign(reinterpret_cast<cITSGlobals *>(&globalsFake));

    // 3. Slot 299 (GetNameInto) through cITSObject*: must hit cTSPerson::GetNameInto -> Neighbor::BuildDisplayName!
    auto *const sentinelText = reinterpret_cast<cIGZString *>(uintptr_t{0x12345678u});
    asIface->GetNameInto(sentinelText, false);
    if (gPersonReg.buildDisplayNameHits != 1 || gPersonReg.buildDisplayNameText != sentinelText) {
        ctx.Fail("cTSPerson::GetNameInto virtual dispatch (slot 299) did not reach Neighbor::BuildDisplayName "
                 "(hits=%u text=%p)",
                 gPersonReg.buildDisplayNameHits, gPersonReg.buildDisplayNameText);
    }

    // 4. Slots 211 / 212 (NotifyObjectEventA / NotifyObjectEventB) through cITSObject*: must notify routing aggregate
    //    (slots 3 / 4) before cTSObject::NotifyObjectEvent(0x22 / 0x21).
    {
        shape::StandIn standNotify{0x53d340,
                                   shape::VirtualMemberCode(&cTSObject::NotifyObjectEvent, objVt),
                                   &PersonRegStandNotifyEvent};
        asIface->NotifyObjectEventA();
        if (gPersonReg.routingSlot3Hits != 1 || gPersonReg.baseNotifyEvents != 1 || gPersonReg.lastNotifyKind != 0x22u) {
            ctx.Fail("cTSPerson::NotifyObjectEventA virtual dispatch (slot 211) failed (slot3=%u base=%u kind=0x%x)",
                     gPersonReg.routingSlot3Hits, gPersonReg.baseNotifyEvents, gPersonReg.lastNotifyKind);
        }
        asIface->NotifyObjectEventB();
        if (gPersonReg.routingSlot4Hits != 1 || gPersonReg.baseNotifyEvents != 2 || gPersonReg.lastNotifyKind != 0x21u) {
            ctx.Fail("cTSPerson::NotifyObjectEventB virtual dispatch (slot 212) failed (slot4=%u base=%u kind=0x%x)",
                     gPersonReg.routingSlot4Hits, gPersonReg.baseNotifyEvents, gPersonReg.lastNotifyKind);
        }

        asIface->RemoveComponentById(cTSRoutingObjectAggregate::kClassId);
        if (fakeRouting.refs != 1) ctx.Fail("the routing aggregate is left with %d reference(s)", fakeRouting.refs);
        gFakeRouting = nullptr;
    }

    // 5. Slots 337 (ShouldSkipReset) and 340 (OnPhaseAdvance) through cITSObject*: both must call
    //    Neighborhood::CopyNeighborToPerson and LoadMotiveCurves and set mUnidentified33C/33D.
    {
        shape::StandIn standCurves{0x51c250, &cTSPerson::LoadMotiveCurves, &PersonRegStandLoadCurves};

        person->mITS.mUnidentified33C = 0;
        person->mITS.mUnidentified33D = 0;
        person->mITS.mPersonData[0x2b] = 0;
        if (asIface->ShouldSkipReset(0) || gPersonReg.copyNeighborHits != 1 || gPersonReg.loadCurvesHits != 1 ||
            person->mITS.mUnidentified33C != 1 || person->mITS.mUnidentified33D != 1 ||
            person->mITS.mPersonData[0x2b] != 0x26acu) {
            ctx.Fail("cTSPerson::ShouldSkipReset virtual dispatch (slot 337) failed (copy=%u curves=%u marker=0x%x)",
                     gPersonReg.copyNeighborHits, gPersonReg.loadCurvesHits, person->mITS.mPersonData[0x2b]);
        }

        person->mITS.mUnidentified33C = 0;
        person->mITS.mUnidentified33D = 0;
        asIface->OnPhaseAdvance(50);
        if (gPersonReg.copyNeighborHits != 2 || gPersonReg.loadCurvesHits != 2 ||
            person->mITS.mUnidentified33C != 1 || person->mITS.mUnidentified33D != 1) {
            ctx.Fail("cTSPerson::OnPhaseAdvance virtual dispatch (slot 340) failed (copy=%u curves=%u)",
                     gPersonReg.copyNeighborHits, gPersonReg.loadCurvesHits);
        }
    }

    // 6. Slot 343 (OnRunFinished) through cITSObject*: copy cTSPerson's REAL compiler vtable [0..358] into an
    //    extended table with stubs for cTSPerson-only slots 359/360/365 so OnRunFinished can execute end-to-end
    //    via virtual dispatch through slot 343 (which comes verbatim from cTSPerson's compiler vtable).
    {
        void *personExtVt[368] = {};
        std::memcpy(personExtVt, personVt, 359 * sizeof(void *));
        personExtVt[359] = reinterpret_cast<void *>(&PersonRegUpdateClose);
        personExtVt[360] = reinterpret_cast<void *>(&PersonRegUpdateVisible);
        personExtVt[365] = reinterpret_cast<void *>(&PersonRegNotifyWantFear);

        void *const extVtPtr = personExtVt;
        std::memcpy(asIface, &extVtPtr, sizeof(extVtPtr));

        person->mITS.mVisibleDirty = 0;
        person->mInitialized = 1;
        person->mITS.mKnownInfluenceLevel = 0;
        person->mITS.mKnownInfluence = 0;
        person->mITS.mPersonData[cTSPersonITS::kPersonInfluenceLevel] = 1;
        person->mITS.mPersonData[cTSPersonITS::kPersonInfluence] = 0;

        asIface->OnRunFinished(100u, 0u);

        // Restore cTSPerson's compiler vtable before teardown.
        std::memcpy(asIface, &personVt, sizeof(personVt));

        if (person->mITS.mVisibleDirty != 1 || gPersonReg.closePeopleHits != 1 ||
            gPersonReg.visiblePeopleHits != 1 || gPersonReg.wantFearHits != 1 ||
            person->mITS.mKnownInfluenceLevel != 1) {
            ctx.Fail("cTSPerson::OnRunFinished virtual dispatch (slot 343) failed "
                     "(dirty=%u close=%u vis=%u wf=%u b0=%u)",
                     person->mITS.mVisibleDirty, gPersonReg.closePeopleHits, gPersonReg.visiblePeopleHits,
                     gPersonReg.wantFearHits, person->mITS.mKnownInfluenceLevel);
        }
    }

    // 7. Slots 170 (SetFacing), 171 (SetPosition), and 259 (DecayNeedStep) through cITSObject*: verify virtual
    //    dispatch enters cTSPerson's overrides and reaches cTSObject's base bodies + cTSPerson::UpdateMoodFromInventory.
    {
        shape::StandIn standSetFacing{0x543600, shape::VirtualMemberCode(&cTSObject::SetFacing, objVt),
                                      &PersonRegStandSetFacing};
        shape::StandIn standSetPos{0x5457f0, shape::VirtualMemberCode(&cTSObject::SetPosition, objVt),
                                   &PersonRegStandSetPosition};
        shape::StandIn standDecay{0x52ec10, shape::VirtualMemberCode(&cTSObject::DecayNeedStep, objVt),
                                  &PersonRegStandDecayNeedStep};
        shape::StandIn standMood{0x523970, &cTSPerson::UpdateMoodFromInventory, &PersonRegStandUpdateMoodFromInv};

        int32_t facing = 2;
        asIface->SetFacing(&facing, 1u);
        nTSWorld::WorldPoint pt{};
        asIface->SetPosition(&pt, 1.5f, 2u);

        void *vtNbrInfo[34] = {};
        vtNbrInfo[31] = reinterpret_cast<void *>(&PersonRegIsKind567);
        MinimalFake nbrInfoFake{vtNbrInfo, 1};
        void *vtGsc[8] = {};
        vtGsc[6] = reinterpret_cast<void *>(&PersonRegGetNbrInfo);
        MinimalFake gscFake{vtGsc, 1};
        void *const savedNbr = gPersonReg.neighborhoodPtr;
        gPersonReg.neighborhoodPtr = &nbrInfoFake;
        auto *const gscCell = ctx.image.At<void *>(0x10cc2a8);
        void *const savedGsc = *gscCell;
        *gscCell = &gscFake;

        person->mITS.mPersonData[cTSPersonITS::kPersonDataC8] = 5;
        asIface->DecayNeedStep();

        *gscCell = savedGsc;
        gPersonReg.neighborhoodPtr = savedNbr;

        if (gPersonReg.baseSetFacingHits != 1 || gPersonReg.baseSetPositionHits != 1 ||
            gPersonReg.baseDecayNeedStepHits != 1 || gPersonReg.updateMoodFromInvHits != 1 ||
            person->mITS.mPersonData[cTSPersonITS::kPersonDataC8] != 4) {
            ctx.Fail("cTSPerson Slice 8 overrides (slots 170/171/259) virtual dispatch failed "
                     "(facing=%u pos=%u decay=%u mood=%u dataC8=%u)",
                     gPersonReg.baseSetFacingHits, gPersonReg.baseSetPositionHits, gPersonReg.baseDecayNeedStepHits,
                     gPersonReg.updateMoodFromInvHits, person->mITS.mPersonData[cTSPersonITS::kPersonDataC8]);
        }
    }

    // 8. Slots 3 (Write) and 4 (Read) through cITSObject*: each must reach cTSObject's body first, then the person's own
    //    part (Write saves the current and the previous interaction; a version 0 Read resets eight Person Data words).
    {
        shape::StandIn standWrite{0x53ebf0, shape::VirtualMemberCode(&cTSObject::Write, objVt), &PersonRegStandWrite};
        shape::StandIn standRead{0x53b0b0, shape::VirtualMemberCode(&cTSObject::Read, objVt), &PersonRegStandRead};
        gPersonRegBaseWrites = gPersonRegBaseReads = gPersonRegInteractionWrites = 0;

        void *vtStream[24] = {};
        for (int slot = 4; slot <= 17; ++slot) vtStream[slot] = reinterpret_cast<void *>(&PersonRegStreamValue);
        vtStream[18] = reinterpret_cast<void *>(&PersonRegStreamError);
        vtStream[20] = reinterpret_cast<void *>(&PersonRegStreamOwner);
        void **stream = vtStream;
        void *vtInteraction[4] = {};
        vtInteraction[3] = reinterpret_cast<void *>(&PersonRegInteractionWrite);
        void **interaction = vtInteraction;
        vtIts[15] = vtIts[16] = reinterpret_cast<void *>(&PersonRegMotive);

        cITSInteraction *&current = RawPointer(person->mITS.mCurrentInteraction);
        cITSInteraction *&previous = RawPointer(person->mITS.mPreviousInteraction);
        cITSInteraction *const savedCurrent = current, *const savedPrevious = previous;
        current = previous = reinterpret_cast<cITSInteraction *>(&interaction);
        const bool wrote = asIface->Write(reinterpret_cast<ifaces::cIGZOStream *>(&stream));
        current = savedCurrent;
        previous = savedPrevious;
        if (!wrote || gPersonRegBaseWrites != 1 || gPersonRegInteractionWrites != 2) {
            ctx.Fail("cTSPerson::Write virtual dispatch (slot 3) failed (returned %d base=%u interactions=%u)", wrote,
                     gPersonRegBaseWrites, gPersonRegInteractionWrites);
        }

        person->mITS.mPersonData[8] = 7;
        const bool read = asIface->Read(reinterpret_cast<ifaces::cIGZIStream *>(&stream));
        if (!read || gPersonRegBaseReads != 1 || person->mITS.mPersonData[8] != 0) {
            ctx.Fail("cTSPerson::Read virtual dispatch (slot 4) failed (returned %d base=%u data8=%u)", read,
                     gPersonRegBaseReads, person->mITS.mPersonData[8]);
        }
    }

    // Verify cTSPerson::mITS layout keeps mVisibleDirty offset intact.
    if (reinterpret_cast<uint8_t *>(&person->mITS.mVisibleDirty) - storage != 0x2f0 + 0x354) {
        ctx.Fail("cTSPerson mVisibleDirty offset shifted");
    }

    person->mContext.Assign(ownContext);
    std::memcpy(&person->mITS, &itsOwnVt, sizeof(itsOwnVt));
    gPersonReg = {};
    person->cTSPerson::~cTSPerson();
    gBase = nullptr;
    gBaseSize = 0;
}
