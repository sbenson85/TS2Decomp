// Differential tests for cTSWinSimView (lane 261220y; src/ui/cTSWinSimView.h, 0x194 bytes):
//   +0   0xde2800 (cITSWinSceneDBShape, 33 slots)
//   +4   0xde2888 (cGZWin, 173 slots)
//   +364 0xde2b40 (cITSWinSimView, 15 slots)
//
// Helpers:
//   0x627835 cTSWinSimView::cTSWinSimView
//   0x6278bd cTSWinSimView::~cTSWinSimView
//   0x62792b cTSWinSimView deleting destructor (+4 slot 170 thunk 0x627923)
//   0x62797c cTSWinSimView::Create (factory; returns +0x16c face)
//   0x627d2b cTSWinSimView::QueryInterface (+4 thunk 0x627d6e, +364 thunk 0x627d76)
//   0x627a07 cTSWinSimView::RotateYaw (+0 slot 26, +364 slot 14 thunk 0x627a1b)
//   0x627a26 cTSWinSimView::Activate (+4 slot 4)
//   0x62877e cTSWinSimView::Teardown (+4 slot 5)
//   0x627d8c cTSWinSimView::SetAreaRect (+4 slot 63)
//   0x6279c5 cTSWinSimView::Draw (+4 slot 101)
//   0x627a83 cTSWinSimView::LoadProperties (+364 slot 5)
//   0x62866b cTSWinSimView::SetSim (+364 slot 6)
//   0x627e26 cTSWinSimView::SetOutfit (+364 slot 7)
//   0x627958 cTSWinSimView::ApplyBodyMorphs (+364 slot 8)
//   0x6279f7 cTSWinSimView::QueryOutfitInterface (+364 slot 9, folded)
//   0x6287a3 cTSWinSimView::ApplySpeciesSettings (+364 slot 10)
//   0x5c2b6c cTSWinSimView::SetCameraAngle (+364 slot 11, folded)
//   0x627dcc cTSWinSimView::SetZoomFactor (+364 slot 12)
//   0x627ddc cTSWinSimView::SetCameraTilt (+364 slot 13)
//
// WinMgr hygiene: every test constructing cTSWinSimView saves, clears, and restores cell 0x10f51ac via uiworld::Cells.

#include "code_patch.h"
#include "difftest.h"
#include "free_recorder.h"
#include "shape.h"
#include "ui_world_fx.h"
#include "vt_pairs.h"

#include "compgeom/ConvexShapes.h"
#include "gz/cGZWin.h"
#include "rz/StaticGetters.h"
#include "sg/SGUtilities.h"
#include "sg/cIViewerRefNode.h"
#include "ui/cTSUIPropertyTable.h"
#include "ui/cTSWinSimView.h"

#include <array>
#include <bit>
#include <cstdint>
#include <cstring>
#include <new>
#include <string>
#include <vector>

namespace simview_test {

using cc_test::cfx::Fake;
using cc_test::cfx::gLog;
using cc_test::cfx::Hex;
using difftest::AllocationCounter;

void Log(const std::string &s)
{
    difftest::NotCounted nc;
    cc_test::cfx::Log(s);
}

inline void WriteOutPtr(uint32_t addr, void *ptr)
{
    std::memcpy(reinterpret_cast<void *>(static_cast<uintptr_t>(addr)), &ptr, sizeof(ptr));
}

template <class R, class... A> R CallThis(difftest::Context &ctx, uint32_t rva, void *self, A... args)
{
    return ctx.Original<R(__thiscall *)(void *, A...)>(rva)(self, args...);
}
template <class R, class... A> R CallCdecl(difftest::Context &ctx, uint32_t rva, A... args)
{
    return ctx.Original<R(__cdecl *)(A...)>(rva)(args...);
}

const vtpair::Entry kVtPairs[] = {
    {"cTSWinSimView+0", cTSWinSimView::kVTable, &cTSWinSimView::OwnVTable},
    {"cTSWinSimView+4", cTSWinSimView::kWinVTable, &cTSWinSimView::OwnWinVTable},
    {"cTSWinSimView+364", cTSWinSimView::kSimViewVTable, &cTSWinSimView::OwnSimViewVTable},
};
REGISTER_VT_PAIRS(kVtPairs);

constexpr uint32_t kCellWinMgrCache = uiworld::kCellWinMgrCache; // 0x10f51ac
constexpr uint32_t kCellOutfitSrv = 0x10faf6c;
constexpr uint32_t kCellSpeciesSrv = 0x10faf70;

void *__cdecl GameNew(size_t n) { return ::operator new(n); }
void __cdecl GameDelete(void *p, size_t) { ::operator delete(p); }

struct HeapPatches {
    shape::CodePatch newPatch;
    shape::CodePatch delPatch;
    explicit HeapPatches(difftest::Context &)
        : newPatch(0x824632u, reinterpret_cast<const void *>(&GameNew)),
          delPatch(0x824624u, reinterpret_cast<const void *>(&GameDelete))
    {}
};

uint32_t ReadU32(const void *p, size_t off)
{
    uint32_t v = 0;
    std::memcpy(&v, static_cast<const uint8_t *>(p) + off, 4);
    return v;
}

void WriteU32(void *p, size_t off, uint32_t v)
{
    std::memcpy(static_cast<uint8_t *>(p) + off, &v, 4);
}

void WritePtr(void *p, size_t off, void *ptr)
{
    std::memcpy(static_cast<uint8_t *>(p) + off, &ptr, sizeof(ptr));
}

void ResetLog() { gLog.clear(); }

bool SameLog(difftest::Context &ctx, const char *label, const std::vector<std::string> &a,
             const std::vector<std::string> &b)
{
    if (a == b) return true;
    size_t i = 0;
    while (i < a.size() && i < b.size() && a[i] == b[i]) ++i;
    ctx.Fail("%s: logs differ at %zu (orig %zu, ours %zu): orig='%s' ours='%s'", label, i, a.size(), b.size(),
             i < a.size() ? a[i].c_str() : "<end>", i < b.size() ? b[i].c_str() : "<end>");
    return false;
}

template <class M> void *ShapePrimaryBody(M member)
{
    return shape::VirtualMemberCode(
        member, static_cast<void *const *>(const_cast<void *>(cTSWinSceneDBShape::OwnVTable())));
}

template <class M> void *ShapeWinBody(M member)
{
    uint8_t *code = static_cast<uint8_t *>(shape::VirtualMemberCode(
        member, static_cast<void *const *>(const_cast<void *>(cTSWinSceneDBShape::OwnWinVTable()))));
    if (code[0] == 0x83 && code[1] == 0xe9 && code[2] == 0x04 && code[3] == 0xe9) {
        int32_t rel = 0;
        std::memcpy(&rel, code + 4, 4);
        return code + 8 + rel;
    }
    return code;
}

const void *ReadVTableAt(const void *obj, size_t off)
{
    const void *vt = nullptr;
    std::memcpy(&vt, static_cast<const uint8_t *>(obj) + off, sizeof(vt));
    return vt;
}

void *VSlotAt(const void *obj, size_t off, size_t slot)
{
    void *const *vt = static_cast<void *const *>(ReadVTableAt(obj, off));
    return vt[slot];
}

void *PrimaryVSlot(void *obj, size_t slot) { return VSlotAt(obj, 0u, slot); }
void *WinVSlot(void *obj, size_t slot) { return VSlotAt(obj, 4u, slot); }
void *SimViewVSlot(void *obj, size_t slot) { return VSlotAt(obj, 0x16cu, slot); }

// Virtual-base fake matching RZAutoRef::ReleaseVirtualBase (+4 vbtable[1]).
struct FakeVBaseObj {
    struct Header {
        void **mainVtable;
        const int32_t *vbtable;
    } hdr{};
    uint8_t pad[8]{};
    Fake baseFace;
    std::string label;
    int32_t vbEntries[2];
    void *mainSlots[48]{};

    explicit FakeVBaseObj(const std::string &lbl) : baseFace((lbl + ".base").c_str()), label(lbl)
    {
        vbEntries[0] = 0;
        vbEntries[1] = static_cast<int32_t>(offsetof(FakeVBaseObj, baseFace) - 4);
        hdr.mainVtable = mainSlots;
        hdr.vbtable = vbEntries;
        baseFace.On(1, 0, [this](void *, const uint32_t *) { Log(label + ".base.AddRef"); return 2u; });
        baseFace.On(2, 0, [this](void *, const uint32_t *) { Log(label + ".base.Release"); return 1u; });
    }

