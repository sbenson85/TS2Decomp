// Differential tests for cTSAudioListener's world-update methods (src/audio/cTSAudioListener.h):
//   - 0x211dce: cTSAudioListener::UpdateWorld
//   - 0x211ece: cTSAudioListener::UpdateWorldFromViewer
//   - 0x21253b: cTSAudioListener::UpdateWorldWithCamera
//
// Original (mapped image) vs ours on the same listener memory, fake camera/scene/world objects, and deterministic stand-ins
// for already-verified callees. Compares full listener state (every written field, lock count), return values, and exact
// ordered call/log traces.
#include "audio/cTSAudioListener.h"
#include "code_patch.h"
#include "compgeom/Frames.h"
#include "compgeom/Linear3.h"
#include "difftest.h"
#include "game/game.h"
#include "misc/UtilitiesC.h"
#include "rz/MiscHelpersA.h"
#include "rz/StaticGetters2.h"
#include "rz/cRZCriticalSection.h"
#include "sg/SGNodeInterfaces.h"
#include "sg/SgSystemService.h"
#include "sg/cSceneManager.h"
#include "shape.h"
#include "ts_services_fixture.h"
#include "vt_pairs.h"
#include "world/WorldHeights.h"
#include "world/WorldService.h"
#include "world/WorldTileMath.h"

#include <windows.h>

#include <cmath>
#include <cstdarg>
#include <cstdint>
#include <cstring>
#include <limits>
#include <new>
#include <random>
#include <vector>

