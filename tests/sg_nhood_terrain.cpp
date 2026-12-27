// nTSSG::cNHoodTerrain (lane 261212s, WL-NTc) differential tests against the original binary.
//
// Covers all 5 vtables (0xdb2fa4+0, 0xdb2fc0+8, 0xdb3018+12, 0xdb302c+16, 0xdb3050+20), factory (0x2a00c0), ctor
// (0x29a5f0), dtors (0x29b400 / 0x29bb00), QueryInterface + 4 face adjustor thunks (0x2a1ef0, 0x2a1f47, 0x2a1f5f,
// 0x2a1f4f, 0x2a1f57), all 18 cINHoodTerrain slots, DoMessage (0x29fda0), all 5 cITSEffectMap slots, all 3
// cITerrainData slots, and all 12 owned helpers (LoadRenderTunables 0x2a1f70, RemoveTriangleFromSubset 0x2a29f0,
// ReleasePaintStrategy 0x2a2ea0, ClearLotTerrainNodes 0x2a2930, TearDownScene 0x2a2ed0, HandleTerrainTypeChanged
// 0x29ff40, RebuildTriangleSubsets 0x2a2320, CreateReflectionNode 0x29d600, UpdateWaterMaterial 0x29fc50,
// RebuildDirtyLevels 0x2a3460, BuildScene 0x29c020, CreateBuilders 0x29ed20).
//
// Narrowings (docs/verification.md):
//  - Constructor 0x29a5f0 leaves scalar grid/bound fields (+0x1c..+0x63, +0x130..+0x137, +0x1f4..+0x20b) uninitialized;
//    ours value-initializes them to 0. Tests plant valid grid/bound state before reading them.
//  - Shutdown (0x2a2c50) and CreateBuilders (0x29ed20) dereference the settings service without a null check
//    (ORIGINAL-BUG 0x2a2cc0, 0x29f592); Load (0x2a1df0) dereferences mTerrain and neighborhood unchecked (0x2a1e67).
//    Tests supply valid service fakes when those paths run.
//  - WL-NTd private helpers (0x2a13c0, 0x2a08b0, 0x2a35b0, 0x2a31a0, 0x2a17f0, 0x2a3340, 0x29d750, 0x29d200,
//    0x29c2f0, 0x29c360, 0x29cf20, 0x29c8d0, 0x29cbd0, 0x29c170, 0x2a2430) are stood in via shape::CodePatch to log
//    calls and arguments identically on both sides.
#include "app/AppInit.h"
#include "difftest.h"
#include "free_recorder.h"
#include "game/game.h"
#include "gz/cGZAny.h"
#include "gz/GraphicServices.h"
#include "lotfx.h"
#include "misc/UtilitiesE.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters.h"
#include "rz/cRZFile.h"
#include "rz/cRZIniFile.h"
#include "rz/cRZMessage2Standard.h"
#include "sg/SGTreeCode.h"
#include "sg/SGUtilities.h"
#include "sg/TerrainIniFiles.h"
#include "sg/cBoundingVolumeBuilder.h"
#include "sg/cCompactorBuilder.h"
#include "sg/cGeometryNode.h"
#include "sg/cIndexedMeshBuilder.h"
#include "sg/cLotImposterDisplay.h"
#include "sg/cNHoodTerrain.h"
#include "sg/cOverlayNode.h"
#include "sg/cShape.h"
#include "sg/cShapeRefNode.h"
#include "sg/cTerrainOverlayGeometry.h"
#include "shape.h"
#include "ts/cTSNHoodTerrain.h"
#include "ts/nTSSGNHoodOccupantManagerTerrain.h"
#include "vt_pairs.h"

#include <algorithm>
#include <cmath>
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

extern "C" const uint8_t ts2_cNHoodTerrain_vftable;
extern "C" const uint8_t ts2_cNHoodTerrain_iface_vftable;
extern "C" const uint8_t ts2_cNHoodTerrain_msg_vftable;
extern "C" const uint8_t ts2_cNHoodTerrain_fx_vftable;
extern "C" const uint8_t ts2_cNHoodTerrain_data_vftable;
extern "C" const uint8_t ts2_cNHoodTerrainSubset_vftable;
extern "C" const uint8_t ts2_cNHoodTerrainPaintAlphaStrat_vftable;
#pragma comment(linker, "/alternatename:_ts2_cNHoodTerrain_vftable=??_7cNHoodTerrain@nTSSG@@6BcRZUnknown@@@")
#pragma comment(linker, "/alternatename:_ts2_cNHoodTerrain_iface_vftable=??_7cNHoodTerrain@nTSSG@@6BcINHoodTerrain@1@@")
#pragma comment(linker, "/alternatename:_ts2_cNHoodTerrain_msg_vftable=??_7cNHoodTerrain@nTSSG@@6BcIGZMessageTarget2@@@")
#pragma comment(linker, "/alternatename:_ts2_cNHoodTerrain_fx_vftable=??_7cNHoodTerrain@nTSSG@@6BcITSEffectMap@@@")
#pragma comment(linker, "/alternatename:_ts2_cNHoodTerrain_data_vftable=??_7cNHoodTerrain@nTSSG@@6BcITerrainData@1@@")
#pragma comment(linker, "/alternatename:_ts2_cNHoodTerrainSubset_vftable=??_7cNHoodTerrainSubset@nTSSG@@6B@")
#pragma comment(linker, "/alternatename:_ts2_cNHoodTerrainPaintAlphaStrat_vftable=??_7cNHoodTerrainPaintAlphaTextureUpdateStrategy@nTSSG@@6B@")

