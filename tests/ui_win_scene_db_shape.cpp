// Differential tests for cTSWinSceneDBShape (lane 261220s; standalone-shape class, src/ui/cTSWinSceneDBShape.h):
//
// Preserves the existing member tests (UpdateScreenArea, GetViewRect, GZWin_GetScreenAreaPtr, SetArea,
// UI_WinPersonHead_SetArea) and adds full coverage of:
//   - Owned vtable pairs (0xdda748 primary, 0xdda7d0 cGZWin face) via REGISTER_VT_PAIRS
//   - Lifecycle: Create (0x5cc6f5), Construct (0x5cb195), Destruct (0x5cb25d), DeletingDestructor (0x5cb31d, +4 thunk
//     0x5cb315) with populated std::set and all 7 counted references (including virtual-base anim objects), checking
//     both flags=0 and flags=1 against original, hook adapter, and our real vtable +4 slot 170 with
//     AllocationCounter::Blocks() == 0 and FreeRecorder.
//   - QueryInterface (0x5ccdcf) on both +0 and +4 faces.
//   - Every primary slot (3..32) and every +4 override (4, 5, 64, 101, 103, 155, 157, 159, 161, 162, 163, 170).
//   - Private recursive light collector (0x5cbe0e) via LoadLighting.
//   - Folded/inherited base slots smoke checks.
#include "code_patch.h"
#include "compgeom/Matrix4.h"
#include "difftest.h"
#include "free_recorder.h"
#include "gz/WrapInt.h"
#include "gz/cGZCanvas.h"
#include "gz/cGZWinMgrW32.h"
#include "hooked_table.h"
#include "misc/Quaternion.h"
#include "misc/UtilitiesC.h"
#include "rz/StaticGetters.h"
#include "rz/cRZString.h"
#include "sg/RoofFaces.h"
#include "sg/SGNodeInterfaces.h"
#include "sg/SGUtilities.h"
#include "sg/SgSystemService.h"
#include "simantics/SimGeometry.h"
#include "shape.h"
#include "ui/cTSWinPersonHead.h"
#include "ui/cTSWinSceneDBShape.h"
#include "vt_pairs.h"

#include <bit>
#include <cfloat>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <limits>
#include <random>
#include <set>
#include <vector>

#pragma comment(linker, "/alternatename:_GZWINFX_Ctor=??0cGZWin@@QAE@XZ")
#pragma comment(linker, "/alternatename:_GZWINFX_Dtor=??1cGZWin@@UAE@XZ")
extern "C" const uint8_t GZWINFX_Ctor, GZWINFX_Dtor;

namespace {

const vtpair::Entry kSceneDBShapeVtPairs[] = {
    {"cTSWinSceneDBShape", cTSWinSceneDBShape::kVTable, &cTSWinSceneDBShape::OwnVTable},
    {"cTSWinSceneDBShape_win", cTSWinSceneDBShape::kWinVTable, &cTSWinSceneDBShape::OwnWinVTable},
};
REGISTER_VT_PAIRS(kSceneDBShapeVtPairs);

constexpr size_t kObjectSize = 0x1a0; // covers cTSWinPersonHead's float at +0x19c
constexpr size_t kShapeSize = cTSWinSceneDBShape::kSize;
constexpr unsigned kViewers = 2;

struct FakeEventBuf {
    void *vt;
    float value;
};

struct Fixture {
    alignas(8) uint8_t object[kObjectSize];
    void *shapeTable[33];
    void *faceTable[173];
    void *viewerTable[147];
    void *sceneTable[97];
    void *rootTable[97];
    void *nodeTable[97];
    void *lightRefTable[99];
    void *lightTable[59];
    void *animMgrTable[19];
    void *animTimerTable[19];
    void *choreoQueueTable[85];
    void *choreoHandlerTable[16];
    void *animResTable[42];
    void *rigMgrTable[20];
    void *lightingMgrTable[46];
    void *lightSettingsTable[11];
    void *sgSysTable[60];
    void *winMgrTable[58];
    void *canvasTable[45];
    void *cursorMgrTable[17];
    void *drawCtxTable[49];
    void *comTable[16];
    void *comDirTable[16];
    void *vbUnkTable[4];
    void *boundTable[40];
    void *strTable[16];
    int32_t vbTableAnim[2]; // [0]=0, [1]=offset from vbptr (+4) to virtual base cIGZUnknown

    struct Viewer {
        void **vtable;
        uint32_t size[3];
        uint8_t entry[0xd0];
    } viewers[kViewers];

    struct VbObj {
        void **vtable;
        int32_t *vbptr;
        uint32_t pad[2];
        void **unkVt; // +0x10 virtual base cIGZUnknown
        uint32_t tag;
    };

    struct SimpleObj {
        void **vtable;
        uint32_t tag;
        uint32_t flags;
        SimpleObj *firstChild;
        SimpleObj *nextSibling;
    };

    SimpleObj sceneObj, rootObj, shapeObj, shapeObj2, nodeObj, lightRefObj[4], lightObj[4], rigRootObj, rigChildA,
        rigChildB, rigGrandChild, rigMgrObj, lightingMgrObj, lightSettingsObj, sgSysObj, winMgrObj, canvasObj,
        cursorMgrObj, drawCtxObj, comObj, comDirObj, boundObj, strObj;
    VbObj animMgrObj, animTimerObj, timerArgObj, choreoQueueObj, handlerObj[2], cloneObj, blendObj, attachObj, animResObj;

    int32_t screen[4];
    int32_t area[4];
    int32_t canvasRect[4];
    float uiScale;
    uint32_t viewerAnswers[3];
    unsigned viewerCalls;
    bool hasCapture;
    bool baseActivateRet;
    bool baseTeardownRet;
    bool shapeQiRet;
    bool lightRefQiRet;
    bool findAnimRet;
    bool attachAnimRet;
    bool rigFound;
    bool rigCloneNull;
    bool comReturnsNull[8]; // indexed by sequence
    int comSeq;
    uint32_t rigChildFlags[3];
    float animDuration;
    int32_t timerTicks;
    bool mgrHasTimer;
    bool lightRefHasLight;
    float lightAttrVal;
    float boxOut[6];
    float localTransform[7];
    const char *strText;
    uint32_t cursorPtrBase;