namespace listener_world_test {

using Blob = std::vector<uint32_t>;
using Lis = cTSAudioListener;

Blob gLog;
std::mt19937 gRng;
uint32_t Bits(float f)
{
    uint32_t u;
    std::memcpy(&u, &f, 4);
    return u;
}
float FromBits(uint32_t u)
{
    float f;
    std::memcpy(&f, &u, 4);
    return f;
}
void PushStr(const char *s)
{
    if (!s) {
        gLog.push_back(0xffffffffu);
        return;
    }
    for (const unsigned char *p = reinterpret_cast<const unsigned char *>(s); *p; ++p) gLog.push_back(*p);
    gLog.push_back(0);
}

// ---- fake objects ----
struct FakeState {
    void **vt;
};
struct FakeViewSvc {
    void **vt;
};
struct FakeSceneMgr {
    void **vt;
};
struct FakeViewer {
    void **vt;
};
struct FakeScene {
    void **vt;
};
struct FakeStrategyMgr {
    void **vt;
};
struct FakeGameState {
    void **vt;
};
struct FakeWorldDB {
    void **vt;
};
struct FakePartitions {
    void **vt;
};
struct FakeZoomCam {
    void **vt;
    int32_t *vbptr;
    void **unkVt; // +8: virtual cIGZUnknown base
};
struct FakeActiveCam {
    void **vt;
    int32_t *vbptr;
    void **unkVt; // +8: virtual cIGZUnknown base
};

void *gStateVT[60];
void *gViewSvcVT[40];
void *gSceneMgrVT[20];
void *gViewerVT[150];
void *gSceneVT[100];
void *gStrategyMgrVT[12];
void *gGameStateVT[8];
void *gWorldDBVT[42];
void *gPartitionsVT[82];
void *gZoomCamVT[24];
void *gZoomUnkVT[4];
void *gActiveCamVT[4];
void *gActiveUnkVT[4];
int32_t gActiveVbTable[2] = {-4, 4}; // offset of unkVt from vbptr (+4 -> +8)
int32_t gZoomVbTable[2] = {-4, 4};   // offset of unkVt from vbptr (+4 -> +8)

FakeState gState{gStateVT};
FakeViewSvc gViewSvc{gViewSvcVT};
FakeSceneMgr gSceneMgr{gSceneMgrVT};
FakeViewer gViewer{gViewerVT};
FakeScene gScene{gSceneVT};
FakeStrategyMgr gStrategyMgr{gStrategyMgrVT};
FakeGameState gGameState{gGameStateVT};
FakeWorldDB gWorldDB{gWorldDBVT};
FakePartitions gPartitions{gPartitionsVT};
FakeZoomCam gZoomCam{gZoomCamVT, gZoomVbTable, gZoomUnkVT};
FakeActiveCam gActiveCam{gActiveCamVT, gActiveVbTable, gActiveUnkVT};

// Per-case scenario knobs.
struct Scenario {
    bool hasState = true;
    bool hasViewSvc = true;
    bool hasActiveCam = true;
    bool activeHasZoom = false;
    bool hasSceneMgr = true;
    bool hasViewer = true;
    bool hasScene = true;
    bool hasCachedSceneMgr = true;
    bool rayHit = false;
    uint32_t modeId = 0x0bea28c2;
    int16_t room = 3;
    int32_t groundLevel = 2;
    nGZSceneGraph::cRigidTransform viewXf{};
    nGZSceneGraph::cRigidTransform storedXf{};
    float focus[3]{};
    float zoomMin = 10.0f;
    float zoomMax = 30.0f;
    float zoomFrac = 0.25f;
    float rayHitDist = 15.0f;
    float fwdVec[3]{0.0f, 1.0f, 0.0f};
    float upVec[3]{0.0f, 0.0f, 1.0f};
    uint32_t expectedStrategy = 0x51a7e901u;
    uint8_t dirty = 1;
    uint8_t primaryPlaced = 0;
    float cameraOffset = 2.0f;
    float heightScale = 0.25f;
    float minHeight = 2.0f;
    float lastPos[3]{};
    float lastRot[4]{0.0f, 0.0f, 0.0f, 1.0f};
    float primaryCur[3]{-9.0f, -8.0f, -7.0f};
};
Scenario gScn;

// Vtable implementations.
void *__fastcall State_GetSceneManager(void *, void *)
{
    gLog.push_back(0x10033);
    return gScn.hasSceneMgr ? &gSceneMgr : nullptr;
}
void *__fastcall State_GetStrategyMgr(void *, void *)
{
    gLog.push_back(0x10046);
    return &gStrategyMgr;
}
void *__fastcall State_GetViewService(void *, void *)
{
    gLog.push_back(0x10053);
    return gScn.hasViewSvc ? &gViewSvc : nullptr;
}
void *__fastcall ViewSvc_GetActiveController(void *, void *)
{
    gLog.push_back(0x20037);
    return gScn.hasActiveCam ? &gActiveCam : nullptr;
}
void *__fastcall SceneMgr_GetScene(void *, void *)
{
    gLog.push_back(0x30017);
    return gScn.hasScene ? &gScene : nullptr;
}
void *__fastcall SceneMgr_GetViewer(void *, void *)
{
    gLog.push_back(0x30018);
    return gScn.hasViewer ? &gViewer : nullptr;
}
nGZSceneGraph::cRigidTransform *__fastcall Viewer_GetView(void *, void *, nGZSceneGraph::cRigidTransform *out,
                                                          uint32_t idx)
{
    gLog.push_back(0x40140);
    gLog.push_back(idx);
    *out = gScn.viewXf;
    return out;
}
nGZSceneGraph::cRigidTransform *__fastcall Viewer_GetTransform(void *, void *, nGZSceneGraph::cRigidTransform *out)
{
    gLog.push_back(0x40053);
    *out = gScn.storedXf;
    return out;
}
uint32_t __fastcall Scene_RayCast(void *, void *, float *t, void *strategy, nGZCompGeom::cRay3 *ray)
{
    gLog.push_back(0x50092);
    gLog.push_back(Bits(*t));
    gLog.push_back(reinterpret_cast<uint32_t>(strategy));
    gLog.push_back(Bits(ray->mShape.origin.x));
    gLog.push_back(Bits(ray->mShape.origin.y));
    gLog.push_back(Bits(ray->mShape.origin.z));
    gLog.push_back(Bits(ray->mShape.direction.x));
    gLog.push_back(Bits(ray->mShape.direction.y));
    gLog.push_back(Bits(ray->mShape.direction.z));
    if (gScn.rayHit) {
        *t = gScn.rayHitDist;
        return 0x1111u;
    }
    return 0u;
}
void *__fastcall StrategyMgr_GetGroundOrHiddenFloor(void *, void *)
{
    gLog.push_back(0x60010);
    return reinterpret_cast<void *>(uintptr_t(gScn.expectedStrategy));
}
uint32_t __fastcall GameState_GetModeId(void *, void *)
{
    gLog.push_back(0x70005);
    return gScn.modeId;
}
void *__fastcall WorldDB_GetPartitions(void *, void *)
{
    gLog.push_back(0x80039);
    return &gPartitions;
}
int16_t __fastcall Partitions_GetRoom(void *, void *, const float *pos, uint32_t a1, uint32_t a2)
{
    gLog.push_back(0x90080);
    gLog.push_back(Bits(pos[0]));
    gLog.push_back(Bits(pos[1]));
    gLog.push_back(Bits(pos[2]));
    gLog.push_back(a1);
    gLog.push_back(a2 & 0xff);
    return gScn.room;
}
float __fastcall ZoomCam_GetZoomFraction(void *, void *)
{
    gLog.push_back(0xa0018);
    return gScn.zoomFrac;
}
bool __fastcall ZoomCam_GetZoomRange(void *, void *, float *lo, float *hi)
{
    gLog.push_back(0xa0019);
    *lo = gScn.zoomMin;
    *hi = gScn.zoomMax;
    return true;
}
nGZCompGeom::Vec3 *__fastcall ZoomCam_GetCurrentPoint(void *, void *, nGZCompGeom::Vec3 *out)
{
    gLog.push_back(0xa0022);
    out->x = gScn.focus[0];
    out->y = gScn.focus[1];
    out->z = gScn.focus[2];
    return out;
}
uint32_t __fastcall ZoomCam_Release(void *, void *)
{
    gLog.push_back(0xa0002);
    return 0;
}
bool __fastcall ActiveUnk_QI(void *, void *, uint32_t iid, void **out)
{
    gLog.push_back(0xb0000);
    gLog.push_back(iid);
    if (gScn.activeHasZoom && iid == 0xeaf75329u) {
        *out = &gZoomCam;
        return true;
    }
    return false;
}
uint32_t __fastcall ActiveUnk_AddRef(void *, void *)
{
    gLog.push_back(0xb0001);
    return 1;
}
uint32_t __fastcall ActiveUnk_Release(void *, void *)
{
    gLog.push_back(0xb0002);
    return 0;
}

// Stand-ins for verified helpers & dispatch targets.
void *__cdecl StandGetStateService()
{
    gLog.push_back(0xc0001);
    return gScn.hasState ? &gState : nullptr;
}
nTSSG::cISceneManager *__cdecl StandGetSceneManager()
{
    gLog.push_back(0xc0002);
    return gScn.hasCachedSceneMgr ? reinterpret_cast<nTSSG::cISceneManager *>(&gSceneMgr) : nullptr;
}
void *__cdecl StandGetGameStateController()
{
    gLog.push_back(0xc0003);
    return &gGameState;
}
nTSWorld::cIWorldDB *__cdecl StandGetWorldDB()
{
    gLog.push_back(0xc0004);
    return reinterpret_cast<nTSWorld::cIWorldDB *>(&gWorldDB);
}
nTSWorld::WorldPoint *__cdecl StandWithLevelOfGround(nTSWorld::WorldPoint *out, const float *in)
{
    gLog.push_back(0xc0005);
    gLog.push_back(Bits(in[0]));
    gLog.push_back(Bits(in[1]));
    gLog.push_back(Bits(in[2]));
    out->x = in[0];
    out->y = in[1];
    out->level = gScn.groundLevel;
    return out;
}
worldmath::TileQuadrant *__cdecl StandPositionToTileQuadrant(worldmath::TileQuadrant *out, const float *in)
{
    gLog.push_back(0xc0006);
    gLog.push_back(Bits(in[0]));
    gLog.push_back(Bits(in[1]));
    std::memcpy(&out->level, &in[2], 4);
    out->x = 4;
    out->y = 7;
    out->quadrant = 2;
    return out;
}
float *__cdecl StandQuadrantCentre(float *out, const worldmath::TileQuadrant *tile)
{
    gLog.push_back(0xc0007);
    out[0] = float(tile->x) + 0.5f;
    out[1] = float(tile->y) + 0.5f;
    std::memcpy(&out[2], &tile->level, 4);
    return out;
}
void __fastcall StandUpdateFromViewer(void *, void *) { gLog.push_back(0xd0001); }
void __fastcall StandUpdateWithCamera(void *, void *, void *cam)
{
    gLog.push_back(0xd0002);
    gLog.push_back(cam == &gZoomCam);
}

// Log interceptor on cRZStd slot 2.
struct VtablePatch {
    void **slot;
    void *saved;
    VtablePatch(uint32_t vtable, unsigned index, void *stand) : slot(GameAddress<void *>(vtable + index * 4))
    {
        DWORD old = 0;
        VirtualProtect(slot, 4, PAGE_READWRITE, &old);
        saved = *slot;
        *slot = stand;
    }
    ~VtablePatch() { *slot = saved; }
};
void __cdecl LogLine(cRZStd *self, const char *channel, uint32_t level, const char *format, ...)
{
    gLog.push_back(0xe0000);
    PushStr(self->mFile);
    gLog.push_back(self->mLine);
    PushStr(channel);
    gLog.push_back(level);
    PushStr(format);
    va_list args;
    va_start(args, format);
    for (const char *f = format; *f; ++f) {
        if (*f != '%' || !f[1] || f[1] == '%') continue;
        const char *c = f + 1;
        while (*c && !std::strchr("diufxs", *c)) ++c;
        if (*c == 'f') {
            const double d = va_arg(args, double);
            uint32_t w[2];
            std::memcpy(w, &d, 8);
            gLog.push_back(w[0]);
            gLog.push_back(w[1]);
        } else {
            gLog.push_back(va_arg(args, uint32_t));
        }
    }
    va_end(args);
}

const bool gInitVTables = [] {
    gStateVT[33] = reinterpret_cast<void *>(&State_GetSceneManager);
    gStateVT[46] = reinterpret_cast<void *>(&State_GetStrategyMgr);
    gStateVT[53] = reinterpret_cast<void *>(&State_GetViewService);
    gViewSvcVT[37] = reinterpret_cast<void *>(&ViewSvc_GetActiveController);
    gSceneMgrVT[17] = reinterpret_cast<void *>(&SceneMgr_GetScene);
    gSceneMgrVT[18] = reinterpret_cast<void *>(&SceneMgr_GetViewer);
    gViewerVT[53] = reinterpret_cast<void *>(&Viewer_GetTransform);
    gViewerVT[140] = reinterpret_cast<void *>(&Viewer_GetView);
    gSceneVT[92] = reinterpret_cast<void *>(&Scene_RayCast);
    gStrategyMgrVT[10] = reinterpret_cast<void *>(&StrategyMgr_GetGroundOrHiddenFloor);
    gGameStateVT[5] = reinterpret_cast<void *>(&GameState_GetModeId);
    gWorldDBVT[39] = reinterpret_cast<void *>(&WorldDB_GetPartitions);
    gPartitionsVT[80] = reinterpret_cast<void *>(&Partitions_GetRoom);
    gZoomCamVT[2] = reinterpret_cast<void *>(&ZoomCam_Release);
    gZoomCamVT[18] = reinterpret_cast<void *>(&ZoomCam_GetZoomFraction);
    gZoomCamVT[19] = reinterpret_cast<void *>(&ZoomCam_GetZoomRange);
    gZoomCamVT[22] = reinterpret_cast<void *>(&ZoomCam_GetCurrentPoint);
    gZoomUnkVT[2] = reinterpret_cast<void *>(&ZoomCam_Release);
    gActiveUnkVT[0] = reinterpret_cast<void *>(&ActiveUnk_QI);
    gActiveUnkVT[1] = reinterpret_cast<void *>(&ActiveUnk_AddRef);
    gActiveUnkVT[2] = reinterpret_cast<void *>(&ActiveUnk_Release);
    return true;
}();

void InitListener(Lis &lis, const Scenario &scn)
{
    lis.mDirty = scn.dirty;
    lis.mPrimary.placed = scn.primaryPlaced;
    lis.mPrimary.current = {scn.primaryCur[0], scn.primaryCur[1], scn.primaryCur[2]};
    lis.mPrimary.target = {11.0f, 12.0f, 13.0f};
    lis.mCameraOffset = scn.cameraOffset;
    lis.mHeightScale = scn.heightScale;
    lis.mMinHeight = scn.minHeight;
    lis.mLastPos = {scn.lastPos[0], scn.lastPos[1], scn.lastPos[2]};
    std::memcpy(lis.mLastRot, scn.lastRot, sizeof(lis.mLastRot));
    lis.mRoom = -1;
    lis.mLevel = 0x55555555u;
    lis.mCameraPos = {-1.0f, -2.0f, -3.0f};
    lis.mForward = {1.0f, 0.0f, 0.0f};
    lis.mUp = {0.0f, 1.0f, 0.0f};
    lis.mFocusPos = {-4.0f, -5.0f, -6.0f};
}

void DumpListener(Blob &b, const Lis &lis)
{
    b.push_back(lis.mDirty);
    b.push_back(uint32_t(lis.mRoom));
    b.push_back(lis.mLevel);
    b.push_back(Bits(lis.mCameraPos.x));
    b.push_back(Bits(lis.mCameraPos.y));
    b.push_back(Bits(lis.mCameraPos.z));
    b.push_back(Bits(lis.mForward.x));
    b.push_back(Bits(lis.mForward.y));
    b.push_back(Bits(lis.mForward.z));
    b.push_back(Bits(lis.mUp.x));
    b.push_back(Bits(lis.mUp.y));
    b.push_back(Bits(lis.mUp.z));
    b.push_back(Bits(lis.mFocusPos.x));
    b.push_back(Bits(lis.mFocusPos.y));
    b.push_back(Bits(lis.mFocusPos.z));
    b.push_back(lis.mPrimary.placed);
    b.push_back(Bits(lis.mPrimary.current.x));
    b.push_back(Bits(lis.mPrimary.current.y));
    b.push_back(Bits(lis.mPrimary.current.z));
    b.push_back(Bits(lis.mPrimary.target.x));
    b.push_back(Bits(lis.mPrimary.target.y));
    b.push_back(Bits(lis.mPrimary.target.z));
    b.push_back(Bits(lis.mLastPos.x));
    b.push_back(Bits(lis.mLastPos.y));
    b.push_back(Bits(lis.mLastPos.z));
    for (int i = 0; i < 4; ++i) b.push_back(Bits(lis.mLastRot[i]));
    b.push_back(lis.mLock.mBlock->lockCount);
}

void CheckBlob(difftest::Context &ctx, const char *name, uint32_t index, const Blob &a, const Blob &b)
{
    ++ctx.cases;
    if (a != b) {
        size_t i = 0;
        while (i < a.size() && i < b.size() && a[i] == b[i]) ++i;
        ctx.Fail("%s case %u: differ at word %u of (%u vs %u): %08x vs %08x", name, index, unsigned(i),
                 unsigned(a.size()), unsigned(b.size()), i < a.size() ? a[i] : 0, i < b.size() ? b[i] : 0);
    }
}

Scenario MakeTransformScenario(uint32_t seed, uint32_t variant)
{
    Scenario s;
    std::mt19937 r(seed * 2654435761u + variant);
    s.viewXf.mValues[0] = float(int32_t(r() % 40) - 20) * 0.5f;
    s.viewXf.mValues[1] = float(int32_t(r() % 40) - 20) * 0.5f;
    s.viewXf.mValues[2] = float(int32_t(r() % 20) + 1) * 0.5f;
    // Normalized quaternion from random components.
    float qx = float(int32_t(r() % 200) - 100);
    float qy = float(int32_t(r() % 200) - 100);
    float qz = float(int32_t(r() % 200) - 100);
    float qw = float(int32_t(r() % 200) - 100);
    if (qx == 0 && qy == 0 && qz == 0 && qw == 0) qw = 1.0f;
    const float qlen = std::sqrt(qx * qx + qy * qy + qz * qz + qw * qw);
    s.viewXf.mValues[3] = qx / qlen;
    s.viewXf.mValues[4] = qy / qlen;
    s.viewXf.mValues[5] = qz / qlen;
    s.viewXf.mValues[6] = qw / qlen;
    for (int i = 0; i < 7; ++i) s.storedXf.mValues[i] = s.viewXf.mValues[i];
    for (int i = 0; i < 3; ++i) s.lastPos[i] = s.storedXf.mValues[i];
    for (int i = 0; i < 4; ++i) s.lastRot[i] = s.storedXf.mValues[i + 3];
    s.focus[0] = float(int32_t(r() % 30) - 15) * 0.5f;
    s.focus[1] = float(int32_t(r() % 30) - 15) * 0.5f;
    s.focus[2] = float(int32_t(r() % 10) - 5) * 0.25f;
    s.zoomMin = float(r() % 15);
    s.zoomMax = s.zoomMin + float(r() % 30 + 1);
    s.zoomFrac = float(r() % 101) / 100.0f;
    s.cameraOffset = float(int32_t(r() % 20) - 10) * 0.25f;
    s.heightScale = float(r() % 10) * 0.1f;
    s.minHeight = float(r() % 8) * 0.5f;
    s.groundLevel = int32_t(r() % 5) - 1;
    s.room = (r() % 3 == 0) ? 0 : int16_t(r() % 12 + 1);
    s.modeId = (r() % 3 == 0) ? 0xabea28c7u : 0x0bea28c2u;
    s.rayHit = (r() % 2) != 0;
    s.rayHitDist = float(r() % 50) * 0.5f;
    s.dirty = uint8_t(r() % 2);
    s.primaryPlaced = uint8_t(r() % 2);
    return s;
}

void ApplyUlpDelta(float &value, int32_t delta)
{
    uint32_t bits;
    std::memcpy(&bits, &value, 4);
    const uint32_t sign = bits >> 31;
    const uint32_t mask = (0u - sign) >> 1;
    uint32_t ord = (bits ^ mask) + sign;
    ord += uint32_t(delta);
    const uint32_t osign = ord >> 31;
    if (osign) {
        bits = 0u - ord;
        bits = bits ^ 0x80000000u;
    } else {
        bits = ord;
    }
    std::memcpy(&value, &bits, 4);
}

// Forward direction vectors testing normal, exact 0, -0, and NaN x-component.
void SetForwardVector(float *fwd, uint32_t kind)
{
    switch (kind) {
    case 0: fwd[0] = 0.0f; fwd[1] = 1.0f; fwd[2] = 0.0f; break;
    case 1: fwd[0] = FromBits(0x80000000u); fwd[1] = 1.0f; fwd[2] = 0.5f; break;
    case 2: fwd[0] = std::numeric_limits<float>::quiet_NaN(); fwd[1] = 1.0f; fwd[2] = 0.25f; break;
    default: fwd[0] = 0.6f; fwd[1] = -0.8f; fwd[2] = 0.2f; break;
    }
}

} // namespace listener_world_test

