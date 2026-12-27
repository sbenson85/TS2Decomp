#include "ts/UserTools.h"

#include "game/vtable.h"
#include "gz/cDraw2D.h"
#include "gz/cGZMessageServer2.h"
#include "gz/cIGZBuffer.h"
#include "gz/cIGZCOM.h"
#include "gz/cIGZMessage2Standard.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/RZMessageServer.h"
#include "rz/StaticGetters.h"
#include "rz/cRZMessage2Standard.h"
#include "rz/cRZString.h"
#include "sg/SgSystemService.h"
#include "sg/cGeometryNode.h"
#include "sg/cIndexedMeshBuilder.h"
#include "sg/cNHoodTerrain.h"
#include "sg/cSceneManager.h"
#include "sg/cShape.h"
#include "sg/cShapeRefNode.h"
#include "simantics/ServiceRefVector.h"
#include "ts/cTSBaseLotInfo.h"
#include "ts/cTSLotInfo.h"
#include "ts/cTSNHoodOccupant.h"
#include "ts/cTSNHoodOccupantManager.h"
#include "ts/cTSNHoodRoadOccupant.h"
#include "ts/cTSNHoodTerrain.h"
#include "ts/cTSNeighborhood.h"
#include "ts/cTSUserToolPlaceLotBase.h"
#include "ui/cTSWinSceneGraph.h"

#include <cfloat>
#include <cmath>
#include <cstdint>
#include <vector>

namespace {

constexpr uint32_t kMsgLotPlacement = 0x6c363981u;
constexpr uint32_t kMsgMoveLot = 0x4c4cccecu;
constexpr uint32_t kMsgCancelTool = 0xac4dffc4u;
constexpr uint32_t kMsgCancelToolData1 = 0x89628273u;
constexpr uint32_t kRotationCursors[4] = {0x1du, 0x1cu, 0x1eu, 0x1fu};

constexpr uint8_t kOccupantMaskRoads = 2;
constexpr uint8_t kOccupantMaskFloraAndProps = 9;
constexpr uint8_t kOccupantMaskAll = 0x0f;

constexpr float kTileSize = 10.0f;
constexpr float kMinDragManhattan = 16.0f;
constexpr double kPiApproxDouble = 3.1415927410125732421875; // 0xdfedc8 (float pi widened to double)
constexpr float kDegreesToRadians = 0.017453292f;          // 0xdb0998
constexpr float kWaterEdgeMaxRise = 10.0f;
constexpr float kWaterRoadMaxDelta = 1.0f;
constexpr float kHeightMatchTolerance = 0.01f;
constexpr float kBeachDropDepth = 3.0f;                    // 0xd9ff30
constexpr float kHeightSnapStep = 0.1875f;                 // 0xdb1db4

// Minimal view for cTSProductNeighborhoodObject +348 slot 10 (0xc16fef: byte at product - 0x2e).
class cIProductRemovableView : public vtable_detail::Pad<10> {
public:
    virtual bool IsRemovableOnLotPlace() = 0; // slot 10 (+0x28)
};

// Minimal view for occupant manager slot 10 (0x28) collecting counted refs into a PlaceLotRefVector.
class cIOccupantMgrCollectView : public vtable_detail::Pad<10> {
public:
    virtual bool CollectOccupantsInRect(const int32_t *rect, uint32_t flags, PlaceLotRefVector *outVec) = 0;
};

bool RectsOverlapInclusive(const int32_t *a, const int32_t *b)
{
    return a[2] >= b[0] && b[2] >= a[0] && a[3] >= b[1] && b[3] >= a[1];
}

// RAII owner for ServiceRefVector matching GZServiceAllocator lifetime (0x22589e / 0x38f140).
struct ScopedOccupantList : ServiceRefVector {
    ScopedOccupantList()
    {
        mFirst = nullptr;
        mLast = nullptr;
        mEnd = nullptr;
    }
    ScopedOccupantList(const ScopedOccupantList &) = delete;
    ScopedOccupantList &operator=(const ScopedOccupantList &) = delete;
    ~ScopedOccupantList() { ReleaseAndFree(); }
};

void ReleaseAndClear(cIGZUnknown *&slot)
{
    if (slot != nullptr) {
        cIGZUnknown *const old = slot;
        slot = nullptr;
        old->Release();
    }
}

void AssignOutNode(cIGZUnknown *&slot, nGZSceneGraph::cIShapeRefNode *node)
{
    slot = node;
}

} // namespace

// 0x5c8b6d
bool cTSUserToolPlaceLotHelpers::RectContainsPointInclusive(const cGZRect *rect, int32_t x, int32_t y)
{
    return x >= rect->left && y >= rect->top && x <= rect->right && y <= rect->bottom;
}

// 0x5cff35
bool cTSUserToolPlaceLotHelpers::RectsOverlapStrict(const cGZRect *a, const cGZRect *b)
{
    return a->right > b->left && a->left < b->right && a->bottom > b->top && a->top < b->bottom;
}