    std::vector<uint32_t> log;
} gf;

uint32_t Tag(const void *p)
{
    if (p == nullptr) return 0;
    const auto *b = static_cast<const uint8_t *>(p);
    if (b >= gf.object && b < gf.object + kObjectSize) return 0x0b000000u | uint32_t(b - gf.object);
    for (unsigned k = 0; k < kViewers; ++k)
        if (p == &gf.viewers[k]) return 0x0a000000u | k;
    if (b >= reinterpret_cast<const uint8_t *>(gf.screen) && b < reinterpret_cast<const uint8_t *>(gf.screen + 4))
        return 0x05000000u | uint32_t(b - reinterpret_cast<const uint8_t *>(gf.screen));
    auto chk = [&](const void *q, uint32_t code) -> uint32_t { return p == q ? code : 0u; };
    if (auto c = chk(&gf.sceneObj, 0x1001)) return c;
    if (auto c = chk(&gf.rootObj, 0x1002)) return c;
    if (auto c = chk(&gf.shapeObj, 0x1003)) return c;
    if (auto c = chk(&gf.shapeObj2, 0x1004)) return c;
    if (auto c = chk(&gf.nodeObj, 0x1005)) return c;
    if (auto c = chk(&gf.rigRootObj, 0x1006)) return c;
    if (auto c = chk(&gf.rigChildA, 0x1007)) return c;
    if (auto c = chk(&gf.rigChildB, 0x1008)) return c;
    if (auto c = chk(&gf.rigGrandChild, 0x1009)) return c;
    for (int i = 0; i < 4; ++i) {
        if (p == &gf.lightRefObj[i]) return 0x2000u | uint32_t(i);
        if (p == &gf.lightObj[i]) return 0x2100u | uint32_t(i);
    }
    if (p == &gf.animMgrObj) return 0x3001;
    if (p == &gf.animMgrObj.unkVt) return 0x3002;
    if (p == &gf.animTimerObj) return 0x3011;
    if (p == &gf.animTimerObj.unkVt) return 0x3012;
    if (p == &gf.timerArgObj) return 0x3021;
    if (p == &gf.timerArgObj.unkVt) return 0x3022;
    if (p == &gf.choreoQueueObj) return 0x3031;
    if (p == &gf.choreoQueueObj.unkVt) return 0x3032;
    if (p == &gf.handlerObj[0]) return 0x3041;
    if (p == &gf.handlerObj[0].unkVt) return 0x3042;
    if (p == &gf.handlerObj[1]) return 0x3051;
    if (p == &gf.handlerObj[1].unkVt) return 0x3052;
    if (p == &gf.cloneObj) return 0x3061;
    if (p == &gf.cloneObj.unkVt) return 0x3062;
    if (p == &gf.blendObj) return 0x3071;
    if (p == &gf.blendObj.unkVt) return 0x3072;
    if (p == &gf.attachObj) return 0x3081;
    if (p == &gf.attachObj.unkVt) return 0x3082;
    if (p == &gf.winMgrObj) return 0x4001;
    if (p == &gf.canvasObj) return 0x4002;
    if (p == &gf.cursorMgrObj) return 0x4003;
    if (p == &gf.drawCtxObj) return 0x4004;
    if (p == &gf.boundObj) return 0x4005;
    if (p == &gf.animResObj) return 0x4006;
    if (p == &gf.animResObj.unkVt) return 0x4009;
    if (p == &gf.comObj) return 0x4007;
    if (p == &gf.sgSysObj) return 0x4008;
    if (uint32_t v = uint32_t(reinterpret_cast<uintptr_t>(p)); v >= 0xdead0000u && v <= 0xdead0100u) return v;
    return 0xffffffffu;
}

void PushLog(std::initializer_list<uint32_t> vals)
{
    gf.log.insert(gf.log.end(), vals);
}

void PushFloat(float f)
{
    gf.log.push_back(std::bit_cast<uint32_t>(f));
}

// ---- Stand-ins ----
void __fastcall StandGZWinCtor(void *self, void *) { PushLog({0x92ff2a, Tag(self)}); }
void __fastcall StandGZWinDtor(void *self, void *) { PushLog({0x930094, Tag(self)}); }
bool __fastcall StandGZWinQI(void *self, void *, uint32_t riid, void **out)
{
    PushLog({0x9325d8, Tag(self), riid});
    if (riid == 0x11111111u) {
        *out = self;
        return true;
    }
    return false;
}
bool __fastcall StandGZWinActivate(void *self, void *)
{
    PushLog({0x9317d9, Tag(self), gf.baseActivateRet ? 1u : 0u});
    return gf.baseActivateRet;
}
bool __fastcall StandGZWinTeardown(void *self, void *)
{
    PushLog({0x9330c1, Tag(self), gf.baseTeardownRet ? 1u : 0u});
    return gf.baseTeardownRet;
}
void __fastcall StandUpdateScreenArea(void *self, void *) { PushLog({103, Tag(self)}); }
void __fastcall StandSetArea(void *self, void *, int32_t l, int32_t t, int32_t r, int32_t b)
{
    PushLog({64, Tag(self), uint32_t(l), uint32_t(t), uint32_t(r), uint32_t(b)});
}
bool __fastcall StandSetCapture(void *self, void *)
{
    PushLog({0x930f6d, Tag(self)});
    return true;
}
bool __fastcall StandHasCapture(void *self, void *)
{
    PushLog({0x930f07, Tag(self), gf.hasCapture ? 1u : 0u});
    return gf.hasCapture;
}
bool __fastcall StandReleaseCapture(void *self, void *)
{
    PushLog({0x930f61, Tag(self)});
    return true;
}
void __fastcall StandSetCursor(void *self, void *, void *cursor, bool apply)
{
    PushLog({0x932be5, Tag(self), Tag(cursor), apply ? 1u : 0u});
}
uint32_t __fastcall StandSetFlag(void *self, void *, uint32_t mask, uint32_t value)
{
    PushLog({0x932c88, Tag(self), mask, value});
    return 0;
}
bool __fastcall StandOnCaptureChanged(void *self, void *, void *a, void *b)
{
    PushLog({0x1474b0, Tag(self), Tag(a), Tag(b)});
    return false;
}
bool __fastcall StandOnMouseEnter(void *self, void *, uint32_t f)
{
    PushLog({0x18a7a0, 162, Tag(self), f});
    return false;
}
bool __fastcall StandOnMouseExit(void *self, void *, uint32_t f)
{
    PushLog({0x18a7a0, 163, Tag(self), f});
    return false;
}
void *__cdecl StandGZCOM()
{
    PushLog({0x1ae18d});
    return &gf.comObj;
}
void *__cdecl StandGetStateSvc()
{
    PushLog({0x211da3});
    return &gf.sgSysObj;
}
void *__cdecl StandGetSgSys()
{
    PushLog({0x20defb});
    return &gf.sgSysObj;
}
void *__cdecl StandGetSvcD()
{
    PushLog({0x9c5bd6});
    return &gf.winMgrObj;
}
void *__fastcall StandQueryIdsA(void *holder, void *)
{
    PushLog({0x20dbd8});
    *static_cast<void **>(holder) = &gf.winMgrObj;
    return holder;
}
void __fastcall StandScopedRelease(void *holder, void *)
{
    PushLog({0x1cbd79, Tag(*static_cast<void **>(holder))});
}
void __cdecl StandGrowByShapeBounds(float *box, int32_t skipFlag, void *frame, void *node)
{
    PushLog({0xae7d00, uint32_t(skipFlag), Tag(frame), Tag(node)});
    std::memcpy(box, gf.boxOut, 24);
}
bool __cdecl StandMakeAnimBlend(void **out, void *anim, float speed, int32_t loops, float start, float end, int32_t mode,
                                float blendIn, float blendOut, float a9, float a10, float a11)
{
    PushLog({0xae4ef0, Tag(anim), std::bit_cast<uint32_t>(speed), uint32_t(loops), std::bit_cast<uint32_t>(start),
             std::bit_cast<uint32_t>(end), uint32_t(mode), std::bit_cast<uint32_t>(blendIn),
             std::bit_cast<uint32_t>(blendOut), std::bit_cast<uint32_t>(a9), std::bit_cast<uint32_t>(a10),
             std::bit_cast<uint32_t>(a11)});
    *out = &gf.blendObj;
    return true;
}
bool __cdecl StandAttachAnim(void **out, void *target, void *scene, const void *placement, void *anim, int32_t now,
                             int32_t start, float a7, float a8, uint32_t a9, uint32_t a10, float a11, void *blend,
                             uint32_t a13, uint32_t a14, float a15, float a16, const void *a17, void *a18, void *a19,
                             uint32_t a20, uint32_t a21)
{
    PushLog({0xae1f50, Tag(target), Tag(scene), Tag(placement), Tag(anim), uint32_t(now), uint32_t(start),
             std::bit_cast<uint32_t>(a7), std::bit_cast<uint32_t>(a8), a9, a10, std::bit_cast<uint32_t>(a11),
             Tag(blend), a13, a14, std::bit_cast<uint32_t>(a15), std::bit_cast<uint32_t>(a16), Tag(a18), Tag(a19), a20,
             a21});
    if (a17) {
        const auto *f = static_cast<const uint32_t *>(a17);
        for (int i = 0; i < 7; ++i) gf.log.push_back(f[i]);
    }
    *out = &gf.attachObj;
    return gf.attachAnimRet;
}

// ---- Generic fake vtable callbacks ----
bool __fastcall FakeQi(void *self, void *, uint32_t riid, void **out)
{
    PushLog({0x100, Tag(self), riid});
    if (self == &gf.shapeObj && gf.shapeQiRet) {
        *out = &gf.boundObj;
        return true;
    }
    for (int i = 0; i < 4; ++i) {
        if (self == &gf.lightRefObj[i] && gf.lightRefQiRet) {
            *out = &gf.lightRefObj[i];
            return true;
        }
    }
    return false;
}
uint32_t __fastcall FakeAddRef(void *self, void *)
{
    PushLog({0x101, Tag(self)});
    return 2;
}
uint32_t __fastcall FakeRelease(void *self, void *)
{
    PushLog({0x102, Tag(self)});
    return 1;
}
void __fastcall FakeSetFlag(void *self, void *, uint32_t mask, uint32_t value)
{
    PushLog({83, Tag(self), mask, value});
}
void *__fastcall FakeGetViewer(void *self, void *)
{
    PushLog({23, Tag(self)});
    const uint32_t answer = gf.viewerAnswers[gf.viewerCalls < 3 ? gf.viewerCalls : 2];
    ++gf.viewerCalls;
    return answer == 0 ? nullptr : &gf.viewers[answer - 1];
}
const int32_t *__fastcall FakeScreenArea(void *self, void *)
{
    PushLog({59, Tag(self)});
    return gf.screen;
}
const int32_t *__fastcall FakeAreaPtr(void *self, void *)
{
    PushLog({56, Tag(self)});
    return gf.area;
}
void __fastcall FakeSlot10(void *self, void *, float value, uint32_t second)
{
    PushLog({10, Tag(self), std::bit_cast<uint32_t>(value), second});
}
void __fastcall FakeStopAnims(void *self, void *) { PushLog({18, Tag(self)}); }
void __fastcall FakeUpdateAnim(void *self, void *) { PushLog({20, Tag(self)}); }
void __fastcall FakeSetScene(void *self, void *, void *s) { PushLog({31, Tag(self), Tag(s)}); }
void *__fastcall FakeGetScene(void *self, void *)
{
    PushLog({32, Tag(self)});
    return &gf.sceneObj;
}
uint32_t *__fastcall FakeGetTargetSize(Fixture::Viewer *self, void *, uint32_t *out)
{
    PushLog({110, Tag(self), out == nullptr ? 0u : 1u});
    std::memcpy(out, self->size, sizeof(self->size));
    return out;
}
void __fastcall FakeSetViewport(Fixture::Viewer *self, void *, uint32_t index, float x, float y, float w, float h)
{
    PushLog({128, Tag(self), index});
    PushFloat(x);
    PushFloat(y);
    PushFloat(w);
    PushFloat(h);
}
void __fastcall FakeSetClearInfo(Fixture::Viewer *self, void *, const uint32_t *info)
{
    PushLog({91, Tag(self)});
    for (int i = 0; i < 7; ++i) gf.log.push_back(info[i]);
}
void __fastcall FakeSetRenderType(Fixture::Viewer *self, void *, uint32_t type) { PushLog({97, Tag(self), type}); }
void __fastcall FakeRender(Fixture::Viewer *self, void *) { PushLog({123, Tag(self)}); }
void __fastcall FakeResizeEntries(Fixture::Viewer *self, void *, uint32_t count) { PushLog({124, Tag(self), count}); }
void __fastcall FakeSetEntryPlacement(Fixture::Viewer *self, void *, uint32_t idx, const uint32_t *p)
{
    PushLog({125, Tag(self), idx});
    for (int i = 0; i < 7; ++i) gf.log.push_back(p[i]);
}
void __fastcall FakeSetPerspective(Fixture::Viewer *self, void *, uint32_t idx, float fov)
{
    PushLog({132, Tag(self), idx, std::bit_cast<uint32_t>(fov)});
}
void __fastcall FakeSetNearFar(Fixture::Viewer *self, void *, uint32_t idx, float n, float f)
{
    PushLog({134, Tag(self), idx, std::bit_cast<uint32_t>(n), std::bit_cast<uint32_t>(f)});
}
void *__fastcall FakeGetEntry(Fixture::Viewer *self, void *, uint32_t idx)
{
    PushLog({139, Tag(self), idx});
    return self->entry;
}
void __fastcall FakeSetTranslation(void *self, void *, const uint32_t *p)
{
    PushLog({64, Tag(self), p[0], p[1], p[2]});
}
void __fastcall FakeSetRotation(void *self, void *, const uint32_t *q)
{
    PushLog({65, Tag(self), q[0], q[1], q[2], q[3]});
}
void __fastcall FakeAddExtension(void *self, void *, void *ext) { PushLog({22, Tag(self), Tag(ext)}); }
void *__fastcall FakeGetParent(void *self, void *)
{
    PushLog({34, Tag(self)});
    return &gf.rootObj;
}
void *__fastcall FakeGetNextSibling(Fixture::SimpleObj *self, void *) { return self->nextSibling; }
struct FakeRange {
    void *cur, *beg, *end;
};
FakeRange *__fastcall FakeGetChildren(Fixture::SimpleObj *self, void *, FakeRange *out)
{
    out->cur = self->firstChild;
    out->beg = self->firstChild;
    out->end = nullptr;
    return out;
}
void __fastcall FakeAddChild(void *self, void *, void *child) { PushLog({45, Tag(self), Tag(child)}); }
void __fastcall FakeRemoveChild(void *self, void *, void *child) { PushLog({46, Tag(self), Tag(child)}); }
uint32_t __fastcall FakeGetFlags(Fixture::SimpleObj *self, void *) { return self->flags; }
void *__fastcall FakeGetLocalTransform(void *self, void *, float *out)
{
    PushLog({53, Tag(self)});
    std::memcpy(out, gf.localTransform, sizeof(gf.localTransform));
    return out;
}
void __fastcall FakeClone(void *self, void *, uint32_t mode, uint32_t iid, void **out, void *ctx)
{
    PushLog({15, Tag(self), mode, iid, Tag(ctx)});
    *out = gf.rigCloneNull ? nullptr : &gf.rigRootObj;
}
void __fastcall FakeSetLightFlag(void *self, void *, uint8_t f) { PushLog({91, Tag(self), f}); }
void __fastcall FakeDropLightCopy(void *self, void *) { PushLog({92, Tag(self)}); }
void __fastcall FakeSetLight(void *self, void *, void *light) { PushLog({93, Tag(self), Tag(light)}); }
void *__fastcall FakeGetLight(void *self, void *)
{
    PushLog({95, Tag(self)});
    return gf.lightRefHasLight ? &gf.lightObj[0] : nullptr;
}
void __fastcall FakeGetAttr(void *self, void *, FakeEventBuf *ev, uint32_t id, uint32_t flags)
{
    PushLog({10, Tag(self), id, flags});
    ev->value = gf.lightAttrVal;
}
void __fastcall FakeSetAttr(void *self, void *, uint32_t id, uint32_t flags, const FakeEventBuf *ev)
{
    PushLog({7, Tag(self), id, flags, std::bit_cast<uint32_t>(ev->value)});
}
void __fastcall FakeLightSetColor(void *self, void *, const uint32_t *c)
{
    PushLog({41, Tag(self), c[0], c[1], c[2]});
}
void __fastcall FakeLightSetIntensity(void *self, void *, float v)
{
    PushLog({42, Tag(self), std::bit_cast<uint32_t>(v)});
}
void __fastcall FakeLightUpdate(void *self, void *) { PushLog({46, Tag(self)}); }
void __fastcall FakeQueueStop(void *self, void *, bool detach) { PushLog({0x300, Tag(self), detach ? 1u : 0u}); }
void __fastcall FakeQueueAddHandler(void *self, void *, void *h) { PushLog({0x317, Tag(self), Tag(h)}); }
void __fastcall FakeQueueDeactivateAll(void *self, void *) { PushLog({0x311, Tag(self)}); }
void __fastcall FakeQueueSetSkipFlag(void *self, void *, int32_t flag) { PushLog({0x330, Tag(self), uint32_t(flag)}); }
void __fastcall FakeQueueCollectIK(void *self, void *, bool inc) { PushLog({0x340, Tag(self), inc ? 1u : 0u}); }
void __fastcall FakeMgrSetTimer(void *self, void *, void *t) { PushLog({0x400, Tag(self), Tag(t)}); }
void __fastcall FakeMgrDetach(void *self, void *) { PushLog({0x401, Tag(self)}); }
void __fastcall FakeMgrUpdate(void *self, void *, bool a, bool b)
{
    PushLog({0x402, Tag(self), a ? 1u : 0u, b ? 1u : 0u});
}
void __fastcall FakeMgrAddQueue(void *self, void *, void *q) { PushLog({0x406, Tag(self), Tag(q)}); }
void *__fastcall FakeMgrTimer(void *self, void *)
{
    PushLog({0x414, Tag(self)});
    return gf.mgrHasTimer ? &gf.animTimerObj : nullptr;
}
void __fastcall FakeTimerStart(void *self, void *) { PushLog({0x500, Tag(self)}); }
int32_t __fastcall FakeTimerUpdate(void *self, void *)
{
    PushLog({0x504, Tag(self)});
    return gf.timerTicks;
}
int32_t __fastcall FakeTimerGetTicks(void *self, void *)
{
    PushLog({0x511, Tag(self)});
    return gf.timerTicks;
}
float __fastcall FakeAnimDuration(void *self, void *)
{
    PushLog({0x636, Tag(self)});
    return gf.animDuration;
}
bool __fastcall FakeSgFindAnim(void *self, void *, const char *name, void **out, uint8_t force)
{
    PushLog({0x726, Tag(self), name ? uint32_t(name[0]) : 0u, force});
    if (!gf.findAnimRet) return false;
    *out = &gf.animResObj;
    return true;
}
void *__fastcall FakeSgGetRigMgr(void *self, void *)
{
    PushLog({0x747, Tag(self)});
    return &gf.rigMgrObj;
}
void *__fastcall FakeSgGetLightingMgr(void *self, void *)
{
    PushLog({0x749, Tag(self)});
    return &gf.lightingMgrObj;
}
void *__fastcall FakeRigLoad(void *self, void *, const char *name)
{
    PushLog({0x808, Tag(self), name ? uint32_t(name[0]) : 0u});
    return nullptr;
}
void *__fastcall FakeRigGetRoot(void *self, void *, const char *name)
{
    PushLog({0x813, Tag(self), name ? uint32_t(name[0]) : 0u});
    return gf.rigFound ? &gf.rigRootObj : nullptr;
}
void *__fastcall FakeLightSettings(void *self, void *)
{
    PushLog({0x925, Tag(self)});
    return &gf.lightSettingsObj;
}
void __fastcall FakeSettingsApply(void *self, void *, void *node) { PushLog({0xa09, Tag(self), Tag(node)}); }
void __fastcall FakeDrawBegin(void *self, void *) { PushLog({0xb43, Tag(self)}); }
void __fastcall FakeDrawEnd(void *self, void *) { PushLog({0xb44, Tag(self)}); }
void *__fastcall FakeWinMgrGetCanvas(void *self, void *)
{
    PushLog({0xc26, Tag(self)});
    return &gf.canvasObj;
}
void *__fastcall FakeWinMgrGetCursorMgr(void *self, void *)
{
    PushLog({0xc33, Tag(self)});
    return &gf.cursorMgrObj;
}
void __fastcall FakeWinMgrSetCursorPos(void *self, void *, int32_t x, int32_t y)
{
    PushLog({0xc36, Tag(self), uint32_t(x), uint32_t(y)});
}
float __fastcall FakeWinMgrGetUIScale(void *self, void *, const int32_t *rect)
{
    PushLog({0xc48, Tag(self), uint32_t(rect[0]), uint32_t(rect[1]), uint32_t(rect[2]), uint32_t(rect[3])});
    return gf.uiScale;
}
void __fastcall FakeWinMgrScaleUp(void *self, void *, int32_t *x, int32_t *y)
{
    PushLog({0xc50, Tag(self), uint32_t(*x), uint32_t(*y)});
    *x += 10;
    *y += 20;
}
void __fastcall FakeWinMgrScaleRectUp(void *self, void *, int32_t *rect)
{
    PushLog({0xc52, Tag(self), uint32_t(rect[0]), uint32_t(rect[1]), uint32_t(rect[2]), uint32_t(rect[3])});
    rect[0] += 1;
    rect[1] += 2;
    rect[2] += 3;
    rect[3] += 4;
}
int32_t *__fastcall FakeCanvasGetRect(void *self, void *, int32_t *out)
{
    PushLog({0xd12, Tag(self)});
    std::memcpy(out, gf.canvasRect, 16);
    return out;
}
void *__fastcall FakeCursorGet(void *self, void *, uint32_t id)
{
    PushLog({0xe09, Tag(self), id});
    return reinterpret_cast<void *>(uintptr_t(0xdead0000u + id));
}
void __fastcall FakeCursorShow(void *self, void *) { PushLog({0xe14, Tag(self)}); }
void __fastcall FakeCursorHide(void *self, void *) { PushLog({0xe15, Tag(self)}); }
bool __fastcall FakeComGetClassObject(void *self, void *, uint32_t clsid, uint32_t iid, void **out)
{
    PushLog({0xf03, Tag(self), clsid, iid});
    const int idx = gf.comSeq++;
    if (idx < 8 && gf.comReturnsNull[idx]) {
        *out = nullptr;
        return false;
    }
    switch (clsid) {
    case 0x25232b11u: *out = &gf.sceneObj; return true;
    case 0x65246462u: *out = &gf.rootObj; return true;
    case 0xdca76dbbu: *out = &gf.viewers[0]; return true;
    case 0x253d2018u: *out = &gf.lightRefObj[idx & 3]; return true;
    case 0xc9c81b9bu: *out = &gf.lightObj[idx & 3]; return true;
    case 0x5afeef66u: *out = &gf.animMgrObj; return true;
    case 0xfafef2f2u: *out = &gf.animTimerObj; return true;
    case 0xdaff3bdau: *out = &gf.choreoQueueObj; return true;
    case 0xa9de6c9cu: *out = &gf.handlerObj[0]; return true;
    case 0x68ece76au: *out = &gf.handlerObj[1]; return true;
    default: *out = nullptr; return false;
    }
}
void *__fastcall FakeBoundGetBox(void *self, void *, float *out)
{
    PushLog({0x1039, Tag(self)});
    std::memcpy(out, gf.boxOut, 24);
    return out;
}
const char *__fastcall FakeStrToChar(void *self, void *)
{
    PushLog({0x1105, Tag(self)});
    return gf.strText;
}

void InitVb(Fixture::VbObj &o, void **vt, uint32_t tag)
{
    o.vtable = vt;
    o.vbptr = gf.vbTableAnim;
    o.pad[0] = 0;
    o.pad[1] = 0;
    o.unkVt = gf.vbUnkTable;
    o.tag = tag;
}

void InitTables()
{
    std::memset(&gf, 0, sizeof(gf));
    gf.vbTableAnim[0] = 0;
    gf.vbTableAnim[1] = 0x0c; // offset from +4 (vbptr) to +0x10 (unkVt) = 0x0c

    gf.shapeTable[10] = reinterpret_cast<void *>(&FakeSlot10);
    gf.shapeTable[18] = reinterpret_cast<void *>(&FakeStopAnims);
    gf.shapeTable[20] = reinterpret_cast<void *>(&FakeUpdateAnim);
    gf.shapeTable[23] = reinterpret_cast<void *>(&FakeGetViewer);
    gf.shapeTable[31] = reinterpret_cast<void *>(&FakeSetScene);
    gf.shapeTable[32] = reinterpret_cast<void *>(&FakeGetScene);

    gf.faceTable[56] = reinterpret_cast<void *>(&FakeAreaPtr);
    gf.faceTable[59] = reinterpret_cast<void *>(&FakeScreenArea);
    gf.faceTable[64] = reinterpret_cast<void *>(&StandSetArea);
    gf.faceTable[83] = reinterpret_cast<void *>(&FakeSetFlag);
    gf.faceTable[98] = reinterpret_cast<void *>(&StandSetCursor);

    gf.viewerTable[2] = reinterpret_cast<void *>(&FakeRelease);
    gf.viewerTable[91] = reinterpret_cast<void *>(&FakeSetClearInfo);
    gf.viewerTable[97] = reinterpret_cast<void *>(&FakeSetRenderType);
    gf.viewerTable[110] = reinterpret_cast<void *>(&FakeGetTargetSize);
    gf.viewerTable[123] = reinterpret_cast<void *>(&FakeRender);
    gf.viewerTable[124] = reinterpret_cast<void *>(&FakeResizeEntries);
    gf.viewerTable[125] = reinterpret_cast<void *>(&FakeSetEntryPlacement);
    gf.viewerTable[128] = reinterpret_cast<void *>(&FakeSetViewport);
    gf.viewerTable[132] = reinterpret_cast<void *>(&FakeSetPerspective);
    gf.viewerTable[134] = reinterpret_cast<void *>(&FakeSetNearFar);
    gf.viewerTable[139] = reinterpret_cast<void *>(&FakeGetEntry);
    gf.viewerTable[64] = reinterpret_cast<void *>(&FakeSetTranslation);
    gf.viewerTable[65] = reinterpret_cast<void *>(&FakeSetRotation);

    for (void **t : {gf.sceneTable, gf.rootTable, gf.nodeTable}) {
        t[0] = reinterpret_cast<void *>(&FakeQi);
        t[1] = reinterpret_cast<void *>(&FakeAddRef);
        t[2] = reinterpret_cast<void *>(&FakeRelease);
        t[15] = reinterpret_cast<void *>(&FakeClone);
        t[22] = reinterpret_cast<void *>(&FakeAddExtension);
        t[34] = reinterpret_cast<void *>(&FakeGetParent);
        t[38] = reinterpret_cast<void *>(&FakeGetNextSibling);
        t[42] = reinterpret_cast<void *>(&FakeGetChildren);
        t[45] = reinterpret_cast<void *>(&FakeAddChild);
        t[46] = reinterpret_cast<void *>(&FakeRemoveChild);
        t[49] = reinterpret_cast<void *>(&FakeGetFlags);
        t[53] = reinterpret_cast<void *>(&FakeGetLocalTransform);
        t[64] = reinterpret_cast<void *>(&FakeSetTranslation);
        t[65] = reinterpret_cast<void *>(&FakeSetRotation);
        t[91] = reinterpret_cast<void *>(&FakeSetLightFlag);
    }

    gf.lightRefTable[0] = reinterpret_cast<void *>(&FakeQi);
    gf.lightRefTable[1] = reinterpret_cast<void *>(&FakeAddRef);
    gf.lightRefTable[2] = reinterpret_cast<void *>(&FakeRelease);
    gf.lightRefTable[7] = reinterpret_cast<void *>(&FakeSetAttr);
    gf.lightRefTable[10] = reinterpret_cast<void *>(&FakeGetAttr);
    gf.lightRefTable[65] = reinterpret_cast<void *>(&FakeSetRotation);
    gf.lightRefTable[91] = reinterpret_cast<void *>(&FakeSetLightFlag);
    gf.lightRefTable[92] = reinterpret_cast<void *>(&FakeDropLightCopy);
    gf.lightRefTable[93] = reinterpret_cast<void *>(&FakeSetLight);
    gf.lightRefTable[95] = reinterpret_cast<void *>(&FakeGetLight);

    gf.lightTable[0] = reinterpret_cast<void *>(&FakeQi);
    gf.lightTable[1] = reinterpret_cast<void *>(&FakeAddRef);
    gf.lightTable[2] = reinterpret_cast<void *>(&FakeRelease);
    gf.lightTable[7] = reinterpret_cast<void *>(&FakeSetAttr);
    gf.lightTable[10] = reinterpret_cast<void *>(&FakeGetAttr);
    gf.lightTable[41] = reinterpret_cast<void *>(&FakeLightSetColor);
    gf.lightTable[42] = reinterpret_cast<void *>(&FakeLightSetIntensity);
    gf.lightTable[46] = reinterpret_cast<void *>(&FakeLightUpdate);

    gf.animMgrTable[0] = reinterpret_cast<void *>(&FakeMgrSetTimer);
    gf.animMgrTable[1] = reinterpret_cast<void *>(&FakeMgrDetach);
    gf.animMgrTable[2] = reinterpret_cast<void *>(&FakeMgrUpdate);
    gf.animMgrTable[6] = reinterpret_cast<void *>(&FakeMgrAddQueue);
    gf.animMgrTable[14] = reinterpret_cast<void *>(&FakeMgrTimer);

    gf.animTimerTable[0] = reinterpret_cast<void *>(&FakeTimerStart);
    gf.animTimerTable[4] = reinterpret_cast<void *>(&FakeTimerUpdate);
    gf.animTimerTable[11] = reinterpret_cast<void *>(&FakeTimerGetTicks);

    gf.choreoQueueTable[0] = reinterpret_cast<void *>(&FakeQueueStop);
    gf.choreoQueueTable[17] = reinterpret_cast<void *>(&FakeQueueAddHandler);
    gf.choreoQueueTable[11] = reinterpret_cast<void *>(&FakeQueueDeactivateAll);
    gf.choreoQueueTable[30] = reinterpret_cast<void *>(&FakeQueueSetSkipFlag);
    gf.choreoQueueTable[40] = reinterpret_cast<void *>(&FakeQueueCollectIK);

    gf.vbUnkTable[1] = reinterpret_cast<void *>(&FakeAddRef);
    gf.vbUnkTable[2] = reinterpret_cast<void *>(&FakeRelease);

    gf.animResTable[36] = reinterpret_cast<void *>(&FakeAnimDuration);
    gf.sgSysTable[26] = reinterpret_cast<void *>(&FakeSgFindAnim);
    gf.sgSysTable[47] = reinterpret_cast<void *>(&FakeSgGetRigMgr);
    gf.sgSysTable[49] = reinterpret_cast<void *>(&FakeSgGetLightingMgr);
    gf.rigMgrTable[8] = reinterpret_cast<void *>(&FakeRigLoad);
    gf.rigMgrTable[13] = reinterpret_cast<void *>(&FakeRigGetRoot);
    gf.lightingMgrTable[25] = reinterpret_cast<void *>(&FakeLightSettings);
    gf.lightSettingsTable[9] = reinterpret_cast<void *>(&FakeSettingsApply);
    gf.drawCtxTable[43] = reinterpret_cast<void *>(&FakeDrawBegin);
    gf.drawCtxTable[44] = reinterpret_cast<void *>(&FakeDrawEnd);
    gf.winMgrTable[26] = reinterpret_cast<void *>(&FakeWinMgrGetCanvas);
    gf.winMgrTable[33] = reinterpret_cast<void *>(&FakeWinMgrGetCursorMgr);
    gf.winMgrTable[36] = reinterpret_cast<void *>(&FakeWinMgrSetCursorPos);
    gf.winMgrTable[48] = reinterpret_cast<void *>(&FakeWinMgrGetUIScale);
    gf.winMgrTable[50] = reinterpret_cast<void *>(&FakeWinMgrScaleUp);
    gf.winMgrTable[52] = reinterpret_cast<void *>(&FakeWinMgrScaleRectUp);
    gf.canvasTable[12] = reinterpret_cast<void *>(&FakeCanvasGetRect);
    gf.cursorMgrTable[9] = reinterpret_cast<void *>(&FakeCursorGet);
    gf.cursorMgrTable[14] = reinterpret_cast<void *>(&FakeCursorShow);
    gf.cursorMgrTable[15] = reinterpret_cast<void *>(&FakeCursorHide);
    gf.comTable[3] = reinterpret_cast<void *>(&FakeComGetClassObject);
    gf.boundTable[39] = reinterpret_cast<void *>(&FakeBoundGetBox);
    gf.strTable[5] = reinterpret_cast<void *>(&FakeStrToChar);

    gf.sceneObj.vtable = gf.sceneTable;
    gf.rootObj.vtable = gf.rootTable;
    gf.shapeObj.vtable = gf.shapeTable;
    gf.shapeObj2.vtable = gf.nodeTable;
    gf.nodeObj.vtable = gf.nodeTable;
    gf.rigRootObj.vtable = gf.nodeTable;
    gf.rigChildA.vtable = gf.nodeTable;
    gf.rigChildB.vtable = gf.nodeTable;
    gf.rigGrandChild.vtable = gf.nodeTable;
    gf.shapeObj.vtable = gf.nodeTable;
    for (int i = 0; i < 4; ++i) {
        gf.lightRefObj[i].vtable = gf.lightRefTable;
        gf.lightObj[i].vtable = gf.lightTable;
    }
    gf.rigMgrObj.vtable = gf.rigMgrTable;
    gf.lightingMgrObj.vtable = gf.lightingMgrTable;
    gf.lightSettingsObj.vtable = gf.lightSettingsTable;
    gf.sgSysObj.vtable = gf.sgSysTable;
    gf.winMgrObj.vtable = gf.winMgrTable;
    gf.canvasObj.vtable = gf.canvasTable;
    gf.cursorMgrObj.vtable = gf.cursorMgrTable;
    gf.drawCtxObj.vtable = gf.drawCtxTable;
    gf.comObj.vtable = gf.comTable;
    gf.boundObj.vtable = gf.boundTable;
    InitVb(gf.animResObj, gf.animResTable, 10);
    gf.strObj.vtable = gf.strTable;

    InitVb(gf.animMgrObj, gf.animMgrTable, 1);
    InitVb(gf.animTimerObj, gf.animTimerTable, 2);
    InitVb(gf.timerArgObj, gf.animTimerTable, 3);
    InitVb(gf.choreoQueueObj, gf.choreoQueueTable, 4);
    InitVb(gf.handlerObj[0], gf.choreoHandlerTable, 5);
    InitVb(gf.handlerObj[1], gf.choreoHandlerTable, 6);
    InitVb(gf.cloneObj, gf.vbUnkTable, 7);
    InitVb(gf.blendObj, gf.vbUnkTable, 8);
    InitVb(gf.attachObj, gf.vbUnkTable, 9);

    for (unsigned k = 0; k < kViewers; ++k) gf.viewers[k].vtable = gf.viewerTable;
    gf.log.reserve(2048);
}

int32_t Coord(std::mt19937 &rng)
{
    switch (rng() % 4) {
    case 0: return int32_t(rng() % 2000) - 500;
    case 1: return int32_t(rng());
    default: return int32_t(rng() % 1024);
    }
}

uint32_t Extent(std::mt19937 &rng)
{
    static const uint32_t kSpecial[] = {0, 1, 0x80000000u, 0xffffffffu, 0x7fffffffu, 0x80000001u, 16777217};
    return rng() % 4 == 0 ? kSpecial[rng() % 7] : 1 + rng() % 4096;
}

void Build(uint32_t seed)
{
    std::mt19937 rng(seed * 2654435761u + 7u);
    for (uint8_t &b : gf.object) b = uint8_t(rng());
    void *words[2] = {gf.shapeTable, gf.faceTable};
    std::memcpy(gf.object, words, sizeof(words));
    for (int32_t &c : gf.screen) c = Coord(rng);
    for (unsigned k = 0; k < kViewers; ++k) {
        gf.viewers[k].vtable = gf.viewerTable;
        gf.viewers[k].size[0] = Extent(rng);
        gf.viewers[k].size[1] = Extent(rng);
        gf.viewers[k].size[2] = uint32_t(rng());
        float fov = 0.2f + float(rng() % 100) * 0.015f;
        std::memcpy(gf.viewers[k].entry + 0x3c, &fov, 4);
        float px = float(int32_t(rng() % 20) - 10);
        float py = float(int32_t(rng() % 20) - 10);
        float pz = float(int32_t(rng() % 20) - 10);
        std::memcpy(gf.viewers[k].entry + 0x58, &px, 4);
        std::memcpy(gf.viewers[k].entry + 0x5c, &py, 4);
        std::memcpy(gf.viewers[k].entry + 0x60, &pz, 4);
        float q[4] = {0.0f, 0.0f, 0.0f, 1.0f};
        std::memcpy(gf.viewers[k].entry + 0x64, q, 16);
    }
    gf.viewerAnswers[0] = rng() % 4 == 0 ? 0 : 1 + rng() % kViewers;
    gf.viewerAnswers[1] = 1 + rng() % kViewers;
    gf.viewerAnswers[2] = 1 + rng() % kViewers;
    for (int32_t &c : gf.area) c = Coord(rng);
    gf.viewerCalls = 0;
    gf.comSeq = 0;
    gf.log.clear();
}

void AreaArgs(uint32_t seed, int32_t out[4])
{
    std::mt19937 rng(seed ^ 0x5ccec2u);
    std::memcpy(out, gf.area, 4 * sizeof(int32_t));
    if (rng() % 3 != 0) {
        int32_t &word = out[rng() % 4];
        word = wrapint::Add(word, rng() % 2 ? 1 : int32_t(rng() | 1u));
    }
}

void SetPtr(uint8_t *obj, size_t off, const void *p)
{
    std::memcpy(obj + off, &p, 4);
}

void SetU32(uint8_t *obj, size_t off, uint32_t v)
{
    std::memcpy(obj + off, &v, 4);
}

void SetF32(uint8_t *obj, size_t off, float v)
{
    std::memcpy(obj + off, &v, 4);
}

uint32_t GetU32(const uint8_t *obj, size_t off)
{
    uint32_t v;
    std::memcpy(&v, obj + off, 4);
    return v;
}

bool SameLog(difftest::Context &ctx, uint32_t seed, const std::vector<uint32_t> &logA)
{
    if (logA != gf.log) {
        size_t i = 0;
        while (i < logA.size() && i < gf.log.size() && logA[i] == gf.log[i]) ++i;
        ctx.Fail("seed %u: logs differ at word %zu (orig %zu, ours %zu): orig %08x, ours %08x", seed, i, logA.size(),
                 gf.log.size(), i < logA.size() ? logA[i] : 0u, i < gf.log.size() ? gf.log[i] : 0u);
        return false;
    }
    return true;
}

bool SameObj(difftest::Context &ctx, uint32_t seed, const uint8_t *a, const uint8_t *b, size_t size = kObjectSize)
{
    for (size_t i = 0; i < size; i += 4) {
        uint32_t wa = GetU32(a, i), wb = GetU32(b, i);
        if (!vtpair::Same(wa, wb)) {
            ctx.Fail("seed %u: object +0x%zx: orig %08x, ours %08x", seed, i, wa, wb);
            return false;
        }
    }
    return true;
}

// Helper to build a live object on the heap using the selected side (false=orig, true=ours).
// Uses StandGZWinCtor so cGZWin base doesn't require a real window manager.
uint8_t *AllocAndConstruct(difftest::Context &ctx, bool ours)
{
    using CtorFn = void *(__thiscall *)(void *);
    if (ours) {
        auto *p = static_cast<uint8_t *>(::operator new(kShapeSize));
        std::memset(p, 0xaa, kShapeSize);
        reinterpret_cast<cTSWinSceneDBShape *>(p)->Construct();
        return p;
    }
    auto *p = static_cast<uint8_t *>(::operator new(kShapeSize));
    std::memset(p, 0xaa, kShapeSize);
    ctx.Original<CtorFn>(0x5cb195)(p);
    return p;
}

void PopulateLifetimeState(uint8_t *obj, bool addLights)
{
    SetPtr(obj, 0x104, &gf.rootObj);
    SetPtr(obj, 0x108, &gf.shapeObj);
    SetPtr(obj, 0x118, &gf.sceneObj);
    SetPtr(obj, 0x11c, &gf.viewers[0]);
    SetPtr(obj, 0x120, &gf.animMgrObj);
    SetPtr(obj, 0x124, &gf.animTimerObj);
    SetPtr(obj, 0x128, &gf.choreoQueueObj);
    if (addLights) {
        // Both original and our std::set share the exact MSVC tree layout & CRT allocator.
        auto *s = reinterpret_cast<std::set<void *> *>(obj + 0x0fc);
        s->insert(&gf.lightRefObj[0]);
        s->insert(&gf.lightRefObj[1]);
        s->insert(&gf.lightRefObj[2]);
    }
}

void DestroyAndFree(difftest::Context &ctx, uint8_t *obj, bool ours)
{
    using DtorFn = void(__thiscall *)(void *);
    if (ours) {
        reinterpret_cast<cTSWinSceneDBShape *>(obj)->Destruct();
    } else {
        ctx.Original<DtorFn>(0x5cb25d)(obj);
    }
    ::operator delete(obj, kShapeSize);
}

template <typename Fn> Fn PrimarySlot(uint8_t *obj, int slot)
{
    void **vt = nullptr;
    std::memcpy(&vt, obj, sizeof(vt));
    return reinterpret_cast<Fn>(vt[slot]);
}

template <typename Fn> Fn WinSlot(uint8_t *obj, int slot)
{
    void **vt = nullptr;
    std::memcpy(&vt, obj + 4, sizeof(vt));
    return reinterpret_cast<Fn>(vt[slot]);
}

// Helper for running a slot on a constructed object using real side vtables (no fake +0/+4 tables).
struct DualObjects {
    uint8_t *orig = nullptr;
    uint8_t *ours = nullptr;
    difftest::Context &ctx;