DIFF_TEST(AudioListener_UpdateWorld, 0x211dce)
{
    using namespace listener_world_test;
    using UpdateWorldFn = void(__thiscall *)(void *);
    const UpdateWorldFn orig = ctx.Original<UpdateWorldFn>(0x211dce);
    shape::StandIn stateSvc(0x211da3, &nTSSG::GetCachedStateService, &StandGetStateService);
    shape::StandIn fromViewer(0x211ece, &Lis::UpdateWorldFromViewer, &StandUpdateFromViewer);
    shape::StandIn withCam(0x21253b, &Lis::UpdateWorldWithCamera, &StandUpdateWithCamera);

    // Exhaustive matrix over every branch of 0x211dce.
    uint32_t idx = 0;
    for (int hs = 0; hs < 2; ++hs)
        for (int hv = 0; hv < 2; ++hv)
            for (int ha = 0; ha < 2; ++ha)
                for (int hz = 0; hz < 2; ++hz) {
                    Scenario scn;
                    scn.hasState = hs != 0;
                    scn.hasViewSvc = hv != 0;
                    scn.hasActiveCam = ha != 0;
                    scn.activeHasZoom = hz != 0;
                    Blob blobs[2];
                    for (int side = 0; side < 2; ++side) {
                        gScn = scn;
                        gLog.clear();
                        alignas(8) uint8_t buf[Lis::kSize]{};
                        if (side == 0) orig(buf);
                        else reinterpret_cast<Lis *>(buf)->UpdateWorld();
                        blobs[side] = gLog;
                    }
                    CheckBlob(ctx, "AudioListener_UpdateWorld", idx++, blobs[0], blobs[1]);
                }
}

