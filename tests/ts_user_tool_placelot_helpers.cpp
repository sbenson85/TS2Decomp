// Differential tests for Lane 261221s:
//   - cTSNHoodUserToolBase::SetLotToolDisabled (0x799c83)
//   - cTSUserToolPlaceLotHelpers (src/ts/UserToolsPlaceLotHelpers.cpp, 20 functions):
//     RectContainsPointInclusive (0x5c8b6d), RectsOverlapStrict (0x5cff35), UpdatePreviewScene (0x7aa2ef),
//     CheckRoadEdges (0x7aa64e), HasBlockingOccupant (0x7aa755), ComputeDragOrientation (0x7aa86d),
//     CreatePreviewArrow (0x7aa961), RecordPendingVertexHeight (0x7aaebc), GetEdgeHeight (0x7ab40c),
//     HasLotOverlap (0x7ab54d), IsSlopeTooSteep (0x7ab657), CheckWaterEdge (0x7ab7cd), CanPlaceLot (0x7ab975),
//     PostLotPlacementMessage (0x7abf3f), UpdatePreviewArrow (0x7abfed), PostMoveLotMessage (0x7ac5cf),
//     CancelTool (0x7ac66f), SetRotationCursor (0x7ac84a), ApplyPendingVertexHeights (0x7ac862),
//     CheckAndApplyLotHeights (0x7ac904).
//
// Narrowings (docs/verification.md):
//   - SetLotToolDisabled (0x799c83), PostLotPlacementMessage (0x7abf3f), PostMoveLotMessage (0x7ac5cf),
//     CheckAndApplyLotHeights (0x7ac904), and CanPlaceLot (0x7ab975): bool parameters tested with 0/1 (and 0x100/0x101
//     for low-byte checks where applicable); raw non-{0,1} low bytes are narrowed to bool matching real callers.
//   - CheckWaterEdge (0x7ab7cd): when no edge is enabled, original initializes lastEdge to the rect pointer (UB if
//     ever equal to 0..3); test checks valid stacks where pointer is never 0..3 (both return false).
//   - ComputeDragOrientation (0x7aa86d): original uses add/sub 12582912.0f floor trick (exact for |raw| < 2^22).
//   - UpdatePreviewScene (0x7aa2ef): local static kHousePlacementOK/NotOK are warmed once before AllocationCounter.
//   - UpdatePreviewArrow (0x7abfed) / CreatePreviewArrow (0x7aa961): axis (0x1049ad8..0x1049ae0) and GZCOM director
//     (0x10c9390/0x10c93f4) are saved/restored via RAII.
#include "difftest.h"
#include "game/game.h"
#include "gz/cIGZBuffer.h"
#include "gz/cIGZMessage2Standard.h"
#include "rz/cRZString.h"
#include "sg/cIndexedMeshBuilder.h"
#include "sg/cNHoodTerrain.h"
#include "simantics/ServiceRefVector.h"
#include "ts/UserTools.h"
#include "ts/cTSBaseLotInfo.h"
#include "ts/cTSNHoodRoadOccupant.h"
#include "ts/cTSUserToolPlaceLotBase.h"
#include "ts_services_fixture.h"

#include <array>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <limits>
#include <vector>