    DualObjects(difftest::Context &c) : ctx(c)
    {
        orig = AllocAndConstruct(ctx, false);
        ours = AllocAndConstruct(ctx, true);
    }
    ~DualObjects()
    {
        DestroyAndFree(ctx, orig, false);
        DestroyAndFree(ctx, ours, true);
    }
};

} // namespace

// ---- Existing tests (kept intact) ----

DIFF_TEST(UI_WinSceneDBShape_UpdateScreenArea, 0x5cc42b)
{
    using Fn = void(__thiscall *)(void *);
    const Fn original = ctx.Original<Fn>(0x5cc42b);
    shape::StandIn update{0x930463, shape::OurVirtualBody<cGZWin>(&cGZWin::UpdateScreenArea), &StandUpdateScreenArea};
    InitTables();
    for (uint32_t seed = 0; seed < 4000; ++seed) {
        Build(seed);
        original(gf.object + 4);
        const std::vector<uint32_t> logA = gf.log;
        uint8_t objectA[kObjectSize];
        std::memcpy(objectA, gf.object, kObjectSize);

        Build(seed);
        auto *face = reinterpret_cast<cGZWin *>(gf.object + 4);
        static_cast<cTSWinSceneDBShape *>(face)->cTSWinSceneDBShape::UpdateScreenArea();
        ++ctx.cases;
        if (!SameLog(ctx, seed, logA) || !SameObj(ctx, seed, objectA, gf.object)) return;
    }
}