// 0x7aa2ef
void cTSUserToolPlaceLotHelpers::UpdatePreviewScene(cTSUserToolPlaceLotBase *self, const cGZRect *rect, bool valid,
                                                    const bool *edgeFlags, bool drawEdges, uint32_t orientation)
{
    auto *const sceneMgr = static_cast<nTSSG::cISceneManager *>(nTSSG::GetCachedSceneManager());
    if (sceneMgr == nullptr) {
        return;
    }

    const cGZRect prevRect{self->mPreview.mRect[0], self->mPreview.mRect[1],
                           self->mPreview.mRect[2], self->mPreview.mRect[3]};
    if (self->mPreview.mLotHighlight != nullptr &&
        *rect == prevRect &&
        orientation == static_cast<uint32_t>(self->mPreview.mOrientation) &&
        drawEdges == (self->mPreview.mDrawEdges != 0) &&
        valid == self->mPreview.mValid) {
        bool allEdgesMatch = true;
        for (int i = 0; i < 4; ++i) {
            if (edgeFlags[i] != (self->mPreview.mEdgeHighlights[i] != nullptr)) {
                allEdgesMatch = false;
                break;
            }
        }
        if (allEdgesMatch) {
            return;
        }
    }

    self->ClearPreviewScene();
    self->mPreview.mRect[0] = rect->left;
    self->mPreview.mRect[1] = rect->top;
    self->mPreview.mRect[2] = rect->right;
    self->mPreview.mRect[3] = rect->bottom;
    self->mPreview.mDrawEdges = drawEdges ? 1u : 0u;
    self->mPreview.mOrientation = static_cast<int32_t>(orientation);
    self->mPreview.mValid = valid;

    const cRZString roadStyle(valid ? "roadIndicatorOK" : "roadIndicatorNotOK");
    nTSSG::NHoodTerrainRect innerRect{rect->left, rect->top, rect->right, rect->bottom};
    nTSSG::NHoodTerrainRect edgeRect{};
    auto *const terrainFx = static_cast<nTSSG::cINHoodTerrain *>(self->mTerrainFx);

    for (int edge = 0; edge < 4; ++edge) {
        if (!edgeFlags[edge]) {
            continue;
        }
        switch (edge) {
        case 0:
            ++innerRect.minX;
            edgeRect.minX = rect->left;
            edgeRect.maxX = rect->left + 1;
            edgeRect.minY = rect->top + (edgeFlags[3] ? 1 : 0);
            edgeRect.maxY = rect->bottom - (edgeFlags[1] ? 1 : 0);
            break;
        case 1:
            --innerRect.maxY;
            edgeRect.minX = rect->left + (edgeFlags[0] ? 1 : 0);
            edgeRect.minY = rect->bottom - 1;
            edgeRect.maxX = rect->right - (edgeFlags[2] ? 1 : 0);
            edgeRect.maxY = rect->bottom;
            break;
        case 2:
            --innerRect.maxX;
            edgeRect.minX = rect->right - 1;
            edgeRect.minY = rect->top + (edgeFlags[3] ? 1 : 0);
            edgeRect.maxX = rect->right;
            edgeRect.maxY = rect->bottom - (edgeFlags[1] ? 1 : 0);
            break;
        case 3:
            ++innerRect.minY;
            edgeRect.minX = rect->left + (edgeFlags[0] ? 1 : 0);
            edgeRect.minY = rect->top;
            edgeRect.maxX = rect->right - (edgeFlags[2] ? 1 : 0);
            edgeRect.maxY = rect->top + 1;
            break;
        default:
            break;
        }

        if (!drawEdges) {
            continue;
        }
        ReleaseAndClear(self->mPreview.mEdgeHighlights[edge]);
        nGZSceneGraph::cIShapeRefNode *edgeNode = nullptr;
        const bool built = terrainFx->BuildLotOutline(&edgeRect, ts2_rva_1049aac, static_cast<uint8_t>(edge),
                                                      &roadStyle, &edgeNode);
        AssignOutNode(self->mPreview.mEdgeHighlights[edge], edgeNode);
        if (built) {
            sceneMgr->AddNode(edgeNode);
        }
    }

    static const cRZString kHousePlacementOK("housePlacementOKHighlight");
    static const cRZString kHousePlacementNotOK("housePlacementNotOKHighlight");
    const cRZString &lotStyle = valid ? kHousePlacementOK : kHousePlacementNotOK;

    ReleaseAndClear(self->mPreview.mLotHighlight);
    nGZSceneGraph::cIShapeRefNode *lotNode = nullptr;
    const bool builtLot = terrainFx->BuildLotOutline(&innerRect, ts2_rva_1049aac, 0, &lotStyle, &lotNode);
    AssignOutNode(self->mPreview.mLotHighlight, lotNode);
    if (builtLot) {
        sceneMgr->AddNode(lotNode);
        if (orientation < 4) {
            const int32_t rectArr[4] = {rect->left, rect->top, rect->right, rect->bottom};
            UpdatePreviewArrow(self, rectArr, static_cast<int32_t>(orientation));
            if (self->mLotPreviewNode != nullptr) {
                sceneMgr->AddNode(static_cast<nGZSceneGraph::cIShapeRefNode *>(self->mLotPreviewNode));
                self->mPreview.mModelAddedToScene = true;
            }
        }
    }
}

// 0x7aa64e
bool cTSUserToolPlaceLotHelpers::CheckRoadEdges(cTSUserToolPlaceLotBase *self, const std::vector<uint8_t> *edgeFlags)
{
    int32_t counts[4] = {};
    int32_t lengths[4] = {};
    bool anyFull = false;

    for (int edge = 0; edge < 4; ++edge) {
        self->mEdgeEnabled[edge] = false;
        const auto &vec = edgeFlags[edge];
        const int32_t len = static_cast<int32_t>(vec.size());
        int32_t count = 0;
        for (int32_t i = 0; i < len; ++i) {
            if (vec[static_cast<size_t>(i)] != 0) {
                ++count;
            }
        }
        counts[edge] = count;
        lengths[edge] = len;

        if (count == len) {
            self->mEdgeEnabled[edge] = true;
            anyFull = true;
        } else {
            for (int32_t i = 1; i <= len - 2; ++i) {
                if (vec[static_cast<size_t>(i)] != 0) {
                    return false;
                }
            }
        }
    }

    if (!anyFull) {
        return false;
    }

    for (int edge = 0; edge < 4; ++edge) {
        if (counts[edge] > 0 && counts[edge] < lengths[edge]) {
            const auto &vec = edgeFlags[edge];
            if (vec.front() != 0) {
                const int prevEdge = (edge + 3) & 3;
                if (counts[prevEdge] != lengths[prevEdge]) {
                    return false;
                }
            }
            if (vec.back() != 0) {
                const int nextEdge = (edge + 1) & 3;
                if (counts[nextEdge] != lengths[nextEdge]) {
                    return false;
                }
            }
        }
    }

    return true;
}