namespace {

using difftest::AllocationCounter;

using Ev = std::array<uint32_t, 8>;
std::vector<Ev> gEvents;
std::vector<Ev> gRefEvents;
std::vector<std::string> gStrEvents;

struct TaggedFake {
    void **vt;
    uint32_t tag;
};

void *gWinVT[64];
void *gMsgSrvVT[12];
void *gSceneMgrVT[16];
void *gTerrainFxVT[24];
void *gTerrainVT[48];
void *gHoodVT[64];
void *gOccMgrVT[16];
void *gOccVT[20];
void *gRoadVT[32];
void *gLotVT[24];
void *gBaseLotVT[44];
void *gShapeRefVT[112];
void *gShapeVT[64];
void *gGeomVT[52];
void *gDirVT[16];
void *gComVT[8];
void *gFwVT[8];
void *gStateSvcVT[40];

TaggedFake gWinObj{gWinVT, 1};
TaggedFake gMsgSrvObj{gMsgSrvVT, 2};
TaggedFake gSceneMgrObj{gSceneMgrVT, 3};
TaggedFake gTerrainFxObj{gTerrainFxVT, 4};
TaggedFake gTerrainObj{gTerrainVT, 5};
TaggedFake gHoodObj{gHoodVT, 6};
TaggedFake gOccMgrObj{gOccMgrVT, 7};
TaggedFake gShapeRefObj{gShapeRefVT, 10};
TaggedFake gShapeObj{gShapeVT, 11};
TaggedFake gGeomObj{gGeomVT, 12};
TaggedFake gDirObj{gDirVT, 13};
TaggedFake gComObj{gComVT, 14};
TaggedFake gFwObj{gFwVT, 15};
TaggedFake gStateSvcObj{gStateSvcVT, 16};

TaggedFake gPreviewLotHL{gShapeRefVT, 100};
TaggedFake gEdgeHL0{gShapeRefVT, 110};
TaggedFake gEdgeHL1{gShapeRefVT, 111};
TaggedFake gEdgeHL2{gShapeRefVT, 112};
TaggedFake gEdgeHL3{gShapeRefVT, 113};
TaggedFake gExistingLot{gLotVT, 200};
TaggedFake gOtherLot{gLotVT, 201};
TaggedFake gBaseLot{gBaseLotVT, 210};
TaggedFake gOccA{gOccVT, 300};
TaggedFake gOccB{gOccVT, 301};
TaggedFake gRoadA{gRoadVT, 310};
TaggedFake gRoadB{gRoadVT, 311};

// Configurable fake state (reset per case).
bool gBuildEdgeOk[4] = {true, true, true, true};
bool gBuildLotOk = true;
int gBuildCallIdx = 0;
int gFailGetClassAt = -1;
int gGetClassIdx = 0;
bool gOccIntersectA = false;
bool gOccFlagA = false;
bool gOccIntersectB = false;
bool gOccFlagB = false;
int32_t gOccBoundsA[4] = {0, 0, 1, 1};
int32_t gOccBoundsB[4] = {0, 0, 1, 1};
bool gOccIsRoadA = true;
bool gOccIsRoadB = true;
uint8_t gRoadConnMaskA = 0x03;
uint8_t gRoadConnMaskB = 0x03;
std::vector<cTSNHoodRoadTileCoord> gRoadCornersA;
std::vector<cTSNHoodRoadTileCoord> gRoadCornersB;
std::vector<void *> gOccResult;
bool gOccMgrOk = true;
bool gOccMgrNullOutOk = false;
uint32_t gOverlapMode = 0; // 0=null, 1=existingLot, 2=otherLot, 3=border-only otherLot
int32_t gOverlapRect[4] = {};
int32_t gExistingLotNum = 42;
int32_t gOtherLotNum = 99;
float gWaterLevel = 20.0f;
float gRoadHeight = 25.0f;
bool gUnderWaterGrid = false;
int32_t gUnderWaterX = -1, gUnderWaterY = -1;
float gDefaultHeight = 25.0f;
std::vector<std::tuple<int32_t, int32_t, float>> gHeightOverrides;
bool gBaseGetHeightsOk = true;
std::vector<float> gBaseHeights;
int32_t gBaseW = 2;
int32_t gBaseH = 2;
uint32_t gBaseRot = 0;
bool gAlignOk = true;

uint32_t Bits(float f)
{
    uint32_t u = 0;
    std::memcpy(&u, &f, 4);
    return u;
}

float LookupHeight(int32_t x, int32_t y)
{
    for (const auto &t : gHeightOverrides) {
        if (std::get<0>(t) == x && std::get<1>(t) == y) {
            return std::get<2>(t);
        }
    }
    return gDefaultHeight;
}

// Genuine compiler-emitted virtual-base fake for nGZSceneGraph::cIIndexedMeshBuilder.
struct FakeMeshBuilder : public nGZSceneGraph::cIIndexedMeshBuilder {
    uint32_t mRefCount = 0;
    bool QueryInterface(uint32_t iid, void **out) override
    {
        gEvents.push_back({900, iid});
        *out = nullptr;
        return false;
    }
    uint32_t AddRef() override { gRefEvents.push_back({1, 50}); return ++mRefCount; }
    uint32_t Release() override { gRefEvents.push_back({2, 50}); return mRefCount ? --mRefCount : 0; }
    void OnEvent(uint32_t, uint32_t, void *, cIGZUnknown *) override {}
    bool OnQuery(uint32_t, uint32_t, void *) override { return false; }
    void NotifyListeners(uint32_t, uint32_t, void *) override {}
    bool AskListeners(uint32_t, uint32_t, void *) override { return false; }
    void SetAttribute(uint32_t, uint32_t, const nGZEvent::cAttributeValue *) override {}
    void Connect(uint32_t, cIGZUnknown *, uint32_t) override {}
    void Disconnect(uint32_t, cIGZUnknown *, uint32_t) override {}
    void GetAttribute(nGZEvent::cAttributeValue *, uint32_t, uint32_t) override {}
    uint32_t IsActive() override { return 0; }
    uint32_t GetEventCount() override { return 0; }
    nGZEvent::cAttributeIDRange GetEventIds() override { return {}; }
    nGZEvent::cEventAttribute GetEventAttribute(uint32_t) override { return {}; }
    nGZEvent::cIAbstractBehaviorType *SetListener(nGZEvent::cIAbstractBehaviorType *) override { return nullptr; }
    void Build(nGZSceneGraph::cIGeometryDataContainer *) override {}
    const char *GetName() override { return "FakeMesh"; }
    void Reset(bool keep) override { gEvents.push_back({901, keep ? 1u : 0u}); }
    void Finish() override { gEvents.push_back({902}); }
    void SetTransform(const AffineTransform3 *) override {}
    void AddPositions(uint32_t, const float *) override {}
    void AddNormals(uint32_t, const float *) override {}
    void AddTexCoords(uint32_t, const float *, uint32_t) override {}
    void AddColours(uint32_t, const float *, uint32_t) override {}
    void AddUnidentified78(uint32_t, const uint32_t *) override {}
    void AddUnidentified84(uint32_t, const uint32_t *) override {}
    void AddPosition(const float *p) override { gEvents.push_back({903, Bits(p[0]), Bits(p[1]), Bits(p[2])}); }
    void AddNormal(const float *n) override { gEvents.push_back({904, Bits(n[0]), Bits(n[1]), Bits(n[2])}); }
    void AddTexCoord(const float *uv, uint32_t set) override
    {
        gEvents.push_back({905, Bits(uv[0]), Bits(uv[1]), set});
    }
    void AddColour(const float *, uint32_t) override {}
    void SetBoneCount(uint32_t) override {}
    void SetBoneData(uint32_t, const void *) override {}
    void AddInfluences(uint32_t, uint32_t, const uint32_t *, const float *) override {}
    void AddInfluence(uint32_t, uint32_t, float) override {}
    void SetMorphTargetCount(uint32_t) override {}
    void SetMorphNames(uint32_t, const char *, const char *) override {}
    void AddMorphPositions(uint32_t, uint32_t, const float *) override {}
    void AddMorphNormals(uint32_t, uint32_t, const float *) override {}
    void SetMorphPositions(uint32_t, uint32_t, const float *, const int32_t *) override {}
    void SetMorphNormals(uint32_t, uint32_t, const float *, const int32_t *) override {}
    void AddMorphPosition(uint32_t, int32_t, const float *) override {}
    void AddMorphNormal(uint32_t, int32_t, const float *) override {}
    void AddMorphPositionAbsolute(uint32_t, int32_t, const float *) override {}
    void AddMorphNormalRaw(uint32_t, int32_t, const float *) override {}
    void SetGroupName(const char *s) override
    {
        gEvents.push_back({906});
        gStrEvents.emplace_back(s ? s : "");
    }
    void MarkUnknown() override { gEvents.push_back({907}); }
    void CommitGroup() override { gEvents.push_back({908}); }
    void AddPositionIndices(uint32_t, const uint32_t *, int32_t) override {}
    void AddNormalIndices(uint32_t, const uint32_t *, int32_t) override {}
    void AddTexCoordIndices(uint32_t, const uint32_t *, uint32_t, int32_t) override {}
    void AddColourIndices(uint32_t, const uint32_t *, uint32_t, int32_t) override {}
    void AddIndices(uint8_t, uint32_t, const uint32_t *, int32_t) override {}
    void AddPositionIndex(uint32_t i) override { gEvents.push_back({909, i}); }
    void AddNormalIndex(uint32_t i) override { gEvents.push_back({910, i}); }
    void AddTexCoordIndex(uint32_t i, uint32_t set) override { gEvents.push_back({911, i, set}); }
    void AddColourIndex(uint32_t, uint32_t) override {}
    void AddIndex(uint8_t, uint32_t) override {}
    bool IsCollecting() override { return false; }
    bool GetUnknown() override { return false; }
    uint32_t CountBones() override { return 0; }
    uint32_t CountMorphTargets() override { return 0; }
    uint32_t CountPositions() override { return 0; }
    uint32_t CountNormals() override { return 0; }
    uint32_t CountTexCoords(uint32_t) override { return 0; }
    uint32_t CountColours(uint32_t) override { return 0; }
};
FakeMeshBuilder gFakeMesh;

// ---- Fake slot callbacks ---------------------------------------------------------------------------------------

void __fastcall FAddRef(TaggedFake *s, void *) { gRefEvents.push_back({1, s->tag}); }
uint32_t __fastcall FRelease(TaggedFake *s, void *) { gRefEvents.push_back({2, s->tag}); return 0; }
void __fastcall FWinSetCursor(TaggedFake *, void *, uint32_t id) { gEvents.push_back({10, id}); }
void __fastcall FWinSetAccel(TaggedFake *, void *, uint32_t id) { gEvents.push_back({11, id}); }

bool __fastcall FMsgSend(TaggedFake *, void *, cIGZMessage2Standard *msg)
{
    gEvents.push_back({20, msg->GetType(), msg->GetData1(), msg->GetData2(), msg->GetData3(), msg->GetData4()});
    return true;
}
bool __fastcall FMsgPost(TaggedFake *, void *, cIGZMessage2Standard *msg, bool urgent)
{
    gEvents.push_back({21, msg->GetType(), msg->GetData1(), msg->GetData2(), urgent ? 1u : 0u});
    return true;
}
void __fastcall FSceneAdd(TaggedFake *, void *, TaggedFake *node)
{
    gEvents.push_back({30, node ? node->tag : 0u});
}
void __fastcall FSceneRem(TaggedFake *, void *, TaggedFake *node)
{
    gEvents.push_back({31, node ? node->tag : 0u});
}
bool __fastcall FBuildOutline(TaggedFake *, void *, const nTSSG::NHoodTerrainRect *rect, float offset, uint8_t rot,
                              const cIGZString *mat, void **outNode)
{
    const bool isEdge = (gBuildCallIdx < 4 && !gBuildEdgeOk[gBuildCallIdx]) ? false : true;
    gEvents.push_back({40, static_cast<uint32_t>(rect->minX), static_cast<uint32_t>(rect->minY),
                       static_cast<uint32_t>(rect->maxX), static_cast<uint32_t>(rect->maxY), Bits(offset), rot});
    gStrEvents.emplace_back(mat ? mat->Data() : "");
    ++gBuildCallIdx;
    if (mat && std::strncmp(mat->Data(), "house", 5) == 0) {
        if (gBuildLotOk) {
            *outNode = &gPreviewLotHL;
            return true;
        }
        *outNode = nullptr;
        return false;
    }
    if (isEdge) {
        TaggedFake *edges[4] = {&gEdgeHL0, &gEdgeHL1, &gEdgeHL2, &gEdgeHL3};
        *outNode = edges[rot & 3];
        return true;
    }
    *outNode = nullptr;
    return false;
}
float __fastcall FTerrainGetHeight(TaggedFake *, void *, int32_t x, int32_t y)
{
    gEvents.push_back({50, static_cast<uint32_t>(x), static_cast<uint32_t>(y)});
    return LookupHeight(x, y);
}
float __fastcall FTerrainGetInterp(TaggedFake *, void *, float x, float y)
{
    gEvents.push_back({51, Bits(x), Bits(y)});
    return 12.25f;
}
void __fastcall FTerrainSetHeight(TaggedFake *, void *, uint32_t x, uint32_t y, float h, bool notify)
{
    gEvents.push_back({52, x, y, Bits(h), notify ? 1u : 0u});
}
float __fastcall FTerrainWater(TaggedFake *, void *)
{
    gEvents.push_back({53});
    return gWaterLevel;
}
bool __fastcall FTerrainUnderWater(TaggedFake *, void *, uint32_t x, uint32_t y)
{
    gEvents.push_back({54, x, y});
    return gUnderWaterGrid && (static_cast<int32_t>(x) == gUnderWaterX && static_cast<int32_t>(y) == gUnderWaterY);
}
void *__fastcall FHoodOverlap(TaggedFake *, void *, const int32_t *rect)
{
    gEvents.push_back({60, static_cast<uint32_t>(rect[0]), static_cast<uint32_t>(rect[1]),
                       static_cast<uint32_t>(rect[2]), static_cast<uint32_t>(rect[3])});
    if (gOverlapMode == 1) return &gExistingLot;
    if (gOverlapMode == 2) return &gOtherLot;
    if (gOverlapMode == 3) {
        if (rect[0] == gOverlapRect[0] && rect[1] == gOverlapRect[1] &&
            rect[2] == gOverlapRect[2] && rect[3] == gOverlapRect[3]) {
            return &gOtherLot;
        }
        return (rect[2] - rect[0] == 1 && rect[3] - rect[1] == 1 &&
                rect[0] == gOverlapRect[0] && rect[1] == gOverlapRect[1])
                   ? &gOtherLot
                   : nullptr;
    }
    return nullptr;
}
bool __fastcall FOccMgrFind(TaggedFake *, void *, const int32_t *rect, uint8_t mask, ServiceRefVector *out)
{
    gEvents.push_back({70, static_cast<uint32_t>(rect[0]), static_cast<uint32_t>(rect[1]),
                       static_cast<uint32_t>(rect[2]), static_cast<uint32_t>(rect[3]), mask, out ? 1u : 0u});
    if (!out) {
        return gOccMgrNullOutOk;
    }
    out->ReleaseAndFree();
    if (!gOccMgrOk) return false;
    for (void *p : gOccResult) {
        out->PushBack(p);
    }
    return true;
}
void __fastcall FOccTileBounds(TaggedFake *s, void *, int32_t *out)
{
    gEvents.push_back({71, s->tag});
    std::memcpy(out, s->tag == 300 ? gOccBoundsA : gOccBoundsB, 16);
}
bool __fastcall FOccIntersects(TaggedFake *s, void *, const float *mn, const float *mx)
{
    gEvents.push_back({72, s->tag, Bits(mn[0]), Bits(mn[1]), Bits(mx[0]), Bits(mx[1])});
    return s->tag == 300 ? gOccIntersectA : gOccIntersectB;
}
bool __fastcall FOccFlag(TaggedFake *s, void *)
{
    gEvents.push_back({73, s->tag});
    return s->tag == 300 ? gOccFlagA : gOccFlagB;
}
bool __fastcall FOccQI(TaggedFake *s, void *, uint32_t iid, void **out)
{
    gEvents.push_back({74, s->tag, iid});
    const bool isRoad = (s->tag == 300) ? gOccIsRoadA : gOccIsRoadB;
    if (iid == cITSNHoodRoadOccupant::kIid && isRoad) {
        *out = (s->tag == 300) ? &gRoadA : &gRoadB;
        gRefEvents.push_back({1, s->tag == 300 ? 310u : 311u});
        return true;
    }
    *out = nullptr;
    return false;
}
bool __fastcall FRoadHasConn(TaggedFake *s, void *, uint32_t side)
{
    gEvents.push_back({75, s->tag, side});
    const uint8_t m = (s->tag == 310) ? gRoadConnMaskA : gRoadConnMaskB;
    return (m & (1u << side)) != 0;
}
void __fastcall FRoadCorners(TaggedFake *s, void *, const cTSNHoodRoadTileCoord *tile,
                             cTSNHoodRoadTileCoordVector *out)
{
    gEvents.push_back({76, s->tag, static_cast<uint32_t>(tile->mX), static_cast<uint32_t>(tile->mY)});
    out->clear();
    const auto &src = (s->tag == 310) ? gRoadCornersA : gRoadCornersB;
    for (const auto &c : src) {
        out->push_back(c);
    }
}
void *__fastcall FLotGetBase(TaggedFake *, void *)
{
    gEvents.push_back({80});
    return &gBaseLot;
}
int32_t __fastcall FLotGetNum(TaggedFake *s, void *)
{
    gEvents.push_back({81, s->tag});
    return s->tag == 200 ? gExistingLotNum : gOtherLotNum;
}
void __fastcall FBaseGetSize(TaggedFake *, void *, int32_t *w, int32_t *h)
{
    *w = gBaseW;
    *h = gBaseH;
    gEvents.push_back({82, static_cast<uint32_t>(gBaseW), static_cast<uint32_t>(gBaseH)});
}
uint32_t __fastcall FBaseGetRot(TaggedFake *, void *)
{
    gEvents.push_back({83, gBaseRot});
    return gBaseRot;
}
float __fastcall FBaseGetRoadH(TaggedFake *, void *)
{
    gEvents.push_back({84, Bits(gRoadHeight)});
    return gRoadHeight;
}
bool __fastcall FBaseGetHeights(TaggedFake *, void *, LotHeightVector *out)
{
    gEvents.push_back({85});
    out->clear();
    if (!gBaseGetHeightsOk) return false;
    for (float f : gBaseHeights) out->push_back(f);
    return true;
}
void __fastcall FShapeRefSetPos(TaggedFake *, void *, const float *p)
{
    gEvents.push_back({90, Bits(p[0]), Bits(p[1]), Bits(p[2])});
}
void __fastcall FShapeRefSetRot(TaggedFake *, void *, const float *q)
{
    gEvents.push_back({91, Bits(q[0]), Bits(q[1]), Bits(q[2]), Bits(q[3])});
}
void __fastcall FShapeRefAddShape(TaggedFake *, void *, TaggedFake *sh)
{
    gEvents.push_back({92, sh ? sh->tag : 0u});
}
void __fastcall FShapeAddPart(TaggedFake *, void *, TaggedFake *part, int32_t lod)
{
    gEvents.push_back({93, part ? part->tag : 0u, static_cast<uint32_t>(lod)});
}
uint32_t __fastcall FShapeBindMat(TaggedFake *, void *, const char *mat, const char *sub)
{
    gEvents.push_back({94});
    gStrEvents.emplace_back(mat ? mat : "");
    gStrEvents.emplace_back(sub ? sub : "");
    return 1;
}
void __fastcall FGeomAddPart(TaggedFake *, void *, void *builder)
{
    auto *const expected = static_cast<nGZSceneGraph::cIGeometryBuilder *>(&gFakeMesh);
    gEvents.push_back({95, builder == expected ? 1u : 0u});
}
bool __fastcall FFwGetSvc(TaggedFake *, void *, uint32_t, uint32_t, void **out)
{
    *out = &gStateSvcObj;
    return true;
}
void *__fastcall FStateGetSceneMgr(TaggedFake *, void *)
{
    return nullptr;
}
void *__fastcall FDirGetFw(TaggedFake *, void *)
{
    return &gComObj;
}
uint32_t __fastcall FComGetClass(TaggedFake *, void *, uint32_t clsid, uint32_t iid, void **out)
{
    gEvents.push_back({96, clsid, iid});
    const int idx = gGetClassIdx++;
    if (idx == gFailGetClassAt) {
        *out = nullptr;
        return 0x100u; // non-zero upper byte with al=0 to verify callers test low byte only
    }
    if (clsid == 0x65245517u) { *out = &gShapeRefObj; return 1u; }
    if (clsid == 0xfc6eb1f7u) { *out = &gShapeObj; return 1u; }
    if (clsid == 0x7ba3838cu) { *out = &gGeomObj; return 1u; }
    if (clsid == 0x9bffc10du) { *out = static_cast<nGZSceneGraph::cIIndexedMeshBuilder *>(&gFakeMesh); return 1u; }
    *out = nullptr;
    return 0u;
}

bool __fastcall FSelfAlign(void *, void *, const int32_t *rect, bool skipFlatten)
{
    gEvents.push_back({97, static_cast<uint32_t>(rect[0]), static_cast<uint32_t>(rect[1]),
                       static_cast<uint32_t>(rect[2]), static_cast<uint32_t>(rect[3]), skipFlatten ? 1u : 0u});
    return gAlignOk;
}
bool __fastcall FSelfValidTile(void *, void *, uint32_t x, uint32_t y)
{
    gEvents.push_back({98, x, y});
    return x < 100 && y < 100;
}

void *gToolVT[44];
bool gTablesInit = false;

void InitFakes(difftest::Context &ctx)
{
    if (gTablesInit) return;
    gTablesInit = true;
    gEvents.reserve(512);
    gRefEvents.reserve(256);
    gStrEvents.reserve(64);
    auto fillRef = [](void **vt, size_t n) {
        for (size_t i = 0; i < n; ++i) vt[i] = nullptr;
        vt[1] = reinterpret_cast<void *>(&FAddRef);
        vt[2] = reinterpret_cast<void *>(&FRelease);
    };
    fillRef(gWinVT, 64);
    gWinVT[17] = reinterpret_cast<void *>(&FWinSetCursor);
    gWinVT[46] = reinterpret_cast<void *>(&FWinSetAccel);
    fillRef(gMsgSrvVT, 12);
    gMsgSrvVT[3] = reinterpret_cast<void *>(&FMsgSend);
    gMsgSrvVT[4] = reinterpret_cast<void *>(&FMsgPost);
    fillRef(gSceneMgrVT, 16);
    gSceneMgrVT[7] = reinterpret_cast<void *>(&FSceneAdd);
    gSceneMgrVT[9] = reinterpret_cast<void *>(&FSceneRem);
    fillRef(gTerrainFxVT, 24);
    gTerrainFxVT[13] = reinterpret_cast<void *>(&FBuildOutline);
    fillRef(gTerrainVT, 48);
    gTerrainVT[8] = reinterpret_cast<void *>(&FTerrainSetHeight);
    gTerrainVT[10] = reinterpret_cast<void *>(&FTerrainGetHeight);
    gTerrainVT[11] = reinterpret_cast<void *>(&FTerrainGetInterp);
    gTerrainVT[16] = reinterpret_cast<void *>(&FTerrainWater);
    gTerrainVT[37] = reinterpret_cast<void *>(&FTerrainUnderWater);
    fillRef(gHoodVT, 64);
    gHoodVT[59] = reinterpret_cast<void *>(&FHoodOverlap);
    fillRef(gOccMgrVT, 16);
    gOccMgrVT[10] = reinterpret_cast<void *>(&FOccMgrFind);
    fillRef(gOccVT, 20);
    gOccVT[0] = reinterpret_cast<void *>(&FOccQI);
    gOccVT[8] = reinterpret_cast<void *>(&FOccTileBounds);
    gOccVT[9] = reinterpret_cast<void *>(&FOccIntersects);
    gOccVT[13] = reinterpret_cast<void *>(&FOccFlag);
    fillRef(gRoadVT, 32);
    gRoadVT[18] = reinterpret_cast<void *>(&FRoadHasConn);
    gRoadVT[26] = reinterpret_cast<void *>(&FRoadCorners);
    fillRef(gLotVT, 24);
    gLotVT[4] = reinterpret_cast<void *>(&FLotGetBase);
    gLotVT[18] = reinterpret_cast<void *>(&FLotGetNum);
    fillRef(gBaseLotVT, 44);
    gBaseLotVT[5] = reinterpret_cast<void *>(&FBaseGetSize);
    gBaseLotVT[10] = reinterpret_cast<void *>(&FBaseGetRot);
    gBaseLotVT[12] = reinterpret_cast<void *>(&FBaseGetRoadH);
    gBaseLotVT[16] = reinterpret_cast<void *>(&FBaseGetHeights);
    fillRef(gShapeRefVT, 112);
    gShapeRefVT[64] = reinterpret_cast<void *>(&FShapeRefSetPos);
    gShapeRefVT[65] = reinterpret_cast<void *>(&FShapeRefSetRot);
    gShapeRefVT[94] = reinterpret_cast<void *>(&FShapeRefAddShape);
    fillRef(gShapeVT, 64);
    gShapeVT[34] = reinterpret_cast<void *>(&FShapeBindMat);
    gShapeVT[41] = reinterpret_cast<void *>(&FShapeAddPart);
    fillRef(gGeomVT, 52);
    gGeomVT[32] = reinterpret_cast<void *>(&FGeomAddPart);
    fillRef(gDirVT, 16);
    gDirVT[12] = reinterpret_cast<void *>(&FDirGetFw);
    fillRef(gComVT, 8);
    gComVT[3] = reinterpret_cast<void *>(&FComGetClass);
    gComVT[4] = reinterpret_cast<void *>(&FDirGetFw);
    fillRef(gFwVT, 8);
    gFwVT[5] = reinterpret_cast<void *>(&FFwGetSvc);
    fillRef(gStateSvcVT, 40);
    gStateSvcVT[33] = reinterpret_cast<void *>(&FStateGetSceneMgr);

    std::memcpy(gToolVT, ctx.image.At(cTSUserToolPlaceLotBase::kVTable), sizeof(gToolVT));
    gToolVT[21] = reinterpret_cast<void *>(&FSelfValidTile);
    gToolVT[38] = reinterpret_cast<void *>(&FSelfAlign);
}

struct GlobalsScope {
    void *savedMsgSrv;
    void *savedSceneMgr;
    void *savedStateSvc;
    void *savedFw;
    uint8_t savedDir[0x64];
    int savedDirGuard;
    float savedAxis[3];
    float savedMaxSlope;
    uint8_t savedStrs[0x80];
    GlobalsScope(bool nullSceneMgr = false)
    {
        savedMsgSrv = *GameAddress<void *>(0x10f519c);
        savedSceneMgr = *GameAddress<void *>(0x10cc460);
        savedStateSvc = *GameAddress<void *>(0x10cc458);
        savedFw = *GameAddress<void *>(0x10c9378);
        std::memcpy(savedDir, GameAddress<void>(0x10c9390), sizeof(savedDir));
        savedDirGuard = *GameAddress<int>(0x10c93f4);
        savedAxis[0] = *GameAddress<float>(0x1049ad8);
        savedAxis[1] = *GameAddress<float>(0x1049adc);
        savedAxis[2] = *GameAddress<float>(0x1049ae0);
        savedMaxSlope = *GameAddress<float>(0x1049aa8);
        std::memcpy(savedStrs, GameAddress<void>(0x10deefc), sizeof(savedStrs));
        new (GameAddress<cRZString>(0x10deefc)) cRZString("housePlacementOKHighlight");
        new (GameAddress<cRZString>(0x10def1c)) cRZString("housePlacementNotOKHighlight");
        new (GameAddress<cRZString>(0x10def3c)) cRZString("roadIndicatorOK");
        new (GameAddress<cRZString>(0x10def5c)) cRZString("roadIndicatorNotOK");
        *GameAddress<void *>(0x10f519c) = &gMsgSrvObj;
        *GameAddress<void *>(0x10cc460) = nullSceneMgr ? nullptr : &gSceneMgrObj;
        *GameAddress<void *>(0x10cc458) = nullSceneMgr ? nullptr : &gStateSvcObj;
        *GameAddress<void *>(0x10c9378) = &gFwObj;
        *GameAddress<int>(0x10c93f4) = 1;
        std::memcpy(GameAddress<void>(0x10c9390), &gDirObj, sizeof(void *));
    }
    ~GlobalsScope()
    {
        GameAddress<cRZString>(0x10def5c)->~cRZString();
        GameAddress<cRZString>(0x10def3c)->~cRZString();
        GameAddress<cRZString>(0x10def1c)->~cRZString();
        GameAddress<cRZString>(0x10deefc)->~cRZString();
        std::memcpy(GameAddress<void>(0x10deefc), savedStrs, sizeof(savedStrs));
        *GameAddress<void *>(0x10f519c) = savedMsgSrv;
        *GameAddress<void *>(0x10cc460) = savedSceneMgr;
        *GameAddress<void *>(0x10cc458) = savedStateSvc;
        *GameAddress<void *>(0x10c9378) = savedFw;
        std::memcpy(GameAddress<void>(0x10c9390), savedDir, sizeof(savedDir));
        *GameAddress<int>(0x10c93f4) = savedDirGuard;
        *GameAddress<float>(0x1049ad8) = savedAxis[0];
        *GameAddress<float>(0x1049adc) = savedAxis[1];
        *GameAddress<float>(0x1049ae0) = savedAxis[2];
        *GameAddress<float>(0x1049aa8) = savedMaxSlope;
    }
};

struct RawTool {
    alignas(16) uint8_t bytes[sizeof(cTSUserToolPlaceLotBase)];
    void Init()
    {
        std::memset(bytes, 0, sizeof(bytes));
        const void *vt = gToolVT;
        std::memcpy(bytes, &vt, 4);
        auto *t = Get();
        t->mSceneGraphWin = reinterpret_cast<cITSWinSceneGraph *>(&gWinObj);
        t->mPlaceNeighborhood = reinterpret_cast<cITSNeighborhood *>(&gHoodObj);
        t->mPlaceTerrain = reinterpret_cast<cITSNHoodTerrain *>(&gTerrainObj);
        t->mOccupantMgr = reinterpret_cast<cIGZUnknown *>(&gOccMgrObj);
        t->mTerrainFx = reinterpret_cast<cIGZUnknown *>(&gTerrainFxObj);
        t->mPreview.mOrientation = -1;
    }
    cTSUserToolPlaceLotBase *Get() { return reinterpret_cast<cTSUserToolPlaceLotBase *>(bytes); }
};

void ResetCase()
{
    gEvents.clear();
    gRefEvents.clear();
    gStrEvents.clear();
    gBuildCallIdx = 0;
    for (bool &b : gBuildEdgeOk) b = true;
    gBuildLotOk = true;
    gFailGetClassAt = -1;
    gGetClassIdx = 0;
    gOccIntersectA = gOccIntersectB = false;
    gOccFlagA = gOccFlagB = false;
    gOccIsRoadA = gOccIsRoadB = true;
    gRoadConnMaskA = gRoadConnMaskB = 0x03;
    gRoadCornersA.clear();
    gRoadCornersB.clear();
    gOccResult.clear();
    gOccMgrOk = true;
    gOccMgrNullOutOk = false;
    gOverlapMode = 0;
    gWaterLevel = 20.0f;
    gRoadHeight = 25.0f;
    gUnderWaterGrid = false;
    gDefaultHeight = 25.0f;
    gHeightOverrides.clear();
    gBaseGetHeightsOk = true;
    gBaseHeights.clear();
    gBaseW = 2;
    gBaseH = 2;
    gBaseRot = 0;
    gAlignOk = true;
}

} // namespace