DIFF_TEST(AudioListener_UpdateWorldFromViewer, 0x211ece)
{
    using namespace listener_world_test;
    using Fn = void(__thiscall *)(void *);
    const Fn orig = ctx.Original<Fn>(0x211ece);
    shape::StandIn stateSvc(0x211da3, &nTSSG::GetCachedStateService, &StandGetStateService);
    shape::StandIn sceneMgr(0x211ce1, &nTSSG::GetCachedSceneManager, &StandGetSceneManager);
    shape::StandIn gameState(0x20dde0, &GetGameStateController, &StandGetGameStateController);
    shape::StandIn worldDb(0x212e61, &worldsvc::GetWorldDB, &StandGetWorldDB);
    shape::StandIn withLvl(0x7ddd90, &worldheights::WithLevelOfGround, &StandWithLevelOfGround);
    shape::StandIn posQuad(0x7dd6c0, &worldmath::PositionToTileQuadrant, &StandPositionToTileQuadrant);
    shape::StandIn quadCtr(0x7dd500, &worldmath::QuadrantCentre, &StandQuadrantCentre);

    std::vector<Scenario> cases;
    // Null guards (0x211ece dereferences GetCachedSceneManager()->GetViewer() without null-checking the cache).
    for (int i = 0; i < 3; ++i) {
        Scenario s = MakeTransformScenario(1, i);
        s.hasState = (i != 0);
        s.hasSceneMgr = (i != 1);
        s.hasViewer = (i != 2);
        cases.push_back(s);
    }
    // TransformMatchesLast edge cases (position + quaternion + negated quaternion + ULP bounds).
    const int32_t ulps[] = {0, 31, 32, -32, -33};
    for (int field = 0; field < 7; ++field) {
        for (int32_t d : ulps) {
            for (int neg = 0; neg < (field >= 3 ? 2 : 1); ++neg) {
                Scenario s = MakeTransformScenario(100 + field, uint32_t(d + 50));
                s.dirty = 0;
                if (neg)
                    for (int k = 0; k < 4; ++k) s.storedXf.mValues[k + 3] = -s.storedXf.mValues[k + 3];
                ApplyUlpDelta(s.storedXf.mValues[field], d);
                cases.push_back(s);
            }
        }
    }
    // +0.0f vs -0.0f match on position and quaternion.
    {
        Scenario s = MakeTransformScenario(200, 0);
        s.dirty = 0;
        s.lastPos[0] = 0.0f;
        s.storedXf.mValues[0] = FromBits(0x80000000u);
        cases.push_back(s);
    }
    // Random stress cases.
    for (uint32_t i = 0; i < 120; ++i) cases.push_back(MakeTransformScenario(300 + i, i));

    for (uint32_t idx = 0; idx < cases.size(); ++idx) {
        Blob blobs[2];
        for (int side = 0; side < 2; ++side) {
            gScn = cases[idx];
            float *const gFwd = GameAddress<float>(0xff394c);
            float *const gUp = GameAddress<float>(0xff3958);
            float savedFwd[3], savedUp[3];
            std::memcpy(savedFwd, gFwd, 12);
            std::memcpy(savedUp, gUp, 12);
            std::memcpy(gFwd, gScn.fwdVec, 12);
            std::memcpy(gUp, gScn.upVec, 12);
            gLog.clear();
            Lis lis;
            InitListener(lis, gScn);
            if (side == 0) orig(&lis);
            else lis.UpdateWorldFromViewer();
            blobs[side] = gLog;
            DumpListener(blobs[side], lis);
            std::memcpy(gFwd, savedFwd, 12);
            std::memcpy(gUp, savedUp, 12);
        }
        CheckBlob(ctx, "AudioListener_UpdateWorldFromViewer", idx, blobs[0], blobs[1]);
    }
}