// 0x7aa755
bool cTSUserToolPlaceLotHelpers::HasBlockingOccupant(cTSUserToolPlaceLotBase *self, const int32_t *rect)
{
    ScopedOccupantList occupants;
    auto *const occupantMgr = static_cast<cITSNHoodOccupantManager *>(self->mOccupantMgr);
    if (!occupantMgr->FindOccupantsInRect(rect, kOccupantMaskAll, &occupants)) {
        return false;
    }

    const float minPt[2] = {static_cast<float>(rect[0]) * kTileSize, static_cast<float>(rect[1]) * kTileSize};
    const float maxPt[2] = {static_cast<float>(rect[2]) * kTileSize, static_cast<float>(rect[3]) * kTileSize};

    for (void **it = occupants.mFirst; it != occupants.mLast; ++it) {
        auto *const occ = static_cast<cITSNHoodOccupant *>(*it);
        if (occ->IntersectsBounds(minPt, maxPt) && !occ->GetProductFlag()) {
            return true;
        }
    }
    return false;
}

// 0x7aa86d
bool __stdcall cTSUserToolPlaceLotHelpers::ComputeDragOrientation(const float *startXY, const float *endXY,
                                                                  uint32_t *outOrientation)
{
    const float dx = endXY[0] - startXY[0];
    const float dy = endXY[1] - startXY[1];
    if (std::fabs(dx) + std::fabs(dy) < kMinDragManhattan) {
        return false;
    }

    const double angle = std::atan2(static_cast<double>(dy), static_cast<double>(dx));
    const float raw = static_cast<float>(4.5 - ((angle + kPiApproxDouble) + (angle + kPiApproxDouble)) / kPiApproxDouble);
    // Original uses the add-and-subtract-12582912.0f floor trick (exact for |raw| < 2^22).
    const int32_t step = static_cast<int32_t>(std::floor(raw));
    int32_t orient = (step + 4) % 4;
    if (orient < 0) {
        orient = 0;
    } else if (orient > 3) {
        orient = 3;
    }
    *outOrientation = static_cast<uint32_t>(orient);
    return true;
}

// 0x7aa961
void cTSUserToolPlaceLotHelpers::CreatePreviewArrow(cTSUserToolPlaceLotBase *self)
{
    if (self->mLotPreviewNode != nullptr) {
        return;
    }

    ReleaseAndClear(self->mLotPreviewNode);
    void *nodeOut = nullptr;
    if ((GZCOM()->GetClassObject(nGZSceneGraph::cShapeRefNodeImpl::kTypeWord,
                                 nGZSceneGraph::cIShapeRefNode::kIid, &nodeOut) & 0xffu) == 0) {
        return;
    }
    self->mLotPreviewNode = static_cast<cIGZUnknown *>(nodeOut);

    cRZAutoRefCount<nGZSceneGraph::cIShape> shape;
    if ((GZCOM()->GetClassObject(nGZSceneGraph::cShape::kClassId, nGZSceneGraph::cIShape::kIid,
                                 shape.AsPPVoid()) & 0xffu) == 0) {
        return;
    }

    cRZAutoRefCount<nGZSceneGraph::cIGeometryNode> geom;
    if ((GZCOM()->GetClassObject(nGZSceneGraph::cGeometryNode::kTypeId,
                                 nGZSceneGraph::cIGeometryNode::kIid, geom.AsPPVoid()) & 0xffu) == 0) {
        return;
    }

    cRZAutoRefCount<nGZSceneGraph::cIIndexedMeshBuilder> mesh;
    if ((GZCOM()->GetClassObject(nGZSceneGraph::cIndexedMeshBuilder::kClassId,
                                 nGZSceneGraph::cIIndexedMeshBuilder::kIid, mesh.AsPPVoid()) & 0xffu) == 0) {
        return;
    }

    geom->AddPart(static_cast<nGZSceneGraph::cIGeometryBuilder *>(mesh.Get()));
    mesh->Reset(false);

    const float positions[4][3] = {
        {-5.0f, -15.0f, 0.0f},
        {-5.0f,  15.0f, 0.0f},
        { 5.0f,  15.0f, 0.0f},
        { 5.0f, -15.0f, 0.0f},
    };
    const float uvs[4][2] = {
        {0.0f, 0.0f},
        {0.0f, 1.0f},
        {1.0f, 1.0f},
        {1.0f, 0.0f},
    };
    const float normal[3] = {0.0f, 0.0f, 1.0f};

    for (const float (&pos)[3] : positions) {
        mesh->AddPosition(pos);
    }
    for (const float (&uv)[2] : uvs) {
        mesh->AddTexCoord(uv, 0);
    }
    mesh->AddNormal(normal);
    mesh->SetGroupName("frontEdgeIndicator");
    mesh->MarkUnknown();
    for (uint32_t idx = 3;; --idx) {
        mesh->AddPositionIndex(idx);
        if (idx == 0) break;
    }
    for (int i = 0; i < 4; ++i) {
        mesh->AddNormalIndex(0);
    }
    for (uint32_t idx = 3;; --idx) {
        mesh->AddTexCoordIndex(idx, 0);
        if (idx == 0) break;
    }
    mesh->CommitGroup();
    mesh->Finish();

    shape->AddPart(geom.Get(), 0);
    shape->BindMaterial("lotPlacementArrow", "frontEdgeIndicator");
    static_cast<nGZSceneGraph::cIShapeRefNode *>(self->mLotPreviewNode)->AddShape(shape.Get());
}