DIFF_TEST(UI_WinSceneDBShape_GetViewRect, 0x5ccb07)
{
    using Fn = void *(__thiscall *)(void *);
    const Fn original = ctx.Original<Fn>(0x5ccb07);
    InitTables();
    Build(1);
    auto *self = reinterpret_cast<cTSWinSceneDBShape *>(gf.object);
    ++ctx.cases;
    if (original(gf.object) != self->GetViewRect())
        ctx.Fail("original %08x, ours %08x", Tag(original(gf.object)), Tag(self->GetViewRect()));
}

DIFF_TEST(GZWin_GetScreenAreaPtr, 0x2441e0)
{
    using Fn = void *(__thiscall *)(void *);
    const Fn original = ctx.Original<Fn>(0x2441e0);
    const auto ours = reinterpret_cast<Fn>(shape::OurVirtualBody<cGZWin>(&cGZWin::GetScreenAreaPtr));
    InitTables();
    Build(2);
    void *const face = gf.object + 4;
    ++ctx.cases;
    if (original(face) != ours(face)) ctx.Fail("original %08x, ours %08x", Tag(original(face)), Tag(ours(face)));
}

DIFF_TEST(UI_WinSceneDBShape_SetArea, 0x5ccec2)
{
    using Fn = void(__thiscall *)(void *, int32_t, int32_t, int32_t, int32_t);
    const Fn original = ctx.Original<Fn>(0x5ccec2);
    shape::StandIn setArea{0x932914, shape::OurVirtualBody<cGZWin>(&cGZWin::SetArea), &StandSetArea};
    InitTables();
    for (uint32_t seed = 0; seed < 4000; ++seed) {
        Build(seed);
        int32_t a[4];
        AreaArgs(seed, a);
        original(gf.object + 4, a[0], a[1], a[2], a[3]);
        const std::vector<uint32_t> logA = gf.log;
        uint8_t objectA[kObjectSize];
        std::memcpy(objectA, gf.object, kObjectSize);

        Build(seed);
        auto *face = reinterpret_cast<cGZWin *>(gf.object + 4);
        static_cast<cTSWinSceneDBShape *>(face)->cTSWinSceneDBShape::SetArea(a[0], a[1], a[2], a[3]);
        ++ctx.cases;
        if (!SameLog(ctx, seed, logA) || !SameObj(ctx, seed, objectA, gf.object)) return;
    }
}

DIFF_TEST(UI_WinPersonHead_SetArea, 0x5c2af8)
{
    using Fn = void(__thiscall *)(void *, int32_t, int32_t, int32_t, int32_t);
    const Fn original = ctx.Original<Fn>(0x5c2af8);
    shape::StandIn setArea{0x932914, shape::OurVirtualBody<cGZWin>(&cGZWin::SetArea), &StandSetArea};
    InitTables();
    for (uint32_t seed = 0; seed < 2000; ++seed) {
        Build(seed);
        int32_t a[4];
        AreaArgs(seed, a);
        original(gf.object + 4, a[0], a[1], a[2], a[3]);
        const std::vector<uint32_t> logA = gf.log;
        uint8_t objectA[kObjectSize];
        std::memcpy(objectA, gf.object, kObjectSize);

        Build(seed);
        auto *face = reinterpret_cast<cGZWin *>(gf.object + 4);
        static_cast<cTSWinPersonHead *>(face)->cTSWinPersonHead::SetArea(a[0], a[1], a[2], a[3]);
        ++ctx.cases;
        if (!SameLog(ctx, seed, logA) || !SameObj(ctx, seed, objectA, gf.object)) return;
    }
}

// ---- Lifecycle: Create, Construct, Destruct, DeletingDestructor ----

DIFF_TEST(UI_WinSceneDBShape_CreateAndConstruct, 0x5cc6f5)
{
    shape::StandIn gzCtor{0x92ff2a, const_cast<uint8_t *>(&GZWINFX_Ctor), &StandGZWinCtor};
    shape::StandIn gzDtor{0x930094, const_cast<uint8_t *>(&GZWINFX_Dtor), &StandGZWinDtor};
    InitTables();

    using CreateFn = void *(__cdecl *)();
    const auto origCreate = ctx.Original<CreateFn>(0x5cc6f5);
    const auto origDtor = ctx.Original<void(__thiscall *)(void *)>(0x5cb25d);

    uint8_t *origObj = nullptr;
    uint8_t *ourObj = nullptr;
    {
        std::vector<uint32_t> logA, logB;
        logA.reserve(32);
        logB.reserve(32);
        difftest::AllocationCounter ac;
        gf.log.clear();
        origObj = static_cast<uint8_t *>(origCreate());
        origDtor(origObj);
        ::operator delete(origObj, kShapeSize);
        ac.Stop();
        logA = gf.log;
        ++ctx.cases;
        if (ac.Blocks() != 0) {
            ctx.Fail("orig Create+Destruct leaked %lld blocks", ac.Blocks());
            return;
        }
        difftest::AllocationCounter ac2;
        gf.log.clear();
        ourObj = reinterpret_cast<uint8_t *>(cTSWinSceneDBShape::Create());
        reinterpret_cast<cTSWinSceneDBShape *>(ourObj)->Destruct();
        ::operator delete(ourObj, kShapeSize);
        ac2.Stop();
        logB = gf.log;
        ++ctx.cases;
        if (ac2.Blocks() != 0) {
            ctx.Fail("ours Create+Destruct leaked %lld blocks", ac2.Blocks());
            return;
        }
        if (logA.size() != logB.size()) {
            ctx.Fail("Create log size mismatch");
            return;
        }
    }

    // Verify initialized fields and vtable words via Construct on pre-filled blocks.
    alignas(8) uint8_t bufA[kShapeSize], bufB[kShapeSize];
    std::memset(bufA, 0x55, sizeof(bufA));
    std::memset(bufB, 0x55, sizeof(bufB));
    gf.log.clear();
    ctx.Original<void *(__thiscall *)(void *)>(0x5cb195)(bufA);
    const auto logA = gf.log;
    gf.log.clear();
    reinterpret_cast<cTSWinSceneDBShape *>(bufB)->Construct();
    ++ctx.cases;
    if (!SameLog(ctx, 1, logA)) return;
    if (!vtpair::IsTableOf(GetU32(bufA, 0), vtpair::Side::Original, cTSWinSceneDBShape::kVTable) ||
        !vtpair::IsTableOf(GetU32(bufB, 0), vtpair::Side::Ours, cTSWinSceneDBShape::kVTable) ||
        !vtpair::IsTableOf(GetU32(bufA, 4), vtpair::Side::Original, cTSWinSceneDBShape::kWinVTable) ||
        !vtpair::IsTableOf(GetU32(bufB, 4), vtpair::Side::Ours, cTSWinSceneDBShape::kWinVTable)) {
        ctx.Fail("vtable words mismatch after Construct");
        return;
    }
    const size_t kCheckedOffsets[] = {0x104, 0x108, 0x118, 0x11c, 0x120, 0x124, 0x128, 0x130, 0x138, 0x13c,
                                      0x140, 0x144, 0x164, 0x168};
    for (size_t off : kCheckedOffsets) {
        if (GetU32(bufA, off) != GetU32(bufB, off)) {
            ctx.Fail("Construct field +0x%zx: orig %08x, ours %08x", off, GetU32(bufA, off), GetU32(bufB, off));
            return;
        }
    }
    if (bufA[0x12c] != bufB[0x12c] || bufA[0x158] != bufB[0x158] || bufA[0x159] != bufB[0x159] ||
        bufA[0x15a] != bufB[0x15a]) {
        ctx.Fail("Construct bool flags mismatch");
        return;
    }
    // Verify DEVIATION(init) zero-initialized fields on ours.
    for (size_t off : {0x10cu, 0x110u, 0x114u, 0x134u, 0x148u, 0x14cu, 0x150u, 0x154u, 0x15cu, 0x160u}) {
        if (GetU32(bufB, off) != 0u) {
            ctx.Fail("DEVIATION(init) field +0x%zx not zero: %08x", off, GetU32(bufB, off));
            return;
        }
    }
    ctx.Original<void(__thiscall *)(void *)>(0x5cb25d)(bufA);
    reinterpret_cast<cTSWinSceneDBShape *>(bufB)->Destruct();
}