    void *get() { return &hdr; }
};

void __fastcall StubChoreoSetScale(void *, void *, float s) { Log("choreo.SetScale(" + Hex(std::bit_cast<uint32_t>(s)) + ")"); }
void __fastcall StubChoreoCollectIK(void *, void *, uint32_t b) { Log("choreo.CollectIK(" + std::to_string(b & 0xff) + ")"); }
void __fastcall StubChoreoClearIK(void *, void *) { Log("choreo.ClearIK"); }
void __fastcall StubAnimMgrUpdate(void *, void *, uint32_t a, uint32_t b)
{
    Log("animMgr.Update(" + std::to_string(a & 0xff) + "," + std::to_string(b & 0xff) + ")");
}
uint32_t __fastcall StubSpeciesSetAgeGender(void *, void *, uint32_t a0, uint32_t a1, uint32_t a2, uint32_t a3,
                                            uint32_t a4, uint32_t a5)
{
    Log("species.SetAgeGender(" + std::to_string(a0) + "," + std::to_string(a1) + "," + std::to_string(a2) + "," +
        std::to_string(a3) + "," + std::to_string(a4) + "," + std::to_string(a5) + ")");
    return 0u;
}

bool __fastcall StandinBaseActivateTrue(void *, void *) { Log("base.Activate(true)"); return true; }
bool __fastcall StandinBaseActivateFalse(void *, void *) { Log("base.Activate(false)"); return false; }
bool __fastcall StandinBaseTeardown(void *, void *) { Log("base.Teardown"); return true; }
void __fastcall StandinBaseRotateYaw(void *, void *, float delta)
{
    Log("base.RotateYaw(" + Hex(std::bit_cast<uint32_t>(delta)) + ")");
}
void __fastcall StandinBaseSetArea(void *, void *, int32_t l, int32_t t, int32_t r, int32_t b)
{
    Log("base.SetArea(" + std::to_string(l) + "," + std::to_string(t) + "," + std::to_string(r) + "," +
        std::to_string(b) + ")");
}
bool __fastcall StandinBaseDraw(void *, void *) { Log("base.Draw"); return true; }

bool __fastcall StandinGZWinActivateTrue(void *, void *) { Log("cGZWin::Activate"); return true; }
void __fastcall StandinGZWinSetArea(void *, void *, int32_t l, int32_t t, int32_t r, int32_t b)
{
    Log("cGZWin::SetArea(" + std::to_string(l) + "," + std::to_string(t) + "," + std::to_string(r) + "," +
        std::to_string(b) + ")");
}
void __fastcall StandinGZWinSetFlag(void *, void *, uint32_t flag, uint32_t val)
{
    Log("cGZWin::SetFlag(" + Hex(flag) + "," + Hex(val) + ")");
}

void __cdecl StandinApplyBodyMorphs(int32_t a, int32_t b, void *q)
{
    Log("ApplyMorphs(" + std::to_string(a) + "," + std::to_string(b) + "," + std::to_string(q != nullptr) + ")");
}

bool __cdecl StandinScaleSkeleton(void *q, float s, uint32_t skip)
{
    Log("ScaleSkeleton(" + std::to_string(q != nullptr) + "," + Hex(std::bit_cast<uint32_t>(s)) + "," +
        std::to_string(skip) + ")");
    return true;
}

static bool gDynReturn = false;
static void *gDynOut = nullptr;
bool __cdecl StandinMakeDynamics(void *q, uint32_t en, uint32_t fr, void **out)
{
    Log("MakeDyn(" + std::to_string(q != nullptr) + "," + std::to_string(en) + "," + std::to_string(fr) + ")");
    *out = gDynOut;
    return gDynReturn;
}

static void *gAnimInstOut = nullptr;
bool __cdecl StandinAttachAnim(void **out, void *target, void *scene, const void *place, void *anim, int32_t now,
                               int32_t start, float a7, float a8, uint32_t a9, uint32_t a10, float a11, void *blend,
                               uint32_t a13, uint32_t a14, float a15, float a16,
                               const nGZCompGeom::RigidTransform3 *a17, cIGZUnknown *a18, void *a19, uint32_t a20,
                               uint32_t a21)
{
    Log("AttachAnim(" + std::to_string(target != nullptr) + "," + std::to_string(scene != nullptr) + "," +
        std::to_string(place != nullptr) + "," + std::to_string(anim != nullptr) + "," + std::to_string(now) + "," +
        std::to_string(start) + "," + Hex(std::bit_cast<uint32_t>(a7)) + "," + Hex(std::bit_cast<uint32_t>(a8)) +
        "," + std::to_string(a9) + "," + std::to_string(a10) + "," + Hex(std::bit_cast<uint32_t>(a11)) + "," +
        std::to_string(blend != nullptr) + "," + std::to_string(a13) + "," + std::to_string(a14) + "," +
        Hex(std::bit_cast<uint32_t>(a15)) + "," + Hex(std::bit_cast<uint32_t>(a16)) + "," +
        std::to_string(a17 != nullptr) + "," + std::to_string(a18 != nullptr) + "," +
        std::to_string(a19 != nullptr) + "," + std::to_string(a20) + "," + std::to_string(a21) + ")");
    *out = gAnimInstOut;
    return true;
}

static Fake *gPelvisFake = nullptr;
nGZSceneGraph::cITransformNode *__cdecl StandinFindNodeByName(const char *name, nGZSceneGraph::cICompositionTreeNode *,
                                                              int32_t skipFlag)
{
    Log(std::string("FindNode(") + name + "," + std::to_string(skipFlag) + ")");
    return gPelvisFake ? reinterpret_cast<nGZSceneGraph::cITransformNode *>(gPelvisFake->get()) : nullptr;
}

static float gPelvisTransform[7] = {1.5f, -2.25f, 0.75f, 0.0f, 0.0f, 0.0f, 1.0f};
const float *__cdecl StandinRelativeTransform(float *out, nGZSceneGraph::cICompositionTreeNode *,
                                              nGZSceneGraph::cICompositionTreeNode *)
{
    Log("RelXform");
    std::memcpy(out, gPelvisTransform, sizeof(gPelvisTransform));
    return out;
}

static Fake *gComFake = nullptr;
void *__cdecl FakeGzCom() { return gComFake ? gComFake->get() : nullptr; }

// Minimal cTSWinSimView-compatible property table fake for LoadProperties tests.
struct PropEntry {
    const char *key;
    const char *value;
};
static std::vector<PropEntry> gPropEntries;
static bool gPropLoadOk = false;

bool __fastcall StandinPropLoadFromChild(cTSUIPropertyTable *self, void *, cIGZWin *, uint32_t childId)
{
    Log("PropLoad(" + Hex(childId) + ")");
    if (!gPropLoadOk) return false;
    for (const auto &e : gPropEntries) {
        self->SetProperty(e.key, e.value);
    }
    return true;
}

// Logs calls to cITSWinSceneDBShape slots 8 (SetViewerRotation), 10 (FrameShapeZoom), 14 (LoadLighting),
// 15 (InitAnimation), 17 (PlayAnimation), 25 (SetRotationControl), 29 (UpdateScaledViewport).
void __fastcall StandinShapeSetRot(void *, void *, const float *q)
{
    Log("shape.SetViewerRot(" + Hex(std::bit_cast<uint32_t>(q[0])) + "," + Hex(std::bit_cast<uint32_t>(q[1])) + "," +
        Hex(std::bit_cast<uint32_t>(q[2])) + "," + Hex(std::bit_cast<uint32_t>(q[3])) + ")");
}
void __fastcall StandinShapeFrameZoom(void *, void *, float z, float t)
{
    Log("shape.FrameZoom(" + Hex(std::bit_cast<uint32_t>(z)) + "," + Hex(std::bit_cast<uint32_t>(t)) + ")");
}
bool __fastcall StandinShapeLoadLighting(void *, void *, const char *name)
{
    Log(std::string("shape.LoadLight(") + (name ? name : "<null>") + ")");
    return true;
}
bool __fastcall StandinShapeInitAnim(void *, void *, void *timer)
{
    Log("shape.InitAnim(" + std::to_string(timer != nullptr) + ")");
    return true;
}
bool __fastcall StandinShapePlayAnim(void *, void *, const cIGZString *name, uint32_t loops, uint32_t a3, float speed)
{
    Log(std::string("shape.PlayAnim(") + (name ? name->ToChar() : "<null>") + "," + std::to_string(loops) + "," +
        std::to_string(a3) + "," + Hex(std::bit_cast<uint32_t>(speed)) + ")");
    return true;
}
void __fastcall StandinShapeSetRotCtrl(void *, void *, uint32_t ax, uint32_t ay, float sx, float sy)
{
    Log("shape.SetRotCtrl(" + std::to_string(ax) + "," + std::to_string(ay) + "," +
        Hex(std::bit_cast<uint32_t>(sx)) + "," + Hex(std::bit_cast<uint32_t>(sy)) + ")");
}
void __fastcall StandinShapeUpdateViewport(void *, void *) { Log("shape.UpdateViewport"); }
void __fastcall StandinSetOutfitForSetSim(void *, void *, void *o, uint32_t catArg, uint32_t flagsArg, bool rot)
{
    Log("SetOutfit(" + std::to_string(o != nullptr) + "," + std::to_string(catArg) + "," + Hex(flagsArg) + "," +
        std::to_string(rot) + ")");
}

bool __fastcall StandinShapeSetNodeSimple(void *, void *, void *node, uint32_t u)
{
    Log("shape.SetNode(" + std::to_string(node != nullptr) + "," + std::to_string(u) + ")");
    return true;
}

} // namespace simview_test