// 0x7aaebc
bool __cdecl cTSUserToolPlaceLotHelpers::RecordPendingVertexHeight(int32_t x, int32_t y, float height,
                                                                   PlaceLotPendingHeightMap *map)
{
    const uint32_t key = static_cast<uint32_t>((x << 16) + y);
    const auto it = map->find(key);
    if (it == map->end()) {
        (*map)[key] = height;
        return true;
    }
    return it->second == height;
}

// 0x7ab40c
float cTSUserToolPlaceLotHelpers::GetEdgeHeight(const cTSUserToolPlaceLotBase *self, int32_t edge)
{
    return self->mEdgeEnabled[edge] ? self->mEdgeHeights[edge] : 0.0f;
}

// 0x7ab54d
bool cTSUserToolPlaceLotHelpers::HasLotOverlap(cTSUserToolPlaceLotBase *self, const int32_t *rect,
                                               const cITSLotInfo *ignoreLot)
{
    if (self->mPlaceNeighborhood->FindLotOverlapping(rect) == nullptr) {
        return false;
    }

    const int32_t inner[4] = {rect[0] + 1, rect[1] + 1, rect[2] - 1, rect[3] - 1};
    const void *const innerLot = self->mPlaceNeighborhood->FindLotOverlapping(inner);
    if (innerLot != nullptr && innerLot != ignoreLot) {
        return true;
    }

    auto *const occupantMgr = static_cast<cITSNHoodOccupantManager *>(self->mOccupantMgr);
    // ORIGINAL-BUG (0x7ab5aa..0x7ab61c): outer loop runs 4 identical passes over the same tile cells.
    for (int pass = 0; pass < 4; ++pass) {
        for (int32_t y = rect[1]; y < rect[3]; ++y) {
            for (int32_t x = rect[0]; x < rect[2]; ++x) {
                const int32_t cell[4] = {x, y, x + 1, y + 1};
                const void *const cellLot = self->mPlaceNeighborhood->FindLotOverlapping(cell);
                if (cellLot != nullptr && cellLot != ignoreLot &&
                    !occupantMgr->FindOccupantsInRect(cell, kOccupantMaskRoads, nullptr)) {
                    return true;
                }
            }
        }
    }
    return false;
}

// 0x7ab657
bool cTSUserToolPlaceLotHelpers::IsSlopeTooSteep(cTSUserToolPlaceLotBase *self, const int32_t *rect)
{
    float minH = FLT_MAX;
    float maxH = -FLT_MAX;
    int32_t minX = 0;
    int32_t minY = 0;
    int32_t maxX = 0;
    int32_t maxY = 0;

    for (int32_t y = rect[1]; y <= rect[3]; ++y) {
        for (int32_t x = rect[0]; x <= rect[2]; ++x) {
            const float h = self->mPlaceTerrain->GetHeightAt(x, y);
            if (h < minH) {
                minH = h;
                minX = x;
                minY = y;
            }
            if (h > maxH) {
                maxH = h;
                maxX = x;
                maxY = y;
            }
        }
    }

    const int32_t dx = maxX - minX;
    const int32_t dy = maxY - minY;
    if (dx == 0 && dy == 0) {
        return false;
    }

    const float dist = static_cast<float>(std::sqrt(static_cast<double>(dx * dx + dy * dy))) * kTileSize;
    return (maxH - minH) / dist > ts2_rva_1049aa8;
}

// 0x7ab7cd
bool cTSUserToolPlaceLotHelpers::CheckWaterEdge(cTSUserToolPlaceLotBase *self, const int32_t *rect,
                                                cITSBaseLotInfo *baseLotInfo)
{
    const float waterLevel = self->mPlaceTerrain->GetWaterLevel();
    float edgeHeight = 0.0f;
    // Original initializes lastEdge to the rect pointer (0x7ab7e5); -1 avoids pointer-as-int UB when no edge is enabled.
    int32_t lastEdge = -1;
    for (int32_t i = 0; i < 4; ++i) {
        if (self->mEdgeEnabled[i]) {
            edgeHeight = self->mEdgeHeights[i];
            lastEdge = i;
        }
    }

    if (edgeHeight - waterLevel > kWaterEdgeMaxRise) {
        return false;
    }

    if (baseLotInfo != nullptr) {
        // Original calls GetRoadHeight() twice and discards the first result (0x7ab854..0x7ab85d).
        (void)baseLotInfo->GetRoadHeight();
        const float roadHeight = baseLotInfo->GetRoadHeight();
        if (std::fabs(edgeHeight - roadHeight) > kWaterRoadMaxDelta) {
            return false;
        }
    }

    switch (lastEdge) {
    case 0:
        for (int32_t y = rect[1]; y <= rect[3]; ++y) {
            if (self->mPlaceTerrain->GetHeightAt(rect[2], y) <= waterLevel) {
                return true;
            }
        }
        break;
    case 1:
        for (int32_t x = rect[0]; x <= rect[2]; ++x) {
            if (self->mPlaceTerrain->GetHeightAt(x, rect[1]) <= waterLevel) {
                return true;
            }
        }
        break;
    case 2:
        for (int32_t y = rect[1]; y <= rect[3]; ++y) {
            if (self->mPlaceTerrain->GetHeightAt(rect[0], y) <= waterLevel) {
                return true;
            }
        }
        break;
    case 3:
        for (int32_t x = rect[0]; x <= rect[2]; ++x) {
            if (self->mPlaceTerrain->GetHeightAt(x, rect[3]) <= waterLevel) {
                return true;
            }
        }
        break;
    default:
        break;
    }

    return false;
}