// ---- Tests -----------------------------------------------------------------------------------------------------

DIFF_TEST(placelot_set_lot_tool_disabled, 0x799c83)
{
    InitFakes(ctx);
    for (int hasWin = 0; hasWin < 2; ++hasWin) {
        for (int dis = 0; dis < 2; ++dis) {
            RawTool a, b;
            a.Init(); b.Init();
            auto *ta = reinterpret_cast<cTSNHoodUserToolBase *>(a.bytes);
            auto *tb = reinterpret_cast<cTSNHoodUserToolBase *>(b.bytes);
            if (!hasWin) { ta->mSceneGraphWin = nullptr; tb->mSceneGraphWin = nullptr; }
            ta->mLotToolDisabled = !dis; tb->mLotToolDisabled = !dis;

            ResetCase();
            ctx.Original<void(__thiscall *)(void *, uint32_t)>(0x799c83)(ta, dis ? 1u : 0u);
            auto evA = gEvents;
            ResetCase();
            tb->SetLotToolDisabled(dis != 0);
            ctx.cases++;
            if (evA != gEvents || std::memcmp(a.bytes, b.bytes, sizeof(cTSNHoodUserToolBase)) != 0)
                ctx.Fail("SetLotToolDisabled mismatch win=%d dis=%d", hasWin, dis);
        }
    }
}

