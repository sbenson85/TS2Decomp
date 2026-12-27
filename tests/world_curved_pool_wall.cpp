// Differential test for nTSSG::cCurvedPoolManager::CreateWall (0x32ae20, lane 261213t).
#include "difftest.h"
#include "rz/StaticGetters.h"
#include "sg/SgSystemService.h"
#include "sg/cCurvedPoolManager.h"
#include "sg/cShapeRefNode.h"
#include "sg/cWorldCurvedPoolQueries.h"
#include "code_patch.h"
#include "game/game.h"
#include "world/WorldTileMath.h"

#include <cmath>
#include <cstdint>
#include <cstring>
#include <random>
#include <vector>

namespace {

struct CallEvent {
    uint32_t kind;
    uint32_t a = 0;
    uint32_t b = 0;
    float f[4] = {};
    bool operator==(const CallEvent &o) const
    {
        if (kind != o.kind || a != o.a || b != o.b) return false;
        for (int i = 0; i < 4; ++i) {
            if (std::fabs(f[i] - o.f[i]) > 1e-5f) return false;
        }
        return true;
    }
};

std::vector<CallEvent> gLog;

void __fastcall UnexpectedSlot(void *, void *) { gLog.push_back({0xdead}); }

// ---- Fake cIExplicitBoundNode (slots 2 Release, 22 AddExtension, 29 SetFlag, 64 SetTranslation, 65 SetRotation, 77 SetShape) ----

struct FakeBoundNode {
    void **vt;
    uint32_t refs = 1;
    void *lastExtension = nullptr;
};

uint32_t __fastcall NodeAddRef(FakeBoundNode *self, void *) { return ++self->refs; }
uint32_t __fastcall NodeRelease(FakeBoundNode *self, void *)
{
    --self->refs;
    gLog.push_back({0x102, self->refs});
    return self->refs;
}
void __fastcall NodeAddExtension(FakeBoundNode *self, void *, void *ext)
{
    self->lastExtension = ext;
    gLog.push_back({0x116, ext ? 1u : 0u});
}
void __fastcall NodeSetFlag(FakeBoundNode *, void *, uint32_t flag, uint32_t val)
{
    gLog.push_back({0x11d, flag, val & 0xffu});
}
void __fastcall NodeSetTranslation(FakeBoundNode *, void *, const float *pos)
{
    CallEvent ev{0x140};
    ev.f[0] = pos[0];
    ev.f[1] = pos[1];
    ev.f[2] = pos[2];
    gLog.push_back(ev);
}
void __fastcall NodeSetRotation(FakeBoundNode *, void *, const float *q)
{
    CallEvent ev{0x141};
    ev.f[0] = q[0];
    ev.f[1] = q[1];
    ev.f[2] = q[2];
    ev.f[3] = q[3];
    gLog.push_back(ev);
}
void __fastcall NodeSetShape(FakeBoundNode *, void *, void *shape)
{
    gLog.push_back({0x14d, shape ? 1u : 0u});
}

void *gNodeVtbl[84];

// ---- Fake cIGZCOM (slot 3: GetClassObject) ----

struct FakeCom {
    void **vt;
    FakeBoundNode *node = nullptr;
};

uint8_t __fastcall ComGetClassObject(FakeCom *self, void *, uint32_t clsid, uint32_t iid, void **out)
{
    gLog.push_back({0x203, clsid, iid});
    *out = self->node;
    if (self->node) ++self->node->refs;
    return 1;
}

void *gComVtbl[8];
FakeCom *gActiveCom = nullptr;
cIGZCOM *__cdecl StandGZCOM() { return reinterpret_cast<cIGZCOM *>(gActiveCom); }

// ---- Fake cIWorldCurvedPoolQueries (slot 10: GetPool) & Fake cIWorldDB (slot 38: GetCurvedPools) ----

struct FakePoolLayer {
    void **vt;
    nTSSG::CurvedPoolRecord record{};
};

const nTSSG::CurvedPoolRecord *__fastcall PoolLayerGetPool(FakePoolLayer *self, void *, int32_t id)
{
    gLog.push_back({0x30a, static_cast<uint32_t>(id)});
    return &self->record;
}

void *gPoolLayerVtbl[14];

struct FakeWorld {
    void **vt;
    FakePoolLayer *pools = nullptr;
};

void *__fastcall WorldGetCurvedPools(FakeWorld *self, void *) { return self->pools; }

void *gWorldVtbl[44];

// ---- Fake bounds object (slot 0: QueryInterface, slot 2: Release) ----

struct FakeBox {
    void **vt;
    uint32_t refs = 1;
};

uint32_t __fastcall BoxRelease(FakeBox *self, void *)
{
    --self->refs;
    gLog.push_back({0x402, self->refs});
    return self->refs;
}

void *gBoxVtbl[6];

struct FakeBoundsHolder {
    void **vt;
    FakeBox *box = nullptr;
};

uint8_t __fastcall BoundsQI(FakeBoundsHolder *self, void *, uint32_t iid, void **out)
{
    gLog.push_back({0x400, iid});
    if (iid == 0xfcfe5320u && self->box) {
        *out = self->box;
        ++self->box->refs;
        return 1;
    }
    *out = nullptr;
    return 0;
}

void *gBoundsVtbl[6];

// ---- Fake cIShape (slot 2: Release, slot 52: GetRenderInfo) ----

struct FakeShape {
    void **vt;
    uint32_t refs = 1;
    uint32_t info3 = 0;
    void *boundsPtr = nullptr;
    bool hasBoundsPtrPtr = true;
};

uint32_t __fastcall ShapeRelease(FakeShape *self, void *)
{
    --self->refs;
    gLog.push_back({0x502, self->refs});
    return self->refs;
}

void __fastcall ShapeGetRenderInfo(FakeShape *self, void *, uint32_t *out)
{
    std::memset(out, 0, 32);
    out[3] = self->info3;
    out[7] = self->hasBoundsPtrPtr ? static_cast<uint32_t>(reinterpret_cast<uintptr_t>(&self->boundsPtr)) : 0u;
    gLog.push_back({0x534, self->info3});
}

void *gShapeVtbl[56];

// ---- Fake cICurvedPoolGeometryNode (slot 7: GetWallSegment) ----

struct FakeGeomNode {
    void **vt;
    nTSSG::WallSegment seg{};
    FakeShape *shape = nullptr;
};

void __fastcall GeomGetWallSegment(FakeGeomNode *self, void *, int32_t id, nTSSG::WallSegment *seg, void **shapeOut)
{
    gLog.push_back({0x607, static_cast<uint32_t>(id)});
    *seg = self->seg;
    *shapeOut = self->shape;
    if (self->shape) ++self->shape->refs;
}

void *gGeomVtbl[12];

// ---- Fake cISceneManager (slot 11: AddChildNode) ----

struct FakeSceneManager {
    void **vt;
};

void __fastcall SceneAddChild(FakeSceneManager *, void *, void *parent, void *child)
{
    gLog.push_back({0x70b, parent ? 1u : 0u, child ? 1u : 0u});
}

void *gSceneVtbl[16];
FakeSceneManager gSceneMgr{gSceneVtbl};

void *__cdecl StandSceneManager() { return &gSceneMgr; }

float *__cdecl StandWithGroundHeight(float *out, const float *in)
{
    out[0] = in[0];
    out[1] = in[1];
    out[2] = in[0] * 0.25f + in[1] * 0.5f + 1.5f;
    return out;
}

void *__cdecl GameNew(size_t n) { return ::operator new(n); }
void __cdecl GameDelete(void *p, size_t n) { ::operator delete(p, n); }

void InitVtables()
{
    for (auto &s : gNodeVtbl) s = reinterpret_cast<void *>(&UnexpectedSlot);
    gNodeVtbl[1] = reinterpret_cast<void *>(&NodeAddRef);
    gNodeVtbl[2] = reinterpret_cast<void *>(&NodeRelease);
    gNodeVtbl[22] = reinterpret_cast<void *>(&NodeAddExtension);
    gNodeVtbl[29] = reinterpret_cast<void *>(&NodeSetFlag);
    gNodeVtbl[64] = reinterpret_cast<void *>(&NodeSetTranslation);
    gNodeVtbl[65] = reinterpret_cast<void *>(&NodeSetRotation);
    gNodeVtbl[77] = reinterpret_cast<void *>(&NodeSetShape);

    for (auto &s : gComVtbl) s = reinterpret_cast<void *>(&UnexpectedSlot);
    gComVtbl[3] = reinterpret_cast<void *>(&ComGetClassObject);

    for (auto &s : gPoolLayerVtbl) s = reinterpret_cast<void *>(&UnexpectedSlot);
    gPoolLayerVtbl[10] = reinterpret_cast<void *>(&PoolLayerGetPool);

    for (auto &s : gWorldVtbl) s = reinterpret_cast<void *>(&UnexpectedSlot);
    gWorldVtbl[38] = reinterpret_cast<void *>(&WorldGetCurvedPools);

    for (auto &s : gBoxVtbl) s = reinterpret_cast<void *>(&UnexpectedSlot);
    gBoxVtbl[2] = reinterpret_cast<void *>(&BoxRelease);

    for (auto &s : gBoundsVtbl) s = reinterpret_cast<void *>(&UnexpectedSlot);
    gBoundsVtbl[0] = reinterpret_cast<void *>(&BoundsQI);

    for (auto &s : gShapeVtbl) s = reinterpret_cast<void *>(&UnexpectedSlot);
    gShapeVtbl[2] = reinterpret_cast<void *>(&ShapeRelease);
    gShapeVtbl[52] = reinterpret_cast<void *>(&ShapeGetRenderInfo);

    for (auto &s : gGeomVtbl) s = reinterpret_cast<void *>(&UnexpectedSlot);
    gGeomVtbl[7] = reinterpret_cast<void *>(&GeomGetWallSegment);

    for (auto &s : gSceneVtbl) s = reinterpret_cast<void *>(&UnexpectedSlot);
    gSceneVtbl[11] = reinterpret_cast<void *>(&SceneAddChild);
}

DIFF_TEST(CurvedPool_CreateWall, 0x32ae20)
{
    InitVtables();
    shape::CodePatch gameNew{0x824632u, shape::CodeOf(&GameNew)};
    shape::CodePatch gameDel{0x824624u, shape::CodeOf(&GameDelete)};
    shape::StandIn comPatch{0x1ae18du, &GZCOM, &StandGZCOM};
    shape::StandIn scenePatch{0x211ce1u, &nTSSG::GetCachedSceneManager, &StandSceneManager};
    shape::StandIn groundPatch{0x7dddc0u, &worldmath::WithGroundHeight, &StandWithGroundHeight};

    auto origCreateWall = ctx.Original<void(__thiscall *)(void *, int32_t)>(0x32ae20);

    void **const worldCell = GameAddress<void *>(0x10cc45c);
    void *const savedWorld = *worldCell;
    void **const fwCell = GameAddress<void *>(0x10c9378);
    void *const savedFw = *fwCell;
    void **const extEvtCell = GameAddress<void *>(0x10f6010);
    void *const savedExtEvt = *extEvtCell;
    FakePoolLayer poolLayer{gPoolLayerVtbl};
    FakeWorld world{gWorldVtbl, &poolLayer};
    *worldCell = &world;
    *fwCell = nullptr;
    *extEvtCell = nullptr;

    std::mt19937 rng(0x32ae20);
    int fullSuccesses = 0;

    for (int trial = 0; trial < 200; ++trial) {
        nTSSG::cCurvedPoolManager mgrA;
        nTSSG::cCurvedPoolManager mgrB;

        // Pre-populate mShapeRef with a non-null sentinel (never released because we clear before dtor).
        int dummyShapeRef = 0;
        *mgrA.mShapeRef.AsPPVoid() = &dummyShapeRef;
        *mgrB.mShapeRef.AsPPVoid() = &dummyShapeRef;

        FakeGeomNode geomNode{gGeomVtbl};
        *mgrA.mNode.AsPPVoid() = &geomNode;
        *mgrB.mNode.AsPPVoid() = &geomNode;

        const int32_t steps = 1 + static_cast<int32_t>(rng() % 3);
        bool failed = false;
        for (int s = 0; s < steps; ++s) {
            const int32_t poolId = static_cast<int32_t>(rng() % 5);
            poolLayer.record.mId = poolId;
            poolLayer.record.mTile[0] = static_cast<int32_t>(rng() % 30) - 10;
            poolLayer.record.mTile[1] = static_cast<int32_t>(rng() % 30) - 10;
            poolLayer.record.mTile[2] = static_cast<int32_t>(rng() % 3) - 1;
            const uint32_t dirs[] = {0u, 2u, 4u, 6u, 1u, 7u, 0xfffffffeu};
            poolLayer.record.mDirection = dirs[rng() % 7];

            const float sx = static_cast<float>(static_cast<int32_t>(rng() % 8) - 2);
            const float sy = static_cast<float>(static_cast<int32_t>(rng() % 8) - 2);
            geomNode.seg = {{sx, sy, -1}, {sx + 1.0f, sy, -1}};

            const bool hasShape = (rng() % 5) != 0;
            const uint32_t info3 = (rng() % 4 == 0) ? 1u : 0u;
            const bool hasBoundsPtrPtr = (rng() % 5) != 0;
            const bool hasBoundsObj = (rng() % 5) != 0;
            const bool hasBox = (rng() % 4) != 0;
            if (hasShape && info3 == 0 && hasBoundsPtrPtr && hasBoundsObj && hasBox) ++fullSuccesses;

            std::vector<CallEvent> logA, logB;
            for (int side = 0; side < 2; ++side) {
                FakeBoundNode boundNode{gNodeVtbl, 1, nullptr};
                FakeCom com{gComVtbl, &boundNode};
                FakeBox box{gBoxVtbl, 1};
                FakeBoundsHolder boundsHolder{gBoundsVtbl, hasBox ? &box : nullptr};
                FakeShape shape{gShapeVtbl, 1, info3, hasBoundsObj ? &boundsHolder : nullptr, hasBoundsPtrPtr};
                geomNode.shape = hasShape ? &shape : nullptr;
                gActiveCom = &com;
                gLog.clear();

                if (side == 0) {
                    origCreateWall(&mgrA, poolId);
                    logA = gLog;
                } else {
                    mgrB.CreateWall(poolId);
                    logB = gLog;
                }
                if (boundNode.refs != 1 || shape.refs != 1 || box.refs != 1) {
                    ctx.Fail("0x32ae20 refcount leak side=%d node=%u shape=%u box=%u", side, boundNode.refs,
                             shape.refs, box.refs);
                    failed = true;
                }
            }
            ++ctx.cases;
            if (logA != logB || mgrA.mPoolByWall.size() != mgrB.mPoolByWall.size() ||
                mgrA.mWalls.size() != mgrB.mWalls.size()) {
                ctx.Fail("0x32ae20 mismatch trial=%d step=%d walls=(%zu,%zu) byWall=(%zu,%zu)", trial, s,
                         mgrA.mWalls.size(), mgrB.mWalls.size(), mgrA.mPoolByWall.size(), mgrB.mPoolByWall.size());
                failed = true;
                break;
            }
            for (const auto &kv : mgrB.mPoolByWall) {
                const auto itA = mgrA.mPoolByWall.find(kv.first);
                if (itA == mgrA.mPoolByWall.end() || itA->second != kv.second) {
                    ctx.Fail("0x32ae20 mPoolByWall value mismatch trial=%d", trial);
                    failed = true;
                    break;
                }
            }
            for (const auto &kv : mgrB.mWalls) {
                const auto itA = mgrA.mWalls.find(kv.first);
                if (itA == mgrA.mWalls.end()) {
                    ctx.Fail("0x32ae20 mWalls key mismatch trial=%d", trial);
                    failed = true;
                    break;
                }
                nTSSG::WallSegment segA{}, segB{};
                void *nodeA = itA->second->GetWall(&segA);
                void *nodeB = kv.second->GetWall(&segB);
                if ((nodeA != nullptr) != (nodeB != nullptr) || std::memcmp(&segA, &segB, sizeof(segA)) != 0) {
                    ctx.Fail("0x32ae20 extension GetWall mismatch trial=%d", trial);
                    failed = true;
                    break;
                }
            }
            if (failed) break;
        }

        // Clear dummy non-refcounted pointers before destructors run.
        std::memset(&mgrA.mShapeRef, 0, sizeof(mgrA.mShapeRef));
        std::memset(&mgrB.mShapeRef, 0, sizeof(mgrB.mShapeRef));
        std::memset(&mgrA.mNode, 0, sizeof(mgrA.mNode));
        std::memset(&mgrB.mNode, 0, sizeof(mgrB.mNode));
        if (failed) break;
    }
    *worldCell = savedWorld;
    *fwCell = savedFw;
    *extEvtCell = savedExtEvt;
    gActiveCom = nullptr;
    if (fullSuccesses < 20) ctx.Fail("too few full successes (%d)", fullSuccesses);
}

} // namespace