// 0x7ab975
bool cTSUserToolPlaceLotHelpers::CanPlaceLot(cTSUserToolPlaceLotBase *self, const int32_t *rect,
                                             cITSLotInfo *existingLot, bool allowWater)
{
    if (!self->IsValidTile(static_cast<uint32_t>(rect[0]), static_cast<uint32_t>(rect[1])) ||
        !self->IsValidTile(static_cast<uint32_t>(rect[2]), static_cast<uint32_t>(rect[3]))) {
        return false;
    }
    if (HasLotOverlap(self, rect, existingLot)) {
        return false;
    }
    if (HasBlockingOccupant(self, rect)) {
        return false;
    }
    if (!allowWater) {
        for (int32_t y = rect[1]; y <= rect[3]; ++y) {
            for (int32_t x = rect[0]; x <= rect[2]; ++x) {
                if (self->mPlaceTerrain->IsVertexUnderWater(static_cast<uint32_t>(x), static_cast<uint32_t>(y))) {
                    return false;
                }
            }
        }
    }

    ScopedOccupantList occupants;
    auto *const occupantMgr = static_cast<cITSNHoodOccupantManager *>(self->mOccupantMgr);
    if (!occupantMgr->FindOccupantsInRect(rect, kOccupantMaskRoads, &occupants)) {
        return false;
    }
    if (IsSlopeTooSteep(self, rect)) {
        return false;
    }

    const cGZRect lotRect{rect[0], rect[1], rect[2], rect[3]};
    const cGZRect innerRect{rect[0] + 1, rect[1] + 1, rect[2] - 1, rect[3] - 1};
    const size_t width = static_cast<size_t>(rect[2] - rect[0]);
    const size_t height = static_cast<size_t>(rect[3] - rect[1]);
    std::vector<uint8_t> edgeFlags[4];
    edgeFlags[0].resize(height, 0);
    edgeFlags[2].resize(height, 0);
    edgeFlags[3].resize(width, 0);
    edgeFlags[1].resize(width, 0);

    for (void **it = occupants.mFirst; it != occupants.mLast; ++it) {
        auto *const occ = static_cast<cITSNHoodOccupant *>(*it);
        int32_t bounds[4] = {};
        occ->GetTileBounds(bounds);
        cGZRect occRect{bounds[0], bounds[1], bounds[2], bounds[3]};
        cGZRect inter{};
        if (!nGZGraphic4::cDraw2D::Intersect(&inter, &occRect, &lotRect) ||
            inter.right <= inter.left || inter.bottom <= inter.top) {
            continue;
        }
        if (RectsOverlapStrict(&innerRect, &inter)) {
            return false;
        }

        cRZAutoRefCount<cITSNHoodRoadOccupant> road;
        if (!occ->QueryInterface(cITSNHoodRoadOccupant::kIid, road.AsPPVoid())) {
            return false;
        }
        int connections = 0;
        for (uint32_t side = 0; side < 4; ++side) {
            if (road->HasRoadConnection(side)) {
                ++connections;
            }
        }
        if (connections < 2) {
            return false;
        }

        if (inter.left == lotRect.left) {
            const int32_t start = inter.top - lotRect.top;
            const int32_t end = inter.bottom - lotRect.top - 1;
            for (int32_t k = start; k <= end; ++k) {
                edgeFlags[0][static_cast<size_t>(k)] = 1;
            }
        }
        if (inter.bottom == lotRect.bottom) {
            const int32_t start = inter.left - lotRect.left;
            const int32_t end = inter.right - lotRect.left - 1;
            for (int32_t k = start; k <= end; ++k) {
                edgeFlags[1][static_cast<size_t>(k)] = 1;
            }
        }
        if (inter.right == lotRect.right) {
            const int32_t start = lotRect.bottom - inter.bottom;
            const int32_t end = lotRect.bottom - inter.top - 1;
            for (int32_t k = start; k <= end; ++k) {
                edgeFlags[2][static_cast<size_t>(k)] = 1;
            }
        }
        if (inter.top == lotRect.top) {
            const int32_t start = lotRect.right - inter.right;
            const int32_t end = lotRect.right - inter.left - 1;
            for (int32_t k = start; k <= end; ++k) {
                edgeFlags[3][static_cast<size_t>(k)] = 1;
            }
        }
    }

    if (!CheckRoadEdges(self, edgeFlags)) {
        return false;
    }

    cITSBaseLotInfo *baseLotInfo = nullptr;
    if (existingLot != nullptr) {
        baseLotInfo = static_cast<cITSBaseLotInfo *>(existingLot->GetBaseLotInfo());
    }
    if (!self->AlignLotEdges(rect, true)) {
        return false;
    }
    if (allowWater && !CheckWaterEdge(self, rect, baseLotInfo)) {
        return false;
    }
    return true;
}