// ---- 1. Factory & initial field layout ----
DIFF_TEST(UI_WinSimView_LayoutAndVTables, 0x62797c)
{
    using namespace simview_test;
    HeapPatches heap(ctx);
    uiworld::Cells cells(ctx);
    cells.Set(kCellWinMgrCache, 0u);

    std::array<uint8_t, 0x24> tail{};
    auto run = [&](bool orig) {
        AllocationCounter ac;
        cITSWinSimView *face = orig ? CallCdecl<cITSWinSimView *>(ctx, 0x62797c) : cTSWinSimView::Create();
        if (face == nullptr) {
            ctx.Fail("Create returned null orig=%d", orig);
            return std::array<uint8_t, 0x24>{};
        }
        auto *base = reinterpret_cast<uint8_t *>(face) - 0x16c;
        std::memcpy(tail.data(), base + 0x170, tail.size());

        // Verify vtable pointers match the registered pair.
        const void *v0 = ReadVTableAt(base, 0u);
        const void *v4 = ReadVTableAt(base, 4u);
        const void *v364 = ReadVTableAt(base, 0x16cu);
        const bool vtOk = orig ? (v0 == GameAddress<void>(cTSWinSimView::kVTable) &&
                                  v4 == GameAddress<void>(cTSWinSimView::kWinVTable) &&
                                  v364 == GameAddress<void>(cTSWinSimView::kSimViewVTable))
                               : (v0 == cTSWinSimView::OwnVTable() &&
                                  v4 == cTSWinSimView::OwnWinVTable() &&
                                  v364 == cTSWinSimView::OwnSimViewVTable());
        if (!vtOk) {
            ctx.Fail("vtable mismatch orig=%d v0=%p v4=%p v364=%p", orig, v0, v4, v364);
        }

        if (orig) {
            CallThis<void *>(ctx, 0x62792b, base, 1u);
        } else {
            cTSWinSimView::DeletingDestructor(reinterpret_cast<cTSWinSimView *>(base), nullptr, 1u);
        }
        if (ac.Blocks() != 0 || ac.Bytes() != 0) {
            ctx.Fail("Create/Delete leaked orig=%d blocks=%lld bytes=%lld", orig, ac.Blocks(), ac.Bytes());
        }
        return tail;
    };

    const auto a = run(true);
    const auto b = run(false);
    if (a != b) {
        ctx.Fail("initial tail bytes differ (orig %zu vs ours %zu)", a.size(), b.size());
    }
}

// ---- 2. FULL 4-way populated ctor/dtor AND 4-way populated deleting dtor (flags=0/1, +4 thunk) ----
DIFF_TEST(UI_WinSimView_Lifecycle4Way, 0x627835)
{
    using namespace simview_test;
    HeapPatches heap(ctx);
    uiworld::Cells cells(ctx);
    cells.Set(kCellWinMgrCache, 0u);

    auto makePopulated = [&](bool ctorOrig, void *buf, Fake &sim, Fake &outfit, Fake &r104, Fake &r108, Fake &r118,
                             Fake &viewer) {
        std::memset(buf, 0, cTSWinSimView::kSize);
        auto *obj = ctorOrig ? static_cast<cTSWinSimView *>(CallThis<void *>(ctx, 0x627835, buf))
                             : ::new (buf) cTSWinSimView();
        WritePtr(buf, 0x104, r104.get());
        WritePtr(buf, 0x108, r108.get());
        WritePtr(buf, 0x118, r118.get());
        WritePtr(buf, 0x11c, viewer.get());
        WritePtr(buf, 0x170, sim.get());
        WritePtr(buf, 0x174, outfit.get());
        return obj;
    };

    // 4-way plain ctor x dtor
    std::vector<std::string> baseLog;
    for (int ctorOrig = 1; ctorOrig >= 0; --ctorOrig) {
        for (int dtorOrig = 1; dtorOrig >= 0; --dtorOrig) {
            Fake sim("sim"), outfit("outfit"), r104("r104"), r108("r108"), r118("r118"), viewer("viewer");
            for (Fake *f : {&sim, &outfit, &r104, &r108, &r118, &viewer}) {
                f->On(2, 0, [f](void *, const uint32_t *) { Log(f->obj.label + ".Release"); return 1u; });
            }
            ResetLog();
            gLog.reserve(32);
            AllocationCounter ac;
            void *buf = ::operator new(cTSWinSimView::kSize);
            auto *obj = makePopulated(ctorOrig != 0, buf, sim, outfit, r104, r108, r118, viewer);
            if (dtorOrig) {
                CallThis<void>(ctx, 0x6278bd, obj);
            } else {
                obj->cTSWinSimView::~cTSWinSimView();
            }
            ::operator delete(buf, cTSWinSimView::kSize);
            if (ac.Blocks() != 0 || ac.Bytes() != 0) {
                ctx.Fail("4-way dtor leaked c=%d d=%d blocks=%lld", ctorOrig, dtorOrig, ac.Blocks());
            }
            if (ctorOrig == 1 && dtorOrig == 1) {
                baseLog = gLog;
            } else {
                SameLog(ctx, ctorOrig ? "dtor(1,0)" : (dtorOrig ? "dtor(0,1)" : "dtor(0,0)"), baseLog, gLog);
            }
        }
    }

    // 4-way deleting dtor (flags=0 and flags=1, primary face AND +4 slot 170 thunk)
    for (uint32_t flags : {0u, 1u}) {
        for (int viaWinThunk = 0; viaWinThunk <= 1; ++viaWinThunk) {
            std::vector<std::string> delBaseLog;
            for (int ctorOrig = 1; ctorOrig >= 0; --ctorOrig) {
                for (int dtorOrig = 1; dtorOrig >= 0; --dtorOrig) {
                    Fake sim("sim"), outfit("outfit"), r104("r104"), r108("r108"), r118("r118"), viewer("viewer");
                    for (Fake *f : {&sim, &outfit, &r104, &r108, &r118, &viewer}) {
                        f->On(2, 0, [f](void *, const uint32_t *) { Log(f->obj.label + ".Release"); return 1u; });
                    }
                    ResetLog();
                    gLog.reserve(32);
                    AllocationCounter ac;
                    void *buf = ::operator new(cTSWinSimView::kSize);
                    auto *obj = makePopulated(ctorOrig != 0, buf, sim, outfit, r104, r108, r118, viewer);

                    void *ret = nullptr;
                    {
                        difftest::FreeRecorder fr;
                        if (viaWinThunk) {
                            using Fn = void *(__thiscall *)(void *, uint32_t);
                            auto fn = reinterpret_cast<Fn>(dtorOrig ? GameAddress<void>(0x627923)
                                                                    : WinVSlot(obj, 170));
                            ret = fn(static_cast<uint8_t *>(buf) + 4, flags);
                        } else {
                            ret = dtorOrig ? CallThis<void *>(ctx, 0x62792b, obj, flags)
                                           : cTSWinSimView::DeletingDestructor(obj, nullptr, flags);
                        }
                        if (flags == 1u) {
                            if (!fr.Freed(buf)) {
                                ctx.Fail("delDtor(f=1,t=%d,c=%d,d=%d): buf %p not freed (count=%zu)", viaWinThunk,
                                         ctorOrig, dtorOrig, buf, fr.Count());
                            }
                        } else {
                            if (fr.Freed(buf)) {
                                ctx.Fail("delDtor(f=0,t=%d,c=%d,d=%d): buf %p unexpectedly freed", viaWinThunk,
                                         ctorOrig, dtorOrig, buf);
                            }
                        }
                    }
                    if (ret != buf) {
                        ctx.Fail("delDtor(f=%u,t=%d,c=%d,d=%d): ret=%p want=%p", flags, viaWinThunk, ctorOrig,
                                 dtorOrig, ret, buf);
                    }
                    if (flags == 0u) {
                        ::operator delete(buf, cTSWinSimView::kSize);
                    }
                    if (ac.Blocks() != 0 || ac.Bytes() != 0) {
                        ctx.Fail("delDtor leaked f=%u t=%d c=%d d=%d blocks=%lld", flags, viaWinThunk, ctorOrig,
                                 dtorOrig, ac.Blocks());
                    }
                    if (ctorOrig == 1 && dtorOrig == 1) {
                        delBaseLog = gLog;
                    } else {
                        SameLog(ctx, "delDtor4way", delBaseLog, gLog);
                    }
                }
            }
        }
    }

    // Unpopulated dtor path + Teardown with populated mSim & mOutfit.
    {
        shape::StandIn td(0x5cd3b0u, ShapeWinBody(&cTSWinSceneDBShape::Teardown), &StandinBaseTeardown);
        auto runTd = [&](bool orig) {
            Fake sim("sim"), outfit("outfit");
            for (Fake *f : {&sim, &outfit}) {
                f->On(2, 0, [f](void *, const uint32_t *) { Log(f->obj.label + ".Release"); return 1u; });
            }
            ResetLog();
            gLog.reserve(16);
            AllocationCounter ac;
            void *buf = ::operator new(cTSWinSimView::kSize);
            std::memset(buf, 0, cTSWinSimView::kSize);
            auto *obj = orig ? static_cast<cTSWinSimView *>(CallThis<void *>(ctx, 0x627835, buf))
                             : ::new (buf) cTSWinSimView();
            WritePtr(buf, 0x170, sim.get());
            WritePtr(buf, 0x174, outfit.get());
            bool ok = orig ? CallThis<bool>(ctx, 0x62877e, static_cast<uint8_t *>(buf) + 4) : obj->Teardown();
            Log("td=" + std::to_string(ok) + ",sim=" + std::to_string(ReadU32(buf, 0x170) != 0) +
                ",out=" + std::to_string(ReadU32(buf, 0x174) != 0));
            if (orig) {
                CallThis<void *>(ctx, 0x62792b, obj, 1u);
            } else {
                cTSWinSimView::DeletingDestructor(obj, nullptr, 1u);
            }
            if (ac.Blocks() != 0) ctx.Fail("Teardown leaked orig=%d", orig);
            return gLog;
        };
        SameLog(ctx, "Teardown", runTd(true), runTd(false));
    }
}