DIFF_TEST(AudioListener_UpdateWorldWithCamera, 0x21253b)
{
    using namespace listener_world_test;
    using Fn = void(__thiscall *)(void *, void *);
    const Fn orig = ctx.Original<Fn>(0x21253b);
    shape::StandIn stateSvc(0x211da3, &nTSSG::GetCachedStateService, &StandGetStateService);
    shape::StandIn gameState(0x20dde0, &GetGameStateController, &StandGetGameStateController);
    shape::StandIn worldDb(0x212e61, &worldsvc::GetWorldDB, &StandGetWorldDB);
    shape::StandIn withLvl(0x7ddd90, &worldheights::WithLevelOfGround, &StandWithLevelOfGround);
    shape::StandIn posQuad(0x7dd6c0, &worldmath::PositionToTileQuadrant, &StandPositionToTileQuadrant);
    shape::StandIn quadCtr(0x7dd500, &worldmath::QuadrantCentre, &StandQuadrantCentre);
    VtablePatch logLine(cRZStd::kVTable, 2, reinterpret_cast<void *>(&LogLine));
    vtpair::MirrorSlots ourLogLine(cRZStd::kVTable, GameAddress<void *>(cRZStd::kVTable), {2});

    std::vector<Scenario> cases;
    // Null guards.
    for (int i = 0; i < 4; ++i) {
        Scenario s = MakeTransformScenario(10, i);
        s.hasState = (i != 0);
        s.hasSceneMgr = (i != 1);
        s.hasViewer = (i != 2);
        s.hasScene = (i != 3);
        cases.push_back(s);
    }
    // TransformMatchesLast edges (dirty 0, pos/quat/neg-quat +-31/32/-32/-33).
    const int32_t ulps[] = {0, 31, 32, -32, -33};
    for (int field = 0; field < 7; ++field) {
        for (int32_t d : ulps) {
            for (int neg = 0; neg < (field >= 3 ? 2 : 1); ++neg) {
                Scenario s = MakeTransformScenario(500 + field, uint32_t(d + 50));
                s.dirty = 0;
                if (neg)
                    for (int k = 0; k < 4; ++k) s.storedXf.mValues[k + 3] = -s.storedXf.mValues[k + 3];
                ApplyUlpDelta(s.storedXf.mValues[field], d);
                cases.push_back(s);
            }
        }
    }
    // forward.x == 0 / -0 / NaN / nonzero with identity quaternion so VectorTo preserves baseFwd.
    for (uint32_t fk = 0; fk < 4; ++fk) {
        for (int hit = 0; hit < 2; ++hit) {
            Scenario s = MakeTransformScenario(700 + fk, hit);
            s.dirty = 1;
            s.rayHit = (hit != 0);
            s.viewXf.mValues[3] = 0.0f;
            s.viewXf.mValues[4] = 0.0f;
            s.viewXf.mValues[5] = 0.0f;
            s.viewXf.mValues[6] = 1.0f;
            SetForwardVector(s.fwdVec, fk);
            cases.push_back(s);
        }
    }
    // Random stress cases.
    for (uint32_t i = 0; i < 120; ++i) cases.push_back(MakeTransformScenario(900 + i, i));

    for (uint32_t idx = 0; idx < cases.size(); ++idx) {
        Blob blobs[2];
        for (int side = 0; side < 2; ++side) {
            gScn = cases[idx];
            float *const gFwd = GameAddress<float>(0xff394c);
            float *const gUp = GameAddress<float>(0xff3958);
            float savedFwd[3], savedUp[3];
            std::memcpy(savedFwd, gFwd, 12);
            std::memcpy(savedUp, gUp, 12);
            std::memcpy(gFwd, gScn.fwdVec, 12);
            std::memcpy(gUp, gScn.upVec, 12);
            gLog.clear();
            Lis lis;
            InitListener(lis, gScn);
            if (side == 0) orig(&lis, &gZoomCam);
            else lis.UpdateWorldWithCamera(reinterpret_cast<cITSCameraSmoothSims1Controller *>(&gZoomCam));
            blobs[side] = gLog;
            DumpListener(blobs[side], lis);
            std::memcpy(gFwd, savedFwd, 12);
            std::memcpy(gUp, savedUp, 12);
        }
        CheckBlob(ctx, "AudioListener_UpdateWorldWithCamera", idx, blobs[0], blobs[1]);
    }
}