// 0x7abce5
void cTSUserToolPlaceLotHelpers::FlattenBeachEdge(cTSUserToolPlaceLotBase *self, const int32_t *rect, int32_t edge)
{
    bool transpose = false;
    int32_t startOuter = 0;
    int32_t endOuter = 0;
    int32_t startInner = 0;
    int32_t endInner = 0;
    int32_t step = 1;

    switch (edge) {
    case 0:
        transpose = true;
        startOuter = rect[1];
        endOuter = rect[3];
        startInner = rect[2];
        endInner = rect[0];
        step = 1;
        break;
    case 1:
        transpose = false;
        startOuter = rect[0];
        endOuter = rect[2];
        startInner = rect[1];
        endInner = rect[3];
        step = -1;
        break;
    case 2:
        transpose = true;
        startOuter = rect[1];
        endOuter = rect[3];
        startInner = rect[0];
        endInner = rect[2];
        step = -1;
        break;
    case 3:
        transpose = false;
        startOuter = rect[0];
        endOuter = rect[2];
        startInner = rect[3];
        endInner = rect[1];
        step = 1;
        break;
    default:
        // Original reads the rect pointer itself as bounds (UB for edge outside 0..3).
        return;
    }

    auto *const terrain = self->mPlaceTerrain;
    const float waterLevel = terrain->GetWaterLevel();
    if (startOuter > endOuter) {
        return;
    }

    // Original uses the add-and-subtract-12582912.0f round-to-nearest-even trick (exact for |x| < 2^22).
    const float lowSnapped = std::rint((waterLevel - kBeachDropDepth) / kHeightSnapStep) * kHeightSnapStep;
    const float highSnapped = std::rint(waterLevel / kHeightSnapStep) * kHeightSnapStep;
    const int32_t v1 = startInner - step;
    const int32_t v2 = startInner - (step * 2);
    const int32_t vStart = startInner - (step * 3);

    for (int32_t u = startOuter; u <= endOuter; ++u) {
        if (transpose) {
            terrain->SetHeightAt(static_cast<uint32_t>(startInner), static_cast<uint32_t>(u), lowSnapped, true);
            terrain->SetHeightAt(static_cast<uint32_t>(v1), static_cast<uint32_t>(u), highSnapped, true);
            terrain->SetHeightAt(static_cast<uint32_t>(v2), static_cast<uint32_t>(u), highSnapped, true);
            for (int32_t v = vStart; v != endInner; v -= step) {
                if (terrain->GetHeightAt(v, u) < waterLevel) {
                    terrain->SetHeightAt(static_cast<uint32_t>(v), static_cast<uint32_t>(u), highSnapped, true);
                }
            }
        } else {
            terrain->SetHeightAt(static_cast<uint32_t>(u), static_cast<uint32_t>(startInner), lowSnapped, true);
            terrain->SetHeightAt(static_cast<uint32_t>(u), static_cast<uint32_t>(v1), highSnapped, true);
            terrain->SetHeightAt(static_cast<uint32_t>(u), static_cast<uint32_t>(v2), highSnapped, true);
            for (int32_t v = vStart; v != endInner; v -= step) {
                if (terrain->GetHeightAt(u, v) < waterLevel) {
                    terrain->SetHeightAt(static_cast<uint32_t>(u), static_cast<uint32_t>(v), highSnapped, true);
                }
            }
        }
    }
}

// 0x7abf3f
void __stdcall cTSUserToolPlaceLotHelpers::PostLotPlacementMessage(uint32_t data1, const int32_t *pos, bool flag)
{
    auto *const server = static_cast<cIGZMessageServer2 *>(GetCachedMessageServer());
    cRZAutoRefCount<cIGZMessage2Standard> msg;
    if (auto *const raw = new cRZMessage2Standard()) {
        msg.Assign(static_cast<cIGZMessage2Standard *>(raw));
    }
    msg->SetType(kMsgLotPlacement);
    msg->SetData1(data1);
    msg->SetData2(static_cast<uint32_t>(pos[0]));
    msg->SetData3(static_cast<uint32_t>(pos[1]));
    msg->SetData4(flag ? 1u : 0u);
    server->MessageSend(msg.Get());
}

// 0x7abfed
void cTSUserToolPlaceLotHelpers::UpdatePreviewArrow(cTSUserToolPlaceLotBase *self, const int32_t *rect,
                                                    int32_t orientation)
{
    if (self->mLotPreviewNode == nullptr) {
        CreatePreviewArrow(self);
    }
    if (self->mLotPreviewNode == nullptr) {
        return;
    }

    const float ax = ts2_rva_1049ad8;
    const float ay = ts2_rva_1049adc;
    const float az = ts2_rva_1049ae0;
    const float invLen = 1.0f / static_cast<float>(std::sqrt(static_cast<double>(ax * ax + ay * ay + az * az)));
    const int32_t steps = (5 - orientation) % 4;
    const float halfAngle = static_cast<float>(steps * 90) * kDegreesToRadians * 0.5f;
    const float sinHalf = static_cast<float>(std::sin(static_cast<double>(halfAngle)));
    const float cosHalf = static_cast<float>(std::cos(static_cast<double>(halfAngle)));
    const float quat[4] = {invLen * ax * sinHalf, invLen * ay * sinHalf, invLen * az * sinHalf, cosHalf};

    auto *const previewNode = static_cast<nGZSceneGraph::cIShapeRefNode *>(self->mLotPreviewNode);
    previewNode->SetRotation(quat);

    const float x0 = static_cast<float>(rect[0]) * kTileSize;
    const float y0 = static_cast<float>(rect[1]) * kTileSize;
    const float x1 = static_cast<float>(rect[2]) * kTileSize;
    const float y1 = static_cast<float>(rect[3]) * kTileSize;
    float pos[3] = {0.0f, 0.0f, 0.0f};
    switch (orientation) {
    case 0:
        pos[0] = x0;
        pos[1] = (y1 + y0) * 0.5f;
        break;
    case 1:
        pos[0] = (x1 + x0) * 0.5f;
        pos[1] = y1;
        break;
    case 2:
        pos[0] = x1;
        pos[1] = (y1 + y0) * 0.5f;
        break;
    case 3:
        pos[0] = (x1 + x0) * 0.5f;
        pos[1] = y0;
        break;
    default:
        break;
    }

    pos[2] = self->mPlaceTerrain->GetInterpolatedHeight(pos[0], pos[1]);
    previewNode->SetTranslation(pos);
}