// ---- 3. QueryInterface across all 3 faces + AsWindow/AsShape/AddRef/Release/QueryOutfitInterface ----
DIFF_TEST(UI_WinSimView_QueryInterfaceAndFaces, 0x627d2b)
{
    using namespace simview_test;
    HeapPatches heap(ctx);
    uiworld::Cells cells(ctx);
    cells.Set(kCellWinMgrCache, 0u);

    auto run = [&](bool orig) {
        Fake outfit("outfit");
        outfit.On(0, 2, [](void *, const uint32_t *a) {
            if (a[0] == 0x12345678u) {
                WriteOutPtr(a[1], reinterpret_cast<void *>(0xbeefu));
                Log("outfit.QI(hit)");
                return 1u;
            }
            Log("outfit.QI(miss)");
            return 0u;
        });
        outfit.On(2, 0, [](void *, const uint32_t *) { Log("outfit.Release"); return 1u; });

        ResetLog();
        gLog.reserve(32);
        AllocationCounter ac;
        void *buf = ::operator new(cTSWinSimView::kSize);
        std::memset(buf, 0, cTSWinSimView::kSize);
        auto *obj = orig ? static_cast<cTSWinSimView *>(CallThis<void *>(ctx, 0x627835, buf))
                         : ::new (buf) cTSWinSimView();
        auto *winFace = static_cast<uint8_t *>(buf) + 4;
        auto *svFace = static_cast<uint8_t *>(buf) + 0x16c;

        // QI on all 3 faces: ppv==null, cITSWinSimView::kIID, cIGZWin::kIID, unknown IID.
        auto doQI = [&](int faceIdx, uint32_t riid, bool nullOut) {
            void *out = reinterpret_cast<void *>(0xdeadbeefu);
            void **ppv = nullOut ? nullptr : &out;
            bool ok = false;
            if (orig) {
                if (faceIdx == 0) ok = CallThis<bool>(ctx, 0x627d2b, obj, riid, ppv);
                else if (faceIdx == 1) ok = CallThis<bool>(ctx, 0x627d6e, winFace, riid, ppv);
                else ok = CallThis<bool>(ctx, 0x627d76, svFace, riid, ppv);
            } else {
                using Fn = bool(__thiscall *)(void *, uint32_t, void **);
                if (faceIdx == 0) ok = reinterpret_cast<Fn>(PrimaryVSlot(obj, 0))(obj, riid, ppv);
                else if (faceIdx == 1) ok = reinterpret_cast<Fn>(WinVSlot(obj, 0))(winFace, riid, ppv);
                else ok = reinterpret_cast<Fn>(SimViewVSlot(obj, 0))(svFace, riid, ppv);
            }
            const intptr_t delta = (!nullOut && ok && out != nullptr)
                                       ? (static_cast<uint8_t *>(out) - static_cast<uint8_t *>(buf))
                                       : -1;
            Log("qi(f=" + std::to_string(faceIdx) + "," + Hex(riid) + "," + std::to_string(nullOut) +
                ")=" + std::to_string(ok) + ",d=" + std::to_string(delta) + ",rc=" + std::to_string(ReadU32(buf, 0xc)));
        };

        for (int f = 0; f < 3; ++f) {
            doQI(f, cITSWinSimView::kIID, true);
            doQI(f, cITSWinSimView::kIID, false);
            doQI(f, 0x01958268u, false); // cIGZWin::kIID
            doQI(f, 0x00000001u, false); // cIGZUnknown::kIID
            doQI(f, 0x11223344u, false);
        }

        // AddRef / Release via +364 thunks.
        uint32_t rc1 = orig ? CallThis<uint32_t>(ctx, 0x62794d, svFace)
                            : reinterpret_cast<uint32_t(__thiscall *)(void *)>(SimViewVSlot(obj, 1))(svFace);
        uint32_t rc2 = orig ? CallThis<uint32_t>(ctx, 0x627d81, svFace)
                            : reinterpret_cast<uint32_t(__thiscall *)(void *)>(SimViewVSlot(obj, 2))(svFace);
        Log("svRef=" + std::to_string(rc1) + "," + std::to_string(rc2));

        // AsWindow (+364 slot 3) and AsShape (+364 slot 4).
        void *asWin = orig ? CallThis<void *>(ctx, 0x5c24f8, svFace)
                           : reinterpret_cast<void *(__thiscall *)(void *)>(SimViewVSlot(obj, 3))(svFace);
        void *asShape = orig ? CallThis<void *>(ctx, 0x5c2503, svFace)
                             : reinterpret_cast<void *(__thiscall *)(void *)>(SimViewVSlot(obj, 4))(svFace);
        Log("asWin=" + std::to_string(asWin == winFace) + ",asShape=" + std::to_string(asShape == buf));

        // QueryOutfitInterface (+364 slot 9): null mOutfit then populated mOutfit.
        void *qout = nullptr;
        bool q0 = orig ? CallThis<bool>(ctx, 0x6279f7, svFace, 0x12345678u, &qout)
                       : obj->QueryOutfitInterface(0x12345678u, &qout);
        Log("qout0=" + std::to_string(q0));
        WritePtr(buf, 0x174, outfit.get());
        bool q1 = orig ? CallThis<bool>(ctx, 0x6279f7, svFace, 0x12345678u, &qout)
                       : obj->QueryOutfitInterface(0x12345678u, &qout);
        bool q2 = orig ? CallThis<bool>(ctx, 0x6279f7, svFace, 0x99999999u, &qout)
                       : obj->QueryOutfitInterface(0x99999999u, &qout);
        Log("qout1=" + std::to_string(q1) + ",p=" + Hex(reinterpret_cast<uintptr_t>(qout)) +
            ",qout2=" + std::to_string(q2));

        if (orig) CallThis<void *>(ctx, 0x62792b, obj, 1u);
        else cTSWinSimView::DeletingDestructor(obj, nullptr, 1u);
        if (ac.Blocks() != 0) ctx.Fail("QI leaked orig=%d", orig);
        return gLog;
    };

    SameLog(ctx, "QueryInterfaceAndFaces", run(true), run(false));
}

