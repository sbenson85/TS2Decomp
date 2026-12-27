// nTSSG::cNHoodTerrain (lane 261212u, WL-NTd) differential tests against the original binary.
//
// Covers all 31 newly verified helpers + ReleaseRefs (0x2a2ea0): 24 cNHoodTerrain mesh/paint/subset/water/skirt/outline
// helpers (0x2a1300, 0x2a13c0, 0x2a35b0, 0x2a0060, 0x2a05a0, 0x29bc10, 0x2a3120, 0x29c770, 0x29c2f0, 0x29c360,
// 0x2a17f0, 0x2a3340, 0x2a08b0, 0x2a0390, 0x29dc70, 0x2a3290, 0x2a31a0, 0x29d750, 0x29d200, 0x29cf20, 0x29c8d0,
// 0x29cbd0, 0x29c170, 0x2a2430), cSubset (0x29acf0, 0x29b7f0, 0x29bbe0), and
// cNHoodTerrainPaintAlphaTextureUpdateStrategy (0x29ac70, 0x2a2ba0, 0x2a3620, 0x29bb60, 0x2a2ea0).
//
// Narrowings (docs/verification.md):
//  - UpdatePaintTextureForType (0x2a3290) dereferences the QueryInterface result without a null check
//    (ORIGINAL-BUG 0x2a3310); tests supply a fake procedural texture whose QueryInterface succeeds.
//  - CreateSubset (0x29bc10) dereferences operator new without a null check (ORIGINAL-BUG 0x29bc82).
//  - InitVariantGrid (0x2a1300) seeds cRZRandom with UINT32_MAX; tests install gRZRandomClockSeedOverride
//    and patch cRZRandom::Construct (0x1b8bc8) to a deterministic seed so both sides draw identical variant grids.
//  - BuildOutlineRect (0x29cbd0) leaves stack uv uninitialized for rotation > 3; tests exercise valid rotations 0..3.
#include "difftest.h"
#include "free_recorder.h"
#include "game/game.h"
#include "lotfx.h"
#include "gz/GraphicServices.h"
#include "gz/cIPixelFormatsManager.h"
#include "gz/cImageManipDX.h"
#include "gz/cSurfaceDX.h"
#include "misc/UtilitiesE.h"
#include "rz/StaticGetters.h"
#include "rz/cRZRandom.h"
#include "sg/SGUtilities.h"
#include "sg/cGeometryNode.h"
#include "sg/cIndexedMeshBuilder.h"
#include "sg/cMaterialDefinition.h"
#include "sg/cMaterialManager.h"
#include "sg/cNHoodTerrain.h"
#include "sg/cProceduralTexture.h"
#include "sg/cShape.h"
#include "sg/cShapeRefNode.h"
#include "sg/cTextureManager.h"
#include "shape.h"
#include "ts/cTSNHoodTerrain.h"

#include <algorithm>
#include <cmath>
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <map>
#include <string>
#include <vector>