// 0x7ac426
void cTSUserToolPlaceLotHelpers::RemoveRemovableOccupants(cTSUserToolPlaceLotBase *self, const int32_t *rect)
{
    ScopedOccupantList occupants;
    auto *const occupantMgr = static_cast<cITSNHoodOccupantManager *>(self->mOccupantMgr);
    if (!occupantMgr->FindOccupantsInRect(rect, kOccupantMaskFloraAndProps, &occupants)) {
        return;
    }

    const float minPt[2] = {static_cast<float>(rect[0]) * kTileSize, static_cast<float>(rect[1]) * kTileSize};
    const float maxPt[2] = {static_cast<float>(rect[2]) * kTileSize, static_cast<float>(rect[3]) * kTileSize};

    for (void **it = occupants.mFirst; it != occupants.mLast; ++it) {
        auto *const occ = static_cast<cITSNHoodOccupant *>(*it);
        if (!occ->IntersectsBounds(minPt, maxPt)) {
            continue;
        }
        cITSProductNeighborhoodObject *const product = occ->GetCatalogResource();
        if (product != nullptr && As<cIProductRemovableView>(product)->IsRemovableOnLotPlace()) {
            occupantMgr->RemoveOccupant(occ);
        }
    }
}

// 0x7ac5cf
void __stdcall cTSUserToolPlaceLotHelpers::PostMoveLotMessage(uint32_t data1, uint32_t data2, bool flag)
{
    auto *const server = static_cast<cIGZMessageServer2 *>(GetCachedMessageServer());
    cRZAutoRefCount<cIGZMessage2Standard> msg;
    if (auto *const raw = new cRZMessage2Standard()) {
        msg.Assign(static_cast<cIGZMessage2Standard *>(raw));
    }
    msg->SetType(kMsgMoveLot);
    msg->SetData1(data1);
    msg->SetData2(data2);
    msg->SetData3(flag ? 1u : 0u);
    server->MessageSend(msg.Get());
}

// 0x7ac66f
void cTSUserToolPlaceLotHelpers::CancelTool(cTSUserToolPlaceLotBase *self)
{
    self->mCancelled = true;
    cRZAutoRefCount<cIGZMessage2Standard> msg;
    if (auto *const raw = new cRZMessage2Standard()) {
        msg.Assign(static_cast<cIGZMessage2Standard *>(raw));
    }
    if (msg) {
        msg->SetType(kMsgCancelTool);
        msg->SetData1(kMsgCancelToolData1);
        auto *const server = static_cast<cIGZMessageServer2 *>(GetCachedMessageServer());
        server->MessagePost(msg.Get(), false);
    }
}

// 0x7ac78f
void cTSUserToolPlaceLotHelpers::UpdateLotTerrainType(cTSUserToolPlaceLotBase *self, cITSLotInfo *lot)
{
    cRZString altName;
    TerrainTypeIdVector typeIds;
    int32_t edgeStrip[4] = {};
    lot->GetEdgeStrip(edgeStrip);
    self->mPlaceTerrain->GetRectTypeWeights(reinterpret_cast<const uint32_t *>(edgeStrip), &typeIds, 1);
    if (!typeIds.empty()) {
        self->mPlaceTerrain->GetTypeAltName(typeIds[0], &altName);
        lot->SetDescription(&altName);
    }
}

// 0x7ac84a
void cTSUserToolPlaceLotHelpers::SetRotationCursor(cTSUserToolPlaceLotBase *self, uint32_t orientation)
{
    if (orientation < 4 && self->mSceneGraphWin != nullptr) {
        self->mSceneGraphWin->SetCursor(kRotationCursors[orientation]);
    }
}

// 0x7ac862
void cTSUserToolPlaceLotHelpers::ApplyPendingVertexHeights(cTSUserToolPlaceLotBase *self,
                                                           const PlaceLotPendingHeightMap *map)
{
    for (const auto &entry : *map) {
        const uint32_t key = entry.first;
        self->mPlaceTerrain->SetHeightAt(key >> 16, key & 0xffffu, entry.second, true);
    }
}

// 0x7ac8f2
void cTSUserToolPlaceLotHelpers::SnapRoadsInRect(cTSUserToolPlaceLotBase *self, const int32_t *rect)
{
    if (self->mOccupantMgr != nullptr) {
        static_cast<cITSNHoodOccupantManager *>(self->mOccupantMgr)->SnapRoadsInRect(rect);
    }
}