// ---- 4. Simple slots: RotateYaw, SetCameraAngle, SetZoomFactor, SetCameraTilt, SetAreaRect, Draw,
//         Activate (3 arms), ApplyBodyMorphs, ApplySpeciesSettings ----
DIFF_TEST(UI_WinSimView_SimpleSlots, 0x627a07)
{
    using namespace simview_test;
    HeapPatches heap(ctx);
    uiworld::Cells cells(ctx);
    cells.Set(kCellWinMgrCache, 0u);

    shape::StandIn rotYaw(0x5ccb71u, ShapePrimaryBody(&cTSWinSceneDBShape::RotateYaw), &StandinBaseRotateYaw);
    shape::StandIn setArea(0x5ccec2u, ShapeWinBody(&cTSWinSceneDBShape::SetArea), &StandinBaseSetArea);
    shape::StandIn draw(0x5cca98u, ShapeWinBody(&cTSWinSceneDBShape::Draw), &StandinBaseDraw);
    shape::StandIn morphs(0x3ad940u, &ApplyOutfitMorphs, &StandinApplyBodyMorphs);

    auto run = [&](bool orig) {
        Fake viewer("viewer"), drawCtx("drawCtx"), choreo("choreo"), outfit("outfit"), speciesSrv("species");
        viewer.On(91, 1, [](void *, const uint32_t *a) {
            const auto *ci = reinterpret_cast<const nGZSceneGraph::cViewerClearInfo *>(a[0]);
            Log("viewer.SetClear(" + std::to_string(ci->mFlags) + ")");
            return 0u;
        });
        viewer.On(104, 1, [](void *, const uint32_t *a) {
            auto *ci = reinterpret_cast<nGZSceneGraph::cViewerClearInfo *>(a[0]);
            ci->mFlags = 7u;
            ci->mColor[0] = 0.25f;
            Log("viewer.GetClear");
            return 0u;
        });
        viewer.On(132, 2, [](void *, const uint32_t *a) {
            Log("viewer.SetPerspective(" + std::to_string(a[0]) + "," + Hex(a[1]) + ")");
            return 0u;
        });
        viewer.On(2, 0, [](void *, const uint32_t *) { Log("viewer.Release"); return 1u; });
        drawCtx.On(43, 0, [](void *, const uint32_t *) { Log("drawCtx.Begin"); return 0u; });
        drawCtx.On(44, 0, [](void *, const uint32_t *) { Log("drawCtx.End"); return 0u; });
        choreo.On(2, 0, [](void *, const uint32_t *) { Log("choreo.Release"); return 1u; });
        outfit.On(2, 0, [](void *, const uint32_t *) { Log("outfit.Release"); return 1u; });
        speciesSrv.On(81, 3, [](void *, const uint32_t *a) {
            Log("species.Apply(" + std::to_string(a[0]) + "," + std::to_string(a[1]) + "," +
                std::to_string(a[2] != 0) + ")");
            return 0u;
        });

        ResetLog();
        gLog.reserve(64);
        AllocationCounter ac;
        void *buf = ::operator new(cTSWinSimView::kSize);
        std::memset(buf, 0, cTSWinSimView::kSize);
        auto *obj = orig ? static_cast<cTSWinSimView *>(CallThis<void *>(ctx, 0x627835, buf))
                         : ::new (buf) cTSWinSimView();
        auto *winFace = static_cast<uint8_t *>(buf) + 4;
        auto *svFace = static_cast<uint8_t *>(buf) + 0x16c;

        // RotateYaw via +0 slot 26 and +364 slot 14 thunk.
        if (orig) {
            CallThis<void>(ctx, 0x627a07, obj, 1.25f);
            CallThis<void>(ctx, 0x627a1b, svFace, -0.5f);
        } else {
            obj->RotateYaw(1.25f);
            reinterpret_cast<void(__thiscall *)(void *, float)>(SimViewVSlot(obj, 14))(svFace, -0.5f);
        }

        // SetZoomFactor + SetCameraTilt (updateNow=false then true).
        {
            shape::StandIn fz(0x5cc14eu, ShapePrimaryBody(&cTSWinSceneDBShape::FrameShapeZoom), &StandinShapeFrameZoom);
            bool okZ = orig ? CallThis<bool>(ctx, 0x627dcc, svFace, 2.5f) : obj->SetZoomFactor(2.5f);
            bool okT0 = orig ? CallThis<bool>(ctx, 0x627ddc, svFace, 3.0f, -0.25f, false)
                             : obj->SetCameraTilt(3.0f, -0.25f, false);
            bool okT1 = orig ? CallThis<bool>(ctx, 0x627ddc, svFace, 1.75f, 0.5f, true)
                             : obj->SetCameraTilt(1.75f, 0.5f, true);
            Log("z=" + std::to_string(okZ) + ",t0=" + std::to_string(okT0) + ",t1=" + std::to_string(okT1) +
                ",mZ=" + Hex(ReadU32(buf, 0x18c)) + ",mT=" + Hex(ReadU32(buf, 0x190)));

            // SetAreaRect (+4 slot 63).
            int32_t rect[4] = {10, 20, 310, 420};
            if (orig) CallThis<void>(ctx, 0x627d8c, winFace, rect);
            else obj->SetAreaRect(rect);
        }

        // SetCameraAngle (+364 slot 11).
        WritePtr(buf, 0x11c, viewer.get());
        for (float deg : {-45.0f, 0.0f, 22.5f, 90.0f}) {
            bool okA = orig ? CallThis<bool>(ctx, 0x5c2b6c, svFace, deg) : obj->SetCameraAngle(deg);
            Log("camAng=" + std::to_string(okA));
        }

        // Draw (+4 slot 101).
        WritePtr(buf, 4 + offsetof(cGZWin, mDrawContext), drawCtx.get());
        {
            shape::StandIn uv(0x5cc5b5u, ShapePrimaryBody(&cTSWinSceneDBShape::UpdateScaledViewport),
                              &StandinShapeUpdateViewport);
            bool okD = orig ? CallThis<bool>(ctx, 0x6279c5, winFace) : obj->Draw();
            Log("draw=" + std::to_string(okD));
        }

        // Activate (+4 slot 4): base fails, base ok + null viewer, base ok + viewer present.
        {
            shape::StandIn actFail(0x5ccbd4u, ShapeWinBody(&cTSWinSceneDBShape::Activate), &StandinBaseActivateFalse);
            bool ok0 = orig ? CallThis<bool>(ctx, 0x627a26, winFace) : obj->Activate();
            Log("act0=" + std::to_string(ok0));
        }
        {
            shape::StandIn actOk(0x5ccbd4u, ShapeWinBody(&cTSWinSceneDBShape::Activate), &StandinBaseActivateTrue);
            WritePtr(buf, 0x11c, nullptr);
            bool ok1 = orig ? CallThis<bool>(ctx, 0x627a26, winFace) : obj->Activate();
            WritePtr(buf, 0x11c, viewer.get());
            bool ok2 = orig ? CallThis<bool>(ctx, 0x627a26, winFace) : obj->Activate();
            Log("act1=" + std::to_string(ok1) + ",act2=" + std::to_string(ok2));
        }

        // ApplyBodyMorphs (+364 slot 8): guard matrix.
        FakeVBaseObj choreoVB("choreo");
        auto callMorphs = [&]() {
            if (orig) CallThis<void>(ctx, 0x627958, svFace);
            else obj->ApplyBodyMorphs();
        };
        callMorphs(); // null choreo
        WritePtr(buf, 0x128, choreoVB.get());
        callMorphs(); // attrs -1, -1
        WriteU32(buf, 0x178, 5u);
        callMorphs(); // attr51 -1
        WriteU32(buf, 0x188, 9u);
        callMorphs(); // all set

        // ApplySpeciesSettings (+364 slot 10): guard matrix.
        auto callSpecies = [&]() {
            if (orig) CallThis<void>(ctx, 0x6287a3, svFace);
            else obj->ApplySpeciesSettings();
        };
        cells.Set(kCellSpeciesSrv, reinterpret_cast<uintptr_t>(speciesSrv.get()));
        WriteU32(buf, 0x17c, 2u);
        WriteU32(buf, 0x180, 1u);
        callSpecies(); // species 0, outfit null
        WritePtr(buf, 0x174, outfit.get());
        callSpecies(); // species 0, outfit non-null (must NOT call service!)
        WriteU32(buf, 0x184, 1u);
        WritePtr(buf, 0x174, nullptr);
        callSpecies(); // species 1, outfit null
        WritePtr(buf, 0x174, outfit.get());
        cells.Set(kCellSpeciesSrv, 0u);
        callSpecies(); // species service null
        cells.Set(kCellSpeciesSrv, reinterpret_cast<uintptr_t>(speciesSrv.get()));
        callSpecies(); // hit!

        if (orig) CallThis<void *>(ctx, 0x62792b, obj, 1u);
        else cTSWinSimView::DeletingDestructor(obj, nullptr, 1u);
        if (ac.Blocks() != 0) ctx.Fail("SimpleSlots leaked orig=%d", orig);
        return gLog;
    };

    SameLog(ctx, "SimpleSlots", run(true), run(false));
}

// ---- 5. Real cTSWinSceneDBShape::Activate -> SetScene/GetScene dispatch check ----
DIFF_TEST(UI_WinSimView_BaseSceneDBShapeDispatch, 0x627a26)
{
    using namespace simview_test;
    HeapPatches heap(ctx);
    uiworld::Cells cells(ctx);
    cells.Set(kCellWinMgrCache, 0u);
    shape::StandIn gzAct{0x9317d9u, shape::OurVirtualBody<cGZWin>(&cGZWin::Activate), &StandinGZWinActivateTrue};
    shape::StandIn gzSetArea{0x932914u, shape::OurVirtualBody<cGZWin>(&cGZWin::SetArea), &StandinGZWinSetArea};
    shape::StandIn gzSetFlag{0x932c88u, shape::OurVirtualBody<cGZWin>(&cGZWin::SetFlag), &StandinGZWinSetFlag};

    Fake com("com"), scene("scene"), root("root"), viewer("viewer");
    gComFake = &com;
    shape::StandIn comPatch(0x1ae18du, &GZCOM, &FakeGzCom);
    com.On(3, 3, [&](void *, const uint32_t *a) {
        if (a[0] == 0x25232b11u) {
            WriteOutPtr(a[2], scene.get());
            Log("com.Scene");
            return 1u;
        }
        if (a[0] == 0xdca76dbbu) {
            WriteOutPtr(a[2], viewer.get());
            Log("com.Viewer");
            return 1u;
        }
        if (a[0] == 0x65246462u) {
            WriteOutPtr(a[2], root.get());
            Log("com.Root");
            return 1u;
        }
        WriteOutPtr(a[2], nullptr);
        return 0u;
    });
    for (Fake *f : {&scene, &root, &viewer}) {
        f->On(1, 0, [f](void *, const uint32_t *) { Log(f->obj.label + ".AddRef"); return 2u; });
        f->On(2, 0, [f](void *, const uint32_t *) { Log(f->obj.label + ".Release"); return 1u; });
    }
    scene.On(45, 1, [](void *, const uint32_t *) { Log("scene.AddChild"); return 0u; });
    viewer.On(91, 1, [](void *, const uint32_t *a) {
        Log("viewer.SetClear(" + Hex(*reinterpret_cast<const uint32_t *>(a[0])) + ")");
        return 0u;
    });
    viewer.On(97, 1, [](void *, const uint32_t *a) { Log("viewer.SetRenderType(" + Hex(a[0]) + ")"); return 0u; });
    viewer.On(104, 1, [](void *, const uint32_t *a) {
        auto *ci = reinterpret_cast<nGZSceneGraph::cViewerClearInfo *>(a[0]);
        ci->mFlags = 1u;
        Log("viewer.GetClear");
        return 0u;
    });
    viewer.On(110, 1, [](void *, const uint32_t *a) {
        auto *sz = reinterpret_cast<uint32_t *>(a[0]);
        sz[0] = 640u;
        sz[1] = 480u;
        return a[0];
    });
    viewer.On(124, 1, [](void *, const uint32_t *a) { Log("viewer.ResizeEntries(" + std::to_string(a[0]) + ")"); return 0u; });
    viewer.On(128, 5, [](void *, const uint32_t *) { Log("viewer.SetViewport"); return 0u; });
    viewer.On(132, 2, [](void *, const uint32_t *a) {
        Log("viewer.SetPerspective(" + std::to_string(a[0]) + "," + Hex(a[1]) + ")");
        return 0u;
    });

    auto run = [&](bool orig) {
        ResetLog();
        gLog.reserve(64);
        AllocationCounter ac;
        void *buf = ::operator new(cTSWinSimView::kSize);
        std::memset(buf, 0, cTSWinSimView::kSize);
        auto *sv = orig ? static_cast<cTSWinSimView *>(CallThis<void *>(ctx, 0x627835, buf))
                        : ::new (buf) cTSWinSimView();
        bool ok = orig ? CallThis<bool>(ctx, 0x627a26, static_cast<uint8_t *>(buf) + 4) : sv->Activate();
        void *gotScene = orig ? CallThis<void *>(ctx, 0x2309ea, buf)
                              : static_cast<cITSWinSceneDBShape *>(sv)->GetScene();
        if (!ok || gotScene != scene.get()) {
            ctx.Fail("Activate/GetScene mismatch orig=%d ok=%d got=%p want=%p", orig, ok, gotScene, scene.get());
        }
        Log("ok=" + std::to_string(ok));
        if (orig) CallThis<void>(ctx, 0x5cd30b, buf, scene.get());
        else static_cast<cITSWinSceneDBShape *>(sv)->SetScene(reinterpret_cast<nGZSceneGraph::cISceneNode *>(scene.get()));
        if (orig) CallThis<void *>(ctx, 0x62792b, buf, 1u);
        else cTSWinSimView::DeletingDestructor(sv, nullptr, 1u);
        if (ac.Blocks() != 0 || ac.Bytes() != 0) {
            ctx.Fail("BaseSceneDBShapeDispatch orig=%d leaked blocks=%lld", orig, ac.Blocks());
        }
        return gLog;
    };

    SameLog(ctx, "BaseSceneDBShapeDispatch", run(true), run(false));
    gComFake = nullptr;
}