DIFF_TEST(UI_WinSceneDBShape_DestructAndDeleting, 0x5cb31d)
{
    shape::StandIn gzCtor{0x92ff2a, const_cast<uint8_t *>(&GZWINFX_Ctor), &StandGZWinCtor};
    shape::StandIn gzDtor{0x930094, const_cast<uint8_t *>(&GZWINFX_Dtor), &StandGZWinDtor};
    InitTables();

    using DelFn = void *(__thiscall *)(void *, uint32_t);
    const auto origDel = ctx.Original<DelFn>(0x5cb31d);
    const auto origSlot170 = ctx.Original<DelFn>(0x5cb315);
    const HookSpec *delHook = hookedtable::HookAt(0x5cb31d);
    if (!delHook) {
        ctx.Fail("missing hook for 0x5cb31d");
        return;
    }
    const auto hookDel = reinterpret_cast<DelFn>(delHook->replacement);

    // 4-way populated lifetime test: flags=0 and flags=1 across original, hook adapter, and real vtable +4 slot 170.
    for (uint32_t flags : {0u, 1u}) {
        // 1. Original 0x5cb31d vs Hook adapter (0x5cb31d)
        uint8_t *oA = AllocAndConstruct(ctx, false);
        PopulateLifetimeState(oA, true);
        gf.log.clear();
        bool freedA = false;
        void *retA = nullptr;
        {
            difftest::FreeRecorder fr;
            difftest::AllocationCounter ac;
            retA = origDel(oA, flags);
            fr.Stop();
            ac.Stop();
            freedA = fr.Freed(oA);
            // Only the 3 populated nodes + head node + object (if flags&1) should be freed.
            const long long expected = flags ? -5 : -4;
            if (ac.Blocks() != expected) {
                ctx.Fail("orig deleting(flags=%u) unexpected block delta %lld (expected %lld)", flags, ac.Blocks(),
                         expected);
                return;
            }
        }
        const auto logA = gf.log;
        if (!freedA) ::operator delete(oA, kShapeSize);

        uint8_t *oB = AllocAndConstruct(ctx, true);
        PopulateLifetimeState(oB, true);
        gf.log.clear();
        bool freedB = false;
        void *retB = nullptr;
        {
            difftest::FreeRecorder fr;
            difftest::AllocationCounter ac;
            retB = hookDel(oB, flags);
            fr.Stop();
            ac.Stop();
            freedB = fr.Freed(oB);
            const long long expected = flags ? -5 : -4;
            if (ac.Blocks() != expected) {
                ctx.Fail("hook deleting(flags=%u) unexpected block delta %lld (expected %lld)", flags, ac.Blocks(),
                         expected);
                return;
            }
        }
        ++ctx.cases;
        if (!SameLog(ctx, flags, logA) || freedA != freedB || (retA == oA) != (retB == oB)) {
            ctx.Fail("hook deleting(flags=%u) mismatch: freed %d/%d ret %d/%d", flags, freedA, freedB, retA == oA,
                     retB == oB);
            return;
        }
        if (!freedB) ::operator delete(oB, kShapeSize);

        // 2. Original +4 slot 170 thunk (0x5cb315) vs our real C++ vtable +4 slot 170
        uint8_t *sA = AllocAndConstruct(ctx, false);
        PopulateLifetimeState(sA, true);
        gf.log.clear();
        bool sFreedA = false;
        void *sRetA = nullptr;
        {
            difftest::FreeRecorder fr;
            sRetA = origSlot170(sA + 4, flags);
            fr.Stop();
            sFreedA = fr.Freed(sA);
        }
        const auto sLogA = gf.log;
        if (!sFreedA) ::operator delete(sA, kShapeSize);

        uint8_t *sB = AllocAndConstruct(ctx, true);
        PopulateLifetimeState(sB, true);
        // Junk the secondary vptr? Keep primary valid so slot 170 runs our real deleting thunk.
        gf.log.clear();
        bool sFreedB = false;
        void *sRetB = nullptr;
        {
            difftest::FreeRecorder fr;
            sRetB = WinSlot<DelFn>(sB, 170)(sB + 4, flags);
            fr.Stop();
            sFreedB = fr.Freed(sB);
        }
        ++ctx.cases;
        if (!SameLog(ctx, 100 + flags, sLogA) || sFreedA != sFreedB || (sRetA == sA) != (sRetB == sB)) {
            ctx.Fail("vtable+4 slot170(flags=%u) mismatch: freed %d/%d", flags, sFreedA, sFreedB);
            return;
        }
        if (!sFreedB) ::operator delete(sB, kShapeSize);
    }

    // 3. True 4-way populated lifetime matrix for mLightNodes (CRT std::set) and all refs:
    //    (orig ctor, orig dtor), (orig ctor, ours dtor), (ours ctor, orig dtor), (ours ctor, ours dtor).
    {
        std::vector<uint32_t> refLog;
        for (int pair = 0; pair < 4; ++pair) {
            const bool ctorOurs = (pair & 2) != 0;
            const bool dtorOurs = (pair & 1) != 0;
            gf.log.clear();
            difftest::AllocationCounter ac;
            uint8_t *p = AllocAndConstruct(ctx, ctorOurs);
            PopulateLifetimeState(p, true);
            DestroyAndFree(ctx, p, dtorOurs);
            ac.Stop();
            ++ctx.cases;
            if (ac.Blocks() != 0) {
                ctx.Fail("4-way populated lifetime (ctorOurs=%d, dtorOurs=%d) leaked %lld blocks", ctorOurs, dtorOurs,
                         ac.Blocks());
                return;
            }
            if (pair == 0) {
                refLog = gf.log;
            } else if (!SameLog(ctx, uint32_t(300 + pair), refLog)) {
                return;
            }
        }
    }
    // 3b. Full create + populate + deleting dtor(1) -> AllocationCounter::Blocks() == 0.
    {
        difftest::AllocationCounter ac;
        uint8_t *p = AllocAndConstruct(ctx, true);
        PopulateLifetimeState(p, true);
        WinSlot<DelFn>(p, 170)(p + 4, 1);
        ac.Stop();
        ++ctx.cases;
        if (ac.Blocks() != 0) {
            ctx.Fail("populated Create+Populate+Deleting(1) leaked %lld blocks", ac.Blocks());
            return;
        }
    }
    // 4. Empty Destruct check (null refs, empty set).
    {
        uint8_t *oA = AllocAndConstruct(ctx, false);
        uint8_t *oB = AllocAndConstruct(ctx, true);
        gf.log.clear();
        ctx.Original<void(__thiscall *)(void *)>(0x5cb25d)(oA);
        const auto logA = gf.log;
        gf.log.clear();
        reinterpret_cast<cTSWinSceneDBShape *>(oB)->Destruct();
        // Compare cTSWinSceneDBShape's own state (skipping cGZWin base bytes, freed std::set head pointer at +0xfc,
        // and DEVIATION(init) zero-initialized fields +0x10c..0x114, +0x134, +0x148..0x154, +0x15c..0x160).
        ++ctx.cases;
        bool ok = SameLog(ctx, 200, logA);
        if (ok && (!vtpair::Same(GetU32(oA, 0), GetU32(oB, 0)) || !vtpair::Same(GetU32(oA, 4), GetU32(oB, 4)) ||
                   GetU32(oA, 0x100) != GetU32(oB, 0x100) || GetU32(oA, 0x104) != GetU32(oB, 0x104) ||
                   GetU32(oA, 0x108) != GetU32(oB, 0x108) || GetU32(oA, 0x118) != GetU32(oB, 0x118) ||
                   GetU32(oA, 0x11c) != GetU32(oB, 0x11c) || GetU32(oA, 0x120) != GetU32(oB, 0x120) ||
                   GetU32(oA, 0x124) != GetU32(oB, 0x124) || GetU32(oA, 0x128) != GetU32(oB, 0x128))) {
            ctx.Fail("empty Destruct state mismatch (vptr/size/refs)");
            ok = false;
        }
        ::operator delete(oA, kShapeSize);
        ::operator delete(oB, kShapeSize);
        if (!ok) return;
    }
}

// ---- QueryInterface and folded getters ----

DIFF_TEST(UI_WinSceneDBShape_QueryInterfaceAndGetters, 0x5ccdcf)
{
    shape::StandIn gzCtor{0x92ff2a, const_cast<uint8_t *>(&GZWINFX_Ctor), &StandGZWinCtor};
    shape::StandIn gzDtor{0x930094, const_cast<uint8_t *>(&GZWINFX_Dtor), &StandGZWinDtor};
    shape::StandIn gzQi{0x9325d8, shape::OurVirtualBody<cGZWin>(&cGZWin::QueryInterface), &StandGZWinQI};
    InitTables();
    DualObjects d(ctx);
    SetPtr(d.orig, 0x118, &gf.sceneObj);
    SetPtr(d.ours, 0x118, &gf.sceneObj);
    SetPtr(d.orig, 0x11c, &gf.viewers[1]);
    SetPtr(d.ours, 0x11c, &gf.viewers[1]);
    SetPtr(d.orig, 0x128, &gf.choreoQueueObj);
    SetPtr(d.ours, 0x128, &gf.choreoQueueObj);

    using QiFn = bool(__thiscall *)(void *, uint32_t, void **);
    using PtrFn = void *(__thiscall *)(void *);
    const auto origQi = ctx.Original<QiFn>(0x5ccdcf);
    for (uint32_t riid : {cITSWinSceneDBShape::kIid, 0x11111111u, 0x99999999u}) {
        void *outA = reinterpret_cast<void *>(0x1234), *outB = reinterpret_cast<void *>(0x1234);
        gf.log.clear();
        const bool rA = origQi(d.orig, riid, &outA);
        const auto logA = gf.log;
        gf.log.clear();
        const bool rB = PrimarySlot<QiFn>(d.ours, 0)(d.ours, riid, &outB);
        ++ctx.cases;
        if (rA != rB ||
            (rA && (uintptr_t(outA) - uintptr_t(d.orig)) != (uintptr_t(outB) - uintptr_t(d.ours))) ||
            (!rA && (outA != reinterpret_cast<void *>(0x1234) || outB != reinterpret_cast<void *>(0x1234))) ||
            !SameLog(ctx, riid, logA)) {
            ctx.Fail("QI(+0) riid=%08x mismatch r=%d/%d", riid, rA, rB);
            return;
        }
        // Also via +4 face vtable slot 0!
        outA = outB = reinterpret_cast<void *>(0x5678);
        gf.log.clear();
        const bool r2A = origQi(d.orig, riid, &outA);
        const auto log2A = gf.log;
        gf.log.clear();
        const bool r2B = WinSlot<QiFn>(d.ours, 0)(d.ours + 4, riid, &outB);
        ++ctx.cases;
        if (r2A != r2B ||
            (r2A && (uintptr_t(outA) - uintptr_t(d.orig)) != (uintptr_t(outB) - uintptr_t(d.ours))) ||
            (!r2A && (outA != reinterpret_cast<void *>(0x5678) || outB != reinterpret_cast<void *>(0x5678))) ||
            !SameLog(ctx, riid + 1, log2A)) {
            ctx.Fail("QI(+4) riid=%08x mismatch r=%d/%d", riid, r2A, r2B);
            return;
        }
    }
    // Folded primary getters: slot 3 (AsWin), slot 16 (GetChoreoQueue), slot 23 (GetViewer), slot 32 (GetScene).
    ++ctx.cases;
    if (PrimarySlot<PtrFn>(d.ours, 3)(d.ours) != d.ours + 4 ||
        PrimarySlot<PtrFn>(d.ours, 16)(d.ours) != &gf.choreoQueueObj ||
        PrimarySlot<PtrFn>(d.ours, 23)(d.ours) != &gf.viewers[1] ||
        PrimarySlot<PtrFn>(d.ours, 32)(d.ours) != &gf.sceneObj) {
        ctx.Fail("folded primary getters mismatch");
        return;
    }
    // Clear refs before DualObjects dtor so StandGZWinDtor doesn't see fake releases.
    SetPtr(d.orig, 0x118, nullptr);
    SetPtr(d.ours, 0x118, nullptr);
    SetPtr(d.orig, 0x11c, nullptr);
    SetPtr(d.ours, 0x11c, nullptr);
    SetPtr(d.orig, 0x128, nullptr);
    SetPtr(d.ours, 0x128, nullptr);
}

// ---- Primary slots 4..8, 18, 19, 24, 25 ----

DIFF_TEST(UI_WinSceneDBShape_SetShapeNode, 0x5cd042)
{
    shape::StandIn gzCtor{0x92ff2a, const_cast<uint8_t *>(&GZWINFX_Ctor), &StandGZWinCtor};
    shape::StandIn gzDtor{0x930094, const_cast<uint8_t *>(&GZWINFX_Dtor), &StandGZWinDtor};
    shape::StandIn grow{0xae7d00, &nGZSceneGraph::GrowByShapeBounds, &StandGrowByShapeBounds};
    InitTables();

    using Fn4 = bool(__thiscall *)(void *, void *, uint32_t);
    using Fn5 = bool(__thiscall *)(void *, void *, void *);
    const auto orig4 = ctx.Original<Fn4>(0x5cd383);
    const auto orig5 = ctx.Original<Fn5>(0x5cd042);

    const float kBoxes[][6] = {
        {1.0f, 2.0f, -3.0f, 5.0f, 6.0f, 7.0f},   // min.z < 0 -> clamped to 0
        {1.0f, 2.0f, 0.5f, 5.0f, 6.0f, 7.0f},    // 0 < min.z < 1 -> not clamped
        {1.0f, 2.0f, 3.0f, 5.0f, 6.0f, 7.0f},    // valid box
        {10.0f, 2.0f, 3.0f, 5.0f, 6.0f, 7.0f},   // inverted x -> 0x19d690 fallback
        {1.0f, 10.0f, 3.0f, 5.0f, 6.0f, 7.0f},   // inverted y -> fallback
        {1.0f, 2.0f, 10.0f, 5.0f, 6.0f, 7.0f},   // inverted z -> fallback
    };
    for (int mask = 0; mask < 16; ++mask) {
        for (size_t bi = 0; bi < 6; ++bi) {
            std::memcpy(gf.boxOut, kBoxes[bi], 24);
            void *const oldShape = (mask & 1) ? &gf.shapeObj : nullptr;
            void *const newShape = (mask & 2) ? &gf.shapeObj2 : nullptr;
            void *const queue = (mask & 4) ? &gf.choreoQueueObj : nullptr;
            void *const bound = (mask & 8) ? &gf.boundObj : nullptr;

            DualObjects d(ctx);
            for (uint8_t *o : {d.orig, d.ours}) {
                SetPtr(o, 0x104, &gf.rootObj);
                SetPtr(o, 0x108, oldShape);
                SetPtr(o, 0x128, queue);
            }
            gf.log.clear();
            const bool rA = orig5(d.orig, newShape, bound);
            const auto logA = gf.log;
            gf.log.clear();
            const bool rB = PrimarySlot<Fn5>(d.ours, 5)(d.ours, newShape, bound);
            ++ctx.cases;
            if (rA != rB || !SameLog(ctx, uint32_t(mask * 10 + bi), logA) ||
                (newShape != nullptr && (GetU32(d.orig, 0x10c) != GetU32(d.ours, 0x10c) ||
                                         GetU32(d.orig, 0x110) != GetU32(d.ours, 0x110) ||
                                         GetU32(d.orig, 0x114) != GetU32(d.ours, 0x114)))) {
                ctx.Fail("SetShapeNode mask=%d bi=%zu mismatch", mask, bi);
                return;
            }
            for (uint8_t *o : {d.orig, d.ours}) {
                SetPtr(o, 0x104, nullptr);
                SetPtr(o, 0x108, nullptr);
                SetPtr(o, 0x128, nullptr);
            }
        }
    }
    // Slot 4 forwards to slot 5 with bounds = nullptr.
    {
        DualObjects d(ctx);
        std::memcpy(gf.boxOut, kBoxes[1], 24);
        SetPtr(d.orig, 0x104, &gf.rootObj);
        SetPtr(d.ours, 0x104, &gf.rootObj);
        gf.log.clear();
        const bool rA = orig4(d.orig, &gf.shapeObj, 0xdeadbeefu);
        const auto logA = gf.log;
        gf.log.clear();
        const bool rB = PrimarySlot<Fn4>(d.ours, 4)(d.ours, &gf.shapeObj, 0xdeadbeefu);
        ++ctx.cases;
        if (rA != rB) {
            ctx.Fail("SetShapeNodeSimple ret mismatch %d vs %d", rA, rB);
            return;
        }
        if (!SameLog(ctx, 999, logA)) return;
        SetPtr(d.orig, 0x104, nullptr);
        SetPtr(d.ours, 0x104, nullptr);
        SetPtr(d.orig, 0x108, nullptr);
        SetPtr(d.ours, 0x108, nullptr);
    }
}