DIFF_TEST(placelot_rect_helpers, 0x5c8b6d)
{
    const cGZRect r{2, 3, 6, 8};
    for (int y = 1; y <= 10; ++y) {
        for (int x = 0; x <= 8; ++x) {
            const bool orig = ctx.Original<bool(__thiscall *)(const cGZRect *, int32_t, int32_t)>(0x5c8b6d)(&r, x, y);
            const bool mine = cTSUserToolPlaceLotHelpers::RectContainsPointInclusive(&r, x, y);
            ctx.cases++;
            if (orig != mine) ctx.Fail("RectContainsPointInclusive(%d,%d): %d vs %d", x, y, orig, mine);
        }
    }
}

DIFF_TEST(placelot_rect_overlap_strict, 0x5cff35)
{
    const cGZRect a{2, 3, 6, 8};
    const cGZRect cases[] = {
        {0, 0, 2, 10}, {6, 0, 9, 10}, {0, 0, 10, 3}, {0, 8, 10, 10},
        {1, 2, 3, 4},  {5, 7, 9, 9},  {3, 4, 5, 6},  {2, 3, 6, 8},
        {0, 4, 10, 5}, {3, 0, 4, 10},
    };
    for (const cGZRect &o : cases) {
        const bool orig = ctx.Original<bool(__thiscall *)(const cGZRect *, const cGZRect *)>(0x5cff35)(&a, &o);
        const bool mine = cTSUserToolPlaceLotHelpers::RectsOverlapStrict(&a, &o);
        ctx.cases++;
        if (orig != mine) ctx.Fail("RectsOverlapStrict mismatch");
    }
}