// ---- 6. LoadProperties (0x627a83) ----
DIFF_TEST(UI_WinSimView_LoadProperties, 0x627a83)
{
    using namespace simview_test;
    HeapPatches heap(ctx);
    uiworld::Cells cells(ctx);
    cells.Set(kCellWinMgrCache, 0u);

    shape::StandIn propLoad(0x744e87u, &cTSUIPropertyTable::LoadFromChild, &StandinPropLoadFromChild);
    shape::StandIn loadLight(0x5cbbf7u, ShapePrimaryBody(&cTSWinSceneDBShape::LoadLighting), &StandinShapeLoadLighting);
    shape::StandIn setRotCtrl(0x5cc55eu, ShapePrimaryBody(&cTSWinSceneDBShape::SetRotationControl), &StandinShapeSetRotCtrl);
    shape::StandIn setRot(0x5cd2a6u, ShapePrimaryBody(&cTSWinSceneDBShape::SetViewerRotation), &StandinShapeSetRot);
    shape::StandIn initAnim(0x5cb47fu, ShapePrimaryBody(&cTSWinSceneDBShape::InitAnimation), &StandinShapeInitAnim);

    struct Case {
        const char *name;
        bool loadOk;
        std::vector<PropEntry> entries;
    };
    const std::vector<Case> cases = {
        {"noChild", false, {}},
        {"empty", true, {}},
        {"unknownOnly", true, {{"otherKey", "123"}}},
        {"allNonZero", true, {
            {"kLightRig", "cas_rig"},
            {"kUpAxisRotationSpeed", "0.75"},
            {"kFOV", "32.5"},
            {"kCameraTranslationFactor", "1.4"},
            {"kZAxisRotation", "0.5"},
        }},
        {"allZero", true, {
            {"kFOV", "0.0"},
            {"kCameraTranslationFactor", "0"},
            {"kZAxisRotation", "0.0"},
        }},
        {"partial", true, {
            {"kLightRig", "rig2"},
            {"kZAxisRotation", "-1.0"},
        }},
    };

    for (const auto &c : cases) {
        gPropLoadOk = c.loadOk;
        gPropEntries = c.entries;
        auto run = [&](bool orig) {
            Fake viewer("viewer");
            viewer.On(132, 2, [](void *, const uint32_t *a) {
                Log("viewer.SetPerspective(" + std::to_string(a[0]) + "," + Hex(a[1]) + ")");
                return 0u;
            });
            viewer.On(2, 0, [](void *, const uint32_t *) { Log("viewer.Release"); return 1u; });
            ResetLog();
            gLog.reserve(32);
            AllocationCounter ac;
            void *buf = ::operator new(cTSWinSimView::kSize);
            std::memset(buf, 0, cTSWinSimView::kSize);
            auto *obj = orig ? static_cast<cTSWinSimView *>(CallThis<void *>(ctx, 0x627835, buf))
                             : ::new (buf) cTSWinSimView();
            WritePtr(buf, 0x11c, viewer.get());
            int32_t count = orig ? CallThis<int32_t>(ctx, 0x627a83, static_cast<uint8_t *>(buf) + 0x16c)
                                 : obj->LoadProperties();
            Log("count=" + std::to_string(count));
            if (orig) CallThis<void *>(ctx, 0x62792b, obj, 1u);
            else cTSWinSimView::DeletingDestructor(obj, nullptr, 1u);
            if (ac.Blocks() != 0 || ac.Bytes() != 0) {
                ctx.Fail("LoadProperties(%s) orig=%d leaked blocks=%lld", c.name, orig, ac.Blocks());
            }
            return gLog;
        };
        SameLog(ctx, c.name, run(true), run(false));
    }
}

// ---- 7. SetSim (0x62866b) ----
DIFF_TEST(UI_WinSimView_SetSim, 0x62866b)
{
    using namespace simview_test;
    HeapPatches heap(ctx);
    uiworld::Cells cells(ctx);
    cells.Set(kCellWinMgrCache, 0u);

    auto runCase = [&](const char *name, bool passSim, bool qiOk, bool defOk, bool resOk, int16_t attr3a,
                       int16_t attr51) {
        auto run = [&](bool orig) {
            Fake simIn("simIn"), simFace("simFace"), model("model"), def("def"), cat("cat"), outfitSrv("outfitSrv"),
                outfit("outfit"), oldSim("oldSim");
            simIn.On(0, 2, [&](void *, const uint32_t *a) {
                Log("simIn.QI(" + Hex(a[0]) + ")");
                if (qiOk && a[0] == 0x5a69d3d5u) {
                    WriteOutPtr(a[1], simFace.get());
                    return 1u;
                }
                return 0u;
            });
            simFace.On(2, 0, [](void *, const uint32_t *) { Log("simFace.Release"); return 1u; });
            simFace.On(8, 0, [&](void *, const uint32_t *) {
                Log("simFace.GetModel");
                return reinterpret_cast<uint32_t>(model.get());
            });
            simFace.On(10, 2, [&](void *, const uint32_t *a) {
                Log("simFace.GetAttr(" + Hex(a[0]) + "," + std::to_string(a[1]) + ")");
                if (a[0] == 0x3au) return static_cast<uint32_t>(static_cast<int32_t>(attr3a));
                if (a[0] == 0x51u) return static_cast<uint32_t>(static_cast<int32_t>(attr51));
                return 0u;
            });
            model.On(61, 0, [&](void *, const uint32_t *) {
                Log("model.GetDef");
                return defOk ? reinterpret_cast<uint32_t>(def.get()) : 0u;
            });
            def.On(67, 0, [&](void *, const uint32_t *) {
                Log("def.GetCat");
                return reinterpret_cast<uint32_t>(cat.get());
            });
            cat.On(11, 0, [](void *, const uint32_t *) { Log("cat.GetGuid"); return 0xabcdef01u; });
            outfitSrv.On(5, 5, [&](void *, const uint32_t *a) {
                const auto *key = reinterpret_cast<const uint32_t *>(a[0]);
                Log("outfitSrv.GetRes(" + Hex(key[0]) + "," + Hex(key[1]) + "," + std::to_string(key[2]) + "," +
                    std::to_string(key[3]) + "," + Hex(a[1]) + ")");
                if (resOk) {
                    WriteOutPtr(a[2], outfit.get());
                    return 1u;
                }
                return 0u;
            });
            outfit.On(2, 0, [](void *, const uint32_t *) { Log("outfit.Release"); return 1u; });
            oldSim.On(2, 0, [](void *, const uint32_t *) { Log("oldSim.Release"); return 1u; });

            // Stand in for SetOutfit (0x627e26) so SetSim's logic is tested cleanly.
            auto ourSetOutfit = shape::VirtualMemberCode(
                &cTSWinSimView::SetOutfit,
                static_cast<void *const *>(const_cast<void *>(cTSWinSimView::OwnSimViewVTable())));
            shape::StandIn setOutfitPatch(0x627e26u, ourSetOutfit, &StandinSetOutfitForSetSim);

            cells.Set(kCellOutfitSrv, reinterpret_cast<uintptr_t>(outfitSrv.get()));
            ResetLog();
            gLog.reserve(32);
            AllocationCounter ac;
            void *buf = ::operator new(cTSWinSimView::kSize);
            std::memset(buf, 0, cTSWinSimView::kSize);
            auto *obj = orig ? static_cast<cTSWinSimView *>(CallThis<void *>(ctx, 0x627835, buf))
                             : ::new (buf) cTSWinSimView();
            WritePtr(buf, 0x170, oldSim.get());
            cIGZUnknown *argSim = passSim ? reinterpret_cast<cIGZUnknown *>(simIn.get()) : nullptr;
            if (orig) CallThis<void>(ctx, 0x62866b, static_cast<uint8_t *>(buf) + 0x16c, argSim, 7u, 0x14u);
            else obj->SetSim(argSim, 7u, 0x14u);
            Log("attrs=" + std::to_string(static_cast<int32_t>(ReadU32(buf, 0x178))) + "," +
                std::to_string(static_cast<int32_t>(ReadU32(buf, 0x188))));
            if (orig) CallThis<void *>(ctx, 0x62792b, obj, 1u);
            else cTSWinSimView::DeletingDestructor(obj, nullptr, 1u);
            if (ac.Blocks() != 0) ctx.Fail("SetSim(%s) leaked orig=%d", name, orig);
            return gLog;
        };
        SameLog(ctx, name, run(true), run(false));
    };

    runCase("nullSim", false, false, false, false, 0, 0);
    runCase("qiFail", true, false, false, false, 0, 0);
    runCase("nullDef", true, true, false, false, 0, 0);
    runCase("resFail", true, true, true, false, 0, 0);
    runCase("okNegSignExt", true, true, true, true, -3, -17);
}