namespace {

using Terrain = nTSSG::cNHoodTerrain;
using ITerrain = nTSSG::cINHoodTerrain;
using Rect = nTSSG::NHoodTerrainRect;
using TriCoord = nTSSG::NHoodTriangleCoord;
using Subset = nTSSG::cNHoodTerrainSubset;
using Strategy = nTSSG::cNHoodTerrainPaintAlphaTextureUpdateStrategy;

struct CallLog {
    std::vector<std::string> entries;
    void Add(const char *fmt, ...)
    {
        char buf[384];
        va_list ap;
        va_start(ap, fmt);
        std::vsnprintf(buf, sizeof(buf), fmt, ap);
        va_end(ap);
        entries.emplace_back(buf);
    }
    bool operator==(const CallLog &o) const { return entries == o.entries; }
};

void CompareLogs(difftest::Context &ctx, const char *label, const CallLog &origLog, const CallLog &oursLog)
{
    if (origLog == oursLog) return;
    const size_t n = (std::min)(origLog.entries.size(), oursLog.entries.size());
    for (size_t i = 0; i < n; ++i) {
        if (origLog.entries[i] != oursLog.entries[i]) {
            ctx.Fail("%s log[%zu] mismatch: orig='%s' ours='%s'", label, i, origLog.entries[i].c_str(),
                     oursLog.entries[i].c_str());
            return;
        }
    }
    ctx.Fail("%s log length mismatch: orig=%zu ours=%zu", label, origLog.entries.size(), oursLog.entries.size());
}

CallLog *gLog = nullptr;

struct FakeObj {
    void **vt;
    uint32_t id;
    uint32_t refs;
};

struct FakeMeshBuilder {
    void **vt;
    const int32_t *vbtable;
    uint32_t id;
    uint32_t refs;
    void **ifaceVt; // +0x10: virtual base cIGeometryBuilder face
    uint32_t ifaceId;
};

static const int32_t kFakeMeshVbTable[2] = {0, 12};

uint32_t __fastcall FakeAddRef(void *p, void *)
{
    auto *f = static_cast<FakeObj *>(p);
    ++f->refs;
    if (gLog) gLog->Add("AddRef(%u)", f->id);
    return f->refs;
}

uint32_t __fastcall FakeRelease(void *p, void *)
{
    auto *f = static_cast<FakeObj *>(p);
    if (f->refs > 0) --f->refs;
    if (gLog) gLog->Add("Release(%u)", f->id);
    return f->refs;
}

bool __fastcall FakeQIFail(void *, void *, uint32_t, void **) { return false; }

void *gComVT[16]{};
void *gTSTerrainVT[48]{};
void *gMatDefVT[24]{};
void *gMatMgrVT[32]{};
void *gShapeVT[64]{};
void *gShapeRefVT[128]{};
void *gGeomNodeVT[64]{};
void *gMeshVT[64]{};
void *gMeshBaseVT[16]{};
void *gProcTexVT[20]{};
void *gTexMgrVT[32]{};
void *gPixFmtMgrVT[16]{};
void *gImgManipVT[16]{};
void *gSurfaceVT[32]{};

FakeObj gCom{gComVT, 1, 1};
FakeObj gTSTerrain{gTSTerrainVT, 2, 1};
FakeObj gMatDef{gMatDefVT, 3, 1};
FakeObj gMatMgr{gMatMgrVT, 4, 1};
FakeObj gTexMgr{gTexMgrVT, 5, 1};
FakeObj gPixFmtMgr{gPixFmtMgrVT, 6, 1};
FakeObj gImgManip{gImgManipVT, 7, 1};
FakeObj gSurface{gSurfaceVT, 8, 1};
FakeObj gGeomNode{gGeomNodeVT, 10, 1};
FakeObj gShape{gShapeVT, 11, 1};
FakeObj gShapeRef{gShapeRefVT, 12, 1};
FakeObj gProcTex{gProcTexVT, 13, 1};
FakeObj gLevelGeomNodes[4]{{gGeomNodeVT, 20, 1}, {gGeomNodeVT, 21, 1}, {gGeomNodeVT, 22, 1}, {gGeomNodeVT, 23, 1}};
FakeObj gLevelShapeRefs[4]{{gShapeRefVT, 30, 1}, {gShapeRefVT, 31, 1}, {gShapeRefVT, 32, 1}, {gShapeRefVT, 33, 1}};
FakeObj gLevelShapes[4]{{gShapeVT, 40, 1}, {gShapeVT, 41, 1}, {gShapeVT, 42, 1}, {gShapeVT, 43, 1}};
FakeMeshBuilder gMeshBuilder{gMeshVT, kFakeMeshVbTable, 50, 1, gMeshBaseVT, 51};

nGZSceneGraph::cIShape *gLevelShapePtrs[4]{
    reinterpret_cast<nGZSceneGraph::cIShape *>(&gLevelShapes[0]),
    reinterpret_cast<nGZSceneGraph::cIShape *>(&gLevelShapes[1]),
    reinterpret_cast<nGZSceneGraph::cIShape *>(&gLevelShapes[2]),
    reinterpret_cast<nGZSceneGraph::cIShape *>(&gLevelShapes[3]),
};

// Configurable test state
bool gReturnNullMatMgr = false;
bool gNullMatMgrOnce = false;
bool gFailGeomCreate = false;
bool gFailMeshCreate = false;
bool gFailShapeCreate = false;
bool gReturnNullWeights = false;
bool gReturnNullPixFmt = false;
uint32_t gNextMatHandle = 100;
uint32_t gNextTexId = 200;
uint8_t gMaxTypeId = 5;
std::vector<uint8_t> gAllTypeIds;
std::map<uint8_t, std::string> gTypeNames;
std::map<uint8_t, uint8_t> gTypeFlags;
std::vector<uint8_t> gRectTypes;
std::map<uint32_t, bool> gHiddenTris;
std::map<uint32_t, bool> gWaterVerts;
std::vector<uint8_t> gWeightMapBuf;
std::vector<uint8_t> gSurfacePixels;
uint32_t gSurfacePitch = 16;
uint32_t gSurfaceRowBytes = 12;
uint32_t gSurfaceRows = 4;
std::map<uint32_t, cIGZUnknown *> gTexHandleTable;

// ---- Fake COM & service stubs ----
bool __fastcall StubComGetClassObject(void *, void *, uint32_t clsid, uint32_t iid, void **out)
{
    if (gLog) gLog->Add("COM::Get(0x%x,0x%x)", clsid, iid);
    if (clsid == 0x49596978) {
        *out = &gMatDef;
        return true;
    }
    if (clsid == 0x7ba3838c) {
        if (gFailGeomCreate) {
            *out = nullptr;
            return false;
        }
        *out = &gGeomNode;
        return true;
    }
    if (clsid == 0x9bffc10d) {
        if (gFailMeshCreate) {
            *out = nullptr;
            return false;
        }
        *out = &gMeshBuilder;
        return true;
    }
    if (clsid == 0xfc6eb1f7) {
        if (gFailShapeCreate) {
            *out = nullptr;
            return false;
        }
        *out = &gShape;
        return true;
    }
    if (clsid == 0x6b81dfe9) {
        *out = &gProcTex;
        return true;
    }
    *out = nullptr;
    return false;
}

cIGZCOM *__cdecl StubGZCOM() { return reinterpret_cast<cIGZCOM *>(&gCom); }
void *__cdecl StubGetMatMgr()
{
    if (gNullMatMgrOnce) {
        gNullMatMgrOnce = false;
        return nullptr;
    }
    return gReturnNullMatMgr ? nullptr : &gMatMgr;
}
nGZSceneGraph::cITextureManager *__cdecl StubTexMgr()
{
    return reinterpret_cast<nGZSceneGraph::cITextureManager *>(&gTexMgr);
}
void *__cdecl StubPixFmtMgr() { return &gPixFmtMgr; }
void *__cdecl StubImgManip() { return &gImgManip; }

void __cdecl StubBindNamedBuilderItems(const char *mat, nGZSceneGraph::cIGeometryNode *gn, nGZSceneGraph::cIShape *sh)
{
    if (gLog) {
        gLog->Add("BindNamed(%s,gn=%u,sh=%u)", mat ? mat : "", reinterpret_cast<FakeObj *>(gn)->id,
                  reinterpret_cast<FakeObj *>(sh)->id);
    }
}

void __fastcall StubTexHandleDestroy(nGZSceneGraph::cTextureHandle *self, void *)
{
    if (gLog && self->mId != 0) gLog->Add("TexHandle::Destroy(%u)", self->mId);
    self->mId = 0;
}

cIGZUnknown *__fastcall StubTexHandleGet(nGZSceneGraph::cTextureHandle *self, void *)
{
    auto it = gTexHandleTable.find(self->mId);
    return it != gTexHandleTable.end() ? it->second : nullptr;
}

void __fastcall StubTexHandleInitFromId(nGZSceneGraph::cTextureHandle *self, void *, uint32_t id)
{
    self->mId = id;
    if (gLog) gLog->Add("TexHandle::Init(%u)", id);
}

nGZSceneGraph::cTextureHandle *__fastcall StubTexHandleAssign(nGZSceneGraph::cTextureHandle *self, void *,
                                                              const nGZSceneGraph::cTextureHandle *src)
{
    if (gLog) gLog->Add("TexHandle::Assign(%u->%u)", self->mId, src->mId);
    self->mId = src->mId;
    return self;
}

void __fastcall StubMatHandleAddRef(void *, void *, int32_t idx)
{
    if (gLog) gLog->Add("MatMgr::AddRef(%d)", idx);
}
void __fastcall StubMatHandleRelease(void *, void *, int32_t idx)
{
    if (gLog) gLog->Add("MatMgr::Release(%d)", idx);
}
uint32_t __fastcall StubMatMgrAddMaterial(void *, void *, cIGZUnknown *, uint32_t flags)
{
    const uint32_t h = gNextMatHandle++;
    if (gLog) gLog->Add("MatMgr::AddMat(flags=%u)->%u", flags, h);
    return h;
}

void __fastcall StubMatDefSetName(void *, void *, const char *name)
{
    if (gLog) gLog->Add("MatDef::Name(%s)", name ? name : "");
}
void __fastcall StubMatDefSetType(void *, void *, const char *type)
{
    if (gLog) gLog->Add("MatDef::Type(%s)", type ? type : "");
}
void __fastcall StubMatDefSetProp(void *, void *, const char *k, const char *v)
{
    if (gLog) gLog->Add("MatDef::Prop(%s=%s)", k ? k : "", v ? v : "");
}

// ---- cITSNHoodTerrain fake slots ----
void __fastcall StubTSGetVertexNormal(void *, void *, uint32_t x, uint32_t y, cTSNHoodTerrainVec3 *out)
{
    out->x = 0.25f * static_cast<float>(x) - 0.5f;
    out->y = 0.125f * static_cast<float>(y) + 0.1f;
    out->z = 1.0f;
}
bool __fastcall StubTSGetVertexFlag(void *, void *, const uint32_t *v)
{
    const uint32_t key = (v[1] << 16) | (v[0] << 2) | (v[2] & 3u);
    auto it = gHiddenTris.find(key);
    return it != gHiddenTris.end() && it->second;
}
void __fastcall StubTSGetRectTerrainTypes(void *, void *, const uint32_t *rect, TerrainTypeIdVector *out)
{
    if (gLog) gLog->Add("TS::GetRectTypes(%u,%u,%u,%u)", rect[0], rect[1], rect[2], rect[3]);
    out->clear();
    for (uint8_t t : gRectTypes) out->push_back(t);
}
uint8_t *__fastcall StubTSGetTypeWeightMap(void *, void *, uint8_t typeId)
{
    if (gLog) gLog->Add("TS::GetWeightMap(%u)", typeId);
    if (gReturnNullWeights) return nullptr;
    return gWeightMapBuf.data();
}
void __fastcall StubTSGetTerrainTypeIds(void *, void *, TerrainTypeIdVector *out)
{
    out->clear();
    for (uint8_t t : gAllTypeIds) out->push_back(t);
}
bool __fastcall StubTSGetTypeName(void *, void *, uint8_t typeId, cIGZString *out)
{
    auto it = gTypeNames.find(typeId);
    const std::string &s = it != gTypeNames.end() ? it->second : std::string("Unknown");
    out->FromChar(s.c_str(), static_cast<uint32_t>(s.size()));
    return true;
}
uint8_t __fastcall StubTSGetTypeFlag(void *, void *, uint8_t typeId)
{
    auto it = gTypeFlags.find(typeId);
    return it != gTypeFlags.end() ? it->second : 1;
}
uint8_t __fastcall StubTSGetMaxTypeId(void *, void *) { return gMaxTypeId; }
bool __fastcall StubTSIsVertexUnderWater(void *, void *, uint32_t x, uint32_t y)
{
    const uint32_t key = (y << 16) | x;
    auto it = gWaterVerts.find(key);
    const bool res = (it != gWaterVerts.end() && it->second);
    if (gLog) gLog->Add("TS::IsUnderWater(%u,%u)=%u", x, y, res ? 1u : 0u);
    return res;
}

// ---- Geometry/Shape/ShapeRef/MeshBuilder fakes ----
void __fastcall StubGeomAddPart(void *p, void *, void *part)
{
    if (gLog) gLog->Add("Geom(%u)::AddPart(base=%u)", static_cast<FakeObj *>(p)->id, static_cast<FakeObj *>(part)->id);
}
void __fastcall StubGeomRebuild(void *p, void *)
{
    if (gLog) gLog->Add("Geom(%u)::Rebuild()", static_cast<FakeObj *>(p)->id);
}
uint32_t __fastcall StubShapeBindMaterial(void *p, void *, const char *mat, const char *sub)
{
    if (gLog) gLog->Add("Shape(%u)::BindMat(%s,%s)", static_cast<FakeObj *>(p)->id, mat ? mat : "", sub ? sub : "");
    return 1;
}
void __fastcall StubShapeAddPart(void *p, void *, void *part, uint32_t lod)
{
    if (gLog) gLog->Add("Shape(%u)::AddPart(%u,%u)", static_cast<FakeObj *>(p)->id, static_cast<FakeObj *>(part)->id, lod);
}
void __fastcall StubShapeRefAddShape(void *p, void *, void *sh)
{
    if (gLog) gLog->Add("ShapeRef(%u)::AddShape(%u)", static_cast<FakeObj *>(p)->id, static_cast<FakeObj *>(sh)->id);
}
void __fastcall StubShapeRefSetLayerTag(void *p, void *, uint32_t tag)
{
    if (gLog) gLog->Add("ShapeRef(%u)::SetLayerTag(%u)", static_cast<FakeObj *>(p)->id, tag);
}
nGZSceneGraph::cShapeRange *__fastcall StubShapeRefGetShapes(void *p, void *, nGZSceneGraph::cShapeRange *out)
{
    const uint32_t id = static_cast<FakeObj *>(p)->id;
    const uint32_t idx = (id >= 30 && id < 34) ? (id - 30) : 0;
    out->mFirst = &gLevelShapePtrs[idx];
    out->mCurrent = out->mFirst;
    out->mEnd = out->mFirst + 1;
    return out;
}

// ---- MeshBuilder logging fakes ----
void __fastcall StubMeshReset(void *, void *, bool keep)
{
    if (gLog) gLog->Add("Mesh::Reset(%u)", keep ? 1u : 0u);
}
void __fastcall StubMeshFinish(void *, void *)
{
    if (gLog) gLog->Add("Mesh::Finish()");
}
void __fastcall StubMeshAddPos(void *, void *, const float *p)
{
    if (gLog) gLog->Add("Mesh::Pos(%.9g,%.9g,%.9g)", p[0], p[1], p[2]);
}
void __fastcall StubMeshAddNorm(void *, void *, const float *n)
{
    if (gLog) gLog->Add("Mesh::Norm(%.9g,%.9g,%.9g)", n[0], n[1], n[2]);
}
void __fastcall StubMeshAddUV(void *, void *, const float *uv, uint32_t set)
{
    if (gLog) gLog->Add("Mesh::UV(%.9g,%.9g,set=%u)", uv[0], uv[1], set);
}
void __fastcall StubMeshSetGroup(void *, void *, const char *name)
{
    if (gLog) gLog->Add("Mesh::Group(%s)", name ? name : "");
}
void __fastcall StubMeshMarkUnknown(void *, void *)
{
    if (gLog) gLog->Add("Mesh::TriBegin()");
}
void __fastcall StubMeshCommitGroup(void *, void *)
{
    if (gLog) gLog->Add("Mesh::TriEnd()");
}
void __fastcall StubMeshAddPosIdx(void *, void *, uint32_t v)
{
    if (gLog) gLog->Add("Mesh::PIdx(%u)", v);
}
void __fastcall StubMeshAddNormIdx(void *, void *, uint32_t v)
{
    if (gLog) gLog->Add("Mesh::NIdx(%u)", v);
}
void __fastcall StubMeshAddUVIdx(void *, void *, uint32_t v, uint32_t set)
{
    if (gLog) gLog->Add("Mesh::TIdx(%u,%u)", v, set);
}
uint32_t __fastcall StubMeshBaseRelease(void *p, void *)
{
    if (gLog) gLog->Add("MeshBase::Release(%u)", static_cast<FakeObj *>(p)->id);
    return 1;
}

// ---- Procedural texture / TextureManager / Graphics fakes ----
bool __fastcall StubProcTexQI(void *p, void *, uint32_t iid, void **out)
{
    if (gLog) gLog->Add("ProcTex::QI(0x%x)", iid);
    if (iid == nGZSceneGraph::cIProceduralTexture::kIid) {
        *out = p;
        return true;
    }
    *out = nullptr;
    return false;
}
void __fastcall StubProcTexCreateClosest(void *, void *, nRZSceneGraph::cITextureUpdateStrategy *strat, uint32_t w,
                                         uint32_t h, uint32_t levels, int32_t minBits, int32_t minAlpha, float q)
{
    if (gLog) {
        gLog->Add("ProcTex::CreateClosest(strat=%u,%ux%u,lv=%u,b=%d,a=%d,q=%.9g)", strat ? 1u : 0u, w, h, levels,
                  minBits, minAlpha, q);
    }
}
void __fastcall StubProcTexRedraw(void *, void *)
{
    if (gLog) gLog->Add("ProcTex::Redraw()");
}
void __fastcall StubTexMgrAddRefId(void *, void *, uint32_t id)
{
    if (gLog) gLog->Add("TexMgr::AddRefId(%u)", id);
}
void __fastcall StubTexMgrReleaseId(void *, void *, uint32_t id)
{
    if (gLog) gLog->Add("TexMgr::ReleaseId(%u)", id);
}
uint32_t __fastcall StubTexMgrAdd(void *, void *, cIGZUnknown *, const char *name, uint32_t flags)
{
    const uint32_t id = gNextTexId++;
    if (gLog) gLog->Add("TexMgr::Add(%s,flags=%u)->%u", name ? name : "", flags, id);
    return id;
}
cIGZUnknown *__fastcall StubTexMgrGetTexture(void *, void *, uint32_t id)
{
    auto it = gTexHandleTable.find(id);
    return it != gTexHandleTable.end() ? it->second : nullptr;
}

static uint32_t gFakeAlpha8Fmt = 0xA8A8;
void *__fastcall StubPixFmtGetARGB(void *, void *, uint32_t bits, uint32_t a, uint32_t r, uint32_t g, uint32_t b)
{
    if (gLog) gLog->Add("PixFmt::GetARGB(%u,%u,%u,%u,%u)", bits, a, r, g, b);
    return gReturnNullPixFmt ? nullptr : &gFakeAlpha8Fmt;
}

void __fastcall StubSurfaceLock(void *p, void *, nGZGraphic4::cSurfaceLock *lock, bool readOnly)
{
    if (gLog) gLog->Add("Surface::Lock(ro=%u)", readOnly ? 1u : 0u);
    lock->surface = reinterpret_cast<nGZGraphic4::cILockableSurface *>(p);
    lock->bits = gSurfacePixels.data();
    lock->pitch = static_cast<int32_t>(gSurfacePitch);
    lock->rowBytes = gSurfaceRowBytes;
    lock->rows = gSurfaceRows;
}
void __fastcall StubSurfaceUnlock(void *, void *, nGZGraphic4::cSurfaceLock *)
{
    if (gLog) gLog->Add("Surface::Unlock()");
}

void __fastcall StubImgManipLoadRect(void *, void *, const void *src, void *fmt, int32_t w, int32_t h, uint32_t pitch,
                                     void *surf, const RECT *dst, const uint32_t *colorKey)
{
    const ptrdiff_t srcOff = static_cast<const uint8_t *>(src) - gWeightMapBuf.data();
    if (gLog) {
        gLog->Add("ImgManip::LoadRect(off=%td,fmt=%u,%dx%d,pitch=%u,surf=%u,rect=%ld,%ld,%ld,%ld,ck=%u)", srcOff,
                  fmt == &gFakeAlpha8Fmt ? 1u : 0u, w, h, pitch, static_cast<FakeObj *>(surf)->id, dst->left, dst->top,
                  dst->right, dst->bottom, colorKey ? *colorKey : 999u);
    }
}

void InitFakeVTables()
{
    auto fill = [](void **vt, size_t n) {
        for (size_t i = 0; i < n; ++i) vt[i] = nullptr;
        vt[0] = reinterpret_cast<void *>(&FakeQIFail);
        vt[1] = reinterpret_cast<void *>(&FakeAddRef);
        vt[2] = reinterpret_cast<void *>(&FakeRelease);
    };
    fill(gComVT, std::size(gComVT));
    gComVT[3] = reinterpret_cast<void *>(&StubComGetClassObject);

    fill(gTSTerrainVT, std::size(gTSTerrainVT));
    gTSTerrainVT[14] = reinterpret_cast<void *>(&StubTSGetVertexNormal);
    gTSTerrainVT[24] = reinterpret_cast<void *>(&StubTSGetVertexFlag);
    gTSTerrainVT[26] = reinterpret_cast<void *>(&StubTSGetRectTerrainTypes);
    gTSTerrainVT[29] = reinterpret_cast<void *>(&StubTSGetTypeWeightMap);
    gTSTerrainVT[30] = reinterpret_cast<void *>(&StubTSGetTerrainTypeIds);
    gTSTerrainVT[31] = reinterpret_cast<void *>(&StubTSGetTypeName);
    gTSTerrainVT[33] = reinterpret_cast<void *>(&StubTSGetTypeFlag);
    gTSTerrainVT[34] = reinterpret_cast<void *>(&StubTSGetMaxTypeId);
    gTSTerrainVT[37] = reinterpret_cast<void *>(&StubTSIsVertexUnderWater);

    fill(gMatDefVT, std::size(gMatDefVT));
    gMatDefVT[10] = reinterpret_cast<void *>(&StubMatDefSetName);
    gMatDefVT[12] = reinterpret_cast<void *>(&StubMatDefSetType);
    gMatDefVT[13] = reinterpret_cast<void *>(&StubMatDefSetProp);

    fill(gMatMgrVT, std::size(gMatMgrVT));
    gMatMgrVT[20] = reinterpret_cast<void *>(&StubMatHandleAddRef);
    gMatMgrVT[21] = reinterpret_cast<void *>(&StubMatHandleRelease);
    gMatMgrVT[23] = reinterpret_cast<void *>(&StubMatMgrAddMaterial);

    fill(gShapeVT, std::size(gShapeVT));
    gShapeVT[34] = reinterpret_cast<void *>(&StubShapeBindMaterial);
    gShapeVT[41] = reinterpret_cast<void *>(&StubShapeAddPart);

    fill(gShapeRefVT, std::size(gShapeRefVT));
    gShapeRefVT[81] = reinterpret_cast<void *>(&StubShapeRefSetLayerTag);
    gShapeRefVT[93] = reinterpret_cast<void *>(&StubShapeRefGetShapes);
    gShapeRefVT[94] = reinterpret_cast<void *>(&StubShapeRefAddShape);

    fill(gGeomNodeVT, std::size(gGeomNodeVT));
    gGeomNodeVT[32] = reinterpret_cast<void *>(&StubGeomAddPart);
    gGeomNodeVT[34] = reinterpret_cast<void *>(&StubGeomRebuild);

    fill(gMeshVT, std::size(gMeshVT));
    gMeshVT[0] = reinterpret_cast<void *>(&StubMeshReset);
    gMeshVT[1] = reinterpret_cast<void *>(&StubMeshFinish);
    gMeshVT[9] = reinterpret_cast<void *>(&StubMeshAddPos);
    gMeshVT[10] = reinterpret_cast<void *>(&StubMeshAddNorm);
    gMeshVT[11] = reinterpret_cast<void *>(&StubMeshAddUV);
    gMeshVT[27] = reinterpret_cast<void *>(&StubMeshSetGroup);
    gMeshVT[28] = reinterpret_cast<void *>(&StubMeshMarkUnknown);
    gMeshVT[29] = reinterpret_cast<void *>(&StubMeshCommitGroup);
    gMeshVT[35] = reinterpret_cast<void *>(&StubMeshAddPosIdx);
    gMeshVT[36] = reinterpret_cast<void *>(&StubMeshAddNormIdx);
    gMeshVT[37] = reinterpret_cast<void *>(&StubMeshAddUVIdx);

    fill(gMeshBaseVT, std::size(gMeshBaseVT));
    gMeshBaseVT[2] = reinterpret_cast<void *>(&StubMeshBaseRelease);

    fill(gProcTexVT, std::size(gProcTexVT));
    gProcTexVT[0] = reinterpret_cast<void *>(&StubProcTexQI);
    gProcTexVT[10] = reinterpret_cast<void *>(&StubProcTexCreateClosest);
    gProcTexVT[12] = reinterpret_cast<void *>(&StubProcTexRedraw);

    fill(gTexMgrVT, std::size(gTexMgrVT));
    gTexMgrVT[18] = reinterpret_cast<void *>(&StubTexMgrAddRefId);
    gTexMgrVT[19] = reinterpret_cast<void *>(&StubTexMgrReleaseId);
    gTexMgrVT[20] = reinterpret_cast<void *>(&StubTexMgrAdd);
    gTexMgrVT[23] = reinterpret_cast<void *>(&StubTexMgrGetTexture);

    fill(gPixFmtMgrVT, std::size(gPixFmtMgrVT));
    gPixFmtMgrVT[6] = reinterpret_cast<void *>(&StubPixFmtGetARGB);

    fill(gImgManipVT, std::size(gImgManipVT));
    gImgManipVT[5] = reinterpret_cast<void *>(&StubImgManipLoadRect);

    fill(gSurfaceVT, std::size(gSurfaceVT));
    gSurfaceVT[26] = reinterpret_cast<void *>(&StubSurfaceLock);
    gSurfaceVT[27] = reinterpret_cast<void *>(&StubSurfaceUnlock);
}

struct BuildPatches {
    shape::CodePatch pComO{0x1ae18du, shape::CodeOf(&StubGZCOM)};
    shape::CodePatch pComM{shape::CodeOf(&GZCOM), shape::CodeOf(&StubGZCOM)};
    shape::CodePatch pMatMgrO{0xae8900u, shape::CodeOf(&StubGetMatMgr)};
    shape::CodePatch pMatMgrM{shape::CodeOf(&GetCachedQueriedObject), shape::CodeOf(&StubGetMatMgr)};
    shape::CodePatch pTexMgrO{0xae8750u, shape::CodeOf(&StubTexMgr)};
    shape::CodePatch pTexMgrM{shape::CodeOf(&nGZSceneGraph::TextureManager), shape::CodeOf(&StubTexMgr)};
    shape::CodePatch pBndO{0xaed340u, shape::CodeOf(&StubBindNamedBuilderItems)};
    shape::CodePatch pBndM{shape::CodeOf(&nGZSceneGraph::BindNamedBuilderItems), shape::CodeOf(&StubBindNamedBuilderItems)};
    shape::CodePatch pPixO{0x18acd0u, shape::CodeOf(&StubPixFmtMgr)};
    shape::CodePatch pPixM{shape::CodeOf(&nGZGraphic4::GetPixelFormatsManagerCached), shape::CodeOf(&StubPixFmtMgr)};
    shape::CodePatch pImgO{0x18d120u, shape::CodeOf(&StubImgManip)};
    shape::CodePatch pImgM{shape::CodeOf(&nGZGraphic4::GetImageManipCached), shape::CodeOf(&StubImgManip)};