DIFF_TEST(UI_WinSceneDBShape_SimpleSlots, 0x5ccade)
{
    shape::StandIn gzCtor{0x92ff2a, const_cast<uint8_t *>(&GZWINFX_Ctor), &StandGZWinCtor};
    shape::StandIn gzDtor{0x930094, const_cast<uint8_t *>(&GZWINFX_Dtor), &StandGZWinDtor};
    shape::StandIn setFlag{0x932c88, shape::OurVirtualBody<cGZWin>(&cGZWin::SetFlag), &StandSetFlag};
    InitTables();
    DualObjects d(ctx);

    using QiShapeFn = bool(__thiscall *)(void *, uint32_t, void **);
    using VecFn = bool(__thiscall *)(void *, const float *);
    using VoidFn = void(__thiscall *)(void *);
    using BoolFn = void(__thiscall *)(void *, uint32_t);
    using MarginsFn = void(__thiscall *)(void *, int32_t, int32_t, int32_t, int32_t);
    using RotCtrlFn = void(__thiscall *)(void *, uint32_t, uint32_t, float, float);

    // Slot 6: QueryShapeInterface (null, false, true)
    for (int c = 0; c < 3; ++c) {
        void *s = c == 0 ? nullptr : &gf.shapeObj;
        gf.shapeQiRet = (c == 2);
        SetPtr(d.orig, 0x108, s);
        SetPtr(d.ours, 0x108, s);
        void *oA = nullptr, *oB = nullptr;
        gf.log.clear();
        bool rA = ctx.Original<QiShapeFn>(0x5ccade)(d.orig, 0x1234, &oA);
        auto logA = gf.log;
        gf.log.clear();
        bool rB = PrimarySlot<QiShapeFn>(d.ours, 6)(d.ours, 0x1234, &oB);
        ++ctx.cases;
        if (rA != rB || oA != oB) {
            ctx.Fail("QueryShapeInterface(%d) mismatch r=%d/%d out=%p/%p", c, rA, rB, oA, oB);
            return;
        }
        if (!SameLog(ctx, uint32_t(c), logA)) return;
    }

    // Slot 7 & 8: SetViewerTranslation / SetViewerRotation (null and non-null, incl. -0.0f bit check)
    const float pos[3] = {1.5f, -2.5f, 3.25f};
    const float quat[4] = {0.1f, -0.2f, 0.0f, 0.9f};
    for (int hasV = 0; hasV < 2; ++hasV) {
        void *v = hasV ? &gf.viewers[0] : nullptr;
        SetPtr(d.orig, 0x11c, v);
        SetPtr(d.ours, 0x11c, v);
        gf.log.clear();
        bool rA = ctx.Original<VecFn>(0x5cd391)(d.orig, pos);
        auto logA = gf.log;
        gf.log.clear();
        bool rB = PrimarySlot<VecFn>(d.ours, 7)(d.ours, pos);
        ++ctx.cases;
        if (rA != rB) {
            ctx.Fail("SetViewerTranslation(%d) ret mismatch %d vs %d", hasV, rA, rB);
            return;
        }
        if (!SameLog(ctx, uint32_t(10 + hasV), logA)) return;

        gf.log.clear();
        rA = ctx.Original<VecFn>(0x5cd2a6)(d.orig, quat);
        logA = gf.log;
        gf.log.clear();
        rB = PrimarySlot<VecFn>(d.ours, 8)(d.ours, quat);
        ++ctx.cases;
        if (rA != rB) {
            ctx.Fail("SetViewerRotation(%d) ret mismatch %d vs %d", hasV, rA, rB);
            return;
        }
        if (!SameLog(ctx, uint32_t(20 + hasV), logA)) return;
    }

    // Slot 18: StopAnimations (null / non-null)
    for (int hasQ = 0; hasQ < 2; ++hasQ) {
        void *q = hasQ ? &gf.choreoQueueObj : nullptr;
        SetPtr(d.orig, 0x128, q);
        SetPtr(d.ours, 0x128, q);
        gf.log.clear();
        ctx.Original<VoidFn>(0x5cce10)(d.orig);
        auto logA = gf.log;
        gf.log.clear();
        PrimarySlot<VoidFn>(d.ours, 18)(d.ours);
        ++ctx.cases;
        if (!SameLog(ctx, uint32_t(30 + hasQ), logA)) return;
    }

    // Slot 19: SetAnimate (0, 1, junk upper bytes)
    for (uint32_t v : {0u, 1u, 0xabcdef00u, 0xabcdef01u}) {
        ctx.Original<BoolFn>(0x5cceb5)(d.orig, v);
        PrimarySlot<BoolFn>(d.ours, 19)(d.ours, v);
        ++ctx.cases;
        if (d.orig[0x12c] != d.ours[0x12c]) {
            ctx.Fail("SetAnimate(%08x): orig %u ours %u", v, d.orig[0x12c], d.ours[0x12c]);
            return;
        }
    }

    // Slot 24: SetMargins
    ctx.Original<MarginsFn>(0x5cd27b)(d.orig, -5, 100, INT32_MIN, INT32_MAX);
    PrimarySlot<MarginsFn>(d.ours, 24)(d.ours, -5, 100, INT32_MIN, INT32_MAX);
    ++ctx.cases;
    for (size_t off : {0x138u, 0x13cu, 0x140u, 0x144u}) {
        if (GetU32(d.orig, off) != GetU32(d.ours, off)) {
            ctx.Fail("SetMargins +0x%zx mismatch", off);
            return;
        }
    }

    // Slot 25: SetRotationControl (all 4 combos of allowX, allowY)
    for (uint32_t x = 0; x < 2; ++x) {
        for (uint32_t y = 0; y < 2; ++y) {
            gf.log.clear();
            ctx.Original<RotCtrlFn>(0x5cc55e)(d.orig, x, y, 0.25f, -0.5f);
            auto logA = gf.log;
            gf.log.clear();
            PrimarySlot<RotCtrlFn>(d.ours, 25)(d.ours, x, y, 0.25f, -0.5f);
            ++ctx.cases;
            if (!SameLog(ctx, 40 + x * 2 + y, logA) || d.orig[0x158] != d.ours[0x158] ||
                d.orig[0x159] != d.ours[0x159] || GetU32(d.orig, 0x15c) != GetU32(d.ours, 0x15c) ||
                GetU32(d.orig, 0x160) != GetU32(d.ours, 0x160)) {
                ctx.Fail("SetRotationControl(%u,%u) mismatch", x, y);
                return;
            }
        }
    }

    for (uint8_t *o : {d.orig, d.ours}) {
        SetPtr(o, 0x108, nullptr);
        SetPtr(o, 0x11c, nullptr);
        SetPtr(o, 0x128, nullptr);
    }
}

// ---- FrameShape (0x5cbec9) and FrameShapeZoom (0x5cc14e) ----

DIFF_TEST(UI_WinSceneDBShape_FrameShape, 0x5cbec9)
{
    shape::StandIn gzCtor{0x92ff2a, const_cast<uint8_t *>(&GZWINFX_Ctor), &StandGZWinCtor};
    shape::StandIn gzDtor{0x930094, const_cast<uint8_t *>(&GZWINFX_Dtor), &StandGZWinDtor};
    InitTables();
    DualObjects d(ctx);
    using Fn9 = void(__thiscall *)(void *);
    using Fn10 = void(__thiscall *)(void *, float, float);
    const auto orig9 = ctx.Original<Fn9>(0x5cbec9);
    const auto orig10 = ctx.Original<Fn10>(0x5cc14e);

    for (uint32_t seed = 0; seed < 400; ++seed) {
        Build(seed);
        std::mt19937 rng(seed ^ 0x5cbec9u);
        void *shape = (seed % 10 == 0) ? nullptr : &gf.shapeObj;
        const float w = (seed % 5 == 0) ? 0.0001f : 0.5f + float(rng() % 50) * 0.1f;
        const float h = 0.5f + float(rng() % 50) * 0.1f;
        const float depth = 0.5f + float(rng() % 50) * 0.1f;
        const int32_t rect[4] = {int32_t(rng() % 100), int32_t(rng() % 100), int32_t(120 + rng() % 400),
                                 int32_t(120 + rng() % 400)};
        const float zoom = (seed % 6 == 0) ? -0.5f : float(rng() % 200) * 0.01f;
        for (uint8_t *o : {d.orig, d.ours}) {
            SetPtr(o, 0x108, shape);
            SetPtr(o, 0x11c, &gf.viewers[0]);
            SetF32(o, 0x10c, w);
            SetF32(o, 0x110, h);
            SetF32(o, 0x114, depth);
            std::memcpy(o + 0x148, rect, 16);
        }
        gf.log.clear();
        orig9(d.orig);
        auto logA = gf.log;
        gf.log.clear();
        PrimarySlot<Fn9>(d.ours, 9)(d.ours);
        ++ctx.cases;
        if (!SameLog(ctx, seed, logA)) return;

        const float tilt = (seed % 4 == 0) ? 0.0f : (float(int32_t(rng() % 200) - 100) * 0.01f);
        gf.log.clear();
        orig10(d.orig, zoom, tilt);
        logA = gf.log;
        gf.log.clear();
        PrimarySlot<Fn10>(d.ours, 10)(d.ours, zoom, tilt);
        ++ctx.cases;
        if (!SameLog(ctx, seed + 10000, logA)) return;
    }
    for (uint8_t *o : {d.orig, d.ours}) {
        SetPtr(o, 0x108, nullptr);
        SetPtr(o, 0x11c, nullptr);
    }
}

// ---- Lights: AddDirectionalLight, AddDirectionalLightAngles, AddAmbientLight, LoadLighting, ScaleLightIntensities, RemoveNode ----