DIFF_TEST(placelot_get_edge_height, 0x7ab40c)
{
    InitFakes(ctx);
    RawTool a, b;
    a.Init(); b.Init();
    for (int i = 0; i < 4; ++i) {
        a.Get()->mEdgeHeights[i] = b.Get()->mEdgeHeights[i] = 10.5f + static_cast<float>(i) * 3.25f;
        for (int en = 0; en < 2; ++en) {
            a.Get()->mEdgeEnabled[i] = b.Get()->mEdgeEnabled[i] = (en != 0);
            const float o = ctx.Original<float(__thiscall *)(const void *, int32_t)>(0x7ab40c)(a.Get(), i);
            const float m = cTSUserToolPlaceLotHelpers::GetEdgeHeight(b.Get(), i);
            ctx.cases++;
            if (o != m) ctx.Fail("GetEdgeHeight(%d, %d): %f vs %f", i, en, o, m);
        }
    }
}

DIFF_TEST(placelot_set_rotation_cursor, 0x7ac84a)
{
    InitFakes(ctx);
    for (uint32_t orient : {0u, 1u, 2u, 3u, 4u, 0xffffffffu}) {
        for (int hasWin = 0; hasWin < 2; ++hasWin) {
            RawTool a, b;
            a.Init(); b.Init();
            if (!hasWin) { a.Get()->mSceneGraphWin = nullptr; b.Get()->mSceneGraphWin = nullptr; }
            ResetCase();
            ctx.Original<void(__thiscall *)(void *, uint32_t)>(0x7ac84a)(a.Get(), orient);
            auto evA = gEvents;
            ResetCase();
            cTSUserToolPlaceLotHelpers::SetRotationCursor(b.Get(), orient);
            ctx.cases++;
            if (evA != gEvents) ctx.Fail("SetRotationCursor(%u, win=%d) events differ", orient, hasWin);
        }
    }
}

DIFF_TEST(placelot_compute_drag_orientation, 0x7aa86d)
{
    const float start[2] = {100.0f, 200.0f};
    const float ends[][2] = {
        {100.0f, 200.0f}, {107.0f, 208.0f}, {108.0f, 208.0f}, {116.0f, 200.0f},
        {100.0f, 220.0f}, {80.0f, 200.0f},  {100.0f, 180.0f}, {115.0f, 215.0f},
        {85.0f, 215.0f},  {85.0f, 185.0f},  {115.0f, 185.0f}, {130.0f, 205.0f},
        {105.0f, 230.0f}, {70.0f, 195.0f},  {95.0f, 170.0f},  {100.0f, 215.9f},
    };
    for (const auto &e : ends) {
        uint32_t oa = 0xaaaa, ob = 0xaaaa;
        const bool ra = ctx.Original<bool(__stdcall *)(const float *, const float *, uint32_t *)>(0x7aa86d)(start, e, &oa);
        const bool rb = cTSUserToolPlaceLotHelpers::ComputeDragOrientation(start, e, &ob);
        ctx.cases++;
        if (ra != rb || oa != ob) ctx.Fail("ComputeDragOrientation(%.1f,%.1f): (%d,%u) vs (%d,%u)", e[0], e[1], ra, oa, rb, ob);
    }
}

DIFF_TEST(placelot_post_messages_and_cancel, 0x7abf3f)
{
    svcfx::AllocatorScope allocator;
    InitFakes(ctx);
    GlobalsScope gs;
    const int32_t pos[2] = {12, -34};
    for (int f = 0; f < 2; ++f) {
        ResetCase();
        {
            AllocationCounter ac;
            ctx.Original<void(__stdcall *)(uint32_t, const int32_t *, bool)>(0x7abf3f)(0x12345678u, pos, f != 0);
            if (ac.Blocks() != 0) ctx.Fail("orig PostLotPlacementMessage leaked");
        }
        auto evA = gEvents;
        ResetCase();
        {
            AllocationCounter ac;
            cTSUserToolPlaceLotHelpers::PostLotPlacementMessage(0x12345678u, pos, f != 0);
            if (ac.Blocks() != 0) ctx.Fail("mine PostLotPlacementMessage leaked");
        }
        ctx.cases++;
        if (evA != gEvents) ctx.Fail("PostLotPlacementMessage mismatch f=%d", f);

        ResetCase();
        ctx.Original<void(__stdcall *)(uint32_t, uint32_t, bool)>(0x7ac5cf)(0x11u, 0x22u, f != 0);
        auto evC = gEvents;
        ResetCase();
        {
            AllocationCounter ac;
            cTSUserToolPlaceLotHelpers::PostMoveLotMessage(0x11u, 0x22u, f != 0);
            if (ac.Blocks() != 0) ctx.Fail("mine PostMoveLotMessage leaked");
        }
        ctx.cases++;
        if (evC != gEvents) ctx.Fail("PostMoveLotMessage mismatch f=%d", f);
    }

    RawTool a, b;
    a.Init(); b.Init();
    ResetCase();
    ctx.Original<void(__thiscall *)(void *)>(0x7ac66f)(a.Get());
    auto evA = gEvents;
    ResetCase();
    {
        AllocationCounter ac;
        cTSUserToolPlaceLotHelpers::CancelTool(b.Get());
        if (ac.Blocks() != 0) ctx.Fail("mine CancelTool leaked");
    }
    ctx.cases++;
    if (evA != gEvents || a.Get()->mCancelled != b.Get()->mCancelled)
        ctx.Fail("CancelTool mismatch");
}

DIFF_TEST(placelot_post_move_msg_rva, 0x7ac5cf)
{
    svcfx::AllocatorScope allocator;
    InitFakes(ctx);
    GlobalsScope gs;
    ResetCase();
    ctx.Original<void(__stdcall *)(uint32_t, uint32_t, bool)>(0x7ac5cf)(0xabcdu, 0xef01u, true);
    auto evA = gEvents;
    ResetCase();
    cTSUserToolPlaceLotHelpers::PostMoveLotMessage(0xabcdu, 0xef01u, true);
    ctx.cases++;
    if (evA != gEvents) ctx.Fail("PostMoveLotMessage direct mismatch");
}

DIFF_TEST(placelot_cancel_tool_rva, 0x7ac66f)
{
    svcfx::AllocatorScope allocator;
    InitFakes(ctx);
    GlobalsScope gs;
    RawTool a, b;
    a.Init(); b.Init();
    ResetCase();
    ctx.Original<void(__thiscall *)(void *)>(0x7ac66f)(a.Get());
    auto evA = gEvents;
    ResetCase();
    cTSUserToolPlaceLotHelpers::CancelTool(b.Get());
    ctx.cases++;
    if (evA != gEvents || !b.Get()->mCancelled) ctx.Fail("CancelTool direct mismatch");
}