// ---- 8. SetOutfit (0x627e26): full branch sweep (flags, species/age pose matrix, dynamics, pelvis/bound) ----
DIFF_TEST(UI_WinSimView_SetOutfit, 0x627e26)
{
    using namespace simview_test;
    HeapPatches heap(ctx);
    uiworld::Cells cells(ctx);
    cells.Set(kCellWinMgrCache, 0u);

    shape::StandIn comPatch(0x1ae18du, &GZCOM, &FakeGzCom);
    shape::StandIn setNode(0x5cd383u, ShapePrimaryBody(&cTSWinSceneDBShape::SetShapeNodeSimple),
                           &StandinShapeSetNodeSimple);
    shape::StandIn playAnim(0x5cb663u, ShapePrimaryBody(&cTSWinSceneDBShape::PlayAnimation), &StandinShapePlayAnim);
    shape::StandIn setRot(0x5cd2a6u, ShapePrimaryBody(&cTSWinSceneDBShape::SetViewerRotation), &StandinShapeSetRot);
    shape::StandIn setArea(0x5ccec2u, ShapeWinBody(&cTSWinSceneDBShape::SetArea), &StandinBaseSetArea);
    shape::StandIn frameZoom(0x5cc14eu, ShapePrimaryBody(&cTSWinSceneDBShape::FrameShapeZoom), &StandinShapeFrameZoom);
    shape::StandIn morphs(0x3ad940u, &ApplyOutfitMorphs, &StandinApplyBodyMorphs);
    shape::StandIn scaleSkel(0xae3cd0u, &nGZSceneGraph::ScaleSkeleton, &StandinScaleSkeleton);
    shape::StandIn makeDyn(0xae5840u, &nGZSceneGraph::MakeDynamicsBehaviors, &StandinMakeDynamics);
    shape::StandIn attachAnim(0xae1f50u, &nGZSceneGraph::AttachAnimation, &StandinAttachAnim);
    shape::StandIn findNode(0xae7490u, &nGZSceneGraph::FindNodeByName, &StandinFindNodeByName);
    shape::StandIn relXform(0xaeb2c0u, &nGZSceneGraph::RelativeTransform, &StandinRelativeTransform);

    struct OutfitCfg {
        const char *name;
        bool passOutfit = true;
        bool hasShape = true;
        uint32_t ageFlags = 0x08u;     // adult
        uint32_t genderFlags = 0x01u;  // male
        uint32_t speciesFlags = 0x01u; // human (0)
        bool speciesSrvPresent = true;
        uint32_t category = 0u;
        uint32_t outfitFlags = 0u;
        bool part4 = true, part8 = true, part10 = true;
        bool hasChoreo = true;
        bool hasAnimMgr = true;
        int32_t attr3a = 1, attr51 = 2;
        bool dynRet = true;
        bool dynNonNull = true;
        bool rotateHalfPi = true;
        bool hasPelvis = true;
        bool hasBound = true;
    };

    const std::vector<OutfitCfg> configs = {
        {"nullOutfit", false},
        {"noShape", true, false},
        // Human outfitFlags=0 / 0xffffffff arms
        {"h_f0_4_10", true, true, 0x01u, 0u, 0x01u, true, 0u, 0u, true, false, true},
        {"h_f0_4_only_8", true, true, 0x02u, 1u, 0x01u, true, 5u, 0xffffffffu, true, true, false},
        {"h_f0_none", true, true, 0x08u, 1u, 0x01u, true, 5u, 0u, true, false, false},
        {"h_f0_8_only", true, true, 0x08u, 1u, 0x01u, true, 5u, 0u, false, true, false},
        // Explicit bitmask arms (4, 0x10, 8)
        {"h_mask_all_ok", true, true, 0x08u, 1u, 0x01u, true, 3u, 0x1cu, true, true, true},
        {"h_mask_4_fail", true, true, 0x08u, 1u, 0x01u, true, 3u, 0x1cu, false, true, true},
        {"h_mask_10_fail", true, true, 0x08u, 1u, 0x01u, true, 3u, 0x1cu, true, true, false},
        {"h_mask_8_fail", true, true, 0x08u, 1u, 0x01u, true, 3u, 0x1cu, true, false, true},
        {"h_mask_none", true, true, 0x08u, 1u, 0x01u, true, 3u, 0x02u, false, false, false},
        // Species pose matrix (1=large dog, 2=small dog, 3=cat) + young/adult ages
        {"sp1_young", true, true, 0x01u, 1u, 0x02u, true, 0u, 0u},
        {"sp1_adult", true, true, 0x08u, 0u, 0x02u, false, 1u, 0u},
        {"sp2_young", true, true, 0x20u, 1u, 0x04u, true, 1u, 0u},
        {"sp2_adult", true, true, 0x08u, 0u, 0x04u, true, 1u, 0u},
        {"sp3_young", true, true, 0x04u, 1u, 0x08u, true, 1u, 0u},
        {"sp3_young_age5", true, true, 0x20u, 1u, 0x08u, true, 1u, 0u},
        {"sp3_adult", true, true, 0x10u, 0u, 0x08u, true, 1u, 0u},
        // Optional subsystems: no choreo, no animMgr, attrs=-1, dynRet=false, rotate=false, no pelvis, no bound
        {"noChoreo_noPelvis", true, true, 0x08u, 1u, 0x01u, true, 5u, 0u, true, true, true, false, true, 1, 2, false, false, false, false, false},
        {"noAnimMgr_noBound", true, true, 0x08u, 1u, 0x01u, true, 5u, 0u, true, true, true, true, false, -1, 2, false, false, false, true, false},
        {"dynFail_noRot", true, true, 0x08u, 1u, 0x01u, true, 5u, 0u, true, true, true, true, true, 1, -1, false, true, false, true, true},
    };

    for (const auto &cfg : configs) {
        auto run = [&](bool orig) {
            Fake com("com"), outfit("outfit"), shapeNode("shapeNode"), shape("shape"), speciesSrv("species");
            Fake pelvis("pelvis"), bound("bound");
            FakeVBaseObj choreo("choreo"), animMgr("animMgr"), dynObj("dyn"), animInstObj("animInst");
            choreo.mainSlots[31] = reinterpret_cast<void *>(&StubChoreoSetScale);
            choreo.mainSlots[40] = reinterpret_cast<void *>(&StubChoreoCollectIK);
            choreo.mainSlots[41] = reinterpret_cast<void *>(&StubChoreoClearIK);
            animMgr.mainSlots[2] = reinterpret_cast<void *>(&StubAnimMgrUpdate);

            gComFake = &com;
            gDynReturn = cfg.dynRet;
            gDynOut = cfg.dynNonNull ? dynObj.get() : nullptr;
            gAnimInstOut = cfg.dynRet ? animInstObj.get() : nullptr;
            gPelvisFake = cfg.hasPelvis ? &pelvis : nullptr;

            com.On(3, 3, [&](void *, const uint32_t *a) {
                if (a[0] == 0x65245517u) {
                    WriteOutPtr(a[2], shapeNode.get());
                    Log("com.ShapeNode");
                    return 1u;
                }
                if (a[0] == 0x3ce553fau) {
                    if (cfg.hasBound) WriteOutPtr(a[2], bound.get());
                    else WriteOutPtr(a[2], nullptr);
                    Log("com.Bound(" + std::to_string(cfg.hasBound) + ")");
                    return cfg.hasBound ? 1u : 0u;
                }
                return 0u;
            });

            outfit.On(22, 0, [&](void *, const uint32_t *) -> uint32_t { return cfg.ageFlags; });
            outfit.On(23, 0, [&](void *, const uint32_t *) -> uint32_t { return cfg.genderFlags; });
            outfit.On(24, 0, [&](void *, const uint32_t *) -> uint32_t { return cfg.speciesFlags; });
            outfit.On(27, 0, [](void *, const uint32_t *) { return std::bit_cast<uint32_t>(1.25f); });
            outfit.On(41, 0, [&](void *, const uint32_t *) -> uint32_t { Log("outfit.DefCat"); return 9u; });
            outfit.On(44, 3, [&](void *, const uint32_t *a) {
                bool ans = (a[0] == 4u) ? cfg.part4 : ((a[0] == 8u) ? cfg.part8 : cfg.part10);
                Log("outfit.HasPart(" + Hex(a[0]) + "," + std::to_string(a[1]) + "," + std::to_string(a[2]) +
                    ")=" + std::to_string(ans));
                return ans ? 1u : 0u;
            });
            outfit.On(88, 1, [&](void *, const uint32_t *a) {
                WriteOutPtr(a[0], cfg.hasShape ? shape.get() : nullptr);
                Log("outfit.GetShape(" + std::to_string(cfg.hasShape) + ")");
                return 0u;
            });
            outfit.On(90, 5, [](void *, const uint32_t *a) {
                Log("outfit.Build(" + std::to_string(a[0] != 0) + "," + std::to_string(a[1]) + "," + Hex(a[2]) +
                    "," + std::to_string(a[3]) + "," + std::to_string(a[4]) + ")");
                return 0u;
            });
            outfit.On(92, 2, [](void *, const uint32_t *a) {
                Log("outfit.PetParts(" + std::to_string(a[0] != 0) + "," + std::to_string(a[1] != 0) + ")");
                return 0u;
            });

            shapeNode.On(45, 1, [](void *, const uint32_t *a) {
                Log("shapeNode.AddChild(" + std::to_string(a[0] != 0) + ")");
                return 0u;
            });
            shapeNode.On(2, 0, [](void *, const uint32_t *) { Log("shapeNode.Release"); return 1u; });
            shape.On(1, 0, [](void *, const uint32_t *) { Log("shape.AddRef"); return 2u; });
            shape.On(2, 0, [](void *, const uint32_t *) { Log("shape.Release"); return 1u; });

            // cfx::Tramp only covers arity 0..5, so bind 6-arg slot 22 directly.
            speciesSrv.obj.table[22] = reinterpret_cast<void *>(&StubSpeciesSetAgeGender);
            speciesSrv.On(81, 3, [](void *, const uint32_t *a) {
                Log("species.Apply(" + std::to_string(a[0]) + "," + std::to_string(a[1]) + "," +
                    std::to_string(a[2] != 0) + ")");
                return 0u;
            });

            // choreo/animMgr are FakeVBaseObjs with Stub* mainSlots above.

            pelvis.On(1, 0, [](void *, const uint32_t *) { Log("pelvis.AddRef"); return 2u; });
            pelvis.On(2, 0, [](void *, const uint32_t *) { Log("pelvis.Release"); return 1u; });

            nGZCompGeom::TranslatedCuboid storedCuboid{};
            auto shapeDataFn = [&](void *, const uint32_t *) -> uint32_t {
                Log("bound.ShapeData");
                return reinterpret_cast<uint32_t>(&storedCuboid);
            };
            // In the original, overloaded ShapeData() puts non-const at slot 44 (0xb0); our cIShapeT names them
            // distinctly (ShapeData=43, ShapeDataConst=44), both returning &mData (folded 0x18ea60).
            bound.On(43, 0, shapeDataFn);
            bound.On(44, 0, shapeDataFn);
            bound.On(39, 1, [&](void *, const uint32_t *a) {
                auto *box = reinterpret_cast<nGZCompGeom::BoundBox *>(a[0]);
                box->min = {0.25f, 0.5f, 0.75f};
                box->max = {1.0f, 1.0f, 1.0f};
                Log("bound.GetBox");
                return a[0];
            });
            bound.On(2, 0, [](void *, const uint32_t *) { Log("bound.Release"); return 1u; });

            cells.Set(kCellSpeciesSrv, cfg.speciesSrvPresent ? reinterpret_cast<uintptr_t>(speciesSrv.get()) : 0u);
            ResetLog();
            gLog.reserve(96);
            AllocationCounter ac;
            void *buf = ::operator new(cTSWinSimView::kSize);
            std::memset(buf, 0, cTSWinSimView::kSize);
            auto *obj = orig ? static_cast<cTSWinSimView *>(CallThis<void *>(ctx, 0x627835, buf))
                             : ::new (buf) cTSWinSimView();
            WritePtr(buf, 0x120, cfg.hasAnimMgr ? animMgr.get() : nullptr);
            WritePtr(buf, 0x128, cfg.hasChoreo ? choreo.get() : nullptr);
            WriteU32(buf, 0x178, static_cast<uint32_t>(cfg.attr3a));
            WriteU32(buf, 0x188, static_cast<uint32_t>(cfg.attr51));

            cIGZUnknown *argOutfit = cfg.passOutfit ? reinterpret_cast<cIGZUnknown *>(outfit.get()) : nullptr;
            if (orig) {
                CallThis<void>(ctx, 0x627e26, static_cast<uint8_t *>(buf) + 0x16c, argOutfit, cfg.category,
                               cfg.outfitFlags, cfg.rotateHalfPi);
            } else {
                obj->SetOutfit(argOutfit, cfg.category, cfg.outfitFlags, cfg.rotateHalfPi);
            }
            Log("state=" + std::to_string(ReadU32(buf, 0x17c)) + "," + std::to_string(ReadU32(buf, 0x180)) + "," +
                std::to_string(ReadU32(buf, 0x184)));
            Log("boundSize=" + Hex(ReadU32(buf, 0x10c)) + "," + Hex(ReadU32(buf, 0x110)) + "," +
                Hex(ReadU32(buf, 0x114)));
            Log("cuboid=" + Hex(std::bit_cast<uint32_t>(storedCuboid.cuboid.half.x)) + "," +
                Hex(std::bit_cast<uint32_t>(storedCuboid.cuboid.half.y)) + "," +
                Hex(std::bit_cast<uint32_t>(storedCuboid.cuboid.half.z)) + "," +
                Hex(std::bit_cast<uint32_t>(storedCuboid.position.x)) + "," +
                Hex(std::bit_cast<uint32_t>(storedCuboid.position.y)) + "," +
                Hex(std::bit_cast<uint32_t>(storedCuboid.position.z)));

            if (orig) CallThis<void *>(ctx, 0x62792b, obj, 1u);
            else cTSWinSimView::DeletingDestructor(obj, nullptr, 1u);
            gComFake = nullptr;
            gPelvisFake = nullptr;
            gDynOut = nullptr;
            gAnimInstOut = nullptr;
            if (ac.Blocks() != 0 || ac.Bytes() != 0) {
                ctx.Fail("SetOutfit(%s) orig=%d leaked blocks=%lld", cfg.name, orig, ac.Blocks());
            }
            return gLog;
        };
        SameLog(ctx, cfg.name, run(true), run(false));
    }
}