DIFF_TEST(UI_WinSceneDBShape_Lights, 0x5cba57)
{
    shape::StandIn gzCtor{0x92ff2a, const_cast<uint8_t *>(&GZWINFX_Ctor), &StandGZWinCtor};
    shape::StandIn gzDtor{0x930094, const_cast<uint8_t *>(&GZWINFX_Dtor), &StandGZWinDtor};
    shape::StandIn gzcom{0x1ae18d, &GZCOM, &StandGZCOM};
    shape::StandIn stateSvc{0x211da3, &nTSSG::GetCachedStateService, &StandGetStateSvc};
    shape::StandIn sgSys{0x20defb, &nTSSG::GetCachedSgSystem, &StandGetSgSys};
    InitTables();

    using DirFn = bool(__thiscall *)(void *, float, const float *, const float *, uint32_t, void **);
    using AngFn = bool(__thiscall *)(void *, float, const float *, float, float, uint32_t, void **);
    using AmbFn = bool(__thiscall *)(void *, float, const float *, uint32_t, void **);
    using LoadFn = bool(__thiscall *)(void *, const char *);
    using ScaleFn = void(__thiscall *)(void *, float);
    using RemFn = bool(__thiscall *)(void *, void *);

    const float color[3] = {0.8f, 0.6f, 0.4f};
    const float dir[3] = {0.3f, 0.4f, -0.8f};

    // Slots 11, 12, 13: outPtr null, outPtr with QI true, outPtr with QI false.
    for (int mode = 0; mode < 3; ++mode) {
        gf.lightRefQiRet = (mode == 1);
        void *outA = nullptr, *outB = nullptr;
        void **ppA = mode == 0 ? nullptr : &outA;
        void **ppB = mode == 0 ? nullptr : &outB;

        DualObjects d(ctx);
        for (uint8_t *o : {d.orig, d.ours}) SetPtr(o, 0x118, &gf.sceneObj);

        gf.comSeq = 0;
        gf.log.clear();
        bool rA = ctx.Original<DirFn>(0x5cba57)(d.orig, 1.25f, color, dir, 0x777, ppA);
        auto logA = gf.log;
        gf.comSeq = 0;
        gf.log.clear();
        bool rB = PrimarySlot<DirFn>(d.ours, 11)(d.ours, 1.25f, color, dir, 0x777, ppB);
        ++ctx.cases;
        if (rA != rB || outA != outB) {
            ctx.Fail("AddDirectionalLight mode=%d mismatch r=%d/%d out=%p/%p", mode, rA, rB, outA, outB);
            return;
        }
        if (!SameLog(ctx, uint32_t(mode), logA)) return;

        gf.comSeq = 0;
        gf.log.clear();
        rA = ctx.Original<AngFn>(0x5cbd79)(d.orig, 0.9f, color, 1.1f, -0.3f, 0x888, ppA);
        logA = gf.log;
        gf.comSeq = 0;
        gf.log.clear();
        rB = PrimarySlot<AngFn>(d.ours, 12)(d.ours, 0.9f, color, 1.1f, -0.3f, 0x888, ppB);
        ++ctx.cases;
        if (rA != rB || outA != outB) {
            ctx.Fail("AddDirectionalLightAngles mode=%d mismatch r=%d/%d out=%p/%p", mode, rA, rB, outA, outB);
            return;
        }
        if (!SameLog(ctx, uint32_t(10 + mode), logA)) return;

        gf.comSeq = 0;
        gf.log.clear();
        rA = ctx.Original<AmbFn>(0x5cb33f)(d.orig, 0.5f, color, 0x999, ppA);
        logA = gf.log;
        gf.comSeq = 0;
        gf.log.clear();
        rB = PrimarySlot<AmbFn>(d.ours, 13)(d.ours, 0.5f, color, 0x999, ppB);
        ++ctx.cases;
        if (rA != rB || outA != outB) {
            ctx.Fail("AddAmbientLight mode=%d mismatch r=%d/%d out=%p/%p", mode, rA, rB, outA, outB);
            return;
        }
        if (!SameLog(ctx, uint32_t(20 + mode), logA)) return;

        for (uint8_t *o : {d.orig, d.ours}) SetPtr(o, 0x118, nullptr);
    }

    // Slot 14: LoadLighting + recursive CollectLightNodes (0x5cbe0e).
    gf.rigRootObj.firstChild = &gf.rigChildA;
    gf.rigChildA.nextSibling = &gf.rigChildB;
    gf.rigChildA.firstChild = &gf.rigGrandChild;
    gf.rigChildB.nextSibling = nullptr;
    gf.rigGrandChild.nextSibling = nullptr;
    gf.rigRootObj.flags = 4;
    gf.rigChildA.flags = 0;
    gf.rigChildB.flags = 4;
    gf.rigGrandChild.flags = 4;

    for (int scenario = 0; scenario < 3; ++scenario) {
        gf.rigFound = (scenario != 0);
        gf.rigCloneNull = (scenario == 2);
        DualObjects d(ctx);
        for (uint8_t *o : {d.orig, d.ours}) SetPtr(o, 0x118, &gf.sceneObj);
        gf.comSeq = 0;
        gf.log.clear();
        bool rA = ctx.Original<LoadFn>(0x5cbbf7)(d.orig, "rig");
        auto logA = gf.log;
        gf.comSeq = 0;
        gf.log.clear();
        bool rB = PrimarySlot<LoadFn>(d.ours, 14)(d.ours, "rig");
        ++ctx.cases;
        if (rA != rB) {
            ctx.Fail("LoadLighting scenario=%d ret mismatch %d vs %d", scenario, rA, rB);
            return;
        }
        if (!SameLog(ctx, uint32_t(30 + scenario), logA)) return;

        auto *setA = reinterpret_cast<std::set<void *> *>(d.orig + 0x0fc);
        auto *setB = reinterpret_cast<std::set<void *> *>(d.ours + 0x0fc);
        if (*setA != *setB) {
            ctx.Fail("LoadLighting scenario=%d light set mismatch (%zu vs %zu)", scenario, setA->size(), setB->size());
            return;
        }
        for (uint8_t *o : {d.orig, d.ours}) SetPtr(o, 0x118, nullptr);
    }

    // Slot 21: ScaleLightIntensities (empty, populated with light, populated without light)
    for (int hasLight = 0; hasLight < 2; ++hasLight) {
        gf.lightRefHasLight = (hasLight != 0);
        gf.lightAttrVal = 2.5f;
        DualObjects d(ctx);
        for (uint8_t *o : {d.orig, d.ours}) {
            auto *os = reinterpret_cast<std::set<void *> *>(o + 0x0fc);
            os->insert(&gf.lightRefObj[0]);
            os->insert(&gf.lightRefObj[1]);
        }
        gf.log.clear();
        ctx.Original<ScaleFn>(0x5ccd27)(d.orig, 0.5f);
        auto logA = gf.log;
        gf.log.clear();
        PrimarySlot<ScaleFn>(d.ours, 21)(d.ours, 0.5f);
        ++ctx.cases;
        if (!SameLog(ctx, uint32_t(40 + hasLight), logA)) return;
    }

    // Slot 22: RemoveNode (scene null, node null, node present -> checks AllocationCounter)
    {
        DualObjects d(ctx);
        SetPtr(d.orig, 0x118, nullptr);
        SetPtr(d.ours, 0x118, nullptr);
        ++ctx.cases;
        if (ctx.Original<RemFn>(0x5cce20)(d.orig, &gf.lightRefObj[0]) !=
            PrimarySlot<RemFn>(d.ours, 22)(d.ours, &gf.lightRefObj[0])) {
            ctx.Fail("RemoveNode(scene=null) ret mismatch");
            return;
        }

        SetPtr(d.orig, 0x118, &gf.sceneObj);
        SetPtr(d.ours, 0x118, &gf.sceneObj);
        ++ctx.cases;
        if (ctx.Original<RemFn>(0x5cce20)(d.orig, nullptr) != PrimarySlot<RemFn>(d.ours, 22)(d.ours, nullptr)) {
            ctx.Fail("RemoveNode(nullptr) ret mismatch");
            return;
        }

        for (uint8_t *o : {d.orig, d.ours}) {
            auto *s = reinterpret_cast<std::set<void *> *>(o + 0x0fc);
            s->insert(&gf.lightRefObj[0]);
            s->insert(&gf.lightRefObj[1]);
        }
        gf.log.clear();
        bool rA = ctx.Original<RemFn>(0x5cce20)(d.orig, &gf.lightRefObj[0]);
        auto logA = gf.log;
        gf.log.clear();
        difftest::AllocationCounter ac;
        bool rB = PrimarySlot<RemFn>(d.ours, 22)(d.ours, &gf.lightRefObj[0]);
        ac.Stop();
        ++ctx.cases;
        if (rA != rB || !SameLog(ctx, 50, logA) || ac.Blocks() != -1) {
            ctx.Fail("RemoveNode mismatch r=%d/%d blocks=%lld", rA, rB, ac.Blocks());
            return;
        }
        SetPtr(d.orig, 0x118, nullptr);
        SetPtr(d.ours, 0x118, nullptr);
    }
}

// ---- Animation: InitAnimation, PlayAnimation, PlayAnimationBlend, UpdateAnimation ----

DIFF_TEST(UI_WinSceneDBShape_Animation, 0x5cb47f)
{
    shape::StandIn gzCtor{0x92ff2a, const_cast<uint8_t *>(&GZWINFX_Ctor), &StandGZWinCtor};
    shape::StandIn gzDtor{0x930094, const_cast<uint8_t *>(&GZWINFX_Dtor), &StandGZWinDtor};
    shape::StandIn gzcom{0x1ae18d, &GZCOM, &StandGZCOM};
    shape::StandIn stateSvc{0x211da3, &nTSSG::GetCachedStateService, &StandGetStateSvc};
    shape::StandIn makeBlend{0xae4ef0, &nGZSceneGraph::MakeAnimationBlend, &StandMakeAnimBlend};
    shape::StandIn attachAnim{0xae1f50, &nGZSceneGraph::AttachAnimation, &StandAttachAnim};
    InitTables();

    using InitFn = bool(__thiscall *)(void *, void *);
    using PlayFn = bool(__thiscall *)(void *, void *, uint32_t, uint32_t, float);
    using BlendFn = int32_t(__thiscall *)(void *, void *, int32_t, uint32_t, int32_t, float);
    using UpdateFn = void(__thiscall *)(void *);

    // Slot 15: InitAnimation combinations.
    for (int mask = 0; mask < 16; ++mask) {
        std::memset(gf.comReturnsNull, 0, sizeof(gf.comReturnsNull));
        if (mask == 15) gf.comReturnsNull[0] = true; // manager fails
        DualObjects d(ctx);
        for (uint8_t *o : {d.orig, d.ours}) {
            if (mask & 1) SetPtr(o, 0x120, &gf.animMgrObj);
            if (mask & 2) SetPtr(o, 0x128, &gf.choreoQueueObj);
            if (mask & 4) SetPtr(o, 0x108, &gf.shapeObj);
        }
        void *timerArg = (mask & 8) ? &gf.timerArgObj : nullptr;
        gf.comSeq = 0;
        gf.log.clear();
        bool rA = ctx.Original<InitFn>(0x5cb47f)(d.orig, timerArg);
        auto logA = gf.log;
        gf.comSeq = 0;
        gf.log.clear();
        bool rB = PrimarySlot<InitFn>(d.ours, 15)(d.ours, timerArg);
        ++ctx.cases;
        if (rA != rB) {
            ctx.Fail("InitAnimation mask=%d ret mismatch %d vs %d", mask, rA, rB);
            return;
        }
        if (!SameLog(ctx, uint32_t(mask), logA)) return;
        for (uint8_t *o : {d.orig, d.ours}) {
            SetPtr(o, 0x120, nullptr);
            SetPtr(o, 0x124, nullptr);
            SetPtr(o, 0x128, nullptr);
            SetPtr(o, 0x108, nullptr);
        }
    }

    // Slot 17 & 30: PlayAnimation & PlayAnimationBlend.
    gf.strText = "idle";
    gf.timerTicks = 1234;
    gf.animDuration = 456.75f;
    for (int i = 0; i < 7; ++i) gf.localTransform[i] = float(i + 1) * 0.25f;

    for (int mask = 0; mask < 10; ++mask) {
        gf.findAnimRet = (mask != 8);
        gf.attachAnimRet = (mask != 9);
        DualObjects d(ctx);
        for (uint8_t *o : {d.orig, d.ours}) {
            SetPtr(o, 0x108, mask == 1 ? nullptr : &gf.shapeObj);
            SetPtr(o, 0x128, mask == 2 ? nullptr : &gf.choreoQueueObj);
            SetPtr(o, 0x124, mask == 3 ? nullptr : &gf.animTimerObj);
        }
        gf.log.clear();
        bool rA = ctx.Original<PlayFn>(0x5cb663)(d.orig, &gf.strObj, 2, 7, 1.5f);
        auto logA = gf.log;
        gf.log.clear();
        bool rB = PrimarySlot<PlayFn>(d.ours, 17)(d.ours, &gf.strObj, 2, 7, 1.5f);
        ++ctx.cases;
        if (rA != rB) {
            ctx.Fail("PlayAnimation mask=%d ret mismatch %d vs %d", mask, rA, rB);
            return;
        }
        if (!SameLog(ctx, uint32_t(100 + mask), logA)) return;

        gf.log.clear();
        int32_t bA = ctx.Original<BlendFn>(0x5cb801)(d.orig, &gf.strObj, 100, 3, 2, 0.75f);
        logA = gf.log;
        gf.log.clear();
        int32_t bB = PrimarySlot<BlendFn>(d.ours, 30)(d.ours, &gf.strObj, 100, 3, 2, 0.75f);
        ++ctx.cases;
        if (bA != bB) {
            ctx.Fail("PlayAnimationBlend mask=%d ret mismatch %d vs %d", mask, bA, bB);
            return;
        }
        if (!SameLog(ctx, uint32_t(200 + mask), logA)) return;

        for (uint8_t *o : {d.orig, d.ours}) {
            SetPtr(o, 0x108, nullptr);
            SetPtr(o, 0x128, nullptr);
            SetPtr(o, 0x124, nullptr);
        }
    }

    // Slot 20: UpdateAnimation (manager null, timer null, timer non-null).
    for (int mode = 0; mode < 3; ++mode) {
        gf.mgrHasTimer = (mode == 2);
        DualObjects d(ctx);
        for (uint8_t *o : {d.orig, d.ours}) SetPtr(o, 0x120, mode == 0 ? nullptr : &gf.animMgrObj);
        gf.log.clear();
        ctx.Original<UpdateFn>(0x5cbe90)(d.orig);
        auto logA = gf.log;
        gf.log.clear();
        PrimarySlot<UpdateFn>(d.ours, 20)(d.ours);
        ++ctx.cases;
        if (!SameLog(ctx, uint32_t(300 + mode), logA)) return;
        for (uint8_t *o : {d.orig, d.ours}) SetPtr(o, 0x120, nullptr);
    }
}

// ---- Rotation (26, 27, 28), UpdateScaledViewport (29), SetScene (31) ----

DIFF_TEST(UI_WinSceneDBShape_RotationViewportScene, 0x5ccb71)
{
    shape::StandIn gzCtor{0x92ff2a, const_cast<uint8_t *>(&GZWINFX_Ctor), &StandGZWinCtor};
    shape::StandIn gzDtor{0x930094, const_cast<uint8_t *>(&GZWINFX_Dtor), &StandGZWinDtor};
    shape::StandIn gzcom{0x1ae18d, &GZCOM, &StandGZCOM};
    shape::StandIn svcD{0x9c5bd6, &GetCachedServiceObjectD, &StandGetSvcD};
    InitTables();

    using RotFn = void(__thiscall *)(void *, float);
    using VoidFn = void(__thiscall *)(void *);
    using SetSceneFn = void(__thiscall *)(void *, void *);

    gf.localTransform[3] = 0.1f;
    gf.localTransform[4] = 0.2f;
    gf.localTransform[5] = 0.3f;
    gf.localTransform[6] = 0.9f;
    for (int hasRoot = 0; hasRoot < 2; ++hasRoot) {
        DualObjects d(ctx);
        for (uint8_t *o : {d.orig, d.ours}) SetPtr(o, 0x104, hasRoot ? &gf.rootObj : nullptr);

        gf.log.clear();
        ctx.Original<RotFn>(0x5ccb71)(d.orig, 0.35f);
        auto logA = gf.log;
        gf.log.clear();
        PrimarySlot<RotFn>(d.ours, 26)(d.ours, 0.35f);
        ++ctx.cases;
        if (!SameLog(ctx, uint32_t(hasRoot), logA)) return;

        gf.log.clear();
        ctx.Original<RotFn>(0x5ccb0e)(d.orig, -0.25f);
        logA = gf.log;
        gf.log.clear();
        PrimarySlot<RotFn>(d.ours, 27)(d.ours, -0.25f);
        ++ctx.cases;
        if (!SameLog(ctx, uint32_t(10 + hasRoot), logA)) return;

        gf.log.clear();
        ctx.Original<VoidFn>(0x5cce79)(d.orig);
        logA = gf.log;
        gf.log.clear();
        PrimarySlot<VoidFn>(d.ours, 28)(d.ours);
        ++ctx.cases;
        if (!SameLog(ctx, uint32_t(20 + hasRoot), logA)) return;

        for (uint8_t *o : {d.orig, d.ours}) SetPtr(o, 0x104, nullptr);
    }

    // Slot 29: UpdateScaledViewport (scale <= 1.0, == 1.0, NaN, > 1.0)
    gf.canvasRect[0] = 0;
    gf.canvasRect[1] = 0;
    gf.canvasRect[2] = 1024;
    gf.canvasRect[3] = 768;
    gf.viewers[0].size[0] = 800;
    gf.viewers[0].size[1] = 600;
    for (float sc : {0.5f, 1.0f, std::numeric_limits<float>::quiet_NaN(), 1.5f, 2.0f}) {
        gf.uiScale = sc;
        DualObjects d(ctx);
        const int32_t scr[4] = {10, 20, 310, 220};
        for (uint8_t *o : {d.orig, d.ours}) {
            std::memcpy(o + 0x28, scr, 16);
            SetPtr(o, 0x11c, &gf.viewers[0]);
        }
        gf.log.clear();
        ctx.Original<VoidFn>(0x5cc5b5)(d.orig);
        auto logA = gf.log;
        gf.log.clear();
        PrimarySlot<VoidFn>(d.ours, 29)(d.ours);
        ++ctx.cases;
        if (!SameLog(ctx, std::bit_cast<uint32_t>(sc), logA)) return;
        for (uint8_t *o : {d.orig, d.ours}) SetPtr(o, 0x11c, nullptr);
    }

    // Slot 31: SetScene clears populated mLightNodes (check AllocationCounter!).
    {
        DualObjects d(ctx);
        for (uint8_t *o : {d.orig, d.ours}) {
            SetPtr(o, 0x118, &gf.sceneObj);
            SetPtr(o, 0x11c, &gf.viewers[1]);
            auto *s = reinterpret_cast<std::set<void *> *>(o + 0x0fc);
            s->insert(&gf.lightRefObj[0]);
            s->insert(&gf.lightRefObj[1]);
        }
        gf.comSeq = 0;
        gf.log.clear();
        ctx.Original<SetSceneFn>(0x5cd30b)(d.orig, &gf.nodeObj);
        auto logA = gf.log;
        gf.comSeq = 0;
        gf.log.clear();
        difftest::AllocationCounter ac;
        PrimarySlot<SetSceneFn>(d.ours, 31)(d.ours, &gf.nodeObj);
        ac.Stop();
        ++ctx.cases;
        if (!SameLog(ctx, 99, logA) || ac.Blocks() != -2) {
            ctx.Fail("SetScene mismatch or leak: blocks=%lld", ac.Blocks());
            return;
        }
        for (uint8_t *o : {d.orig, d.ours}) {
            SetPtr(o, 0x118, nullptr);
            SetPtr(o, 0x11c, nullptr);
        }
    }
}