DIFF_TEST(placelot_create_and_update_preview_arrow, 0x7aa961)
{
    InitFakes(ctx);
    GlobalsScope gs;
    // Test CreatePreviewArrow: already created, failure at each of 4 GetClassObject calls, and full success.
    for (int failAt = -1; failAt < 4; ++failAt) {
        RawTool a, b;
        a.Init(); b.Init();
        ResetCase();
        gFailGetClassAt = failAt;
        ctx.Original<void(__thiscall *)(void *)>(0x7aa961)(a.Get());
        auto evA = gEvents; auto refA = gRefEvents; auto strA = gStrEvents;

        ResetCase();
        gFailGetClassAt = failAt;
        cTSUserToolPlaceLotHelpers::CreatePreviewArrow(b.Get());
        ctx.cases++;
        if (evA != gEvents || refA != gRefEvents || strA != gStrEvents ||
            (a.Get()->mLotPreviewNode != nullptr) != (b.Get()->mLotPreviewNode != nullptr))
            ctx.Fail("CreatePreviewArrow mismatch failAt=%d", failAt);
    }

    // Already non-null early return.
    {
        RawTool a, b;
        a.Init(); b.Init();
        a.Get()->mLotPreviewNode = reinterpret_cast<cIGZUnknown *>(&gShapeRefObj);
        b.Get()->mLotPreviewNode = reinterpret_cast<cIGZUnknown *>(&gShapeRefObj);
        ResetCase();
        ctx.Original<void(__thiscall *)(void *)>(0x7aa961)(a.Get());
        auto evA = gEvents;
        ResetCase();
        cTSUserToolPlaceLotHelpers::CreatePreviewArrow(b.Get());
        ctx.cases++;
        if (evA != gEvents || !gEvents.empty()) ctx.Fail("CreatePreviewArrow early-out mismatch");
    }

    // Test UpdatePreviewArrow (0x7abfed) with default & non-default axis, orientations -1..5, and lazy create.
    const float axes[][3] = {{0.0f, 0.0f, 1.0f}, {1.0f, 2.0f, 3.0f}};
    const int32_t rect[4] = {10, 20, 14, 26};
    for (const auto &ax : axes) {
        *GameAddress<float>(0x1049ad8) = ax[0];
        *GameAddress<float>(0x1049adc) = ax[1];
        *GameAddress<float>(0x1049ae0) = ax[2];
        for (int32_t orient : {-1, 0, 1, 2, 3, 4, 5}) {
            RawTool a, b;
            a.Init(); b.Init();
            a.Get()->mLotPreviewNode = reinterpret_cast<cIGZUnknown *>(&gShapeRefObj);
            b.Get()->mLotPreviewNode = reinterpret_cast<cIGZUnknown *>(&gShapeRefObj);
            ResetCase();
            ctx.Original<void(__thiscall *)(void *, const int32_t *, int32_t)>(0x7abfed)(a.Get(), rect, orient);
            auto evA = gEvents;
            ResetCase();
            cTSUserToolPlaceLotHelpers::UpdatePreviewArrow(b.Get(), rect, orient);
            ctx.cases++;
            if (evA != gEvents) ctx.Fail("UpdatePreviewArrow mismatch orient=%d", orient);
        }
    }

    // Lazy creation returning null (GetClassObject fails at 0).
    {
        RawTool a, b;
        a.Init(); b.Init();
        ResetCase(); gFailGetClassAt = 0;
        ctx.Original<void(__thiscall *)(void *, const int32_t *, int32_t)>(0x7abfed)(a.Get(), rect, 0);
        auto evA = gEvents;
        ResetCase(); gFailGetClassAt = 0;
        cTSUserToolPlaceLotHelpers::UpdatePreviewArrow(b.Get(), rect, 0);
        ctx.cases++;
        if (evA != gEvents) ctx.Fail("UpdatePreviewArrow lazy-fail mismatch");
    }
}

DIFF_TEST(placelot_update_preview_arrow_rva, 0x7abfed)
{
    InitFakes(ctx);
    GlobalsScope gs;
    RawTool a, b;
    a.Init(); b.Init();
    a.Get()->mLotPreviewNode = reinterpret_cast<cIGZUnknown *>(&gShapeRefObj);
    b.Get()->mLotPreviewNode = reinterpret_cast<cIGZUnknown *>(&gShapeRefObj);
    const int32_t rect[4] = {4, 5, 9, 12};
    ResetCase();
    ctx.Original<void(__thiscall *)(void *, const int32_t *, int32_t)>(0x7abfed)(a.Get(), rect, 2);
    auto evA = gEvents;
    ResetCase();
    cTSUserToolPlaceLotHelpers::UpdatePreviewArrow(b.Get(), rect, 2);
    ctx.cases++;
    if (evA != gEvents) ctx.Fail("UpdatePreviewArrow direct mismatch");
}

DIFF_TEST(placelot_update_preview_scene, 0x7aa2ef)
{
    InitFakes(ctx);
    // Warm static kHousePlacementOK/NotOK strings before any AllocationCounter checks.
    {
        GlobalsScope gs;
        RawTool w;
        w.Init();
        const cGZRect wr{1, 1, 5, 5};
        const bool ef[4] = {false, false, false, false};
        ResetCase();
        cTSUserToolPlaceLotHelpers::UpdatePreviewScene(w.Get(), &wr, true, ef, false, 4);
        ResetCase();
        cTSUserToolPlaceLotHelpers::UpdatePreviewScene(w.Get(), &wr, false, ef, false, 4);
    }

    // Null scene manager early out (framework 0x10c9378 -> state service returning null scene manager).
    {
        GlobalsScope gs(true);
        RawTool a, b;
        a.Init(); b.Init();
        const cGZRect r{1, 2, 5, 6};
        const bool ef[4] = {true, false, false, false};
        ResetCase();
        ctx.Original<void(__thiscall *)(void *, const cGZRect *, bool, const bool *, bool, uint32_t)>(0x7aa2ef)(
            a.Get(), &r, true, ef, true, 0);
        auto evA = gEvents;
        ResetCase();
        cTSUserToolPlaceLotHelpers::UpdatePreviewScene(b.Get(), &r, true, ef, true, 0);
        ctx.cases++;
        if (evA != gEvents || !gEvents.empty()) ctx.Fail("UpdatePreviewScene null sceneMgr mismatch");
    }

    GlobalsScope gs;
    const cGZRect r{2, 3, 7, 9};
    // All 16 edge combinations x valid x drawEdges x orient (0, 4).
    for (int mask = 0; mask < 16; ++mask) {
        const bool ef[4] = {(mask & 1) != 0, (mask & 2) != 0, (mask & 4) != 0, (mask & 8) != 0};
        for (int valid = 0; valid < 2; ++valid) {
            for (int drawEdges = 0; drawEdges < 2; ++drawEdges) {
                for (uint32_t orient : {0u, 3u, 4u}) {
                    RawTool a, b;
                    a.Init(); b.Init();
                    a.Get()->mLotPreviewNode = reinterpret_cast<cIGZUnknown *>(&gShapeRefObj);
                    b.Get()->mLotPreviewNode = reinterpret_cast<cIGZUnknown *>(&gShapeRefObj);
                    ResetCase();
                    ctx.Original<void(__thiscall *)(void *, const cGZRect *, bool, const bool *, bool, uint32_t)>(
                        0x7aa2ef)(a.Get(), &r, valid != 0, ef, drawEdges != 0, orient);
                    auto evA = gEvents; auto refA = gRefEvents; auto strA = gStrEvents;

                    ResetCase();
                    cTSUserToolPlaceLotHelpers::UpdatePreviewScene(b.Get(), &r, valid != 0, ef, drawEdges != 0, orient);
                    ctx.cases++;
                    if (evA != gEvents || refA != gRefEvents || strA != gStrEvents ||
                        std::memcmp(a.bytes, b.bytes, sizeof(cTSUserToolPlaceLotBase)) != 0)
                        ctx.Fail("UpdatePreviewScene mismatch mask=%d v=%d d=%d o=%u", mask, valid, drawEdges, orient);
                }
            }
        }
    }

    // Cache hit & individual cache misses + BuildLotOutline failures.
    {
        RawTool a, b;
        a.Init(); b.Init();
        const bool ef[4] = {true, false, true, false};
        a.Get()->mPreview.mLotHighlight = reinterpret_cast<cIGZUnknown *>(&gPreviewLotHL);
        b.Get()->mPreview.mLotHighlight = reinterpret_cast<cIGZUnknown *>(&gPreviewLotHL);
        a.Get()->mPreview.mEdgeHighlights[0] = reinterpret_cast<cIGZUnknown *>(&gEdgeHL0);
        b.Get()->mPreview.mEdgeHighlights[0] = reinterpret_cast<cIGZUnknown *>(&gEdgeHL0);
        a.Get()->mPreview.mEdgeHighlights[2] = reinterpret_cast<cIGZUnknown *>(&gEdgeHL2);
        b.Get()->mPreview.mEdgeHighlights[2] = reinterpret_cast<cIGZUnknown *>(&gEdgeHL2);
        for (RawTool *t : {&a, &b}) {
            t->Get()->mPreview.mRect[0] = r.left; t->Get()->mPreview.mRect[1] = r.top;
            t->Get()->mPreview.mRect[2] = r.right; t->Get()->mPreview.mRect[3] = r.bottom;
            t->Get()->mPreview.mValid = true;
            t->Get()->mPreview.mDrawEdges = 1;
            t->Get()->mPreview.mOrientation = 1;
        }
        // Exact cache hit -> 0 events.
        ResetCase();
        ctx.Original<void(__thiscall *)(void *, const cGZRect *, bool, const bool *, bool, uint32_t)>(0x7aa2ef)(
            a.Get(), &r, true, ef, true, 1);
        auto evA = gEvents;
        ResetCase();
        cTSUserToolPlaceLotHelpers::UpdatePreviewScene(b.Get(), &r, true, ef, true, 1);
        ctx.cases++;
        if (evA != gEvents || !gEvents.empty()) ctx.Fail("UpdatePreviewScene cache-hit mismatch");

        // Cache miss on edge flag + BuildLotOutline returning false for edge and lot.
        const bool ef2[4] = {true, true, true, false};
        ResetCase(); gBuildEdgeOk[1] = false; gBuildLotOk = false;
        ctx.Original<void(__thiscall *)(void *, const cGZRect *, bool, const bool *, bool, uint32_t)>(0x7aa2ef)(
            a.Get(), &r, true, ef2, true, 1);
        evA = gEvents; auto refA = gRefEvents;
        ResetCase(); gBuildEdgeOk[1] = false; gBuildLotOk = false;
        cTSUserToolPlaceLotHelpers::UpdatePreviewScene(b.Get(), &r, true, ef2, true, 1);
        ctx.cases++;
        if (evA != gEvents || refA != gRefEvents ||
            std::memcmp(a.bytes, b.bytes, sizeof(cTSUserToolPlaceLotBase)) != 0)
            ctx.Fail("UpdatePreviewScene cache-miss/fail mismatch");
    }
}