namespace simview_test {
bool __cdecl StandinApplyNamedPairsForMorphs(nGZSceneGraph::cICompositionTreeNode *root, uint32_t filter,
                                             uint32_t mode, const char *first, const char *second,
                                             const nGZEvent::cAttributeValue *value, cIGZUnknown **cell)
{
    Log(std::string("ApplyNamedPairs(") + (root ? "node" : "null") + "," + Hex(filter) + "," + Hex(mode) + "," +
        first + "," + second + "," + Hex(std::bit_cast<uint32_t>(value->mValues[0])) + ")");
    if (cell && *cell == nullptr) {
        static Fake sCache("morphCache");
        static bool sInit = false;
        if (!sInit) {
            sInit = true;
            sCache.On(2, 0, [](void *, const uint32_t *) { Log("morphCache.Release"); return 1u; });
        }
        *cell = reinterpret_cast<cIGZUnknown *>(sCache.get());
    }
    return true;
}
} // namespace simview_test

// ---- 9. ApplyOutfitMorphs (0x3ad940): fat & pregnant morphs via cIChoreoQueue + ApplyNamedPairs ----
DIFF_TEST(UI_WinSimView_ApplyOutfitMorphs, 0x3ad940)
{
    using namespace simview_test;
    HeapPatches heap(ctx);
    shape::StandIn applyPairs(0xaeab90u, &nGZSceneGraph::ApplyNamedPairs, &StandinApplyNamedPairsForMorphs);

    struct Case {
        const char *name;
        bool hasQueue = true;
        bool hasOwner = true;
        bool qiNode = true;
        int32_t ageAttr = 0x18;
        uint32_t flags = 0u;
    };
    const Case cases[] = {
        {"null_queue", false},
        {"null_owner", true, false},
        {"qi_fail", true, true, false},
        {"age_neg", true, true, true, -1, 7u},
        {"age_2", true, true, true, 2, 7u},
        {"age_3_thin", true, true, true, 3, 0u},
        {"age_3_fat", true, true, true, 3, 1u},
        {"age_18_no_preg", true, true, true, 0x12, 7u},
        {"age_19_preg0", true, true, true, 0x13, 0u},
        {"age_19_preg_half", true, true, true, 0x13, 4u},
        {"age_19_preg_full", true, true, true, 0x13, 2u},
        {"age_19_both_bits_fat", true, true, true, 0x13, 0xff000007u},
        {"age_50_preg_half", true, true, true, 0x32, 5u},
        {"age_51_no_preg", true, true, true, 0x33, 6u},
    };

    for (const Case &c : cases) {
        auto run = [&](bool orig) {
            ResetLog();
            FakeVBaseObj queue("queue");
            Fake owner("owner"), root("root");
            root.On(2, 0, [](void *, const uint32_t *) { Log("root.Release"); return 1u; });
            owner.On(0, 2, [&](void *, const uint32_t *a) {
                Log("owner.QI(" + Hex(a[0]) + ")");
                if (c.qiNode && a[0] == nGZSceneGraph::cICompositionTreeNode::kIid) {
                    WriteOutPtr(a[1], root.get());
                    return 1u;
                }
                WriteOutPtr(a[1], nullptr);
                return 0u;
            });
            queue.baseFace.On(18, 0, [&](void *, const uint32_t *) {
                Log("queue.GetOwner");
                return c.hasOwner ? static_cast<uint32_t>(reinterpret_cast<uintptr_t>(owner.get())) : 0u;
            });
            using SetMorphFn = void(__fastcall *)(void *, void *, const char *, float, uint32_t);
            SetMorphFn fn = [](void *, void *, const char *name, float w, uint32_t apply) {
                Log(std::string("queue.SetMorph(") + name + "," + Hex(std::bit_cast<uint32_t>(w)) + "," +
                    std::to_string(apply & 0xffu) + ")");
            };
            queue.mainSlots[32] = reinterpret_cast<void *>(fn);
            auto *qPtr = c.hasQueue ? static_cast<nGZSceneDBAnim::cIChoreoQueue *>(queue.get()) : nullptr;
            int64_t blocks = 0, bytes = 0;
            {
                AllocationCounter ac;
                if (orig) CallCdecl<void>(ctx, 0x3ad940u, c.ageAttr, c.flags, qPtr);
                else ApplyOutfitMorphs(c.ageAttr, c.flags, qPtr);
                blocks = ac.Blocks();
                bytes = ac.Bytes();
            }
            if (blocks != 0 || bytes != 0) {
                ctx.Fail("ApplyOutfitMorphs(%s) orig=%d leaked %lld blocks", c.name, orig, blocks);
            }
            return gLog;
        };
        SameLog(ctx, c.name, run(true), run(false));
    }
}