// 0x7ac904
bool cTSUserToolPlaceLotHelpers::CheckAndApplyLotHeights(cTSUserToolPlaceLotBase *self, int32_t lotId,
                                                         cITSBaseLotInfo *lotInfo, int32_t originX, int32_t originY,
                                                         int32_t rotation, bool dryRun)
{
    PlaceLotPendingHeightMap heightMap;
    ScopedOccupantList occupants;
    LotHeightVector heights;

    if (!lotInfo->GetHeights(&heights)) {
        return false;
    }

    int32_t width = 0;
    int32_t depth = 0;
    lotInfo->GetSize(&width, &depth);
    if (static_cast<int32_t>(heights.size()) != (width + 1) * (depth + 1)) {
        return false;
    }

    const int32_t baseRot = static_cast<int32_t>(lotInfo->GetRotation());
    const int32_t localRect[4] = {0, 0, width, depth};
    cGZRect edgeStrip{};
    cTSUserToolPlaceLotBase::ComputeEdgeRect(baseRot, localRect, &edgeStrip.left);

    const float baseHeight = GetEdgeHeight(self, rotation);
    const int32_t deltaRot = ((rotation - baseRot) + 4) % 4;
    auto *const occupantMgr = static_cast<cITSNHoodOccupantManager *>(self->mOccupantMgr);

    size_t idx = 0;
    int32_t rx = 0;
    int32_t ry = 0;
    for (int32_t y = 0; y <= depth; ++y) {
        for (int32_t x = 0; x <= width; ++x, ++idx) {
            const float targetHeight = baseHeight + heights[idx];
            switch (deltaRot) {
            case 0:
                rx = x;
                ry = y;
                break;
            case 1:
                rx = y;
                ry = width - x;
                break;
            case 2:
                rx = width - x;
                ry = depth - y;
                break;
            case 3:
                rx = depth - y;
                ry = x;
                break;
            default:
                break;
            }

            const int32_t wx = originX + rx;
            const int32_t wy = originY + ry;
            if (!RecordPendingVertexHeight(wx, wy, targetHeight, &heightMap)) {
                return false;
            }

            if (RectContainsPointInclusive(&edgeStrip, x, y)) {
                continue;
            }

            const float curHeight = self->mPlaceTerrain->GetHeightAt(wx, wy);
            if (std::fabs(curHeight - targetHeight) <= kHeightMatchTolerance) {
                continue;
            }

            const int32_t around[4] = {wx - 1, wy - 1, wx + 1, wy + 1};
            auto *const overlap = static_cast<cITSLotInfo *>(self->mPlaceNeighborhood->FindLotOverlapping(around));
            if (overlap != nullptr && overlap->GetLotNumber() != lotId) {
                return false;
            }

            if (!occupantMgr->FindOccupantsInRect(around, kOccupantMaskRoads, &occupants)) {
                continue;
            }

            cTSNHoodRoadTileCoordVector corners;
            for (void **it = occupants.mFirst; it != occupants.mLast; ++it) {
                auto *const occ = static_cast<cIGZUnknown *>(*it);
                cRZAutoRefCount<cITSNHoodRoadOccupant> road;
                if (!occ->QueryInterface(cITSNHoodRoadOccupant::kIid, road.AsPPVoid())) {
                    continue;
                }
                const cTSNHoodRoadTileCoord tile{wx, wy};
                road->GetConnectedTileCorners(&tile, &corners);
                for (const cTSNHoodRoadTileCoord &corner : corners) {
                    if (!RecordPendingVertexHeight(corner.mX, corner.mY, targetHeight, &heightMap)) {
                        return false;
                    }
                }
            }
        }
    }

    if (!dryRun) {
        ApplyPendingVertexHeights(self, &heightMap);
    }
    return true;
}

// 0x7aaf1b
void cTSUserToolPlaceLotBase::AlignSurroundingEdgeOccupants(const int32_t *rect, int32_t skipEdge, float targetHeight)
{
    int32_t skipEdgeRect[4] = {};
    ComputeEdgeRect(skipEdge, rect, skipEdgeRect);
    const int32_t expanded[4] = {rect[0] - 1, rect[1] - 1, rect[2] + 1, rect[3] + 1};
    PlaceLotRefVector occupants;

    for (int32_t edge = 0; edge < 4; ++edge) {
        int32_t edgeRect[4] = {};
        ComputeEdgeRect(edge, expanded, edgeRect);
        if (edgeRect[0] < 0 || edgeRect[1] < 0 || edgeRect[0] > mPlaceWidth || edgeRect[1] > mPlaceHeight ||
            edgeRect[2] < 0 || edgeRect[3] < 0 || edgeRect[2] > mPlaceWidth || edgeRect[3] > mPlaceHeight) {
            continue;
        }
        occupants.clear();
        As<cIOccupantMgrCollectView>(mOccupantMgr)->CollectOccupantsInRect(edgeRect, kOccupantMaskRoads,
                                                                           &occupants);
        if (occupants.empty()) {
            continue;
        }
        bool useInitial = false;
        float compatHeight = 0.0f;
        if (RectsOverlapInclusive(edgeRect, skipEdgeRect)) {
            useInitial = true;
            compatHeight = targetHeight;
        }
        if (FindCompatibleEdgeHeight(&occupants, &compatHeight, useInitial)) {
            const float snapped = std::rint(compatHeight / kHeightSnapStep) * kHeightSnapStep;
            SetOccupantRectHeights(&occupants, snapped);
        }
    }
}

// 0x7ac705 (138 B, ret 4): snaps every terrain vertex in rect on mPlaceTerrain to 0.1875f increments when it differs.
void cTSUserToolPlaceLotBase::SnapTerrainRectHeights(const int32_t *rect)
{
    for (int32_t y = rect[1]; y <= rect[3]; ++y) {
        for (int32_t x = rect[0]; x <= rect[2]; ++x) {
            const float h = mPlaceTerrain->GetHeightAt(x, y);
            const float snapped = std::rint(h / kHeightSnapStep) * kHeightSnapStep;
            if (snapped != h) {
                mPlaceTerrain->SetHeightAt(static_cast<uint32_t>(x), static_cast<uint32_t>(y), snapped, true);
            }
        }
    }
}