    // Save/init the 5 static cRZString globals whose CRT static initializers (StaticInitRZStrings.cpp slots 141..145)
    // do not run in difftest's uninitialized image (0xffa7c8 is "Alpha_N_").
    static constexpr uint32_t kStaticStrRvas[5] = {0xffa7a8, 0xffa7c8, 0x10d8e2c, 0x10d8e4c, 0x10d8e6c};
    static constexpr const char *kStaticStrVals[5] = {
        "NPaint",
        "Alpha_N_",
        "neighborhood-canvas-outOfWater",
        "neighborhood-canvas-underWater",
        "neighborhood-canvas-straddle",
    };
    uint8_t savedStaticStrs[5][sizeof(cRZString)]{};

    BuildPatches()
    {
        InitFakeVTables();
        for (size_t i = 0; i < 5; ++i) {
            auto *dst = GameAddress<cRZString>(kStaticStrRvas[i]);
            std::memcpy(savedStaticStrs[i], dst, sizeof(cRZString));
            ::new (dst) cRZString(kStaticStrVals[i]);
        }
    }
    ~BuildPatches()
    {
        for (size_t i = 0; i < 5; ++i) {
            auto *dst = GameAddress<cRZString>(kStaticStrRvas[i]);
            dst->~cRZString();
            std::memcpy(dst, savedStaticStrs[i], sizeof(cRZString));
        }
    }
};

Terrain *CreateOrigTerrain(difftest::Context &ctx)
{
    ITerrain *iface = ctx.Original<ITerrain *(__cdecl *)()>(0x2a00c0)();
    auto *t = static_cast<Terrain *>(iface);
    static_cast<cIGZUnknown *>(static_cast<rz::cRZUnknown *>(t))->AddRef();
    return t;
}

Terrain *CreateOursTerrain()
{
    auto *t = static_cast<Terrain *>(Terrain::Create());
    static_cast<cIGZUnknown *>(static_cast<rz::cRZUnknown *>(t))->AddRef();
    return t;
}

void DestroyTerrain(Terrain *t)
{
    auto *unk = static_cast<cIGZUnknown *>(static_cast<rz::cRZUnknown *>(t));
    unk->Release();
}

uint32_t FixedRandomSeed(int, uint32_t) { return 0x12345678u; }

cRZRandom *__fastcall StubOrigRandomCtor(cRZRandom *self, void *, uint32_t seed)
{
    return self->ConstructAt(seed, 0x2a1358);
}

// ============================================================================
// Test 1: InitVariantGrid (0x2a1300), SetupGrid (0x2a13c0), RebuildNormals (0x2a35b0)
// ============================================================================
DIFF_TEST(NHoodTerrainBuild_SetupGridAndNormals, 0x2a13c0)
{
    BuildPatches patches;
    svcfx::AllocatorScope allocScope;
    gRZRandomClockSeedOverride = &FixedRandomSeed;
    shape::CodePatch pRndO{0x1b8bc8u, shape::CodeOf(&StubOrigRandomCtor)};

    auto runSide = [&](bool ours, CallLog &log) {
        gLog = &log;
        *GameAddress<uint32_t>(0xffa400) = 4;
        Terrain *t = ours ? CreateOursTerrain() : CreateOrigTerrain(ctx);
        t->mCellSize = 10.0f;
        t->mTriVertexOffsets[0][0] = 99;
        t->mTerrain.Assign(reinterpret_cast<cITSNHoodTerrain *>(&gTSTerrain));

        auto callSetup = [&](uint32_t w, uint32_t h) {
            if (ours) {
                t->SetupGrid(w, h);
            } else {
                ctx.Original<void(__thiscall *)(Terrain *, uint32_t, uint32_t)>(0x2a13c0)(t, w, h);
            }
            log.Add("setup(%u,%u):vw=%u,vh=%u,tw=%u,th=%u,stride=%u,cw=%u,ch=%u,lsc=%u,pw=%u,ph=%u,vgw=%u,vgh=%u,"
                    "pos=%zu,nrm=%zu,uv=%zu,ts=%zu,tf=%zu,vg=%zu",
                    w, h, t->mVertexWidth, t->mVertexHeight, t->mTileWidth, t->mTileHeight, t->mRowTriangleStride,
                    t->mChunkWidth, t->mChunkHeight, t->mLevelSubsetCount, t->mPaintTextureWidth,
                    t->mPaintTextureHeight, t->mVariantGridWidth, t->mVariantGridHeight, t->mPositions.size(),
                    t->mNormals.size(), t->mTexCoords.size(), t->mTriangleSubsets.size(), t->mTriangleFlags.size(),
                    t->mVariantGrid.size());
            log.Add("triOff=%u,%u,%u;%u,%u,%u", t->mTriVertexOffsets[0][0], t->mTriVertexOffsets[0][1],
                    t->mTriVertexOffsets[0][2], t->mTriVertexOffsets[1][0], t->mTriVertexOffsets[1][1],
                    t->mTriVertexOffsets[1][2]);
            for (size_t i = 0; i < t->mPositions.size(); ++i) {
                log.Add("v[%zu]=(%.9g,%.9g,%.9g) n=(%.9g,%.9g,%.9g) uv=(%.9g,%.9g)", i, t->mPositions[i].v[0],
                        t->mPositions[i].v[1], t->mPositions[i].v[2], t->mNormals[i].v[0], t->mNormals[i].v[1],
                        t->mNormals[i].v[2], t->mTexCoords[i].v[0], t->mTexCoords[i].v[1]);
            }
            for (size_t i = 0; i < t->mVariantGrid.size(); ++i) {
                log.Add("vg[%zu]=%u", i, t->mVariantGrid[i]);
            }
        };

        // 1) Initial 5x4 grid (tiles 4x3 -> pow2 8x4, variantGrid 1x1)
        callSetup(5, 4);
        // 2) Same variant count again (mVariantGrid.size() == total skip branch)
        t->mVariantGrid[0] = 77;
        callSetup(5, 4);
        // 3) Larger 10x7 grid (tiles 9x6 -> pow2 16x8, chunks 2x1, variantGrid 3x2)
        callSetup(10, 7);
        // 4) Smaller 4x3 grid (shrink branch on vectors and mVariantGrid)
        callSetup(4, 3);

        // RebuildNormals (0x2a35b0): partial rect, single vertex, empty rect
        const Rect rects[3] = {{1, 0, 2, 2}, {0, 1, 0, 1}, {2, 1, 1, 1}};
        for (const Rect &r : rects) {
            if (ours) {
                t->RebuildNormals(&r);
            } else {
                ctx.Original<void(__thiscall *)(Terrain *, const Rect *)>(0x2a35b0)(t, &r);
            }
            for (size_t i = 0; i < t->mNormals.size(); ++i) {
                log.Add("rn[%zu]=(%.9g,%.9g,%.9g)", i, t->mNormals[i].v[0], t->mNormals[i].v[1], t->mNormals[i].v[2]);
            }
        }

        DestroyTerrain(t);
        gLog = nullptr;
    };

    CallLog origLog, oursLog;
    runSide(false, origLog);
    runSide(true, oursLog);
    gRZRandomClockSeedOverride = nullptr;
    CompareLogs(ctx, "SetupGridAndNormals", origLog, oursLog);
    ++ctx.cases;
}

// ============================================================================
// Test 2: ExpandRect (0x2a0060), ClassifyTriangleWater (0x2a05a0), CreateSubset (0x29bc10),
//         FindOrCreateSubset (0x2a3120), cSubset (0x29acf0/0x29b7f0/0x29bbe0), AddTriangleToSubset (0x29c770),
//         AssignTriangleBaseSubset (0x29c2f0), AssignTrianglePaintSubsets (0x29c360),
//         AssignAllSubsets (0x2a17f0), RebuildLevel (0x2a3340)
// ============================================================================
DIFF_TEST(NHoodTerrainBuild_SubsetsAndLevels, 0x2a17f0)
{
    BuildPatches patches;
    svcfx::AllocatorScope allocScope;
    gRZRandomClockSeedOverride = &FixedRandomSeed;
    shape::CodePatch pRndO{0x1b8bc8u, shape::CodeOf(&StubOrigRandomCtor)};

    auto runSide = [&](bool ours, CallLog &log) {
        gLog = &log;
        *GameAddress<uint32_t>(0xffa400) = 4;
        gTypeFlags = {{1, 1}, {2, 3}, {3, 1}};
        gHiddenTris.clear();
        gHiddenTris[(1u << 16) | (1u << 2) | 1u] = true; // hide tile (1,1) tri 1

        Terrain *t = ours ? CreateOursTerrain() : CreateOrigTerrain(ctx);
        t->mCellSize = 10.0f;
        t->mWaterLevel = 5.0f;
        t->mTerrain.Assign(reinterpret_cast<cITSNHoodTerrain *>(&gTSTerrain));
        if (ours) {
            t->SetupGrid(10, 10);
        } else {
            ctx.Original<void(__thiscall *)(Terrain *, uint32_t, uint32_t)>(0x2a13c0)(t, 10, 10);
        }

        // Plant varied heights: row 0..2 below water (<= 5), row 3 at 5.0 (exact boundary!), row 4..9 above water (> 5),
        // plus one isolated peak at (1, 1) so vertex [1] differs from [0] and [2] in triangle (0, 0, tri 0).
        for (uint32_t y = 0; y < t->mVertexHeight; ++y) {
            for (uint32_t x = 0; x < t->mVertexWidth; ++x) {
                float z = (y < 3) ? 2.0f : (y == 3 ? 5.0f : 9.0f);
                t->mPositions[t->mVertexWidth * y + x].v[2] = z;
            }
        }
        t->mPositions[t->mVertexWidth * 1 + 1].v[2] = 9.0f;

        // ExpandRect (0x2a0060): interior and clamped
        {
            Rect r1{2, 2, 4, 4};
            Rect r2{0, 0, 9, 9};
            if (ours) {
                t->ExpandRect(&r1, 1);
                t->ExpandRect(&r2, 2);
            } else {
                ctx.Original<void(__thiscall *)(Terrain *, Rect *, int32_t)>(0x2a0060)(t, &r1, 1);
                ctx.Original<void(__thiscall *)(Terrain *, Rect *, int32_t)>(0x2a0060)(t, &r2, 2);
            }
            log.Add("exp1=%d,%d,%d,%d exp2=%d,%d,%d,%d", r1.minX, r1.minY, r1.maxX, r1.maxY, r2.minX, r2.minY, r2.maxX,
                    r2.maxY);
        }

        // ClassifyTriangleWater (0x2a05a0): straddle via vertex 1 only, all-under, boundary-under (z==water), straddle, all-above
        const TriCoord waterTris[5] = {{0, 0, 0}, {2, 0, 0}, {0, 2, 1}, {0, 3, 0}, {0, 5, 1}};
        for (const TriCoord &tc : waterTris) {
            bool u = false, a = false;
            if (ours) {
                t->ClassifyTriangleWater(&tc, &u, &a);
            } else {
                ctx.Original<void(__thiscall *)(Terrain *, const TriCoord *, bool *, bool *)>(0x2a05a0)(t, &tc, &u, &a);
            }
            log.Add("water(%u,%u,%u)=u:%u,a:%u", tc.x, tc.y, tc.triangle, u ? 1u : 0u, a ? 1u : 0u);
        }

        // Populate paint materials for types 1 (1 variant) and 2 (3 variants); type 3 intentionally missing!
        {
            auto addMat = [&](uint8_t typeId, uint8_t var, const char *matName) {
                const uint32_t key = (static_cast<uint32_t>(typeId) << 16) + var;
                auto &e = t->mPaintMaterials[key];
                e.mMaterialName.mString = matName;
                e.mAlphaTextureName.mString = std::string("Alpha_N_") + matName;
            };
            addMat(1, 0, "NPaintGrass");
            addMat(2, 0, "NPaintSand-00");
            addMat(2, 1, "NPaintSand-01");
            addMat(2, 2, "NPaintSand-02");
        }

        // AssignAllSubsets (0x2a17f0): exercises FindOrCreateSubset, CreateSubset, AssignTriangleBaseSubset,
        // AssignTrianglePaintSubsets, AddTriangleToSubset, cSubset ctor
        gRectTypes = {1, 2, 3}; // 3 is missing from mPaintMaterials -> skipped
        if (ours) {
            t->AssignAllSubsets();
        } else {
            ctx.Original<void(__thiscall *)(Terrain *)>(0x2a17f0)(t);
        }
        for (size_t i = 0; i < t->mSubsets.size(); ++i) {
            log.Add("afterAll[%zu]=%s", i, t->mSubsets[i]->mName.Text());
        }

        // Now change rect types and re-run AssignTrianglePaintSubsets on tile (0,0) tri 0 to exercise removal & re-add!
        gRectTypes = {2};
        const TriCoord reTri{0, 0, 0};
        if (ours) {
            t->AssignTrianglePaintSubsets(&reTri);
        } else {
            ctx.Original<void(__thiscall *)(Terrain *, const TriCoord *)>(0x29c360)(t, &reTri);
        }

        // Also test out-of-order AddTriangleToSubset (front, middle, back) on a fresh subset
        {
            cRZString sName("manual_sub"), mName("manual_mat");
            uint16_t sIdx = 0;
            uint16_t sIdxDup = 0;
            if (ours) {
                sIdx = t->FindOrCreateSubset(&sName, &mName);
                sIdxDup = t->FindOrCreateSubset(&sName, &mName);
            } else {
                sIdx = ctx.Original<uint16_t(__thiscall *)(Terrain *, cRZString *, cRZString *)>(0x2a3120)(t, &sName, &mName);
                sIdxDup = ctx.Original<uint16_t(__thiscall *)(Terrain *, cRZString *, cRZString *)>(0x2a3120)(t, &sName, &mName);
            }
            log.Add("manualSub=%u,dup=%u", sIdx, sIdxDup);
            const TriCoord order[3] = {{2, 2, 1}, {0, 0, 0}, {1, 1, 0}};
            for (const TriCoord &tc : order) {
                if (ours) {
                    t->AddTriangleToSubset(t->mSubsets[sIdx], &tc);
                } else {
                    ctx.Original<void(__thiscall *)(Terrain *, Subset *, const TriCoord *)>(0x29c770)(t, t->mSubsets[sIdx], &tc);
                }
            }
        }

        // Dump subset state
        log.Add("subsets=%zu,subsetMap=%zu", t->mSubsets.size(), t->mSubsetMap.size());
        for (size_t i = 0; i < t->mSubsets.size(); ++i) {
            const Subset *s = t->mSubsets[i];
            log.Add("sub[%zu]:name=%s,mat=%s,tris=%zu,idx=%zu", i, s->mName.Text(), s->mMaterialName.Text(),
                    s->mTriangles.size(), s->mIndices.size());
            if (!s->mTriangles.empty()) {
                log.Add("  firstTri=%u,lastTri=%u,firstIdx=%u,%u,%u", s->mTriangles.front(), s->mTriangles.back(),
                        s->mIndices[0], s->mIndices[1], s->mIndices[2]);
            }
        }

        // RebuildLevel (0x2a3340): null geom node, levels 0, 1, 2, 3
        for (int i = 0; i < 4; ++i) {
            t->mLevelShapeRefNodes[i].Assign(reinterpret_cast<nGZSceneGraph::cIShapeRefNode *>(&gLevelShapeRefs[i]));
        }
        // Level 0 with null geom node first
        if (ours) {
            t->RebuildLevel(0);
        } else {
            ctx.Original<void(__thiscall *)(Terrain *, int32_t)>(0x2a3340)(t, 0);
        }
        for (int i = 0; i < 4; ++i) {
            t->mLevelGeometryNodes[i].Assign(reinterpret_cast<nGZSceneGraph::cIGeometryNode *>(&gLevelGeomNodes[i]));
        }
        for (int lvl = 0; lvl < 4; ++lvl) {
            // Sort BindMat calls for level 3 since unordered_map iteration order is implementation-defined
            const size_t start = log.entries.size();
            if (ours) {
                t->RebuildLevel(lvl);
            } else {
                ctx.Original<void(__thiscall *)(Terrain *, int32_t)>(0x2a3340)(t, lvl);
            }
            if (lvl == 3 && log.entries.size() > start + 1) {
                std::sort(log.entries.begin() + static_cast<ptrdiff_t>(start + 1), log.entries.end());
            }
        }

        // Destroying terrain releases every cSubset -> exercises cSubset::~cSubset (0x29b7f0) & DeletingDestructor (0x29bbe0)!
        DestroyTerrain(t);
        gLog = nullptr;
    };

    CallLog origLog, oursLog;
    runSide(false, origLog);
    runSide(true, oursLog);
    gRZRandomClockSeedOverride = nullptr;
    CompareLogs(ctx, "SubsetsAndLevels", origLog, oursLog);
    ++ctx.cases;
}

// ============================================================================
// Test 3: BuildPaintMaterials (0x2a08b0), GetPaintAlphaTextureName (0x2a0390),
//         CreatePaintTextureForType (0x29dc70), UpdatePaintTextureForType (0x2a3290),
//         UpdatePaintTextures (0x2a31a0), cNHoodTerrainPaintAlphaTextureUpdateStrategy
//         (0x29ac70, 0x2a2ba0, 0x2a3620, 0x29bb60, 0x2a2ea0)
// ============================================================================
DIFF_TEST(NHoodTerrainBuild_PaintMaterialsAndTextures, 0x2a08b0)
{
    BuildPatches patches;
    svcfx::AllocatorScope allocScope;

    auto runSide = [&](bool ours, CallLog &log) {
        gLog = &log;
        gReturnNullMatMgr = false;
        gReturnNullWeights = false;
        gReturnNullPixFmt = false;
        gNextMatHandle = 100;
        gNextTexId = 200;
        gMaxTypeId = 4;
        gAllTypeIds = {1, 2, 4};
        gTypeNames = {{1, "Grass"}, {2, "Sand"}, {4, "Rock"}};
        gTypeFlags = {{1, 1}, {2, 3}, {4, 0}}; // variantCount 1, 3, and 0!
        gTexHandleTable.clear();

        Terrain *t = ours ? CreateOursTerrain() : CreateOrigTerrain(ctx);
        t->mVertexWidth = 8;
        t->mVertexHeight = 6;
        t->mPaintTextureWidth = 16;
        t->mPaintTextureHeight = 8;
        t->mTerrain.Assign(reinterpret_cast<cITSNHoodTerrain *>(&gTSTerrain));

        // 1) BuildPaintMaterials (0x2a08b0) with valid matMgr
        if (ours) {
            t->BuildPaintMaterials();
        } else {
            ctx.Original<void(__thiscall *)(Terrain *)>(0x2a08b0)(t);
        }
        log.Add("mats=%zu,strats=%zu,texs=%zu", t->mPaintMaterials.size(), t->mPaintStrategies.size(),
                t->mPaintTextures.size());

        // 2) GetPaintAlphaTextureName (0x2a0390): found & missing
        {
            cRZString found, missing("keep");
            if (ours) {
                t->GetPaintAlphaTextureName(2, &found);
                t->GetPaintAlphaTextureName(99, &missing);
            } else {
                ctx.Original<void(__thiscall *)(Terrain *, uint8_t, cRZString *)>(0x2a0390)(t, 2, &found);
                ctx.Original<void(__thiscall *)(Terrain *, uint8_t, cRZString *)>(0x2a0390)(t, 99, &missing);
            }
            log.Add("alphaName:found=%s,missing=%s", found.ToChar(), missing.ToChar());
        }

        // 3) UpdatePaintTextures (0x2a31a0) -> CreatePaintTextureForType (0x29dc70) & UpdatePaintTextureForType (0x2a3290)
        // Map texId 200 (type 1) to gProcTex, leave 201 (type 2) unmapped (null Get() branch!)
        gTexHandleTable[200] = reinterpret_cast<cIGZUnknown *>(&gProcTex);
        const Rect r1{1, 1, 4, 3};
        const Rect r2{0, 2, 5, 4};
        if (ours) {
            t->UpdatePaintTextures(&r1);
            t->UpdatePaintTextures(&r2); // second call hits already-created strategy + GrowDirty expansion!
            t->CreatePaintTextureForType(1);  // pre-filled slot early return
            t->CreatePaintTextureForType(99); // out-of-bounds early return
        } else {
            ctx.Original<void(__thiscall *)(Terrain *, const Rect *)>(0x2a31a0)(t, &r1);
            ctx.Original<void(__thiscall *)(Terrain *, const Rect *)>(0x2a31a0)(t, &r2);
            ctx.Original<void(__thiscall *)(Terrain *, uint8_t)>(0x29dc70)(t, 1);
            ctx.Original<void(__thiscall *)(Terrain *, uint8_t)>(0x29dc70)(t, 99);
        }

        // 4) Exercise Strategy::Update (0x2a3620) & GrowDirty (0x2a2ba0) directly on t->mPaintStrategies[1]
        Strategy *strat = t->mPaintStrategies[1];
        log.Add("strat1:type=%u,dirty=%u,clear=%u,rect=%d,%d,%d,%d", strat->mTypeId, strat->mDirty ? 1u : 0u,
                strat->mClear ? 1u : 0u, strat->mDirtyRect.minX, strat->mDirtyRect.minY, strat->mDirtyRect.maxX,
                strat->mDirtyRect.maxY);

        gWeightMapBuf.assign(64, 0x5Au);
        gSurfacePixels.assign(gSurfacePitch * gSurfaceRows, 0xFFu);
        auto *surf = reinterpret_cast<nGZGraphic4::cILockableSurface *>(&gSurface);

        // (a) first = true -> clears surface + uploads whole terrain rect
        strat->Update(surf, 0, true);
        uint32_t nonZeroInCleared = 0;
        for (uint32_t row = 0; row < gSurfaceRows; ++row) {
            for (uint32_t col = 0; col < gSurfaceRowBytes; ++col) {
                if (gSurfacePixels[row * gSurfacePitch + col] != 0) ++nonZeroInCleared;
            }
        }
        log.Add("afterFirst:dirty=%u,clear=%u,nonZero=%u", strat->mDirty ? 1u : 0u, strat->mClear ? 1u : 0u,
                nonZeroInCleared);

        // (b) first = false, not dirty -> no-op
        strat->Update(surf, 0, false);

        // (c) dirty with null weights, then null pixFmt, then valid upload
        const Rect subRect{2, 1, 5, 3};
        if (ours) {
            strat->GrowDirty(&subRect);
        } else {
            ctx.Original<void(__thiscall *)(Strategy *, const Rect *)>(0x2a2ba0)(strat, &subRect);
        }
        gReturnNullWeights = true;
        strat->Update(surf, 0, false);
        gReturnNullWeights = false;
        gReturnNullPixFmt = true;
        strat->Update(surf, 0, false);
        gReturnNullPixFmt = false;
        strat->Update(surf, 0, false);
        log.Add("afterSub:dirty=%u", strat->mDirty ? 1u : 0u);

        // (d) ReleaseRefs (0x2a2ea0) directly on strat
        if (ours) {
            strat->ReleaseRefs();
        } else {
            ctx.Original<void(__thiscall *)(Strategy *)>(0x2a2ea0)(strat);
        }
        log.Add("afterRelRefs:owner=%u,terr=%u", strat->mOwner.Get() ? 1u : 0u, strat->mTerrain.Get() ? 1u : 0u);

        // 5) BuildPaintMaterials again with valid matMgr (exercises clearing non-empty mPaintStrategies/mPaintMaterials!)
        if (ours) {
            t->BuildPaintMaterials();
        } else {
            ctx.Original<void(__thiscall *)(Terrain *)>(0x2a08b0)(t);
        }

        // 6) BuildPaintMaterials on a fresh terrain when initial matMgr lookup returns null (exercises matMgr == nullptr branch)
        {
            Terrain *tNull = ours ? CreateOursTerrain() : CreateOrigTerrain(ctx);
            tNull->mPaintTextureWidth = 16;
            tNull->mPaintTextureHeight = 8;
            tNull->mTerrain.Assign(reinterpret_cast<cITSNHoodTerrain *>(&gTSTerrain));
            gNullMatMgrOnce = true;
            if (ours) {
                tNull->BuildPaintMaterials();
            } else {
                ctx.Original<void(__thiscall *)(Terrain *)>(0x2a08b0)(tNull);
            }
            gNullMatMgrOnce = false;
            log.Add("nullMatMgr:mats=%zu", tNull->mPaintMaterials.size());
            DestroyTerrain(tNull);
        }

        DestroyTerrain(t);
        gLog = nullptr;
    };

    CallLog origLog, oursLog;
    runSide(false, origLog);
    runSide(true, oursLog);
    CompareLogs(ctx, "PaintMaterialsAndTextures", origLog, oursLog);
    ++ctx.cases;
}

// ============================================================================
// Test 4: BuildWaterNode (0x29d750) and BuildSkirtNode (0x29d200)
// ============================================================================
DIFF_TEST(NHoodTerrainBuild_WaterAndSkirt, 0x29d750)
{
    BuildPatches patches;
    svcfx::AllocatorScope allocScope;

    auto runSide = [&](bool ours, CallLog &log) {
        gLog = &log;
        gReturnNullMatMgr = false;
        gNextMatHandle = 300;
        gWaterVerts.clear();
        gWaterVerts[(0u << 16) | 0u] = true; // cell (0,0) wet via (0,0)
        gWaterVerts[(2u << 16) | 3u] = true; // cell (2,1) wet via (3,2)

        Terrain *t = ours ? CreateOursTerrain() : CreateOrigTerrain(ctx);
        t->mCellSize = 7.5f;
        t->mWaterLevel = 4.25f;
        t->mTileWidth = 3;  // worldW = 22.5 -> cellsX = 3, vertsX = 4 (last x clamped to 22.5)
        t->mTileHeight = 2; // worldH = 15.0 -> cellsY = 2, vertsY = 3 (last y clamped to 15.0)
        t->mReflectionEnabled = true;
        t->mTerrain.Assign(reinterpret_cast<cITSNHoodTerrain *>(&gTSTerrain));

        auto *node = reinterpret_cast<nGZSceneGraph::cIShapeRefNode *>(&gShapeRef);

        auto runWater = [&]() {
            return ours ? t->BuildWaterNode(node)
                        : ctx.Original<bool(__thiscall *)(Terrain *, nGZSceneGraph::cIShapeRefNode *)>(0x29d750)(t, node);
        };
        auto runSkirt = [&]() {
            return ours ? t->BuildSkirtNode(node)
                        : ctx.Original<bool(__thiscall *)(Terrain *, nGZSceneGraph::cIShapeRefNode *)>(0x29d200)(t, node);
        };

        // Failure paths
        gFailGeomCreate = true;
        log.Add("w_nogeom=%u,s_nogeom=%u", runWater() ? 1u : 0u, runSkirt() ? 1u : 0u);
        gFailGeomCreate = false;

        gFailMeshCreate = true;
        log.Add("w_nomesh=%u,s_nomesh=%u", runWater() ? 1u : 0u, runSkirt() ? 1u : 0u);
        gFailMeshCreate = false;

        gFailShapeCreate = true;
        log.Add("w_noshape=%u,s_noshape=%u", runWater() ? 1u : 0u, runSkirt() ? 1u : 0u);
        gFailShapeCreate = false;

        // Success paths
        log.Add("w_ok=%u", runWater() ? 1u : 0u);
        log.Add("s_ok=%u", runSkirt() ? 1u : 0u);

        DestroyTerrain(t);
        gLog = nullptr;
    };

    CallLog origLog, oursLog;
    runSide(false, origLog);
    runSide(true, oursLog);
    CompareLogs(ctx, "WaterAndSkirt", origLog, oursLog);
    ++ctx.cases;
}

// ============================================================================
// Test 5: BuildOutlinePoint (0x29cf20), BuildOutlineLine (0x29c8d0), BuildOutlineRect (0x29cbd0),
//         AppendHighlightQuad (0x29c170), FindOrCreateOutlineMaterialSet (0x2a2430)
// ============================================================================
DIFF_TEST(NHoodTerrainBuild_OutlinesAndHighlights, 0x29cbd0)
{
    BuildPatches patches;
    svcfx::AllocatorScope allocScope;

    auto runSide = [&](bool ours, CallLog &log) {
        gLog = &log;
        gReturnNullMatMgr = false;
        gNextMatHandle = 500;

        Terrain *t = ours ? CreateOursTerrain() : CreateOrigTerrain(ctx);
        t->mVertexWidth = 6;
        t->mVertexHeight = 5;
        t->mPositions.resize(30);
        t->mNormals.resize(30);
        for (uint32_t y = 0; y < 5; ++y) {
            for (uint32_t x = 0; x < 6; ++x) {
                const uint32_t idx = y * 6 + x;
                t->mPositions[idx].v[0] = static_cast<float>(x) * 10.0f;
                t->mPositions[idx].v[1] = static_cast<float>(y) * 10.0f;
                t->mPositions[idx].v[2] = 0.5f * static_cast<float>(x + y);
                t->mNormals[idx].v[0] = 0.1f * static_cast<float>(x);
                t->mNormals[idx].v[1] = 0.2f * static_cast<float>(y);
                t->mNormals[idx].v[2] = 1.0f;
            }
        }

        auto *mesh = reinterpret_cast<nGZSceneGraph::cIIndexedMeshBuilder *>(&gMeshBuilder);

        // 1) BuildOutlinePoint (0x29cf20)
        if (ours) {
            t->BuildOutlinePoint(mesh, 2, 1, 0.75f, 0);
        } else {
            ctx.Original<void(__thiscall *)(Terrain *, nGZSceneGraph::cIIndexedMeshBuilder *, uint32_t, uint32_t, float,
                                            uint8_t)>(0x29cf20)(t, mesh, 2, 1, 0.75f, 0);
        }

        // 2) BuildOutlineLine (0x29c8d0): horizontal, vertical, and degenerate point
        const Rect lineRects[3] = {{1, 2, 4, 2}, {2, 1, 2, 3}, {3, 3, 3, 3}};
        for (const Rect &r : lineRects) {
            if (ours) {
                t->BuildOutlineLine(mesh, &r, 0.5f, 0);
            } else {
                ctx.Original<void(__thiscall *)(Terrain *, nGZSceneGraph::cIIndexedMeshBuilder *, const Rect *, float,
                                                uint8_t)>(0x29c8d0)(t, mesh, &r, 0.5f, 0);
            }
        }

        // 3) BuildOutlineRect (0x29cbd0): all 4 rotations (0..3) on a non-square 3x2 rect
        const Rect rect3x2{1, 1, 4, 3};
        for (uint8_t rot = 0; rot < 4; ++rot) {
            if (ours) {
                t->BuildOutlineRect(mesh, &rect3x2, 1.25f, rot);
            } else {
                ctx.Original<void(__thiscall *)(Terrain *, nGZSceneGraph::cIIndexedMeshBuilder *, const Rect *, float,
                                                uint8_t)>(0x29cbd0)(t, mesh, &rect3x2, 1.25f, rot);
            }
        }

        // 4) AppendHighlightQuad (0x29c170): vcount 0 -> 4 -> 8
        uint32_t vcount = 0;
        if (ours) {
            t->AppendHighlightQuad(1, 2, 0.25f, &vcount, mesh);
            t->AppendHighlightQuad(3, 1, 0.5f, &vcount, mesh);
        } else {
            ctx.Original<void(__thiscall *)(Terrain *, uint32_t, uint32_t, float, uint32_t *,
                                            nGZSceneGraph::cIIndexedMeshBuilder *)>(0x29c170)(t, 1, 2, 0.25f, &vcount,
                                                                                              mesh);
            ctx.Original<void(__thiscall *)(Terrain *, uint32_t, uint32_t, float, uint32_t *,
                                            nGZSceneGraph::cIIndexedMeshBuilder *)>(0x29c170)(t, 3, 1, 0.5f, &vcount,
                                                                                              mesh);
        }
        log.Add("quad_vcount=%u", vcount);

        // 5) FindOrCreateOutlineMaterialSet (0x2a2430): null matMgr on fresh terrain, then create, hit, second create
        cRZString baseA("lotoutline-res");
        cRZString baseB("lotoutline-com");
        cRZString baseC("lotoutline-dorm");
        auto findOrCreate = [&](const cRZString *name) {
            return ours ? t->FindOrCreateOutlineMaterialSet(name)
                        : ctx.Original<int32_t(__thiscall *)(Terrain *, const cRZString *)>(0x2a2430)(t, name);
        };
        gReturnNullMatMgr = true;
        const int32_t iNull = findOrCreate(&baseC);
        gReturnNullMatMgr = false;
        t->mOutlineMaterials.clear();
        const int32_t i0 = findOrCreate(&baseA);
        const int32_t i0Hit = findOrCreate(&baseA);
        const int32_t i1 = findOrCreate(&baseB);
        const int32_t i1Hit = findOrCreate(&baseB);
        log.Add("outMats=%d,%d,%d,%d,%d,size=%zu", i0, i0Hit, i1, i1Hit, iNull, t->mOutlineMaterials.size());
        for (size_t i = 0; i < 2; ++i) {
            for (size_t j = 0; j < t->mOutlineMaterials[i].mMaterialNames.size(); ++j) {
                log.Add("set[%zu][%zu]=%s(h=%d)", i, j, t->mOutlineMaterials[i].mMaterialNames[j].ToChar(),
                        t->mOutlineMaterials[i].mMaterials[j].mIndex);
            }
        }

        DestroyTerrain(t);
        gLog = nullptr;
    };

    CallLog origLog, oursLog;
    runSide(false, origLog);
    runSide(true, oursLog);
    CompareLogs(ctx, "OutlinesAndHighlights", origLog, oursLog);
    ++ctx.cases;
}

} // namespace