DIFF_TEST(placelot_check_road_edges, 0x7aa64e)
{
    InitFakes(ctx);
    auto run = [&](const std::vector<uint8_t> e[4]) {
        RawTool a, b;
        a.Init(); b.Init();
        const bool ra = ctx.Original<bool(__thiscall *)(void *, const std::vector<uint8_t> *)>(0x7aa64e)(a.Get(), e);
        const bool rb = cTSUserToolPlaceLotHelpers::CheckRoadEdges(b.Get(), e);
        ctx.cases++;
        if (ra != rb || std::memcmp(a.Get()->mEdgeEnabled, b.Get()->mEdgeEnabled, 4) != 0)
            ctx.Fail("CheckRoadEdges mismatch: %d vs %d", ra, rb);
    };
    { std::vector<uint8_t> e[4] = {{0,0,0}, {0,0,0}, {0,0,0}, {0,0,0}}; run(e); } // none full
    { std::vector<uint8_t> e[4] = {{1,1,1}, {0,0,0}, {0,0,0}, {0,0,0}}; run(e); } // edge 0 full
    { std::vector<uint8_t> e[4] = {{1,1,1}, {1,0,0}, {0,0,0}, {0,0,0}}; run(e); } // corner matches prev full
    { std::vector<uint8_t> e[4] = {{1,1,1}, {0,0,1}, {0,0,0}, {0,0,0}}; run(e); } // corner fails next not full
    { std::vector<uint8_t> e[4] = {{0,0,0}, {0,0,1}, {1,1,1}, {0,0,0}}; run(e); } // corner matches next full
    { std::vector<uint8_t> e[4] = {{0,0,0}, {1,0,0}, {1,1,1}, {0,0,0}}; run(e); } // corner fails prev not full
    { std::vector<uint8_t> e[4] = {{1,1,1}, {0,1,0}, {0,0,0}, {0,0,0}}; run(e); } // interior partial fails
    { std::vector<uint8_t> e[4] = {{1,1,1}, {1,0,1}, {1,1,1}, {1,1,1}}; run(e); } // both ends match full
    { std::vector<uint8_t> e[4] = {{}, {}, {}, {}}; run(e); }                     // empty vectors (0 == 0)
}

DIFF_TEST(placelot_has_blocking_occupant, 0x7aa755)
{
    svcfx::AllocatorScope allocator;
    InitFakes(ctx);
    const int32_t rect[4] = {1, 2, 5, 6};
    for (int mgrOk = 0; mgrOk < 2; ++mgrOk) {
        for (int inter = 0; inter < 2; ++inter) {
            for (int flag = 0; flag < 2; ++flag) {
                RawTool a, b;
                a.Init(); b.Init();
                ResetCase();
                gOccMgrOk = (mgrOk != 0);
                gOccResult = {&gOccA, &gOccB};
                gOccIntersectA = (inter != 0);
                gOccFlagA = (flag != 0);
                gOccIntersectB = false;
                gOccFlagB = false;
                const bool ra = ctx.Original<bool(__thiscall *)(void *, const int32_t *)>(0x7aa755)(a.Get(), rect);
                auto evA = gEvents;
                ResetCase();
                gOccMgrOk = (mgrOk != 0);
                gOccResult = {&gOccA, &gOccB};
                gOccIntersectA = (inter != 0);
                gOccFlagA = (flag != 0);
                gOccIntersectB = false;
                gOccFlagB = false;
                bool rb = false;
                {
                    AllocationCounter ac;
                    rb = cTSUserToolPlaceLotHelpers::HasBlockingOccupant(b.Get(), rect);
                    if (ac.Blocks() != 0) ctx.Fail("HasBlockingOccupant leaked");
                }
                ctx.cases++;
                if (ra != rb || evA != gEvents) ctx.Fail("HasBlockingOccupant mismatch %d/%d/%d", mgrOk, inter, flag);
            }
        }
    }
}

DIFF_TEST(placelot_has_lot_overlap, 0x7ab54d)
{
    InitFakes(ctx);
    const int32_t rect[4] = {2, 3, 5, 6};
    auto ignore = reinterpret_cast<const cITSLotInfo *>(&gExistingLot);
    for (uint32_t mode = 0; mode <= 3; ++mode) {
        for (int roadOk = 0; roadOk < 2; ++roadOk) {
            RawTool a, b;
            a.Init(); b.Init();
            ResetCase();
            gOverlapMode = mode;
            std::memcpy(gOverlapRect, rect, 16);
            gOccMgrNullOutOk = (roadOk != 0);
            const bool ra = ctx.Original<bool(__thiscall *)(void *, const int32_t *, const void *)>(0x7ab54d)(
                a.Get(), rect, ignore);
            auto evA = gEvents;
            ResetCase();
            gOverlapMode = mode;
            std::memcpy(gOverlapRect, rect, 16);
            gOccMgrNullOutOk = (roadOk != 0);
            const bool rb = cTSUserToolPlaceLotHelpers::HasLotOverlap(b.Get(), rect, ignore);
            ctx.cases++;
            if (ra != rb || evA != gEvents) ctx.Fail("HasLotOverlap mismatch mode=%u roadOk=%d", mode, roadOk);
        }
    }
}

DIFF_TEST(placelot_is_slope_too_steep, 0x7ab657)
{
    InitFakes(ctx);
    GlobalsScope gs;
    *GameAddress<float>(0x1049aa8) = 0.5f;
    const int32_t rect[4] = {1, 1, 3, 3};
    // Include exact boundary: (3, 1) at 35.0f -> (35 - 25) / (2 * 10) == 0.5f == ts2_rva_1049aa8.
    const std::tuple<int32_t, int32_t, float> peaks[] = {
        {3, 3, 25.0f}, {3, 3, 35.0f}, {3, 3, 40.0f}, {3, 3, 60.0f},
        {3, 1, 35.0f}, {3, 3, std::numeric_limits<float>::quiet_NaN()},
    };
    for (const auto &peak : peaks) {
        RawTool a, b;
        a.Init(); b.Init();
        ResetCase();
        gHeightOverrides = {peak};
        const bool ra = ctx.Original<bool(__thiscall *)(void *, const int32_t *)>(0x7ab657)(a.Get(), rect);
        auto evA = gEvents;
        ResetCase();
        gHeightOverrides = {peak};
        const bool rb = cTSUserToolPlaceLotHelpers::IsSlopeTooSteep(b.Get(), rect);
        ctx.cases++;
        if (ra != rb || evA != gEvents) ctx.Fail("IsSlopeTooSteep mismatch peak=%f", std::get<2>(peak));
    }
}

DIFF_TEST(placelot_check_water_edge, 0x7ab7cd)
{
    InitFakes(ctx);
    const int32_t rect[4] = {2, 3, 5, 6};
    auto baseInfo = reinterpret_cast<cITSBaseLotInfo *>(&gBaseLot);
    for (int edge = -1; edge < 4; ++edge) {
        for (int hasBase = 0; hasBase < 2; ++hasBase) {
            for (float edgeH : {18.0f, 19.5f, 30.0f, 31.0f}) {
                for (float lowH : {15.0f, 20.0f, 25.0f}) {
                    RawTool a, b;
                    a.Init(); b.Init();
                    if (edge >= 0) {
                        a.Get()->mEdgeEnabled[edge] = b.Get()->mEdgeEnabled[edge] = true;
                        a.Get()->mEdgeHeights[edge] = b.Get()->mEdgeHeights[edge] = edgeH;
                    }
                    ResetCase();
                    gWaterLevel = 20.0f;
                    gRoadHeight = 18.0f;
                    gDefaultHeight = lowH;
                    const bool ra = ctx.Original<bool(__thiscall *)(void *, const int32_t *, void *)>(0x7ab7cd)(
                        a.Get(), rect, hasBase ? baseInfo : nullptr);
                    auto evA = gEvents;
                    ResetCase();
                    gWaterLevel = 20.0f;
                    gRoadHeight = 18.0f;
                    gDefaultHeight = lowH;
                    const bool rb = cTSUserToolPlaceLotHelpers::CheckWaterEdge(b.Get(), rect,
                                                                               hasBase ? baseInfo : nullptr);
                    ctx.cases++;
                    if (ra != rb || evA != gEvents)
                        ctx.Fail("CheckWaterEdge mismatch edge=%d base=%d eh=%.1f lh=%.1f", edge, hasBase, edgeH, lowH);
                }
            }
        }
    }
}