// ---- +4 overrides: Activate, Teardown, Draw, Mouse/Capture handlers ----

DIFF_TEST(UI_WinSceneDBShape_WinOverrides, 0x5ccbd4)
{
    shape::StandIn gzCtor{0x92ff2a, const_cast<uint8_t *>(&GZWINFX_Ctor), &StandGZWinCtor};
    shape::StandIn gzDtor{0x930094, const_cast<uint8_t *>(&GZWINFX_Dtor), &StandGZWinDtor};
    shape::StandIn gzAct{0x9317d9, shape::OurVirtualBody<cGZWin>(&cGZWin::Activate), &StandGZWinActivate};
    shape::StandIn gzTear{0x9330c1, shape::OurVirtualBody<cGZWin>(&cGZWin::Teardown), &StandGZWinTeardown};
    shape::StandIn gzcom{0x1ae18d, &GZCOM, &StandGZCOM};
    shape::StandIn setCap{0x930f6d, &cGZWin::SetCapture, &StandSetCapture};
    shape::StandIn hasCap{0x930f07, &cGZWin::HasCapture, &StandHasCapture};
    shape::StandIn relCap{0x930f61, &cGZWin::ReleaseCapture, &StandReleaseCapture};
    shape::StandIn setCur{0x932be5, shape::OurVirtualBody<cGZWin>(&cGZWin::SetCursor), &StandSetCursor};
    shape::StandIn setFlag{0x932c88, shape::OurVirtualBody<cGZWin>(&cGZWin::SetFlag), &StandSetFlag};
    shape::StandIn qIdsA{0x20dbd8, &ServiceQueryHolder::QueryWithIdsA, &StandQueryIdsA};
    shape::StandIn scRel{0x1cbd79, &ScopedRef::ReleaseObject, &StandScopedRelease};
    // Let real cTSWinSceneDBShape::SetArea run on both sides; stand in only cGZWin::SetArea (0x932914).
    shape::StandIn setArea{0x932914, shape::OurVirtualBody<cGZWin>(&cGZWin::SetArea), &StandSetArea};
    InitTables();

    using BoolVoidFn = bool(__thiscall *)(void *);
    using MouseFn = bool(__thiscall *)(void *, int32_t, int32_t, uint32_t);
    using CapFn = bool(__thiscall *)(void *, void *, void *);
    using EnterFn = bool(__thiscall *)(void *, uint32_t);

    // Activate (base false and base true)
    for (int baseOk = 0; baseOk < 2; ++baseOk) {
        gf.baseActivateRet = (baseOk != 0);
        DualObjects d(ctx);
        gf.viewers[0].size[0] = 640;
        gf.viewers[0].size[1] = 480;
        const int32_t area[4] = {5, 6, 105, 206};
        for (uint8_t *o : {d.orig, d.ours}) std::memcpy(o + 0xcc, area, 16);
        gf.comSeq = 0;
        gf.log.clear();
        bool rA = ctx.Original<BoolVoidFn>(0x5ccbd4)(d.orig + 4);
        auto logA = gf.log;
        gf.comSeq = 0;
        gf.log.clear();
        bool rB = WinSlot<BoolVoidFn>(d.ours, 4)(d.ours + 4);
        ++ctx.cases;
        if (rA != rB) {
            ctx.Fail("Activate baseOk=%d ret mismatch %d vs %d", baseOk, rA, rB);
            return;
        }
        if (!SameLog(ctx, uint32_t(baseOk), logA)) return;
        for (uint8_t *o : {d.orig, d.ours}) {
            SetPtr(o, 0x104, nullptr);
            SetPtr(o, 0x118, nullptr);
            SetPtr(o, 0x11c, nullptr);
        }
    }

    // Teardown (populated & empty, base true & false)
    for (int pop = 0; pop < 2; ++pop) {
        gf.baseTeardownRet = (pop == 0);
        DualObjects d(ctx);
        if (pop) {
            PopulateLifetimeState(d.orig, true);
            PopulateLifetimeState(d.ours, true);
        }
        gf.log.clear();
        bool rA = ctx.Original<BoolVoidFn>(0x5cd3b0)(d.orig + 4);
        auto logA = gf.log;
        gf.log.clear();
        difftest::AllocationCounter ac;
        bool rB = WinSlot<BoolVoidFn>(d.ours, 5)(d.ours + 4);
        ac.Stop();
        ++ctx.cases;
        if (rA != rB || !SameLog(ctx, uint32_t(10 + pop), logA) || ac.Blocks() != (pop ? -3 : 0)) {
            ctx.Fail("Teardown pop=%d mismatch r=%d/%d blocks=%lld", pop, rA, rB, ac.Blocks());
            return;
        }
    }

    // Draw (all 4 combos of mAnimate, mViewer) with non-null mAnimManager so UpdateAnimation logs!
    gf.mgrHasTimer = false;
    for (int mask = 0; mask < 4; ++mask) {
        DualObjects d(ctx);
        for (uint8_t *o : {d.orig, d.ours}) {
            SetPtr(o, 0x8c, &gf.drawCtxObj);
            o[0x12c] = uint8_t(mask & 1);
            SetPtr(o, 0x11c, (mask & 2) ? &gf.viewers[0] : nullptr);
            SetPtr(o, 0x120, &gf.animMgrObj);
        }
        gf.log.clear();
        bool rA = ctx.Original<BoolVoidFn>(0x5cca98)(d.orig + 4);
        auto logA = gf.log;
        gf.log.clear();
        bool rB = WinSlot<BoolVoidFn>(d.ours, 101)(d.ours + 4);
        ++ctx.cases;
        if (rA != rB) {
            ctx.Fail("Draw mask=%d ret mismatch %d vs %d", mask, rA, rB);
            return;
        }
        if (!SameLog(ctx, uint32_t(20 + mask), logA)) return;
        for (uint8_t *o : {d.orig, d.ours}) {
            SetPtr(o, 0x11c, nullptr);
            SetPtr(o, 0x120, nullptr);
        }
    }

    // Mouse handlers (155, 157, 159, 161, 162, 163) across all flag combos.
    gf.localTransform[3] = 0.0f;
    gf.localTransform[4] = 0.0f;
    gf.localTransform[5] = 0.0f;
    gf.localTransform[6] = 1.0f;
    for (int mask = 0; mask < 16; ++mask) {
        const bool ax = (mask & 1) != 0;
        const bool ay = (mask & 2) != 0;
        const bool drag = (mask & 4) != 0;
        gf.hasCapture = (mask & 8) != 0;

        DualObjects d(ctx);
        const int32_t scr[4] = {-11, -7, 100, 50};
        for (uint8_t *o : {d.orig, d.ours}) {
            std::memcpy(o + 0x28, scr, 16);
            o[0x158] = ax ? 1 : 0;
            o[0x159] = ay ? 1 : 0;
            o[0x15a] = drag ? 1 : 0;
            SetF32(o, 0x15c, 0.5f);
            SetF32(o, 0x160, -0.25f);
            SetU32(o, 0x164, 10);
            SetU32(o, 0x168, 20);
            SetPtr(o, 0x104, &gf.rootObj);
        }

        // 155 OnMouseDown
        gf.log.clear();
        bool rA = ctx.Original<MouseFn>(0x5cc7ee)(d.orig + 4, 33, 44, 0);
        auto logA = gf.log;
        gf.log.clear();
        bool rB = WinSlot<MouseFn>(d.ours, 155)(d.ours + 4, 33, 44, 0);
        ++ctx.cases;
        if (rA != rB || d.orig[0x15a] != d.ours[0x15a] || GetU32(d.orig, 0x164) != GetU32(d.ours, 0x164) ||
            GetU32(d.orig, 0x168) != GetU32(d.ours, 0x168)) {
            ctx.Fail("OnMouseDown mask=%d mismatch r=%d/%d drag=%u/%u", mask, rA, rB, d.orig[0x15a], d.ours[0x15a]);
            return;
        }
        if (!SameLog(ctx, 100 + mask, logA)) return;

        // 157 OnMouseUp
        gf.log.clear();
        rA = ctx.Original<MouseFn>(0x5cc9e4)(d.orig + 4, 55, 66, 0);
        logA = gf.log;
        gf.log.clear();
        rB = WinSlot<MouseFn>(d.ours, 157)(d.ours + 4, 55, 66, 0);
        ++ctx.cases;
        if (rA != rB || d.orig[0x15a] != d.ours[0x15a]) {
            ctx.Fail("OnMouseUp mask=%d mismatch r=%d/%d drag=%u/%u", mask, rA, rB, d.orig[0x15a], d.ours[0x15a]);
            return;
        }
        if (!SameLog(ctx, 200 + mask, logA)) return;

        // 159 OnMouseMove (distinct dx=30, dy=35 so yaw/pitch axis swaps are caught!)
        d.orig[0x15a] = d.ours[0x15a] = drag ? 1 : 0;
        SetU32(d.orig, 0x164, 10);
        SetU32(d.orig, 0x168, 20);
        SetU32(d.ours, 0x164, 10);
        SetU32(d.ours, 0x168, 20);
        gf.log.clear();
        rA = ctx.Original<MouseFn>(0x5cc94c)(d.orig + 4, 40, 55, 0);
        logA = gf.log;
        gf.log.clear();
        rB = WinSlot<MouseFn>(d.ours, 159)(d.ours + 4, 40, 55, 0);
        ++ctx.cases;
        if (rA != rB || GetU32(d.orig, 0x164) != GetU32(d.ours, 0x164) ||
            GetU32(d.orig, 0x168) != GetU32(d.ours, 0x168)) {
            ctx.Fail("OnMouseMove mask=%d mismatch r=%d/%d", mask, rA, rB);
            return;
        }
        if (!SameLog(ctx, 300 + mask, logA)) return;

        // 161 OnCaptureChanged (old == Self() i.e. +4 face, and old != Self())
        for (int isSelf = 0; isSelf < 2; ++isSelf) {
            void *oldA = isSelf ? static_cast<void *>(d.orig + 4) : &gf.sceneObj;
            void *oldB = isSelf ? static_cast<void *>(d.ours + 4) : &gf.sceneObj;
            gf.log.clear();
            rA = ctx.Original<CapFn>(0x5cc730)(d.orig + 4, oldA, nullptr);
            logA = gf.log;
            gf.log.clear();
            rB = WinSlot<CapFn>(d.ours, 161)(d.ours + 4, oldB, nullptr);
            ++ctx.cases;
            if (rA != rB || d.orig[0x15a] != d.ours[0x15a]) {
                ctx.Fail("OnCaptureChanged mask=%d isSelf=%d mismatch r=%d/%d drag=%u/%u", mask, isSelf, rA, rB,
                         d.orig[0x15a], d.ours[0x15a]);
                return;
            }
            if (!SameLog(ctx, 400 + mask * 2 + isSelf, logA)) return;
        }

        // 162 OnMouseEnter & 163 OnMouseExit
        gf.log.clear();
        rA = ctx.Original<EnterFn>(0x5cc866)(d.orig + 4, 7);
        logA = gf.log;
        gf.log.clear();
        rB = WinSlot<EnterFn>(d.ours, 162)(d.ours + 4, 7);
        ++ctx.cases;
        if (rA != rB) {
            ctx.Fail("OnMouseEnter mask=%d ret mismatch %d vs %d", mask, rA, rB);
            return;
        }
        if (!SameLog(ctx, 500 + mask, logA)) return;

        gf.log.clear();
        rA = ctx.Original<EnterFn>(0x5cc8d9)(d.orig + 4, 9);
        logA = gf.log;
        gf.log.clear();
        rB = WinSlot<EnterFn>(d.ours, 163)(d.ours + 4, 9);
        ++ctx.cases;
        if (rA != rB) {
            ctx.Fail("OnMouseExit mask=%d ret mismatch %d vs %d", mask, rA, rB);
            return;
        }
        if (!SameLog(ctx, 600 + mask, logA)) return;

        for (uint8_t *o : {d.orig, d.ours}) SetPtr(o, 0x104, nullptr);
    }

    // Smoke-verify inherited folded slots on our real vtable:
    // 51(0x7108a0), 52(0x9317b0), 57(0x23e5c0), 81(0x4799d0), 89(0x208280), 92(0x3af6b0), 160(0x147110).
    {
        DualObjects d(ctx);
        SetU32(d.ours, 0xcc, 111);
        SetU32(d.ours, 0xd0, 222);
        using GetI32Fn = int32_t(__thiscall *)(void *);
        using SetU32RetBool = bool(__thiscall *)(void *, uint32_t);
        using SetU32Void = void(__thiscall *)(void *, uint32_t);
        using WheelFn = bool(__thiscall *)(void *, int32_t, int32_t, uint32_t, int32_t);
        ++ctx.cases;
        if (WinSlot<GetI32Fn>(d.ours, 51)(d.ours + 4) != 111 || WinSlot<GetI32Fn>(d.ours, 52)(d.ours + 4) != 222 ||
            WinSlot<void *(__thiscall *)(void *)>(d.ours, 57)(d.ours + 4) != d.ours + 0x18 ||
            !WinSlot<SetU32RetBool>(d.ours, 81)(d.ours + 4, 0x55667788u) || GetU32(d.ours, 0xf0) != 0x55667788u ||
            WinSlot<void *(__thiscall *)(void *)>(d.ours, 89)(d.ours + 4) != d.ours + 0x64 ||
            WinSlot<WheelFn>(d.ours, 160)(d.ours + 4, 1, 2, 3, 4)) {
            ctx.Fail("inherited folded slots check failed");
            return;
        }
        WinSlot<SetU32Void>(d.ours, 92)(d.ours + 4, 0x12345678u);
        if (GetU32(d.ours, 0xc0) != 0x12345678u) {
            ctx.Fail("inherited SetKey slot 92 mismatch");
            return;
        }
    }
}