namespace {

const vtpair::Entry kNHoodTerrainVtPairs[] = {
    {"nTSSG::cNHoodTerrain", 0xdb2fa4, [] { return static_cast<const void *>(&ts2_cNHoodTerrain_vftable); }},
    {"nTSSG::cNHoodTerrain (cINHoodTerrain)", 0xdb2fc0,
     [] { return static_cast<const void *>(&ts2_cNHoodTerrain_iface_vftable); }},
    {"nTSSG::cNHoodTerrain (cIGZMessageTarget2)", 0xdb3018,
     [] { return static_cast<const void *>(&ts2_cNHoodTerrain_msg_vftable); }},
    {"nTSSG::cNHoodTerrain (cITSEffectMap)", 0xdb302c,
     [] { return static_cast<const void *>(&ts2_cNHoodTerrain_fx_vftable); }},
    {"nTSSG::cNHoodTerrain (cITerrainData)", 0xdb3050,
     [] { return static_cast<const void *>(&ts2_cNHoodTerrain_data_vftable); }},
    {"nTSSG::cNHoodTerrain::cSubset", 0xdb2f8c,
     [] { return static_cast<const void *>(&ts2_cNHoodTerrainSubset_vftable); }},
    {"nTSSG::cNHoodTerrainPaintAlphaTextureUpdateStrategy", 0xdb306c,
     [] { return static_cast<const void *>(&ts2_cNHoodTerrainPaintAlphaStrat_vftable); }},
};
REGISTER_VT_PAIRS(kNHoodTerrainVtPairs);

using Terrain = nTSSG::cNHoodTerrain;
using ITerrain = nTSSG::cINHoodTerrain;
using Rect = nTSSG::NHoodTerrainRect;
using TriCoord = nTSSG::NHoodTriangleCoord;
using Subset = nTSSG::cNHoodTerrainSubset;
using Vec3 = nGZCompGeom::Vec3;
using BoundBox = nGZCompGeom::BoundBox;

struct CallLog {
    std::vector<std::string> entries;
    void Add(const char *fmt, ...)
    {
        char buf[256];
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
Terrain *gActiveBase = nullptr;

struct FakeObj {
    void **vt;
    uint32_t id;
    uint32_t refs;
};

int PtrTag(const void *p)
{
    if (!p) return 0;
    if (gActiveBase) {
        const auto diff = reinterpret_cast<uintptr_t>(p) - reinterpret_cast<uintptr_t>(gActiveBase);
        if (diff < Terrain::kSize) return 10000 + static_cast<int>(diff);
    }
    return static_cast<int>(static_cast<const FakeObj *>(p)->id);
}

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

// ---- Global fake state ----
void *gSettingsVT[16]{};
void *gMsgSrvVT[16]{};
void *gSceneVT[32]{};
void *gSystemVT[64]{};
void *gGlobalsVT[32]{};
void *gNbhdVT[64]{};
void *gTSTerrainVT[48]{};
void *gImposterVT[24]{};
void *gMatDefVT[24]{};
void *gMatMgrVT[32]{};
void *gMatParserVT[16]{};
void *gShapeVT[64]{};
void *gShapeRefVT[128]{};
void *gGeomNodeVT[64]{};
void *gTransformVT[64]{};
void *gViewerVT[132]{};
void *gOverlayVT[16]{};
void *gOverlayMgrVT[16]{};
void *gComVT[16]{};
void *gFwVT[16]{};
void *gStdMsgVT[40]{};
void *gStrategyVT[8]{};
void *gVtxFmtMgrVT[12]{};

FakeObj gVtxFmtMgr{gVtxFmtMgrVT, 95, 1};
FakeObj gVtxFmtObj{gStrategyVT, 96, 1};

FakeObj gSettings{gSettingsVT, 1, 1};
FakeObj gMsgSrv{gMsgSrvVT, 2, 1};
FakeObj gScene{gSceneVT, 3, 1};
FakeObj gSystem{gSystemVT, 4, 1};
FakeObj gGlobals{gGlobalsVT, 5, 1};
FakeObj gNbhd{gNbhdVT, 6, 1};
FakeObj gTSTerrain{gTSTerrainVT, 7, 1};
FakeObj gImposter{gImposterVT, 8, 1};
FakeObj gMatDef{gMatDefVT, 9, 1};
FakeObj gMatMgr{gMatMgrVT, 10, 1};
FakeObj gMatParser{gMatParserVT, 11, 1};
FakeObj gCom{gComVT, 12, 1};
FakeObj gFw{gFwVT, 13, 1};
FakeObj gOverlayMgr5{gOverlayMgrVT, 14, 1};
FakeObj gOverlayMgr6{gOverlayMgrVT, 15, 1};
FakeObj gTransformNode{gTransformVT, 16, 1};
FakeObj gViewerNode{gViewerVT, 17, 1};
FakeObj gOverlay0{gOverlayVT, 18, 1};
FakeObj gOverlay1{gOverlayVT, 19, 1};
FakeObj gOverlayNode0{gTransformVT, 20, 1};
FakeObj gOverlayNode1{gTransformVT, 21, 1};
FakeObj gLotNode0{gShapeRefVT, 22, 1};
FakeObj gWaterNode{gShapeRefVT, 24, 1};
FakeObj gWaterShapeRef{gShapeRefVT, 25, 1};
FakeObj gSkirtNode{gShapeRefVT, 26, 1};
FakeObj gLightingNode{gShapeRefVT, 27, 1};
FakeObj gLightingImposterNode{gShapeRefVT, 28, 1};
FakeObj gLevelShapeRefs[4]{{gShapeRefVT, 30, 1}, {gShapeRefVT, 31, 1}, {gShapeRefVT, 32, 1}, {gShapeRefVT, 33, 1}};
FakeObj gLevelGeomNodes[4]{{gGeomNodeVT, 40, 1}, {gGeomNodeVT, 41, 1}, {gGeomNodeVT, 42, 1}, {gGeomNodeVT, 43, 1}};
FakeObj gShapes[12]{
    {gShapeVT, 50, 1}, {gShapeVT, 51, 1}, {gShapeVT, 52, 1}, {gShapeVT, 53, 1}, {gShapeVT, 54, 1}, {gShapeVT, 55, 1},
    {gShapeVT, 56, 1}, {gShapeVT, 57, 1}, {gShapeVT, 58, 1}, {gShapeVT, 59, 1}, {gShapeVT, 60, 1}, {gShapeVT, 61, 1},
};
FakeObj gOutShapeRef{gShapeRefVT, 70, 1};
FakeObj gOutGeomNode{gGeomNodeVT, 71, 1};

struct FakeStrategy {
    void **vt;
    uint32_t id;
    uint32_t refs;
    cIGZUnknown *ref0;
    cIGZUnknown *ref1;
};
FakeObj gStratRefA{gTransformVT, 80, 1};
FakeObj gStratRefB{gTransformVT, 81, 1};

struct FakeBoundsInfo {
    uint32_t flags;
    BoundBox *box;
};
BoundBox gLevelBoxes[4]{
    {{1.0f, 2.0f, -3.0f}, {10.0f, 12.0f, 5.0f}},
    {{-2.0f, 0.0f, 1.0f}, {15.0f, 8.0f, 9.0f}},
    {{0.0f, -5.0f, -1.0f}, {7.0f, 20.0f, 4.0f}},
    {{0.0f, 0.0f, 0.0f}, {100.0f, 100.0f, 100.0f}},
};
FakeBoundsInfo gLevelBoundsInfo[4]{{0, &gLevelBoxes[0]}, {0, &gLevelBoxes[1]}, {0, &gLevelBoxes[2]}, {0, &gLevelBoxes[3]}};

nGZSceneGraph::cIShape *gLightShapePtrs[2]{reinterpret_cast<nGZSceneGraph::cIShape *>(&gShapes[0]),
                                          reinterpret_cast<nGZSceneGraph::cIShape *>(&gShapes[1])};
nGZSceneGraph::cIShape *gImposterShapePtrs[2]{reinterpret_cast<nGZSceneGraph::cIShape *>(&gShapes[2]),
                                              reinterpret_cast<nGZSceneGraph::cIShape *>(&gShapes[3])};

bool gFailGeomCreate = false;
bool gFailMeshCreate = false;
bool gFindLotResult = false;
bool gBuildMeshSucceeds = true;
bool gBuildWaterResult = true;
bool gBuildSkirtResult = true;
bool gHaveOverlay5 = true;
bool gHaveOverlay6 = true;
bool gHaveSceneMgr = true;
int32_t gHighlightMatSetIdx = 0;
uint32_t gShapeAllocIdx = 0;
uint32_t gShapeRefAllocIdx = 0;
uint32_t gGeomAllocIdx = 0;
uint32_t gMatHandleCounter = 100;
float gNbhdCellSize = 10.0f;
float gTSWaterLevel = 5.5f;
uint32_t gNbhdWidth = 4;
uint32_t gNbhdHeight = 3;
std::vector<uint8_t> gRectTypesToReturn;
uint8_t gTypeFlagTable[256]{};

struct FakeMsg {
    void **vt;
    uint32_t id;
    uint32_t refs;
    uint32_t type;
    uint32_t d1, d2, d3;
    bool hasData2;
    void *void2;
    bool qiStandard;
};
FakeMsg gMsg{gStdMsgVT, 90, 1, 0, 0, 0, 0, false, nullptr, true};

// ---- Fake virtual implementations ----
bool __fastcall SettingsAddNotif(void *, void *, cIGZMessageTarget2 *t, uint32_t msgId, const GZServiceString *key,
                                 void *defVal)
{
    const auto *b = static_cast<const gz::AnyBoolean *>(defVal);
    if (gLog) gLog->Add("SettingsAddNotif(target=%d,msg=0x%x,key=%s,def=%u)", PtrTag(t), msgId, key->c_str(), b ? b->mValue : 99u);
    return true;
}
bool __fastcall SettingsRemoveAll(void *, void *, cIGZMessageTarget2 *t)
{
    if (gLog) gLog->Add("SettingsRemoveAll(target=%d)", PtrTag(t));
    return true;
}
bool __fastcall FwGetService(void *, void *, uint32_t id, uint32_t iid, void **out)
{
    if (gLog) gLog->Add("FwGetService(0x%x,0x%x)", id, iid);
    if (id == 0x0ac1887e && iid == 0x6bb22f38) {
        gSettings.refs++;
        *out = &gSettings;
        return true;
    }
    if (id == 0x9a353ce8 && iid == 0xfa353cdb) {
        gSystem.refs++;
        *out = &gSystem;
        return true;
    }
    *out = nullptr;
    return false;
}
void __fastcall SceneAddNode(void *, void *, void *node)
{
    if (gLog) gLog->Add("SceneAddNode(%d)", PtrTag(node));
}
void __fastcall SceneAddNodeToFrame(void *, void *, void *node, int32_t frame)
{
    if (gLog) gLog->Add("SceneAddNodeToFrame(%d,%d)", PtrTag(node), frame);
}
void __fastcall SceneRemoveNode(void *, void *, void *node)
{
    if (gLog) gLog->Add("SceneRemoveNode(%d)", PtrTag(node));
}
void __fastcall SceneRemoveNodeFromFrame(void *, void *, void *node, int32_t frame)
{
    if (gLog) gLog->Add("SceneRemoveNodeFromFrame(%d,%d)", PtrTag(node), frame);
}
void *__fastcall SysGetScene(void *, void *) { return gHaveSceneMgr ? &gScene : nullptr; }
void *__fastcall SysGetImposter(void *, void *) { return &gImposter; }
void *__fastcall SysGetOverlay(void *, void *, int32_t idx)
{
    if (gLog) gLog->Add("SysGetOverlay(%d)", idx);
    if (idx == 5) return gHaveOverlay5 ? &gOverlayMgr5 : nullptr;
    if (idx == 6) return gHaveOverlay6 ? &gOverlayMgr6 : nullptr;
    return nullptr;
}
void *__fastcall GlobalsGetNbhd(void *, void *) { return &gNbhd; }
void *__fastcall GlobalsGetTSTerrain(void *, void *) { return &gTSTerrain; }
float __fastcall NbhdCellSize(void *, void *) { return gNbhdCellSize; }
uint32_t __fastcall NbhdWidth(void *, void *) { return gNbhdWidth; }
uint32_t __fastcall NbhdHeight(void *, void *) { return gNbhdHeight; }
float __fastcall TSTerrainGetHeight(void *, void *, uint32_t x, uint32_t y) { return static_cast<float>(x * 3 + y * 5) * 0.5f; }
float __fastcall TSTerrainGetWaterLevel(void *, void *) { return gTSWaterLevel; }
void __fastcall TSTerrainRebuildDerived(void *, void *)
{
    if (gLog) gLog->Add("TSTerrain::RebuildDerivedMaps");
}
void __fastcall TSTerrainGetTypeName(void *, void *, cIGZString *out) { out->FromChar("Temperate", 9); }
void __fastcall TSTerrainGetRectTypes(void *, void *, const uint32_t *rect, TerrainTypeIdVector *out)
{
    if (gLog) gLog->Add("TSTerrain::GetRectTypes(%u,%u,%u,%u)", rect[0], rect[1], rect[2], rect[3]);
    for (uint8_t t : gRectTypesToReturn) out->push_back(t);
}
uint8_t __fastcall TSTerrainGetTypeFlag(void *, void *, uint32_t typeId) { return gTypeFlagTable[typeId & 0xff]; }
bool __fastcall ImposterFindLot(void *, void *, uint32_t lotId, void *)
{
    if (gLog) gLog->Add("ImposterFindLot(%u)", lotId);
    return gFindLotResult;
}
void __fastcall MatDefSetName(void *, void *, const char *name)
{
    if (gLog) gLog->Add("MatDef::SetName(%s)", name ? name : "<null>");
}
void __fastcall MatDefSetType(void *, void *, const char *type)
{
    if (gLog) gLog->Add("MatDef::SetType(%s)", type ? type : "<null>");
}
void __fastcall MatDefSetProp(void *, void *, const char *k, const char *v)
{
    if (gLog) gLog->Add("MatDef::SetProp(%s=%s)", k ? k : "<null>", v ? v : "<null>");
}
uint32_t __fastcall MatMgrFindOrLoad(void *, void *, const char *name)
{
    if (gLog) gLog->Add("MatMgr::FindOrLoad(%s)", name ? name : "<null>");
    return gMatHandleCounter++;
}
void __fastcall MatMgrAddRefIndex(void *, void *, int32_t idx)
{
    if (gLog) gLog->Add("MatMgr::AddRefIndex(%d)", idx);
}
void __fastcall MatMgrReleaseIndex(void *, void *, int32_t idx)
{
    if (gLog) gLog->Add("MatMgr::ReleaseIndex(%d)", idx);
}
uint32_t __fastcall MatMgrAddMat(void *, void *, void *def, uint32_t flags)
{
    if (gLog) gLog->Add("MatMgr::AddMat(%d,%u)", PtrTag(def), flags);
    return gMatHandleCounter++;
}
void __fastcall MatParserSetPair(void *, void *, const char *grp, const char *k, const char *v)
{
    if (gLog) gLog->Add("MatParser::SetPair(%s,%s,%s)", grp ? grp : "<null>", k ? k : "<null>", v ? v : "<null>");
}
uint32_t __fastcall ShapeBindMat(void *p, void *, const char *mat, const char *sub)
{
    if (gLog) gLog->Add("Shape(%d)::BindMat(%s,%s)", PtrTag(p), mat ? mat : "<null>", sub ? sub : "<null>");
    return 1;
}
uint32_t __fastcall ShapeBindAll(void *p, void *, const char *mat)
{
    if (gLog) gLog->Add("Shape(%d)::BindAll(%s)", PtrTag(p), mat ? mat : "<null>");
    return 1;
}
uint32_t __fastcall ShapeAddPart(void *p, void *, void *part, int32_t lod)
{
    if (gLog) gLog->Add("Shape(%d)::AddPart(%d,%d)", PtrTag(p), PtrTag(part), lod);
    return 1;
}
void __fastcall NodeSetFlag(void *p, void *, uint32_t flag, bool val)
{
    if (gLog) gLog->Add("Node(%d)::SetFlag(0x%x,%u)", PtrTag(p), flag, val ? 1u : 0u);
}
void __fastcall NodeAddChild(void *p, void *, void *child)
{
    if (gLog) gLog->Add("Node(%d)::AddChild(%d)", PtrTag(p), PtrTag(child));
}
void __fastcall NodeRemoveChild(void *p, void *, void *child)
{
    if (gLog) gLog->Add("Node(%d)::RemoveChild(%d)", PtrTag(p), PtrTag(child));
}
void __fastcall ShapeRefAddLayer(void *p, void *, const char *layer)
{
    if (gLog) gLog->Add("ShapeRef(%d)::AddLayer(%s)", PtrTag(p), layer ? layer : "<null>");
}
void __fastcall ShapeRefSetLayerTag(void *p, void *, uint32_t tag)
{
    if (gLog) gLog->Add("ShapeRef(%d)::SetLayerTag(%u)", PtrTag(p), tag);
}
void __fastcall ShapeRefSetFlags(void *p, void *, uint16_t flags)
{
    if (gLog) gLog->Add("ShapeRef(%d)::SetFlags(0x%x)", PtrTag(p), flags);
}
nGZSceneGraph::cShapeRange *__fastcall ShapeRefGetShapes(void *p, void *, nGZSceneGraph::cShapeRange *out)
{
    if (p == &gLightingNode) {
        out->mFirst = gLightShapePtrs;
        out->mCurrent = gLightShapePtrs;
        out->mEnd = gLightShapePtrs + 2;
    } else {
        out->mFirst = gImposterShapePtrs;
        out->mCurrent = gImposterShapePtrs;
        out->mEnd = gImposterShapePtrs + 2;
    }
    return out;
}
void __fastcall ShapeRefAddShape(void *p, void *, void *shape)
{
    if (gLog) gLog->Add("ShapeRef(%d)::AddShape(%d)", PtrTag(p), PtrTag(shape));
}
uint32_t __fastcall ShapeRefShapeCount(void *p, void *) { return (p == &gLightingNode || p == &gLightingImposterNode) ? 2u : 0u; }
void __fastcall GeomAddPart(void *p, void *, void *builder)
{
    if (gLog) gLog->Add("Geom(%d)::AddPart(nonnull=%u)", PtrTag(p), builder ? 1u : 0u);
}
void __fastcall GeomClearParts(void *p, void *)
{
    if (gLog) gLog->Add("Geom(%d)::ClearParts", PtrTag(p));
}
void *__fastcall GeomGetBoundsInfo(void *p, void *)
{
    for (int i = 0; i < 4; ++i) {
        if (p == &gLevelGeomNodes[i]) return &gLevelBoundsInfo[i];
    }
    return &gLevelBoundsInfo[0];
}
void __fastcall ViewerSetBoundFlag(void *p, void *, bool v)
{
    if (gLog) gLog->Add("Viewer(%d)::SetBoundFlag(%u)", PtrTag(p), v ? 1u : 0u);
}
void __fastcall ViewerSetTexByName(void *p, void *, const char *n, void *t)
{
    if (gLog) gLog->Add("Viewer(%d)::SetTexByName(%s,%d)", PtrTag(p), n ? n : "<null>", PtrTag(t));
}
void __fastcall ViewerSetRenderType(void *p, void *, uint32_t rt)
{
    if (gLog) gLog->Add("Viewer(%d)::SetRenderType(%u)", PtrTag(p), rt);
}
void __fastcall ViewerSetLayerTagMatch(void *p, void *, uint32_t m)
{
    if (gLog) gLog->Add("Viewer(%d)::SetLayerTagMatch(%u)", PtrTag(p), m);
}
void __fastcall ViewerSetBoundAndPlane(void *p, void *, void *bound, const float *plane, uint32_t flags)
{
    if (gLog)
        gLog->Add("Viewer(%d)::SetBoundAndPlane(%d,[%.2f,%.2f,%.2f,%.2f],%u)", PtrTag(p), PtrTag(bound), plane[0],
                  plane[1], plane[2], plane[3], flags);
}
void __fastcall ViewerSetMatCount(void *p, void *, uint32_t c)
{
    if (gLog) gLog->Add("Viewer(%d)::SetMatCount(%u)", PtrTag(p), c);
}
void __fastcall ViewerSetMat(void *p, void *, uint32_t idx, const char *name)
{
    if (gLog) gLog->Add("Viewer(%d)::SetMat(%u,%s)", PtrTag(p), idx, name ? name : "<null>");
}
bool __fastcall OverlayInit(void *p, void *)
{
    if (gLog) gLog->Add("Overlay(%d)::Init", PtrTag(p));
    return true;
}
bool __fastcall OverlayShutdown(void *p, void *)
{
    if (gLog) gLog->Add("Overlay(%d)::Shutdown", PtrTag(p));
    return true;
}
void *__fastcall OverlayGetNode(void *p, void *) { return p == &gOverlay0 ? &gOverlayNode0 : &gOverlayNode1; }
bool __fastcall MsgQI(void *p, void *, uint32_t iid, void **out)
{
    auto *m = static_cast<FakeMsg *>(p);
    if (iid == 0x65297976 && m->qiStandard) {
        m->refs++;
        *out = m;
        return true;
    }
    *out = nullptr;
    return false;
}
uint32_t __fastcall MsgGetType(void *p, void *) { return static_cast<FakeMsg *>(p)->type; }
uint32_t __fastcall MsgGetData1(void *p, void *) { return static_cast<FakeMsg *>(p)->d1; }
bool __fastcall MsgHasData2(void *p, void *) { return static_cast<FakeMsg *>(p)->hasData2; }
uint32_t __fastcall MsgGetData2(void *p, void *) { return static_cast<FakeMsg *>(p)->d2; }
void *__fastcall MsgGetVoid2(void *p, void *) { return static_cast<FakeMsg *>(p)->void2; }
uint32_t __fastcall MsgGetData3(void *p, void *) { return static_cast<FakeMsg *>(p)->d3; }

bool __fastcall ComGetClassObject(void *, void *, uint32_t clsid, uint32_t iid, void **out)
{
    if (gLog) gLog->Add("COM::GetClass(0x%x,0x%x)", clsid, iid);
    if (clsid == 0x7ba3838c) {
        if (gFailGeomCreate) {
            *out = nullptr;
            return false;
        }
        FakeObj *o = (gGeomAllocIdx < 4) ? &gLevelGeomNodes[gGeomAllocIdx++] : &gOutGeomNode;
        o->refs++;
        *out = o;
        return true;
    }
    if (clsid == 0x9bffc10d) {
        if (gFailMeshCreate) {
            *out = nullptr;
            return false;
        }
        auto *b = ::new nGZSceneGraph::cIndexedMeshBuilder();
        auto *iface = static_cast<nGZSceneGraph::cIIndexedMeshBuilder *>(b);
        iface->AddRef();
        *out = iface;
        return true;
    }
    if (clsid == 0x1cfeceb8) {
        auto *b = ::new nGZSceneGraph::cBoundingVolumeBuilder();
        auto *iface = static_cast<nGZSceneGraph::cIBoundingVolumeBuilder *>(b);
        iface->AddRef();
        *out = iface;
        return true;
    }
    if (clsid == 0xdcdda078) {
        auto *b = ::new nGZSceneGraph::cCompactorBuilder();
        auto *iface = static_cast<nGZSceneGraph::cICompactorBuilder *>(b);
        iface->AddRef();
        *out = iface;
        return true;
    }
    if (clsid == 0xfc6eb1f7) {
        FakeObj *o = &gShapes[gShapeAllocIdx++ % 12];
        o->refs++;
        *out = o;
        return true;
    }
    if (clsid == 0x65246462) {
        gTransformNode.refs++;
        *out = &gTransformNode;
        return true;
    }
    if (clsid == 0x65245517) {
        FakeObj *o = nullptr;
        switch (gShapeRefAllocIdx++) {
        case 0: o = &gLevelShapeRefs[0]; break;
        case 1: o = &gLevelShapeRefs[1]; break;
        case 2: o = &gLevelShapeRefs[2]; break;
        case 3: o = &gLevelShapeRefs[3]; break;
        case 4: o = &gLightingImposterNode; break;
        case 5: o = &gLightingNode; break;
        case 6: o = &gWaterShapeRef; break;
        case 7: o = &gSkirtNode; break;
        default: o = &gOutShapeRef; break;
        }
        o->refs++;
        *out = o;
        return true;
    }
    if (clsid == 0x49596978) {
        gMatDef.refs++;
        *out = &gMatDef;
        return true;
    }
    if (clsid == 0x0c152b8e) {
        gViewerNode.refs++;
        *out = &gViewerNode;
        return true;
    }
    *out = nullptr;
    return false;
}

void __fastcall VtxFmtBegin(void *, void *) {}
void __fastcall VtxFmtAddElem(void *, void *, uint32_t, uint32_t, uint32_t, uint8_t) {}
void __fastcall VtxFmtEnd(void *, void *, void **out)
{
    gVtxFmtObj.refs++;
    *out = &gVtxFmtObj;
}

void InitFakeVTables()
{
    static bool done = false;
    if (done) return;
    done = true;

    auto initBase = [](void **vt) {
        vt[0] = reinterpret_cast<void *>(&FakeQIFail);
        vt[1] = reinterpret_cast<void *>(&FakeAddRef);
        vt[2] = reinterpret_cast<void *>(&FakeRelease);
    };
    initBase(gSettingsVT);
    gSettingsVT[4] = reinterpret_cast<void *>(&SettingsAddNotif);
    gSettingsVT[6] = reinterpret_cast<void *>(&SettingsRemoveAll);

    initBase(gMsgSrvVT);
    initBase(gFwVT);
    gFwVT[5] = reinterpret_cast<void *>(&FwGetService);

    initBase(gComVT);
    gComVT[3] = reinterpret_cast<void *>(&ComGetClassObject);

    initBase(gSceneVT);
    gSceneVT[7] = reinterpret_cast<void *>(&SceneAddNode);
    gSceneVT[8] = reinterpret_cast<void *>(&SceneAddNodeToFrame);
    gSceneVT[9] = reinterpret_cast<void *>(&SceneRemoveNode);
    gSceneVT[10] = reinterpret_cast<void *>(&SceneRemoveNodeFromFrame);

    initBase(gSystemVT);
    gSystemVT[33] = reinterpret_cast<void *>(&SysGetScene);
    gSystemVT[43] = reinterpret_cast<void *>(&SysGetImposter);
    gSystemVT[45] = reinterpret_cast<void *>(&SysGetOverlay);

    initBase(gGlobalsVT);
    gGlobalsVT[6] = reinterpret_cast<void *>(&GlobalsGetNbhd);
    gGlobalsVT[11] = reinterpret_cast<void *>(&GlobalsGetTSTerrain);

    initBase(gNbhdVT);
    gNbhdVT[50] = reinterpret_cast<void *>(&NbhdCellSize);
    gNbhdVT[52] = reinterpret_cast<void *>(&NbhdWidth);
    gNbhdVT[53] = reinterpret_cast<void *>(&NbhdHeight);

    initBase(gTSTerrainVT);
    gTSTerrainVT[10] = reinterpret_cast<void *>(&TSTerrainGetHeight);
    gTSTerrainVT[16] = reinterpret_cast<void *>(&TSTerrainGetWaterLevel);
    gTSTerrainVT[19] = reinterpret_cast<void *>(&TSTerrainRebuildDerived);
    gTSTerrainVT[22] = reinterpret_cast<void *>(&TSTerrainGetTypeName);
    gTSTerrainVT[26] = reinterpret_cast<void *>(&TSTerrainGetRectTypes);
    gTSTerrainVT[33] = reinterpret_cast<void *>(&TSTerrainGetTypeFlag);

    initBase(gImposterVT);
    gImposterVT[11] = reinterpret_cast<void *>(&ImposterFindLot);

    initBase(gMatDefVT);
    gMatDefVT[10] = reinterpret_cast<void *>(&MatDefSetName);
    gMatDefVT[12] = reinterpret_cast<void *>(&MatDefSetType);
    gMatDefVT[13] = reinterpret_cast<void *>(&MatDefSetProp);

    initBase(gMatMgrVT);
    gMatMgrVT[19] = reinterpret_cast<void *>(&MatMgrFindOrLoad);
    gMatMgrVT[20] = reinterpret_cast<void *>(&MatMgrAddRefIndex);
    gMatMgrVT[21] = reinterpret_cast<void *>(&MatMgrReleaseIndex);
    gMatMgrVT[23] = reinterpret_cast<void *>(&MatMgrAddMat);

    gMatParserVT[0] = reinterpret_cast<void *>(&MatParserSetPair);

    initBase(gShapeVT);
    gShapeVT[34] = reinterpret_cast<void *>(&ShapeBindMat);
    gShapeVT[35] = reinterpret_cast<void *>(&ShapeBindAll);
    gShapeVT[41] = reinterpret_cast<void *>(&ShapeAddPart);

    initBase(gTransformVT);
    gTransformVT[29] = reinterpret_cast<void *>(&NodeSetFlag);
    gTransformVT[45] = reinterpret_cast<void *>(&NodeAddChild);
    gTransformVT[46] = reinterpret_cast<void *>(&NodeRemoveChild);

    initBase(gShapeRefVT);
    gShapeRefVT[29] = reinterpret_cast<void *>(&NodeSetFlag);
    gShapeRefVT[45] = reinterpret_cast<void *>(&NodeAddChild);
    gShapeRefVT[46] = reinterpret_cast<void *>(&NodeRemoveChild);
    gShapeRefVT[77] = reinterpret_cast<void *>(&ShapeRefAddLayer);
    gShapeRefVT[81] = reinterpret_cast<void *>(&ShapeRefSetLayerTag);
    gShapeRefVT[91] = reinterpret_cast<void *>(&ShapeRefSetFlags);
    gShapeRefVT[93] = reinterpret_cast<void *>(&ShapeRefGetShapes);
    gShapeRefVT[94] = reinterpret_cast<void *>(&ShapeRefAddShape);
    gShapeRefVT[98] = reinterpret_cast<void *>(&ShapeRefShapeCount);

    initBase(gGeomNodeVT);
    gGeomNodeVT[32] = reinterpret_cast<void *>(&GeomAddPart);
    gGeomNodeVT[33] = reinterpret_cast<void *>(&GeomClearParts);
    gGeomNodeVT[49] = reinterpret_cast<void *>(&GeomGetBoundsInfo);

    initBase(gViewerVT);
    gViewerVT[66] = reinterpret_cast<void *>(&ViewerSetBoundFlag);
    gViewerVT[81] = reinterpret_cast<void *>(&ShapeRefSetLayerTag);
    gViewerVT[95] = reinterpret_cast<void *>(&ViewerSetTexByName);
    gViewerVT[97] = reinterpret_cast<void *>(&ViewerSetRenderType);
    gViewerVT[98] = reinterpret_cast<void *>(&ViewerSetLayerTagMatch);
    gViewerVT[101] = reinterpret_cast<void *>(&ViewerSetBoundAndPlane);
    gViewerVT[123] = reinterpret_cast<void *>(&ViewerSetMatCount);
    gViewerVT[124] = reinterpret_cast<void *>(&ViewerSetMat);

    initBase(gOverlayVT);
    gOverlayVT[3] = reinterpret_cast<void *>(&OverlayInit);
    gOverlayVT[4] = reinterpret_cast<void *>(&OverlayShutdown);
    gOverlayVT[13] = reinterpret_cast<void *>(&OverlayGetNode);

    initBase(gOverlayMgrVT);
    initBase(gStrategyVT);
    initBase(gVtxFmtMgrVT);
    gVtxFmtMgrVT[3] = reinterpret_cast<void *>(&VtxFmtBegin);
    gVtxFmtMgrVT[4] = reinterpret_cast<void *>(&VtxFmtAddElem);
    gVtxFmtMgrVT[5] = reinterpret_cast<void *>(&VtxFmtEnd);

    initBase(gStdMsgVT);
    gStdMsgVT[0] = reinterpret_cast<void *>(&MsgQI);
    gStdMsgVT[4] = reinterpret_cast<void *>(&MsgGetType);
    gStdMsgVT[9] = reinterpret_cast<void *>(&MsgGetData1);
    gStdMsgVT[13] = reinterpret_cast<void *>(&MsgHasData2);
    gStdMsgVT[14] = reinterpret_cast<void *>(&MsgGetData2);
    gStdMsgVT[15] = reinterpret_cast<void *>(&MsgGetVoid2);
    gStdMsgVT[19] = reinterpret_cast<void *>(&MsgGetData3);
}

// ---- Stand-ins for global getters and WL-NTd private helpers ----
void *__cdecl StubGZCOM() { return &gCom; }
void *__cdecl StubRZFramework() { return &gFw; }
void *__cdecl StubTSGlobals() { return &gGlobals; }
void *__cdecl StubGetMatManager() { return &gMatMgr; }
void *__cdecl StubGetMatParser() { return &gMatParser; }
void *__cdecl StubGetVtxFmtMgr() { return &gVtxFmtMgr; }

void __fastcall StubAddNotif(MessageIdSet *set, void *, cIGZMessageTarget2 *t, cIGZMessageServer2 *s)
{
    if (gLog) gLog->Add("MsgSet::AddNotif(n=%zu,target=%d,srv=%d)", set->size(), PtrTag(t), PtrTag(s));
}
void __fastcall StubRemNotif(MessageIdSet *set, void *, cIGZMessageTarget2 *t, cIGZMessageServer2 *s)
{
    if (gLog) gLog->Add("MsgSet::RemNotif(n=%zu,target=%d,srv=%d)", set->size(), PtrTag(t), PtrTag(s));
}
void __cdecl StubSetNodeTag(void *node, const char *tag)
{
    if (gLog) gLog->Add("SetNodeTag(%d,%s)", PtrTag(node), tag ? tag : "<null>");
}
void __cdecl StubSetFlagInTree(void *node, uint32_t flag, bool val)
{
    if (gLog) gLog->Add("SetFlagInTree(%d,0x%x,%u)", PtrTag(node), flag, val ? 1u : 0u);
}
void __cdecl StubResetShapesInTree(void *node)
{
    if (gLog) gLog->Add("ResetShapesInTree(%d)", PtrTag(node));
}
const void *gObservedOv0Node = nullptr;
const void *gObservedOv1Node = nullptr;
void __cdecl StubNodeTransformChanged(void *node)
{
    if (gLog) {
        if (gObservedOv0Node || gObservedOv1Node) {
            gLog->Add("NodeTransformChanged(ov0=%u,ov1=%u)", node == gObservedOv0Node ? 1u : 0u,
                      node == gObservedOv1Node ? 1u : 0u);
        } else {
            gLog->Add("NodeTransformChanged(%d)", PtrTag(node));
        }
    }
}
void __cdecl StubBindNamedBuilderItems(const char *name, void *geom, void *shape)
{
    if (gLog) gLog->Add("BindNamedBuilderItems(%s,%d,%d)", name ? name : "<null>", PtrTag(geom), PtrTag(shape));
}
bool __stdcall StubBuildNHoodTerrainMesh(const cIGZString *name, nTSSG::LotEntry *, cIGZUnknown **out)
{
    if (gLog) gLog->Add("BuildNHoodTerrainMesh(%s)", name ? name->ToChar() : "<null>");
    if (gBuildMeshSucceeds) {
        gLotNode0.refs++;
        *out = reinterpret_cast<cIGZUnknown *>(&gLotNode0);
        return true;
    }
    *out = nullptr;
    return false;
}
nGZSceneGraph::ShapeMaterialHandle *__fastcall StubMatHandleCtor(nGZSceneGraph::ShapeMaterialHandle *h, void *,
                                                                 int32_t idx)
{
    h->mIndex = idx;
    if (gLog) gLog->Add("MatHandle::Ctor(%d)", idx);
    return h;
}
void __fastcall StubMatHandleRelease(nGZSceneGraph::ShapeMaterialHandle *h, void *)
{
    if (h->mIndex != -1 && gLog) gLog->Add("MatHandle::Release(%d)", h->mIndex);
    h->mIndex = -1;
}
nGZSceneGraph::ShapeMaterialHandle *__fastcall StubMatHandleAssign(nGZSceneGraph::ShapeMaterialHandle *dst, void *,
                                                                   const nGZSceneGraph::ShapeMaterialHandle *src)
{
    if (gLog) gLog->Add("MatHandle::Assign(%d->%d)", dst->mIndex, src->mIndex);
    dst->mIndex = src->mIndex;
    return dst;
}
void __fastcall StubTexHandleDestroy(nGZSceneGraph::cTextureHandle *h, void *)
{
    if (gLog) gLog->Add("TexHandle::Destroy(0x%x)", h->mId);
    h->mId = 0xffffffffu;
}

// WL-NTd private helper stand-ins.
void __fastcall StubSetupGrid(Terrain *, void *, uint32_t w, uint32_t h)
{
    if (gLog) gLog->Add("SetupGrid(%u,%u)", w, h);
}
void __fastcall StubBuildPaintMats(Terrain *, void *)
{
    if (gLog) gLog->Add("BuildPaintMaterials");
}
void __fastcall StubRebuildNormals(Terrain *, void *, const Rect *r)
{
    if (gLog) gLog->Add("RebuildNormals(%d,%d,%d,%d)", r->minX, r->minY, r->maxX, r->maxY);
}
void __fastcall StubUpdatePaintTex(Terrain *, void *, const Rect *r)
{
    if (gLog) gLog->Add("UpdatePaintTextures(%d,%d,%d,%d)", r->minX, r->minY, r->maxX, r->maxY);
}
void __fastcall StubAssignAllSubsets(Terrain *, void *)
{
    if (gLog) gLog->Add("AssignAllSubsets");
}
void __fastcall StubRebuildLevel(Terrain *, void *, int32_t level)
{
    if (gLog) gLog->Add("RebuildLevel(%d)", level);
}
bool __fastcall StubBuildWaterNode(Terrain *, void *, void *node)
{
    if (gLog) gLog->Add("BuildWaterNode(%d)", PtrTag(node));
    return gBuildWaterResult;
}
bool __fastcall StubBuildSkirtNode(Terrain *, void *, void *node)
{
    if (gLog) gLog->Add("BuildSkirtNode(%d)", PtrTag(node));
    return gBuildSkirtResult;
}
void __fastcall StubAssignBaseSubset(Terrain *, void *, const TriCoord *c)
{
    if (gLog) gLog->Add("AssignBaseSubset(%u,%u,%u)", c->x, c->y, c->triangle);
}
void __fastcall StubAssignPaintSubsets(Terrain *, void *, const TriCoord *c)
{
    if (gLog) gLog->Add("AssignPaintSubsets(%u,%u,%u)", c->x, c->y, c->triangle);
}
void __fastcall StubOutlinePoint(Terrain *, void *, void *, uint32_t x, uint32_t y, float z, bool f)
{
    if (gLog) gLog->Add("OutlinePoint(%u,%u,%.2f,%u)", x, y, z, f ? 1u : 0u);
}
void __fastcall StubOutlineLine(Terrain *, void *, void *, const Rect *r, float z, bool f)
{
    if (gLog) gLog->Add("OutlineLine(%d,%d,%d,%d,%.2f,%u)", r->minX, r->minY, r->maxX, r->maxY, z, f ? 1u : 0u);
}
void __fastcall StubOutlineRect(Terrain *, void *, void *, const Rect *r, float z, bool f)
{
    if (gLog) gLog->Add("OutlineRect(%d,%d,%d,%d,%.2f,%u)", r->minX, r->minY, r->maxX, r->maxY, z, f ? 1u : 0u);
}
void __fastcall StubAppendHighlightQuad(Terrain *, void *, uint32_t x, uint32_t y, float z, uint32_t *vc, void *)
{
    if (gLog) gLog->Add("AppendHighlightQuad(%u,%u,%.2f,vc=%u)", x, y, z, *vc);
    *vc += 4;
}
int32_t __fastcall StubFindOutlineMatSet(Terrain *, void *, const cRZString *s)
{
    if (gLog) gLog->Add("FindOutlineMatSet(%s)", s->ToChar());
    return gHighlightMatSetIdx;
}

Terrain *CreateOrigTerrain(difftest::Context &ctx)
{
    auto *face = ctx.Original<ITerrain *(__cdecl *)()>(0x2a00c0)();
    return face ? reinterpret_cast<Terrain *>(reinterpret_cast<uint8_t *>(face) - 8) : nullptr;
}

Terrain *CreateOursTerrain()
{
    auto *face = Terrain::Create();
    return face ? static_cast<Terrain *>(face) : nullptr;
}

void ResetCounters()
{
    gShapeAllocIdx = 0;
    gShapeRefAllocIdx = 0;
    gGeomAllocIdx = 0;
    gMatHandleCounter = 100;
}

nTSSG::cNHoodTerrainGeometry::Vec3 MakeVec3(float x, float y, float z)
{
    nTSSG::cNHoodTerrainGeometry::Vec3 r;
    r.v[0] = x;
    r.v[1] = y;
    r.v[2] = z;
    return r;
}

nTSSG::cNHoodTerrainGeometry::Vec2 MakeVec2(float u, float v)
{
    nTSSG::cNHoodTerrainGeometry::Vec2 r;
    r.v[0] = u;
    r.v[1] = v;
    return r;
}

void PlantGrid(Terrain *t, uint32_t vw, uint32_t vh, float cellSize, float waterLevel)
{
    t->mCellSize = cellSize;
    t->mWaterLevel = waterLevel;
    t->mVertexWidth = vw;
    t->mVertexHeight = vh;
    t->mTileWidth = vw - 1;
    t->mTileHeight = vh - 1;
    t->mRowTriangleStride = (vw - 1) * 2;
    t->mChunkWidth = ((vw - 1) >> 3) + 1;
    t->mChunkHeight = ((vh - 1) >> 3) + 1;
    t->mLevelSubsetCount = t->mChunkWidth * t->mChunkHeight;
    t->mPositions.resize(vw * vh);
    t->mNormals.resize(vw * vh);
    t->mTexCoords.resize(vw * vh);
    for (uint32_t y = 0; y < vh; ++y) {
        for (uint32_t x = 0; x < vw; ++x) {
            const uint32_t idx = vw * y + x;
            t->mPositions[idx] = MakeVec3(static_cast<float>(x) * cellSize, static_cast<float>(y) * cellSize,
                                          static_cast<float>(x * 2 + y * 3) * 0.25f);
            const float nx = 0.1f * static_cast<float>(x + 1);
            const float ny = 0.15f * static_cast<float>(y + 1);
            const float nz = 1.0f;
            const float inv = 1.0f / std::sqrt(nx * nx + ny * ny + nz * nz);
            t->mNormals[idx] = MakeVec3(nx * inv, ny * inv, nz * inv);
            t->mTexCoords[idx] = MakeVec2(static_cast<float>(x), static_cast<float>(y));
        }
    }
    t->mBound = {{0.0f, 0.0f, -10.0f}, {static_cast<float>(vw - 1) * cellSize, static_cast<float>(vh - 1) * cellSize, 20.0f}};
}

// Patches both original RVAs and our C++ replacements for shared callees, plus WL-NTd private helper RVAs.
struct CommonPatches {
    shape::CodePatch pComO{0x1ae18du, shape::CodeOf(&StubGZCOM)};
    shape::CodePatch pComM{shape::CodeOf(&GZCOM), shape::CodeOf(&StubGZCOM)};
    shape::CodePatch pFwO{0x14323fu, shape::CodeOf(&StubRZFramework)};
    shape::CodePatch pFwM{shape::CodeOf(&RZFramework), shape::CodeOf(&StubRZFramework)};
    shape::CodePatch pGlbO{0x20ddfbu, shape::CodeOf(&StubTSGlobals)};
    shape::CodePatch pGlbM{shape::CodeOf(&TSGlobals), shape::CodeOf(&StubTSGlobals)};
    shape::CodePatch pMatMgrO{0xae8900u, shape::CodeOf(&StubGetMatManager)};
    shape::CodePatch pMatMgrM{shape::CodeOf(&GetCachedQueriedObject), shape::CodeOf(&StubGetMatManager)};
    shape::CodePatch pMatParO{0xae8980u, shape::CodeOf(&StubGetMatParser)};
    shape::CodePatch pMatParM{shape::CodeOf(&GetMaterialParserCached), shape::CodeOf(&StubGetMatParser)};
    shape::CodePatch pVfO{0x18dcf0u, shape::CodeOf(&StubGetVtxFmtMgr)};
    shape::CodePatch pVfM{shape::CodeOf(&nGZGraphic4::GetVertexFormatsManagerCached), shape::CodeOf(&StubGetVtxFmtMgr)};
    shape::CodePatch pAddNO{0x1c0458u, shape::CodeOf(&StubAddNotif)};
    shape::CodePatch pAddNM{shape::CodeOf(&MessageIdSet::AddNotifications), shape::CodeOf(&StubAddNotif)};
    shape::CodePatch pRemNO{0x1c081eu, shape::CodeOf(&StubRemNotif)};
    shape::CodePatch pRemNM{shape::CodeOf(&MessageIdSet::RemoveNotifications), shape::CodeOf(&StubRemNotif)};
    shape::CodePatch pTagO{0xae78f0u, shape::CodeOf(&StubSetNodeTag)};
    shape::CodePatch pTagM{shape::CodeOf(&nGZSceneGraph::SetNodeTag), shape::CodeOf(&StubSetNodeTag)};
    shape::CodePatch pFlgO{0xaeac50u, shape::CodeOf(&StubSetFlagInTree)};
    shape::CodePatch pFlgM{shape::CodeOf(&nGZSceneGraph::SetFlagInTree), shape::CodeOf(&StubSetFlagInTree)};
    shape::CodePatch pRstO{0xae7e60u, shape::CodeOf(&StubResetShapesInTree)};
    shape::CodePatch pRstM{shape::CodeOf(&nGZSceneGraph::ResetShapesInTree), shape::CodeOf(&StubResetShapesInTree)};
    shape::CodePatch pXfmO{0xa39700u, shape::CodeOf(&StubNodeTransformChanged)};
    shape::CodePatch pXfmM{shape::CodeOf(&nGZSceneGraph::NodeTransformChanged), shape::CodeOf(&StubNodeTransformChanged)};
    shape::CodePatch pBndO{0xaed340u, shape::CodeOf(&StubBindNamedBuilderItems)};
    shape::CodePatch pBndM{shape::CodeOf(&nGZSceneGraph::BindNamedBuilderItems), shape::CodeOf(&StubBindNamedBuilderItems)};
    shape::CodePatch pMshO{0x29de40u, shape::CodeOf(&StubBuildNHoodTerrainMesh)};
    shape::CodePatch pMshM{shape::CodeOf(&nTSSG::BuildNHoodTerrainMesh), shape::CodeOf(&StubBuildNHoodTerrainMesh)};
    shape::CodePatch pTexDstO{0xae82b0u, shape::CodeOf(&StubTexHandleDestroy)};
    shape::CodePatch pTexDstM{shape::CodeOf(&nGZSceneGraph::cTextureHandle::Destroy), shape::CodeOf(&StubTexHandleDestroy)};

    // WL-NTd private helpers (patched on both original RVAs and our implementations to isolate WL-NTc callers).
    shape::CodePatch pSetupGrid{0x2a13c0u, shape::CodeOf(&StubSetupGrid)};
    shape::CodePatch pSetupGridM{shape::CodeOf(&Terrain::SetupGrid), shape::CodeOf(&StubSetupGrid)};
    shape::CodePatch pBuildPaint{0x2a08b0u, shape::CodeOf(&StubBuildPaintMats)};
    shape::CodePatch pBuildPaintM{shape::CodeOf(&Terrain::BuildPaintMaterials), shape::CodeOf(&StubBuildPaintMats)};
    shape::CodePatch pRebuildNorm{0x2a35b0u, shape::CodeOf(&StubRebuildNormals)};
    shape::CodePatch pRebuildNormM{shape::CodeOf(&Terrain::RebuildNormals), shape::CodeOf(&StubRebuildNormals)};
    shape::CodePatch pUpdPaintTex{0x2a31a0u, shape::CodeOf(&StubUpdatePaintTex)};
    shape::CodePatch pUpdPaintTexM{shape::CodeOf(&Terrain::UpdatePaintTextures), shape::CodeOf(&StubUpdatePaintTex)};
    shape::CodePatch pAssignAll{0x2a17f0u, shape::CodeOf(&StubAssignAllSubsets)};
    shape::CodePatch pAssignAllM{shape::CodeOf(&Terrain::AssignAllSubsets), shape::CodeOf(&StubAssignAllSubsets)};
    shape::CodePatch pRebuildLvl{0x2a3340u, shape::CodeOf(&StubRebuildLevel)};
    shape::CodePatch pRebuildLvlM{shape::CodeOf(&Terrain::RebuildLevel), shape::CodeOf(&StubRebuildLevel)};
    shape::CodePatch pBuildWater{0x29d750u, shape::CodeOf(&StubBuildWaterNode)};
    shape::CodePatch pBuildWaterM{shape::CodeOf(&Terrain::BuildWaterNode), shape::CodeOf(&StubBuildWaterNode)};
    shape::CodePatch pBuildSkirt{0x29d200u, shape::CodeOf(&StubBuildSkirtNode)};
    shape::CodePatch pBuildSkirtM{shape::CodeOf(&Terrain::BuildSkirtNode), shape::CodeOf(&StubBuildSkirtNode)};
    shape::CodePatch pAssignBase{0x29c2f0u, shape::CodeOf(&StubAssignBaseSubset)};
    shape::CodePatch pAssignBaseM{shape::CodeOf(&Terrain::AssignTriangleBaseSubset), shape::CodeOf(&StubAssignBaseSubset)};
    shape::CodePatch pAssignPaint{0x29c360u, shape::CodeOf(&StubAssignPaintSubsets)};
    shape::CodePatch pAssignPaintM{shape::CodeOf(&Terrain::AssignTrianglePaintSubsets),
                                   shape::CodeOf(&StubAssignPaintSubsets)};
    shape::CodePatch pOutPt{0x29cf20u, shape::CodeOf(&StubOutlinePoint)};
    shape::CodePatch pOutPtM{shape::CodeOf(&Terrain::BuildOutlinePoint), shape::CodeOf(&StubOutlinePoint)};
    shape::CodePatch pOutLn{0x29c8d0u, shape::CodeOf(&StubOutlineLine)};
    shape::CodePatch pOutLnM{shape::CodeOf(&Terrain::BuildOutlineLine), shape::CodeOf(&StubOutlineLine)};
    shape::CodePatch pOutRc{0x29cbd0u, shape::CodeOf(&StubOutlineRect)};
    shape::CodePatch pOutRcM{shape::CodeOf(&Terrain::BuildOutlineRect), shape::CodeOf(&StubOutlineRect)};
    shape::CodePatch pAppQuad{0x29c170u, shape::CodeOf(&StubAppendHighlightQuad)};
    shape::CodePatch pAppQuadM{shape::CodeOf(&Terrain::AppendHighlightQuad), shape::CodeOf(&StubAppendHighlightQuad)};
    shape::CodePatch pFindOutMat{0x2a2430u, shape::CodeOf(&StubFindOutlineMatSet)};
    shape::CodePatch pFindOutMatM{shape::CodeOf(&Terrain::FindOrCreateOutlineMaterialSet),
                                  shape::CodeOf(&StubFindOutlineMatSet)};

    void *savedSgSys = nullptr;
    void *savedScene = nullptr;

    CommonPatches()
    {
        InitFakeVTables();
        savedSgSys = *GameAddress<void *>(0x10cc458);
        savedScene = *GameAddress<void *>(0x10cc460);
        *GameAddress<void *>(0x10cc458) = &gSystem;
        *GameAddress<void *>(0x10cc460) = &gScene;
    }
    ~CommonPatches()
    {
        *GameAddress<void *>(0x10cc458) = savedSgSys;
        *GameAddress<void *>(0x10cc460) = savedScene;
    }
};

} // namespace

// ---- Test 1: Lifecycle, 5 vtables, QI/AddRef/Release across all 5 faces, Init/Shutdown, ReleasePaintStrategy ----
// Covers: 0x2a00c0, 0x29a5f0, 0x29b400, 0x29bb00, 0x2a1ef0, 0x2a1f47, 0x2a1f5f, 0x2a1f4f, 0x2a1f57, 0x2a0880,
//         0x2a2c50, 0x2a2930, 0x2a2ed0, 0x2a2ea0.
DIFF_TEST(NHoodTerrain_LifecycleAndFaces, 0x2a00c0)
{
    CommonPatches patches;
    svcfx::AllocatorScope allocScope;

    auto runSide = [&](bool ours, CallLog &log) {
        gLog = &log;
        ResetCounters();
        *GameAddress<uint8_t>(0x10d8e20) = 1;

        Terrain *t = ours ? CreateOursTerrain() : CreateOrigTerrain(ctx);
        gActiveBase = t;
        if (!t) {
            ctx.Fail("Create returned null");
            return;
        }

        log.Add("ctor:init=%u,scene=%u,dirty=%u,water=%u,refl=%u,reg=%u,msgs=%zu", t->mInitialized ? 1u : 0u,
                t->mSceneInFrame ? 1u : 0u, t->mDirty ? 1u : 0u, t->mWaterVisible ? 1u : 0u,
                t->mReflectionEnabled ? 1u : 0u, t->mRegisteredReflectionListener ? 1u : 0u, t->mMessageIds.size());
        for (uint32_t id : t->mMessageIds) log.Add("msg=0x%x", id);

        auto *f0 = static_cast<cIGZUnknown *>(static_cast<rz::cRZUnknown *>(t));
        auto *f8 = static_cast<cIGZUnknown *>(static_cast<ITerrain *>(t));
        auto *f12 = static_cast<cIGZUnknown *>(static_cast<cIGZMessageTarget2 *>(t));
        auto *f16 = static_cast<cIGZUnknown *>(static_cast<cITSEffectMap *>(t));
        auto *f20 = static_cast<cIGZUnknown *>(static_cast<nTSSG::cITerrainData *>(t));
        cIGZUnknown *faces[5] = {f0, f8, f12, f16, f20};
        const uint32_t iids[6] = {1, 0x8bcc813e, 0x452294aa, 0x2c2a7106, 0xdeadbeef, 0};

        f8->AddRef();
        for (int fi = 0; fi < 5; ++fi) {
            bool okNull = faces[fi]->QueryInterface(0x8bcc813e, nullptr);
            log.Add("f%d:qi_null=%u", fi, okNull ? 1u : 0u);
            for (uint32_t iid : iids) {
                void *out = reinterpret_cast<void *>(0x12345678);
                const uint32_t rcBefore = t->mRefCount;
                bool ok = faces[fi]->QueryInterface(iid, &out);
                int off = ok ? (PtrTag(out) - 10000) : -1;
                log.Add("f%d:qi(0x%x)=%u,off=%d,rc=%u", fi, iid, ok ? 1u : 0u, off, t->mRefCount);
                if (ok && out && t->mRefCount > rcBefore) static_cast<cIGZUnknown *>(out)->Release();
            }
            faces[fi]->AddRef();
            uint32_t rc = faces[fi]->Release();
            log.Add("f%d:ar_rc=%u", fi, rc);
        }

        auto *it = static_cast<ITerrain *>(t);
        log.Add("shutdown_uninit=%u", it->Shutdown() ? 1u : 0u);

        log.Add("init=%u,flag=%u", it->Init() ? 1u : 0u, t->mInitialized ? 1u : 0u);
        t->mRegisteredReflectionListener = true;
        t->mSceneInFrame = true;
        t->mTerrainNode.Assign(reinterpret_cast<nGZSceneGraph::cICompositionTreeNode *>(&gTransformNode));
        t->mWaterNode.Assign(reinterpret_cast<nGZSceneGraph::cIShapeRefNode *>(&gWaterNode));
        t->mOverlayNodes[0].Assign(reinterpret_cast<nTSSG::cIOverlayNode *>(&gOverlay0));
        t->mOverlayNodes[1].Assign(reinterpret_cast<nTSSG::cIOverlayNode *>(&gOverlay1));
        t->mLevelGeometryNodes[0].Assign(reinterpret_cast<nGZSceneGraph::cIGeometryNode *>(&gLevelGeomNodes[0]));
        t->mLevelShapeRefNodes[0].Assign(reinterpret_cast<nGZSceneGraph::cIShapeRefNode *>(&gLevelShapeRefs[0]));
        t->mLightingNode.Assign(reinterpret_cast<nGZSceneGraph::cIShapeRefNode *>(&gLightingNode));
        t->mLightingImposterNode.Assign(reinterpret_cast<nGZSceneGraph::cIShapeRefNode *>(&gLightingImposterNode));
        t->mTerrain.Assign(reinterpret_cast<cITSNHoodTerrain *>(&gTSTerrain));
        t->mLotTerrainNodes[1].Assign(reinterpret_cast<nGZSceneGraph::cICompositionTreeNode *>(&gLotNode0));

        auto *sub = ::new Subset();
        sub->AddRef();
        sub->mTriangles.push_back(7);
        sub->mIndices.push_back(1);
        t->mSubsets.push_back(sub);
        t->mPositions.push_back(MakeVec3(1.0f, 2.0f, 3.0f));
        t->mNormals.push_back(MakeVec3(0.0f, 0.0f, 1.0f));
        t->mTexCoords.push_back(MakeVec2(0.0f, 0.0f));
        t->mSubsetMap[1] = 0;
        t->mSubsetNames[cRZString("s1")] = 0;
        t->mTriangleFlags.push_back(1);
        t->mTriangleSubsets.push_back({0});
        t->mPaintTextures.emplace_back();
        t->mPaintTextures.back().mId = 55u;
        t->mWaterMaterial.mIndex = 77;

        auto *strat = ::new FakeStrategy{gStrategyVT, 85, 1, reinterpret_cast<cIGZUnknown *>(&gStratRefA),
                                         reinterpret_cast<cIGZUnknown *>(&gStratRefB)};
        t->mPaintStrategies.push_back(reinterpret_cast<nTSSG::NHoodPaintStrategyBase *>(strat));

        const bool shutOk = it->Shutdown();
        log.Add("shutdown=%u,init=%u,scene=%u,reg=%u,subs=%zu,lots=%zu", shutOk ? 1u : 0u,
                t->mInitialized ? 1u : 0u, t->mSceneInFrame ? 1u : 0u, t->mRegisteredReflectionListener ? 1u : 0u,
                t->mSubsets.size(), t->mLotTerrainNodes.size());
        delete strat;

        uint32_t finalRc = f0->Release();
        log.Add("finalRc=%u", finalRc);

        // Exercise ~cNHoodTerrain (0x29b400) directly via Release():
        // (a) initialized terrain -> dtor calls Shutdown();
        // (b) uninitialized terrain with populated mSubsets and mPaintStrategies -> dtor runs its own release loops.
        {
            Terrain *tDtor1 = ours ? CreateOursTerrain() : CreateOrigTerrain(ctx);
            gActiveBase = tDtor1;
            auto *d0 = static_cast<cIGZUnknown *>(static_cast<rz::cRZUnknown *>(tDtor1));
            d0->AddRef();
            static_cast<ITerrain *>(tDtor1)->Init();
            tDtor1->mLotTerrainNodes[2].Assign(reinterpret_cast<nGZSceneGraph::cICompositionTreeNode *>(&gLotNode0));
            log.Add("dtor1_rc=%u", d0->Release());
        }
        {
            Terrain *tDtor2 = ours ? CreateOursTerrain() : CreateOrigTerrain(ctx);
            gActiveBase = tDtor2;
            auto *d0 = static_cast<cIGZUnknown *>(static_cast<rz::cRZUnknown *>(tDtor2));
            d0->AddRef();
            auto *sub2 = ::new Subset();
            sub2->AddRef();
            sub2->AddRef();
            tDtor2->mSubsets.push_back(sub2);
            auto *strat2 = ::new FakeStrategy{gStrategyVT, 86, 2, nullptr, nullptr};
            tDtor2->mPaintStrategies.push_back(reinterpret_cast<nTSSG::NHoodPaintStrategyBase *>(strat2));
            const uint32_t dtor2Rc = d0->Release();
            const uint32_t sub2Rc = sub2->Release();
            log.Add("dtor2_rc=%u,sub_rc=%u,strat_rc=%u", dtor2Rc, sub2Rc, strat2->refs);
            delete strat2;
        }
        gActiveBase = nullptr;
        gLog = nullptr;
    };

    CallLog origLog, oursLog;
    runSide(false, origLog);
    runSide(true, oursLog);
    CompareLogs(ctx, "LifecycleAndFaces", origLog, oursLog);
    ++ctx.cases;
}

// ---- Test 2: LoadRenderTunables (0x2a1f70) ----
namespace tunables_test {
std::vector<std::string> gPaths;
std::vector<std::pair<std::string, std::string>> gExisting;
std::string gCurIniPath;

void __cdecl StubGetOptionList(uint32_t optId, appdebugger::ListHeader *list, uint32_t a, uint32_t b, uint32_t c)
{
    if (gLog) gLog->Add("GetOptList(0x%x,%u,%u,0x%x)", optId, a, b, c);
    auto *sentinel = static_cast<nTSSG::terrainini::PathNode *>(list->mHead);
    for (const auto &s : gPaths) {
        auto *node = static_cast<nTSSG::terrainini::PathNode *>(appdebugger::AllocateListNodes(1, 0));
        ::new (&node->mText) GZString(s.c_str());
        node->mNext = sentinel;
        node->mPrev = sentinel->mPrev;
        sentinel->mPrev->mNext = node;
        sentinel->mPrev = node;
        list->mSize++;
    }
}
bool __cdecl StubPathExists(const cIGZString &p)
{
    const char *s = p.ToChar();
    for (const auto &kv : gExisting) {
        if (kv.first == s) return true;
    }
    return false;
}
void __fastcall StubIniSetPath(cRZIniFile *, void *, const cIGZString &p)
{
    gCurIniPath = p.ToChar();
    if (gLog) gLog->Add("Ini::SetPath(%s)", gCurIniPath.c_str());
}
bool __fastcall StubIniGetString(cRZIniFile *, void *, const cIGZString &sec, const cIGZString &key, cIGZString *out)
{
    if (gLog) gLog->Add("Ini::GetString(%s,%s)", sec.ToChar(), key.ToChar());
    for (const auto &kv : gExisting) {
        if (kv.first == gCurIniPath) {
            if (kv.second.empty()) return false;
            out->FromChar(kv.second.c_str(), static_cast<uint32_t>(kv.second.size()));
            return true;
        }
    }
    return false;
}
} // namespace tunables_test

DIFF_TEST(NHoodTerrain_LoadRenderTunables, 0x2a1f70)
{
    svcfx::AllocatorScope allocScope;
    shape::CodePatch pOptO{0x1d0c60u, shape::CodeOf(&tunables_test::StubGetOptionList)};
    shape::CodePatch pOptM{shape::CodeOf(&appinit::GetAppOptionList), shape::CodeOf(&tunables_test::StubGetOptionList)};
    shape::CodePatch pExO{0x1c1242u, shape::CodeOf(&tunables_test::StubPathExists)};
    shape::CodePatch pExM{shape::CodeOf(&cRZFile::PathExists), shape::CodeOf(&tunables_test::StubPathExists)};
    cRZIniFile probeIni;
    void *const *const iniVt = *reinterpret_cast<void *const *const *>(&probeIni);
    shape::CodePatch pSetO{0x9c6b06u, shape::CodeOf(&tunables_test::StubIniSetPath)};
    shape::CodePatch pSetM{shape::VirtualMemberCode(&cRZIniFile::SetPath, iniVt),
                           shape::CodeOf(&tunables_test::StubIniSetPath)};
    shape::CodePatch pGetO{0x9c679fu, shape::CodeOf(&tunables_test::StubIniGetString)};
    shape::CodePatch pGetM{shape::VirtualMemberCode(&cRZIniFile::GetString, iniVt),
                           shape::CodeOf(&tunables_test::StubIniGetString)};

    const struct Case {
        std::vector<std::string> paths;
        std::vector<std::pair<std::string, std::string>> existing;
    } cases[] = {
        {{}, {}},
        {{"missing.ini"}, {}},
        {{"first.ini", "second.ini"}, {{"second.ini", "8"}, {"first.ini", ""}}},
        {{"first.ini", "second.ini"}, {{"second.ini", ""}, {"first.ini", "16"}}},
    };

    for (size_t ci = 0; ci < std::size(cases); ++ci) {
        tunables_test::gPaths = cases[ci].paths;
        tunables_test::gExisting = cases[ci].existing;

        CallLog origLog, oursLog;
        *GameAddress<uint8_t>(0x10d8e20) = 0;
        *GameAddress<uint32_t>(0xffa400) = 99;
        gLog = &origLog;
        ctx.Original<void(__cdecl *)()>(0x2a1f70)();
        const uint8_t origLoaded = *GameAddress<uint8_t>(0x10d8e20);
        const uint32_t origGrid = *GameAddress<uint32_t>(0xffa400);

        *GameAddress<uint8_t>(0x10d8e20) = 0;
        *GameAddress<uint32_t>(0xffa400) = 99;
        gLog = &oursLog;
        Terrain::LoadRenderTunables();
        const uint8_t oursLoaded = *GameAddress<uint8_t>(0x10d8e20);
        const uint32_t oursGrid = *GameAddress<uint32_t>(0xffa400);
        gLog = nullptr;

        if (origLoaded != oursLoaded || origGrid != oursGrid) {
            ctx.Fail("LoadRenderTunables case %zu: loaded %u/%u grid %u/%u", ci, origLoaded, oursLoaded, origGrid,
                     oursGrid);
        }
        CompareLogs(ctx, "LoadRenderTunables", origLog, oursLog);
        ++ctx.cases;
    }
}

// ---- Test 3: GetGridSize (0x2a0640), GetPoint (0x2a0410), GetNormal (0x2a0330), cITSEffectMap (0x2a0130, 0x2a1d80,
//              0x2a0660, 0x2a1ac0, 0x2a3870), cITerrainData (0x2a0560, 0x2a0440, 0x2a0540), UpdateHeights (0x2a23e0),
//              SetVertexHeight (0x2a2b70) ----
DIFF_TEST(NHoodTerrain_GridEffectMapAndData, 0x2a0660)
{
    CommonPatches patches;
    svcfx::AllocatorScope allocScope;

    auto runSide = [&](bool ours, std::vector<float> &outVals, std::vector<uint32_t> &outInts) {
        Terrain *t = ours ? CreateOursTerrain() : CreateOrigTerrain(ctx);
        PlantGrid(t, 5, 4, 10.0f, 3.25f);
        t->mTerrain.Assign(reinterpret_cast<cITSNHoodTerrain *>(&gTSTerrain));

        auto *it = static_cast<ITerrain *>(t);
        auto *fx = static_cast<cITSEffectMap *>(t);
        auto *td = static_cast<nTSSG::cITerrainData *>(t);

        uint32_t gw = 0, gh = 0;
        it->GetGridSize(&gw, &gh);
        outInts.push_back(gw);
        outInts.push_back(gh);

        Vec3 pt{}, nIn{}, nOutX{}, nOutY{};
        it->GetPoint(2, 1, &pt);
        it->GetNormal(2, 1, &nIn);
        it->GetNormal(5, 1, &nOutX);
        it->GetNormal(1, 4, &nOutY);
        outVals.insert(outVals.end(), {pt.x, pt.y, pt.z, nIn.x, nIn.y, nIn.z, nOutX.x, nOutX.y, nOutX.z, nOutY.x, nOutY.y, nOutY.z});

        t->mDirty = false;
        it->UpdateHeights();
        outInts.push_back(t->mDirty ? 1u : 0u);
        Vec3 ptLast{};
        it->GetPoint(0, 3, &ptLast);
        outVals.push_back(ptLast.z);
        it->SetVertexHeight(1, 2, 12.75f);
        it->GetPoint(1, 2, &pt);
        outVals.push_back(pt.z);

        float bx0 = 0, by0 = 0, bx1 = 0, by1 = 0;
        fx->GetBounds(&bx0, &by0, &bx1, &by1);
        outVals.insert(outVals.end(), {bx0, by0, bx1, by1, fx->GetScale()});

        const float testPts[][2] = {{-0.1f, 5.0f}, {5.0f, -0.1f}, {0.0f, 0.0f}, {25.0f, 15.0f},
                                    {50.0f, 40.0f}, {50.1f, 10.0f}, {10.0f, 40.1f}};
        for (const auto &p : testPts) outInts.push_back(fx->Contains(p[0], p[1]) ? 1u : 0u);

        const float samplePts[][2] = {{0.0f, 0.0f}, {10.0f, 10.0f}, {13.5f, 17.25f}, {27.8f, 19.1f}, {30.0f, 20.0f}};
        for (const auto &p : samplePts) {
            outVals.push_back(fx->GetHeight(p[0], p[1]));
            fx::Vector3 n{};
            fx->GetNormal(&n, p[0], p[1]);
            outVals.insert(outVals.end(), {n.x, n.y, n.z});
        }

        const float *vp = nullptr, *np = nullptr, *tp = nullptr;
        int32_t cs = 0, rs = 0;
        td->GetGrid(&vp, &np, &tp, &cs, &rs);
        outInts.push_back(vp == t->mPositions.data()->v ? 1u : 0u);
        outInts.push_back(np == t->mNormals.data()->v ? 1u : 0u);
        outInts.push_back(tp == t->mTexCoords.data()->v ? 1u : 0u);
        outInts.push_back(static_cast<uint32_t>(cs));
        outInts.push_back(static_cast<uint32_t>(rs));
        td->GetGrid(nullptr, nullptr, nullptr, &cs, &rs);
        outInts.push_back(static_cast<uint32_t>(rs));

        // Verify GetGrid after Shutdown() (vectors cleared with capacity > 0: still returns non-null buffer pointer).
        t->mInitialized = true;
        it->Shutdown();
        const float *vp2 = nullptr, *np2 = nullptr, *tp2 = nullptr;
        td->GetGrid(&vp2, &np2, &tp2, &cs, &rs);
        outInts.push_back(vp2 != nullptr ? 1u : 0u);
        outInts.push_back(np2 != nullptr ? 1u : 0u);
        outInts.push_back(tp2 != nullptr ? 1u : 0u);
        PlantGrid(t, 5, 4, 10.0f, 3.25f);

        BoundBox cb{}, fullB{};
        const int32_t cells[4] = {1, 0, 3, 2};
        td->GetCellsBound(cells, &cb);
        td->GetBound(&fullB);
        outVals.insert(outVals.end(), {cb.min.x, cb.min.y, cb.min.z, cb.max.x, cb.max.y, cb.max.z, fullB.min.x,
                                       fullB.min.y, fullB.min.z, fullB.max.x, fullB.max.y, fullB.max.z});

        static_cast<cIGZUnknown *>(static_cast<rz::cRZUnknown *>(t))->AddRef();
        static_cast<cIGZUnknown *>(static_cast<rz::cRZUnknown *>(t))->Release();
    };

    std::vector<float> origF, oursF;
    std::vector<uint32_t> origI, oursI;
    runSide(false, origF, origI);
    runSide(true, oursF, oursI);

    if (origI != oursI || origF.size() != oursF.size()) {
        ctx.Fail("GridEffectMapAndData int/size mismatch");
    } else {
        for (size_t i = 0; i < origF.size(); ++i) {
            if (!(std::fabs(origF[i] - oursF[i]) <= 1e-5f)) {
                ctx.Fail("GridEffectMapAndData float[%zu]: orig=%g ours=%g", i, origF[i], oursF[i]);
                break;
            }
        }
    }
    ++ctx.cases;
}

// ---- Test 4: HideTriangle (0x2a0790), RemoveTriangleFromSubset (0x2a29f0), ShowTriangle (0x2a2c00),
//              RebuildTriangleSubsets (0x2a2320), HandleTerrainTypeChanged (0x29ff40), DoMessage (0x29fda0) ----
DIFF_TEST(NHoodTerrain_TrianglesAndMessages, 0x29fda0)
{
    CommonPatches patches;
    svcfx::AllocatorScope allocScope;

    auto runSide = [&](bool ours, CallLog &log) {
        gLog = &log;
        ResetCounters();
        Terrain *t = ours ? CreateOursTerrain() : CreateOrigTerrain(ctx);
        gActiveBase = t;
        PlantGrid(t, 4, 3, 10.0f, 2.0f);
        t->mTerrain.Assign(reinterpret_cast<cITSNHoodTerrain *>(&gTSTerrain));
        t->mTerrainNode.Assign(reinterpret_cast<nGZSceneGraph::cICompositionTreeNode *>(&gTransformNode));
        t->mWaterShapeRefNode.Assign(reinterpret_cast<nGZSceneGraph::cIShapeRefNode *>(&gWaterShapeRef));

        const uint32_t triCount = t->mTileWidth * t->mTileHeight * 2;
        t->mTriangleFlags.assign(triCount, 0);
        t->mTriangleSubsets.resize(triCount);

        for (int s = 0; s < 4; ++s) {
            auto *sub = ::new Subset();
            sub->AddRef();
            sub->mTriangles = {0, 1, 2};
            sub->mIndices = {10, 11, 12, 20, 21, 22, 30, 31, 32};
            t->mSubsets.push_back(sub);
        }
        t->mLevelSubsets[0] = {0};
        t->mLevelSubsets[1] = {1};
        t->mLevelSubsets[2] = {2};
        t->mTriangleSubsets[1] = {3};
        t->mSubsetMap[42] = 3;

        auto *it = static_cast<ITerrain *>(t);
        auto *mt = static_cast<cIGZMessageTarget2 *>(t);

        const TriCoord c1{0, 0, 1};
        t->mDirty = false;
        it->HideTriangle(&c1);
        log.Add("hide1:flag=%u,dirty=%u,sub0=%zu,idx0=%zu,sub3=%zu,extra=%zu", t->mTriangleFlags[1], t->mDirty ? 1u : 0u,
                t->mSubsets[0]->mTriangles.size(), t->mSubsets[0]->mIndices.size(), t->mSubsets[3]->mTriangles.size(),
                t->mTriangleSubsets[1].size());
        t->mDirty = false;
        it->HideTriangle(&c1);
        log.Add("hide1_again:dirty=%u", t->mDirty ? 1u : 0u);

        const TriCoord c0{0, 0, 0};
        it->ShowTriangle(&c0);
        log.Add("show0_noop:dirty=%u", t->mDirty ? 1u : 0u);
        it->ShowTriangle(&c1);
        log.Add("show1:flag=%u,dirty=%u", t->mTriangleFlags[1], t->mDirty ? 1u : 0u);

        t->mTriangleFlags[2] = 1;
        log.Add("domsg_null=%u", mt->DoMessage(nullptr) ? 1u : 0u);

        gMsg.qiStandard = false;
        log.Add("domsg_nonstd=%u", mt->DoMessage(&gMsg) ? 1u : 0u);
        gMsg.qiStandard = true;

        gMsg.type = 0x6c09445c; gMsg.d1 = 2; gMsg.d2 = 1;
        const bool okH = mt->DoMessage(&gMsg);
        log.Add("domsg_h=%u,z=%.2f", okH ? 1u : 0u, t->mPositions[4 * 1 + 2].v[2]);

        gMsg.type = 0x2bfb06fa; gMsg.d1 = 0; gMsg.d2 = 0; gMsg.d3 = 0;
        const bool okHide = mt->DoMessage(&gMsg);
        log.Add("domsg_hide=%u,f0=%u", okHide ? 1u : 0u, t->mTriangleFlags[0]);

        gMsg.type = 0x0bfb0707; gMsg.d1 = 0; gMsg.d2 = 0; gMsg.d3 = 0;
        const bool okShow = mt->DoMessage(&gMsg);
        log.Add("domsg_show=%u,f0=%u", okShow ? 1u : 0u, t->mTriangleFlags[0]);

        gMsg.type = 0xac3a02d9;
        t->mDirty = false;
        const bool okType = mt->DoMessage(&gMsg);
        log.Add("domsg_type=%u,dirty=%u,map=%zu", okType ? 1u : 0u, t->mDirty ? 1u : 0u,
                t->mSubsetMap.size());

        gz::AnyBoolean bTrue(1);
        gMsg.type = 0xccbb504f; gMsg.hasData2 = false; gMsg.void2 = &bTrue;
        log.Add("domsg_refl_nohas=%u", mt->DoMessage(&gMsg) ? 1u : 0u);
        gMsg.hasData2 = true;
        const bool okRefl = mt->DoMessage(&gMsg);
        log.Add("domsg_refl_on=%u,refl=%u", okRefl ? 1u : 0u, t->mReflectionEnabled ? 1u : 0u);

        gMsg.type = 0x12345678;
        log.Add("domsg_unk=%u", mt->DoMessage(&gMsg) ? 1u : 0u);

        static_cast<cIGZUnknown *>(static_cast<rz::cRZUnknown *>(t))->AddRef();
        static_cast<cIGZUnknown *>(static_cast<rz::cRZUnknown *>(t))->Release();
        gActiveBase = nullptr;
        gLog = nullptr;
    };

    CallLog origLog, oursLog;
    runSide(false, origLog);
    runSide(true, oursLog);
    CompareLogs(ctx, "TrianglesAndMessages", origLog, oursLog);
    ++ctx.cases;
}

// ---- Test 5: AddLotTerrain (0x29bd30), RemoveLotTerrain (0x2a2a60), BuildLotOutline (0x29f940),
//              BuildLotHighlight (0x29e780), GetRectTerrainMaterials (0x2a01a0) ----
DIFF_TEST(NHoodTerrain_LotsOutlinesAndMaterials, 0x29bd30)
{
    CommonPatches patches;
    svcfx::AllocatorScope allocScope;

    auto runSide = [&](bool ours, CallLog &log) {
        gLog = &log;
        ResetCounters();
        Terrain *t = ours ? CreateOursTerrain() : CreateOrigTerrain(ctx);
        gActiveBase = t;
        PlantGrid(t, 6, 5, 10.0f, 2.0f);
        t->mInitialized = true;
        t->mTerrain.Assign(reinterpret_cast<cITSNHoodTerrain *>(&gTSTerrain));

        nTSSG::NHoodOutlineMaterialSet matSet;
        matSet.mBaseName.FromChar("hl", 2);
        matSet.mMaterialNames.resize(12);
        for (int i = 0; i < 12; ++i) {
            char nb[32];
            std::snprintf(nb, sizeof(nb), "hl_mat_%d", i);
            matSet.mMaterialNames[i].FromChar(nb, static_cast<uint32_t>(std::strlen(nb)));
        }
        t->mOutlineMaterials.push_back(std::move(matSet));

        auto *it = static_cast<ITerrain *>(t);
        cRZString matName("lotMat");

        const Rect oob{-5, 0, -1, 2};
        log.Add("add_oob=%u", it->AddLotTerrain(&oob, 1.0f, matName.AsInterface(), 77));
        // Rect past mTileWidth (5) but <= mVertexWidth (6): must return 0 (clamps against mTileWidth/mTileHeight).
        const Rect pastTile{6, 1, 6, 2};
        log.Add("add_past_tile=%u", it->AddLotTerrain(&pastTile, 1.0f, matName.AsInterface(), 78));
        // Rect extending past last tile edge: clamped to mTileWidth (5) / mTileHeight (4).
        const Rect clampTile{2, 2, 7, 6};
        gFindLotResult = false;
        uint32_t kClamp = it->AddLotTerrain(&clampTile, 0.5f, matName.AsInterface(), 79);
        log.Add("add_clamp_tile=%u", kClamp);
        it->RemoveLotTerrain(kClamp);

        const Rect rGood{1, 1, 3, 3};
        gFindLotResult = true;
        gBuildMeshSucceeds = true;
        uint32_t k1 = it->AddLotTerrain(&rGood, 0.5f, matName.AsInterface(), 42);
        log.Add("add_k1=%u", k1);

        gFindLotResult = false;
        gFailGeomCreate = false;
        gFailMeshCreate = false;
        uint32_t k2 = it->AddLotTerrain(&rGood, 0.5f, matName.AsInterface(), 43);
        log.Add("add_k2=%u", k2);
        gFindLotResult = true;
        gBuildMeshSucceeds = false;
        log.Add("add_failmesh=%u", it->AddLotTerrain(&rGood, 0.5f, matName.AsInterface(), 44));
        gBuildMeshSucceeds = true;

        nGZSceneGraph::cIShapeRefNode *outN = nullptr;
        const Rect rPt{2, 2, 2, 2}, rLineH{1, 2, 4, 2}, rLineV{2, 1, 2, 3}, rBad{0, 0, 9, 2};
        log.Add("out_bad=%u", it->BuildLotOutline(&rBad, 1.0f, false, matName.AsInterface(), &outN) ? 1u : 0u);
        log.Add("out_pt=%u", it->BuildLotOutline(&rPt, 1.0f, true, matName.AsInterface(), &outN) ? 1u : 0u);
        if (outN) outN->Release();
        log.Add("out_lh=%u", it->BuildLotOutline(&rLineH, 1.0f, false, matName.AsInterface(), &outN) ? 1u : 0u);
        if (outN) outN->Release();
        log.Add("out_lv=%u", it->BuildLotOutline(&rLineV, 1.0f, false, matName.AsInterface(), &outN) ? 1u : 0u);
        if (outN) outN->Release();
        log.Add("out_rect=%u", it->BuildLotOutline(&rGood, 1.0f, false, matName.AsInterface(), &outN) ? 1u : 0u);
        if (outN) outN->Release();

        gFailGeomCreate = true;
        log.Add("out_nogeom=%u", it->BuildLotOutline(&rPt, 1.0f, false, matName.AsInterface(), &outN) ? 1u : 0u);
        gFailGeomCreate = false;
        gFailMeshCreate = true;
        log.Add("out_nomesh=%u", it->BuildLotOutline(&rPt, 1.0f, false, matName.AsInterface(), &outN) ? 1u : 0u);
        gFailMeshCreate = false;

        const Rect rDeg{2, 2, 2, 3}, rW1{1, 1, 2, 4}, rW2{1, 1, 3, 4}, rH1{1, 1, 4, 2}, rFull{0, 0, 4, 4};
        log.Add("hl_deg=%u", it->BuildLotHighlight(&rDeg, 0.25f, matName.AsInterface(), &outN) ? 1u : 0u);
        gHighlightMatSetIdx = -1;
        log.Add("hl_noset=%u", it->BuildLotHighlight(&rFull, 0.25f, matName.AsInterface(), &outN) ? 1u : 0u);
        gHighlightMatSetIdx = 0;
        gFailGeomCreate = true;
        log.Add("hl_nogeom=%u", it->BuildLotHighlight(&rFull, 0.25f, matName.AsInterface(), &outN) ? 1u : 0u);
        gFailGeomCreate = false;
        gFailMeshCreate = true;
        log.Add("hl_nomesh=%u", it->BuildLotHighlight(&rFull, 0.25f, matName.AsInterface(), &outN) ? 1u : 0u);
        gFailMeshCreate = false;
        log.Add("hl_w1=%u", it->BuildLotHighlight(&rW1, 0.25f, matName.AsInterface(), &outN) ? 1u : 0u);
        if (outN) outN->Release();
        log.Add("hl_w2=%u", it->BuildLotHighlight(&rW2, 0.25f, matName.AsInterface(), &outN) ? 1u : 0u);
        if (outN) outN->Release();
        log.Add("hl_h1=%u", it->BuildLotHighlight(&rH1, 0.25f, matName.AsInterface(), &outN) ? 1u : 0u);
        if (outN) outN->Release();
        log.Add("hl_full=%u", it->BuildLotHighlight(&rFull, 0.25f, matName.AsInterface(), &outN) ? 1u : 0u);
        if (outN) outN->Release();

        it->RemoveLotTerrain(0);
        it->RemoveLotTerrain(999);
        it->RemoveLotTerrain(k1);
        log.Add("lots_after_rem=%zu", t->mLotTerrainNodes.size());
        t->mInitialized = false;
        it->RemoveLotTerrain(k2);
        log.Add("lots_uninit_rem=%zu", t->mLotTerrainNodes.size());

        *GameAddress<uint32_t>(0xffa400) = 2;
        t->mVariantGridWidth = 3;
        t->mVariantGridHeight = 3;
        t->mVariantGrid = {5, 7, 3, 2, 9, 1, 0, 4, 6};
        gRectTypesToReturn = {1, 2, 3};
        gTypeFlagTable[1] = 3;
        gTypeFlagTable[2] = 2;
        gTypeFlagTable[3] = 4;
        t->mPaintMaterials[(1u << 16) + (9u % 3u)].mMaterialName.FromChar("paint_1", 7);
        t->mPaintMaterials[(2u << 16) + (9u % 2u)].mMaterialName.FromChar("paint_2", 7);

        std::vector<cRZString> mats;
        mats.emplace_back("stale");
        it->GetRectTerrainMaterials(&rBad, &mats);
        log.Add("mats_bad=%zu", mats.size());
        const Rect rMat{2, 2, 4, 3};
        it->GetRectTerrainMaterials(&rMat, &mats);
        log.Add("mats_ok=%zu", mats.size());
        for (const auto &s : mats) log.Add("mat=%s", s.ToChar());

        static_cast<cIGZUnknown *>(static_cast<rz::cRZUnknown *>(t))->AddRef();
        static_cast<cIGZUnknown *>(static_cast<rz::cRZUnknown *>(t))->Release();
        gActiveBase = nullptr;
        gLog = nullptr;
    };

    auto *origOutOfWater = GameAddress<cRZString>(0x10d8e2c);
    uint8_t savedOutOfWater[sizeof(cRZString)];
    std::memcpy(savedOutOfWater, origOutOfWater, sizeof(cRZString));
    ::new (origOutOfWater) cRZString("neighborhood-canvas-outOfWater");

    CallLog origLog, oursLog;
    runSide(false, origLog);
    runSide(true, oursLog);

    origOutOfWater->~cRZString();
    std::memcpy(origOutOfWater, savedOutOfWater, sizeof(cRZString));

    CompareLogs(ctx, "LotsOutlinesAndMaterials", origLog, oursLog);
    ++ctx.cases;
}

// ---- Test 6: Load (0x2a1df0), BuildScene (0x29c020), CreateBuilders (0x29ed20), Update (0x2a1d50),
//              RebuildDirtyLevels (0x2a3460), SetWaterVisible (0x2a0020), SetReflectionEnabled (0x29ff60),
//              CreateReflectionNode (0x29d600), UpdateWaterMaterial (0x29fc50) ----
DIFF_TEST(NHoodTerrain_SceneWaterAndUpdate, 0x29ed20)
{
    CommonPatches patches;
    svcfx::AllocatorScope allocScope;

    auto runSide = [&](bool ours, CallLog &log) {
        gLog = &log;
        ResetCounters();
        gBuildWaterResult = true;
        gBuildSkirtResult = true;
        gHaveOverlay5 = true;
        gHaveOverlay6 = true;
        gHaveSceneMgr = true;

        Terrain *t = ours ? CreateOursTerrain() : CreateOrigTerrain(ctx);
        auto *f0 = static_cast<cIGZUnknown *>(static_cast<rz::cRZUnknown *>(t));
        f0->AddRef();
        gActiveBase = t;
        PlantGrid(t, 4, 3, 10.0f, 4.5f);

        auto *it = static_cast<ITerrain *>(t);

        it->Load();
        log.Add("after_load:cell=%.9g,wl=%.9g,scene=%u,reg=%u,dirty=%u,ov1_s12=%u,b=[%.9g,%.9g,%.9g,%.9g,%.9g,%.9g]",
                t->mCellSize, t->mWaterLevel, t->mSceneInFrame ? 1u : 0u, t->mRegisteredReflectionListener ? 1u : 0u,
                t->mDirty ? 1u : 0u, t->mOverlayNodes[1] ? t->mOverlayNodes[1]->UnidentifiedSlot12() : 99u,
                t->mBound.min.x, t->mBound.min.y, t->mBound.min.z, t->mBound.max.x, t->mBound.max.y, t->mBound.max.z);

        gObservedOv0Node = t->mOverlayNodes[0] ? t->mOverlayNodes[0]->GetNode() : nullptr;
        gObservedOv1Node = t->mOverlayNodes[1] ? t->mOverlayNodes[1]->GetNode() : nullptr;
        it->Update();
        t->mDirty = true;
        it->Update();
        gObservedOv0Node = nullptr;
        gObservedOv1Node = nullptr;
        log.Add("after_upd:dirty=%u", t->mDirty ? 1u : 0u);

        it->SetWaterVisible(true);
        it->SetWaterVisible(false);
        it->SetWaterVisible(true);
        log.Add("water_vis=%u", t->mWaterVisible ? 1u : 0u);

        it->SetReflectionEnabled(false);
        it->SetReflectionEnabled(true);
        log.Add("refl_on=%u,mat=%d", t->mReflectionEnabled ? 1u : 0u, t->mWaterMaterial.mIndex);
        it->SetReflectionEnabled(false);
        log.Add("refl_off=%u,mat=%d,node=%u", t->mReflectionEnabled ? 1u : 0u, t->mWaterMaterial.mIndex,
                t->mReflectionNode ? 1u : 0u);

        t->mInitialized = true;
        it->Shutdown();

        // Also test SetWaterVisible / SetReflectionEnabled when mTerrainNode is null.
        it->SetWaterVisible(false);
        it->SetReflectionEnabled(true);
        it->SetReflectionEnabled(false);
        f0->Release();
        gActiveBase = nullptr;
        gLog = nullptr;
    };

    auto *origLightMat = GameAddress<cRZString>(0x10d8e8c);
    auto *origImpMat = GameAddress<cRZString>(0x10d8eac);
    uint8_t savedLightMat[sizeof(cRZString)], savedImpMat[sizeof(cRZString)];
    std::memcpy(savedLightMat, origLightMat, sizeof(cRZString));
    std::memcpy(savedImpMat, origImpMat, sizeof(cRZString));
    ::new (origLightMat) cRZString("nhoodTerrainLightingMaterial");
    ::new (origImpMat) cRZString("neighborhood-underwater-terrain");

    CallLog origLog, oursLog;
    runSide(false, origLog);
    runSide(true, oursLog);

    origLightMat->~cRZString();
    origImpMat->~cRZString();
    std::memcpy(origLightMat, savedLightMat, sizeof(cRZString));
    std::memcpy(origImpMat, savedImpMat, sizeof(cRZString));

    CompareLogs(ctx, "SceneWaterAndUpdate", origLog, oursLog);
    ++ctx.cases;
}