DIFF_TEST(placelot_can_place_lot, 0x7ab975)
{
    svcfx::AllocatorScope allocator;
    InitFakes(ctx);
    GlobalsScope gs;
    *GameAddress<float>(0x1049aa8) = 0.5f;
    const int32_t rect[4] = {10, 10, 13, 13};
    auto existing = reinterpret_cast<cITSLotInfo *>(&gExistingLot);

    auto run = [&](const int32_t *r, bool allowWater, bool withExisting, const char *label) {
        RawTool a, b;
        a.Init(); b.Init();
        auto evReset = [&]() {
            gEvents.clear(); gRefEvents.clear();
        };
        evReset();
        const bool ra = ctx.Original<bool(__thiscall *)(void *, const int32_t *, void *, bool)>(0x7ab975)(
            a.Get(), r, withExisting ? existing : nullptr, allowWater);
        auto evA = gEvents; auto refA = gRefEvents;
        evReset();
        bool rb = false;
        {
            AllocationCounter ac;
            rb = cTSUserToolPlaceLotHelpers::CanPlaceLot(b.Get(), r, withExisting ? existing : nullptr, allowWater);
            if (ac.Blocks() != 0) ctx.Fail("CanPlaceLot[%s] leaked", label);
        }
        ctx.cases++;
        if (ra != rb || evA != gEvents || refA != gRefEvents ||
            std::memcmp(a.Get()->mEdgeEnabled, b.Get()->mEdgeEnabled, 4) != 0)
            ctx.Fail("CanPlaceLot[%s] mismatch: %d vs %d", label, ra, rb);
    };

    // Full valid placement covering left edge with road (3 tiles high).
    ResetCase();
    gOccResult = {&gOccA};
    gOccBoundsA[0] = 10; gOccBoundsA[1] = 10; gOccBoundsA[2] = 11; gOccBoundsA[3] = 13;
    gOccIsRoadA = true; gRoadConnMaskA = 0x05; // 2 connections
    run(rect, false, false, "valid-left");
    run(rect, false, true, "valid-left-existing");
    gWaterLevel = 25.0f; gDefaultHeight = 25.0f; gRoadHeight = 0.0f;
    run(rect, true, true, "valid-water-fail-roadh");
    gWaterLevel = 20.0f;
    gAlignOk = false;
    run(rect, false, false, "align-fail");
    gAlignOk = true;
    // Cover all 4 edges with road occupant covering the whole lot.
    gOccBoundsA[0] = 10; gOccBoundsA[1] = 10; gOccBoundsA[2] = 13; gOccBoundsA[3] = 13;
    run(rect, false, false, "strict-inner-overlap");
    // Road along right/bottom/top edges.
    gOccBoundsA[0] = 12; gOccBoundsA[1] = 10; gOccBoundsA[2] = 13; gOccBoundsA[3] = 13;
    run(rect, false, false, "right-edge");
    gOccBoundsA[0] = 10; gOccBoundsA[1] = 12; gOccBoundsA[2] = 13; gOccBoundsA[3] = 13;
    run(rect, false, false, "bottom-edge");
    gOccBoundsA[0] = 10; gOccBoundsA[1] = 10; gOccBoundsA[2] = 13; gOccBoundsA[3] = 11;
    run(rect, false, false, "top-edge");
    // Non-road occupant and <2 road connections.
    gOccBoundsA[0] = 10; gOccBoundsA[1] = 10; gOccBoundsA[2] = 11; gOccBoundsA[3] = 13;
    gOccIsRoadA = false;
    run(rect, false, false, "not-road");
    gOccIsRoadA = true; gRoadConnMaskA = 0x01;
    run(rect, false, false, "1-conn");
    // Underwater vertex rejection.
    gOccResult.clear();
    gUnderWaterGrid = true; gUnderWaterX = 11; gUnderWaterY = 12;
    run(rect, false, false, "underwater");
    gUnderWaterGrid = false;
    // Invalid tile bounds, overlap, blocking occupant, FindOccupants fail, steep slope.
    const int32_t badRect[4] = {10, 10, 150, 13};
    run(badRect, false, false, "bad-tile");
    gOverlapMode = 2;
    run(rect, false, false, "lot-overlap");
    gOverlapMode = 0;
    gOccResult = {&gOccA}; gOccIntersectA = true; gOccFlagA = false;
    run(rect, false, false, "blocking-occ");
    gOccIntersectA = false; gOccMgrOk = false;
    run(rect, false, false, "occmgr-fail");
    gOccMgrOk = true; gHeightOverrides = {{13, 13, 100.0f}};
    run(rect, false, false, "steep-slope");
}

DIFF_TEST(placelot_pending_height_map, 0x7aaebc)
{
    InitFakes(ctx);
    // RecordPendingVertexHeight (0x7aaebc)
    PlaceLotPendingHeightMap ma, mb;
    struct Entry { int32_t x, y; float h; };
    const Entry entries[] = {
        {1, 2, 10.0f}, {1, 2, 10.0f}, {1, 2, 11.0f}, {5, 6, 20.5f},
        {1, 2, std::numeric_limits<float>::quiet_NaN()}, {30, 40, -5.25f},
    };
    for (const auto &e : entries) {
        const bool ra = ctx.Original<bool(__cdecl *)(int32_t, int32_t, float, void *)>(0x7aaebc)(e.x, e.y, e.h, &ma);
        const bool rb = cTSUserToolPlaceLotHelpers::RecordPendingVertexHeight(e.x, e.y, e.h, &mb);
        ctx.cases++;
        if (ra != rb || ma.size() != mb.size()) ctx.Fail("RecordPendingVertexHeight mismatch (%d,%d)", e.x, e.y);
    }

    // ApplyPendingVertexHeights (0x7ac862)
    RawTool a, b;
    a.Init(); b.Init();
    ResetCase();
    ctx.Original<void(__thiscall *)(void *, const void *)>(0x7ac862)(a.Get(), &ma);
    auto evA = gEvents;
    ResetCase();
    cTSUserToolPlaceLotHelpers::ApplyPendingVertexHeights(b.Get(), &mb);
    ctx.cases++;
    if (evA != gEvents || evA.size() != ma.size()) ctx.Fail("ApplyPendingVertexHeights mismatch");
}

DIFF_TEST(placelot_apply_pending_heights_rva, 0x7ac862)
{
    InitFakes(ctx);
    PlaceLotPendingHeightMap m;
    m[(10u << 16) + 20u] = 15.5f;
    m[(11u << 16) + 21u] = 16.5f;
    RawTool a, b;
    a.Init(); b.Init();
    ResetCase();
    ctx.Original<void(__thiscall *)(void *, const void *)>(0x7ac862)(a.Get(), &m);
    auto evA = gEvents;
    ResetCase();
    cTSUserToolPlaceLotHelpers::ApplyPendingVertexHeights(b.Get(), &m);
    ctx.cases++;
    if (evA != gEvents) ctx.Fail("ApplyPendingVertexHeights direct mismatch");
}

DIFF_TEST(placelot_check_and_apply_lot_heights, 0x7ac904)
{
    svcfx::AllocatorScope allocator;
    InitFakes(ctx);
    auto baseInfo = reinterpret_cast<cITSBaseLotInfo *>(&gBaseLot);

    auto run = [&](int32_t lotId, int32_t ox, int32_t oy, int32_t rot, bool dryRun, const char *label) {
        RawTool a, b;
        a.Init(); b.Init();
        a.Get()->mEdgeEnabled[rot & 3] = b.Get()->mEdgeEnabled[rot & 3] = true;
        a.Get()->mEdgeHeights[rot & 3] = b.Get()->mEdgeHeights[rot & 3] = 20.0f;
        gEvents.clear(); gRefEvents.clear();
        const bool ra = ctx.Original<bool(__thiscall *)(void *, int32_t, void *, int32_t, int32_t, int32_t, bool)>(
            0x7ac904)(a.Get(), lotId, baseInfo, ox, oy, rot, dryRun);
        auto evA = gEvents; auto refA = gRefEvents;
        gEvents.clear(); gRefEvents.clear();
        bool rb = false;
        {
            AllocationCounter ac;
            rb = cTSUserToolPlaceLotHelpers::CheckAndApplyLotHeights(b.Get(), lotId, baseInfo, ox, oy, rot, dryRun);
            if (ac.Blocks() != 0) ctx.Fail("CheckAndApplyLotHeights[%s] leaked", label);
        }
        ctx.cases++;
        if (ra != rb || evA != gEvents || refA != gRefEvents)
            ctx.Fail("CheckAndApplyLotHeights[%s] mismatch: %d vs %d", label, ra, rb);
    };

    ResetCase();
    gBaseW = 2; gBaseH = 3; gBaseRot = 0;
    // Bump at (x=2, y=1) -> idx = 5, strictly outside edgeStrip {0, 0, 1, 3} so height-conflict checks execute.
    gBaseHeights = {0, 0, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0};
    gDefaultHeight = 20.0f;
    // All 4 rotations (with non-square 2x3 rect), dryRun 0 and 1.
    for (int32_t rot = 0; rot < 4; ++rot) {
        run(42, 10, 10, rot, false, "apply-rot");
        run(42, 10, 10, rot, true, "dryrun-rot");
    }
    // Overlapping other lot vs same lot.
    gOverlapMode = 2;
    run(42, 10, 10, 0, false, "other-lot-conflict");
    run(99, 10, 10, 0, false, "same-lot-ok");
    gOverlapMode = 0;
    // Connected road corners matching and conflicting.
    gOccResult = {&gOccA, &gOccB};
    gOccIsRoadA = true; gOccIsRoadB = false;
    gRoadCornersA = {{50, 50}};
    run(42, 10, 10, 0, false, "road-corner-ok");
    gBaseHeights = {0, 0, 0, 0, 0, 5.0f, 0, 0, 0, 0, 0, 0};
    gRoadCornersA = {{11, 10}}; // recorded as 20.0f, target at (12,11) is 25.0f -> conflict!
    run(42, 10, 10, 0, false, "road-corner-conflict");
    // FindOccupantsInRect returns false on border mismatch -> continues cleanly.
    gOccMgrOk = false;
    run(42, 10, 10, 0, false, "occmgr-false");
    gOccMgrOk = true;
    // GetHeights failure and size mismatch.
    gBaseGetHeightsOk = false;
    run(42, 10, 10, 0, false, "getheights-fail");
    gBaseGetHeightsOk = true;
    gBaseHeights = {0, 0};
    run(42, 10, 10, 0, false, "size-mismatch");
}
