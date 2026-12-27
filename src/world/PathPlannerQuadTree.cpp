#include "world/PathPlannerQuadTree.h"

#include "gz/cRZAutoRefCount.h"
#include "world/PathPlannerPath.h"

#include <cfloat>
#include <cmath>
#include <new>

namespace nPathPlanner {

namespace {

// Costs above this are "cannot pass" (0xda7504, FLT_MAX / 2).
constexpr float kUnreachable = 1.7014117e38f;
// How far inside a cell a step from a neighbour lands (0xda74e8), and the run below which the goal line is level
// (0xda74e0).
constexpr float kBorderInset = 0.01f;
constexpr float kLevelRun = 0.0001f;
// The least fraction of a segment ClipSegment counts as passing through a cell (0xda7658).
constexpr float kMinClip = 1e-5f;

// The straight-line distance (the planner's sqrt through double).
float Distance(float dx, float dy) { return float(std::sqrt(double(dy * dy + dx * dx))); }

// A cell's centre along one axis, computed through double as the cost code does (the cell's own position, set by
// Init, is computed in float).
float Centre(int32_t index, float size) { return float((double(index) + 0.5) * double(size)); }

// The search's level rules: which mFlags bit of cSearchParams excludes cells of a level (0x206250, 0x206d90).
uint32_t ExcludingFlag(uint32_t level)
{
    switch (level) {
    case 2: case 3: return 0x001;
    case 4: case 5: return 0x002;
    case 6: case 7: return 0x004;
    case 8: case 9: return 0x008;
    case 10: case 11: return 0x010;
    case 12: case 13: return 0x400;
    case 14: case 15: return 0x020;
    default: return 0;
    }
}

constexpr uint32_t kLevelRuleFlags = 0x43f;    // the flags ExcludingFlag can name
constexpr uint32_t kSearchFlatCost = 0x040;    // cells of level 0 cost 1 (0x206250)
constexpr uint32_t kSearchAvoidRuled = 0x080;  // ruled-out cells cost 1000
constexpr uint32_t kSearchIgnoreRuled = 0x100; // ruled-out cells cost 1

// The level and the flags Init and the leaf with no level-giving edge leave: level 0x11, the cell's level unknown.
constexpr uint32_t kUnknownLevel = 0x11000;

} // namespace

// ---- construction ----

// 0x205200. The original leaves mFlags unset before Init, which keeps its bits under 0xffff1100: a fresh cell's
// are zero here.
cQuadTreeCell::cQuadTreeCell(int32_t depth, int32_t column, int32_t row, int32_t level, float size)
    : cAStarGraphNode(0.0f, 0.0f, 0)
{
    Init(depth, column, row, level, size);
}

// 0x205300: the edges' storage, the children, then the base.
cQuadTreeCell::~cQuadTreeCell() = default;

// 0x2053b0.
void *cQuadTreeCell::operator new(size_t) { return Pool().rz::cRZFastFixedAllocator2Common::Alloc(); }

// 0x2053e0 (0x205460 frees through `::delete` instead when asked to).
void cQuadTreeCell::operator delete(void *block)
{
    if (block) Pool().rz::cRZFastFixedAllocator2<kSize>::Free(block);
}

// 0x206760: the level is set on either side of the position, as the original does.
void cQuadTreeCell::Init(int32_t depth, int32_t column, int32_t row, int32_t level, float size)
{
    mDepth = depth;
    mCostScale = FLT_MAX;
    mColumn = column;
    mRow = row;
    SetLevel(level);
    mSize = size;
    mFlags = (mFlags & 0xffff1100) | kUnknownLevel | kUniform;
    mParentCell = nullptr;
    if (!mFixedPosition) {
        mX = (float(column) + 0.5f) * size;
        mY = (float(row) + 0.5f) * size;
    }
    SetLevel(level);
    for (fx::CountedRef<cQuadTreeCell> &child : mChildren) child.Reset();
    mEdges.clear();
}

// 0x206d30.
void cQuadTreeCell::SetChild(int32_t index, cQuadTreeCell *cell)
{
    if (cell) cell->mParentCell = this;
    if (mChildren[index].Get()) mChildren[index]->mParentCell = nullptr;
    mChildren[index].Assign(cell);
}

// 0x208790: fields +0x00..+0x2c cleared (the cost too); the evaluated answer (+0x30, +0x34) is left as it was.
void cQuadTreeCell::Square(cCellEdge *square) const
{
    square->mUnidentified10 = 0;
    square->mCost = 0.0f;
    square->mLevel = 0;
    square->mSide = 0;
    square->mFlags = 0;
    square->mId = 0;
    square->mCallback = nullptr;
    square->mData = nullptr;
    square->mEvaluated = false;
    square->mBounds[0] = float(mColumn) * mSize;
    square->mBounds[1] = float(mRow) * mSize;
    square->mBounds[2] = float(mColumn + 1) * mSize;
    square->mBounds[3] = float(mRow + 1) * mSize;
}

// ---- graph node ----

// 0x206d20.
void cQuadTreeCell::ResetSearch()
{
    mFlags &= ~kLevelRuled;
    cAStarGraphNode::ResetSearch();
}

// 0x205a40.
float cQuadTreeCell::StepCost(cSearchParams *params, cAStarGraphNode *from, const float *goal, float fromX, float fromY,
                              float *outX, float *outY, cPortal **crossed, uint16_t *side, bool fixed)
{
    if (!from) {
        *outX = mX;
        *outY = mY;
        return 0.0f;
    }

    if (from->IsMarker()) {
        // From a marker: the marker itself, clamped into the cell.
        if (fixed) {
            *outX = mX;
            *outY = mY;
        } else {
            const float loX = float(mColumn) * mSize;
            const float hiX = float(mColumn + 1) * mSize;
            const float x = fromX <= loX ? loX : fromX;
            *outX = hiX < x ? hiX : x;
            const float loY = float(mRow) * mSize;
            const float hiY = float(mRow + 1) * mSize;
            const float y = fromY <= loY ? loY : fromY;
            *outY = hiY < y ? hiY : y;
        }
        return PathCost(params, *outX, *outY, fromX, fromY, crossed, side);
    }

    cQuadTreeCell *cell = from->Cell();
    if (!cell) {
        if (fixed) {
            *outX = mX;
            *outY = mY;
        } else {
            *outX = Centre(mColumn, mSize);
            *outY = Centre(mRow, mSize);
        }
        return PathCost(params, *outX, *outY, fromX, fromY, crossed, side);
    }

    if (fixed) {
        *outX = mX;
        *outY = mY;
    } else {
        const float rowHi = float(mRow + 1) * mSize;
        const float rowLo = float(mRow) * mSize;
        const float colHi = float(mColumn + 1) * mSize;
        const float colLo = float(mColumn) * mSize;
        const float cellRowLo = float(cell->mRow) * cell->mSize;
        const float cellRowHi = float(cell->mRow + 1) * cell->mSize;
        const float cellColLo = float(cell->mColumn) * cell->mSize;
        const float cellColHi = float(cell->mColumn + 1) * cell->mSize;
        // The gaps between the two cells along each axis (the larger one is the border the step crosses).
        const float gapY = cellRowLo - rowHi > rowLo - cellRowHi ? cellRowLo - rowHi : rowLo - cellRowHi;
        const float gapX = cellColLo - colHi > colLo - cellColHi ? cellColLo - colHi : colLo - cellColHi;
        const float fromCellX = cell->mX;
        const float fromCellY = cell->mY;

        if (gapY >= gapX) {
            // Across a horizontal border: just inside it, where the line from the neighbour to the goal meets it,
            // kept within the span the two cells share.
            const float cellY = Centre(cell->mRow, cell->mSize);
            const float y = rowLo > cellY ? rowLo + kBorderInset : rowHi - kBorderInset;
            *outY = y;
            const float lo = (cellColLo > colLo ? cellColLo : colLo) + kBorderInset;
            const float hi = (cellColHi < colHi ? cellColHi : colHi) - kBorderInset;
            float x = goal[0];
            if (((goal[1] >= y && y >= cellY) || (y >= goal[1] && cellY >= y)) &&
                std::fabs(goal[1] - fromCellY) > kLevelRun) {
                x = (goal[0] - fromCellX) * (y - fromCellY) / (goal[1] - fromCellY) + fromCellX;
            }
            *outX = lo >= x ? lo : (hi < x ? hi : x);
        } else {
            // Across a vertical border, the same way.
            const float cellX = Centre(cell->mColumn, cell->mSize);
            const float x = colLo > cellX ? colLo + kBorderInset : colHi - kBorderInset;
            *outX = x;
            const float lo = (cellRowLo > rowLo ? cellRowLo : rowLo) + kBorderInset;
            const float hi = (cellRowHi < rowHi ? cellRowHi : rowHi) - kBorderInset;
            float y = goal[1];
            if (((goal[0] >= x && x >= cellX) || (x >= goal[0] && cellX >= x)) &&
                std::fabs(goal[0] - fromCellX) > kLevelRun) {
                y = (goal[1] - fromCellY) * (x - fromCellX) / (goal[0] - fromCellX) + fromCellY;
            }
            *outY = lo >= y ? lo : (hi < y ? hi : y);
        }
    }
    return PathCostVia(params, *outX, *outY, fromX, fromY, cell, crossed, side);
}

// 0x206250.
float cQuadTreeCell::CostScale(cSearchParams *params)
{
    ApplyLevelRules(params);
    if (!(mFlags & kLevelRuled)) {
        if (params && (params->mFlags & kSearchFlatCost) && LevelBits() < (1u << kLevelShift)) return 1.0f;
        return mCostScale;
    }
    if (params) {
        if (params->mFlags & kSearchAvoidRuled) return 1000.0f;
        if (params->mFlags & kSearchIgnoreRuled) return 1.0f;
    }
    const uint32_t level = LevelBits();
    if (level < 0x6000) return 1.0f;
    if (level < 0x8000) return 2.0f;
    if (level < 0xc000) return 3.0f;
    return 4.0f;
}

// ---- costs ----

// 0x205570.
float cQuadTreeCell::PathCost(cSearchParams *params, float fromX, float fromY, float toX, float toY, cPortal **crossed,
                              uint16_t *side)
{
    const float scale = CostScale(params);
    if (scale > kUnreachable) return FLT_MAX;

    cPortal *portal = nullptr;
    cCellEdge *edge = nullptr;
    float portalCost = 0.0f;
    float cost;
    if (FindPortalEdge(&portal, &edge) &&
        CrossPortal(params, edge, portal, fromX, fromY, toX, toY, &portalCost, crossed, side)) {
        cost = portalCost > kUnreachable ? FLT_MAX : Distance(fromX - toX, fromY - toY) * scale + portalCost;
    } else {
        cost = Distance(fromX - toX, fromY - toY) * scale;
    }
    if (portal) portal->Release();
    return cost;
}

// 0x205730: the walk's share outside `other` is costed at this cell's scale, the rest at the other's; either cell's
// portal on the way adds its crossing cost.
float cQuadTreeCell::PathCostVia(cSearchParams *params, float fromX, float fromY, float toX, float toY,
                                 cQuadTreeCell *other, cPortal **crossed, uint16_t *side)
{
    const float otherScale = other->CostScale(params);
    if (otherScale > kUnreachable) return FLT_MAX;
    const float thisScale = CostScale(params);
    if (thisScale > kUnreachable) return FLT_MAX;

    // The fraction of the walk from (fromX, fromY) that lies outside `other`, by the first of its sides it crosses.
    float outside = 0.0f;
    if (other != this) {
        const float size = other->mSize;
        float border = float(other->mColumn + 1) * size;
        float from = fromX;
        float to = toX;
        bool crosses = from > border && from != to;
        if (!crosses) {
            border = float(other->mColumn) * size;
            crosses = border > from && from != to;
        }
        if (!crosses) {
            from = fromY;
            to = toY;
            border = float(other->mRow + 1) * size;
            crosses = from > border && from != to;
        }
        if (!crosses) {
            border = float(other->mRow) * size;
            crosses = border > from && from != to;
        }
        if (crosses) {
            const float t = (from - border) / (from - to);
            outside = 0.0f > t ? 0.0f : (1.0f < t ? 1.0f : t);
        }
    }

    const float distance = Distance(toX - fromX, toY - fromY);
    const float thisWeight = outside * thisScale;
    const float otherWeight = (1.0f - outside) * otherScale;

    cPortal *portal = nullptr;
    cCellEdge *edge = nullptr;
    float portalCost = 0.0f;
    bool viaPortal = FindPortalEdge(&portal, &edge) &&
                     CrossPortal(params, edge, portal, toX, toY, fromX, fromY, &portalCost, crossed, side);
    if (!viaPortal) {
        if (portal) {
            portal->Release();
            portal = nullptr;
        }
        portalCost = 0.0f;
        viaPortal = other->FindPortalEdge(&portal, &edge) &&
                    other->CrossPortal(params, edge, portal, toX, toY, fromX, fromY, &portalCost, crossed, side);
    }

    float cost;
    if (!viaPortal) {
        cost = (thisWeight + otherWeight) * distance;
    } else if (portalCost > kUnreachable) {
        cost = FLT_MAX;
    } else {
        cost = (thisWeight + otherWeight) * distance + portalCost;
    }
    if (portal) portal->Release();
    return cost;
}

// 0x206a90.
bool cQuadTreeCell::CrossPortal(cSearchParams *params, cCellEdge *edge, cPortal *portal, float fromX, float fromY,
                                float toX, float toY, float *cost, cPortal **crossed, uint16_t *side)
{
    if (!edge || !portal) return false;
    const uint16_t fromSide = portal->SideOf(fromX, fromY);
    const uint16_t toSide = portal->SideOf(toX, toY);
    if (fromSide == toSide) return false;
    if (cost) {
        if (!portal->IsBlocked(params, fromSide == 1)) {
            *cost = portal->mWidth;
        } else if (params && (params->mFlags & cSearchParams::kBlockedPortalsCost)) {
            *cost = cSearchParams::kBlockedPortalCost;
        } else {
            *cost = FLT_MAX;
        }
    }
    if (crossed) {
        *crossed = portal;
        portal->AddRef();
    }
    if (side) *side = fromSide;
    return true;
}

// 0x206070: only a leaf's first side-0 edge is looked at.
bool cQuadTreeCell::FindPortalEdge(cPortal **portal, cCellEdge **edge)
{
    if (HasChildren() || !HasSide0Edge()) return false;
    for (cCellEdge *candidate : mEdges) {
        if (candidate->mSide != 0) continue;
        if (!candidate->mData) return false;
        cRZAutoRefCount<cPortal> found;
        candidate->mData->QueryInterface(cPortal::kIid, found.AsPPVoid());
        if (!found) return false;
        if (edge) *edge = candidate;
        *portal = found.Get();
        found->AddRef();
        return true;
    }
    return false;
}

// 0x206b80: unlike FindPortalEdge, a parent's own edges count too.
bool cQuadTreeCell::CrossesPortal(cSearchParams *params, float fromX, float fromY, float toX, float toY, float *cost,
                                  cPortal **crossed, uint16_t *side)
{
    if (!HasSide0Edge()) return false;
    for (cCellEdge *edge : mEdges) {
        if (edge->mSide != 0) continue;
        if (!edge->mData) return false;
        cRZAutoRefCount<cPortal> portal;
        edge->mData->QueryInterface(cPortal::kIid, portal.AsPPVoid());
        if (!portal) return false;
        return CrossPortal(params, edge, portal.Get(), fromX, fromY, toX, toY, cost, crossed, side);
    }
    return false;
}

// ---- cached answers ----

// 0x206480.
bool cQuadTreeCell::HasCallbackEdge()
{
    if (mFlags & kCallbackEdgesDirty) {
        mFlags &= ~(kCallbackEdgesDirty | kHasCallbackEdge);
        for (cCellEdge *edge : mEdges) {
            if (edge->mCallback) {
                mFlags |= kHasCallbackEdge;
                break;
            }
        }
    }
    return (mFlags & kHasCallbackEdge) != 0;
}

// 0x2063e0.
bool cQuadTreeCell::HasSide1Edge()
{
    if (mFlags & kSide1EdgesDirty) {
        mFlags &= ~(kSide1EdgesDirty | kHasSide1Edge);
        for (cCellEdge *edge : mEdges) {
            if (edge->mSide == 1) {
                mFlags |= kHasSide1Edge;
                break;
            }
        }
    }
    return (mFlags & kHasSide1Edge) != 0;
}

// 0x206160
void cQuadTreeCell::ReportObstacles(cSearchParams *params, cPathObstacleInfo *info)
{
    cQuadTreeCell *cell = this;
    while (cell->HasChildren()) {
        if (!cell->Uniform()) return;
        cell = cell->mChildren[0].Get();
    }
    if (cell->HasSide0Edge()) return;
    for (cCellEdge *edge : cell->mEdges) {
        uint32_t level = edge->mLevel;
        if (edge->mCallback) {
            edge->Evaluate(params);
            level = edge->mEvaluatedLevel;
        }
        // Each edge whose level is above 1 is reported. The image does not check info, which FindPath passes from an
        // unchecked QueryInterface; a null one reports nothing here.
        if (level > 1 && info) info->AddObstacle(edge->mSide, edge->mId);
    }
}

// 0x206430
bool cQuadTreeCell::HasSide0Edge()
{
    if (mFlags & kSide0EdgesDirty) {
        mFlags &= ~(kSide0EdgesDirty | kHasSide0Edge);
        for (cCellEdge *edge : mEdges) {
            if (edge->mSide == 0) {
                mFlags |= kHasSide0Edge;
                break;
            }
        }
    }
    return (mFlags & kHasSide0Edge) != 0;
}

// 0x2063b0: down the first children to a leaf.
float cQuadTreeCell::FirstLeafCostScale()
{
    // ORIGINAL-BUG: 0x2063b0 follows child 0 whenever any child is set, without checking child 0 itself. The quad tree
    // always sets all four children together, so the null child is never reached.
    if (HasChildren()) return mChildren[0]->FirstLeafCostScale();
    return CostScale(nullptr);
}

void cQuadTreeCell::ApplyLevelRules(cSearchParams *params)
{
    if (mFlags & kCostDirty) Recompute(params);
    const uint32_t flags = mFlags;
    mFlags &= ~kLevelRuled;
    if (!params) return;
    const uint32_t level = (flags & kLevelMask) >> kLevelShift;
    if (params->mLevelLimit < 2 || params->mLevelLimit < level) {
        if (params->mFlags & kLevelRuleFlags) {
            const uint32_t excluding = ExcludingFlag(level);
            if (params->mFlags & excluding) mFlags |= kLevelRuled;
        }
    } else {
        params->mLevelLimit = level;
        if (LevelBits() > (1u << kLevelShift)) mFlags |= kLevelRuled;
    }
}

// 0x206d90.
void cQuadTreeCell::Recompute(cSearchParams *params)
{
    mFlags &= ~(kHasSide1Edge | kHasSide0Edge);

    if (HasChildren()) {
        if (!Uniform()) {
            mCostScale = FLT_MAX;
            mFlags = (mFlags & ~kLevelMask) | kUnknownLevel;
        } else {
            cQuadTreeCell *first = mChildren[0].Get();
            first->ApplyLevelRules(params);
            if (first->mFlags & kLevelRuled) {
                mFlags &= ~kLevelMask;
            } else {
                mFlags = (mFlags & ~kLevelMask) | first->LevelBits();
            }
            mCostScale = first->CostScale(params);
        }
        mFlags &= ~kCostDirty;
        return;
    }

    // A leaf: the dearest edge sets the cost and the highest level-giving edge the level. Once a portal edge is seen,
    // only it and the edges of level 0 or 1 count (the scan starts over from the first edge).
    float cost = 1.0f;
    int32_t level = 0;
    bool levelGiven = false;
    auto take = [&](float edgeCost, uint32_t edgeLevel) {
        cost = edgeCost > cost ? edgeCost : cost;
        if (level < int32_t(edgeLevel)) level = int32_t(edgeLevel);
    };
    for (auto it = mEdges.begin(); it != mEdges.end(); ++it) {
        if ((*it)->mSide == 0 && !(mFlags & kHasSide0Edge)) {
            mFlags |= kHasSide0Edge;
            cost = 1.0f;
            level = 0;
            it = mEdges.begin();
        }
        cCellEdge *edge = *it;
        if (edge->mFlags & cCellEdge::kSetsLevel) levelGiven = true;

        if (edge->mSide == 1) {
            // A portal beside the cell counts while it is closed on the cell's side.
            mFlags |= kHasSide1Edge;
            cRZAutoRefCount<cPortal> portal;
            if (edge->mData) edge->mData->QueryInterface(cPortal::kIid, portal.AsPPVoid());
            if (portal && portal->IsClosed(portal->SideOf(Centre(mColumn, mSize), Centre(mRow, mSize)))) {
                take(edge->mCost, edge->mLevel);
            }
        } else if (!edge->mCallback) {
            if ((mFlags & kHasSide0Edge) && edge->mLevel > 1) continue;
            take(edge->mCost, edge->mLevel);
        } else {
            edge->Evaluate(params);
            if ((mFlags & kHasSide0Edge) && edge->mEvaluatedLevel > 1) continue;
            take(edge->mEvaluatedCost, edge->mEvaluatedLevel);
        }
    }

    mFlags &= ~(kSide0EdgesDirty | kSide1EdgesDirty);
    if (levelGiven) {
        mFlags = (mFlags & ~kLevelMask) | ((uint32_t(level) << kLevelShift) & kLevelMask);
    } else {
        mFlags = (mFlags & ~kLevelMask) | kUnknownLevel;
    }
    if (LevelBits() > (1u << kLevelShift)) cost = FLT_MAX;
    mCostScale = cost;
    mFlags &= ~kCostDirty;
}

// 0x2064d0: the four children are alike: leaves (or alike themselves) with no callback or portal edges, one level, and
// first-leaf costs within kBorderInset of each other. Every test runs on the children in order and stops at the first
// failure; the children are not null-checked.
bool cQuadTreeCell::Uniform()
{
    if (!(mFlags & kUniformDirty)) return (mFlags & kUniform) != 0;
    if (!HasChildren()) {
        mFlags = (mFlags & ~kUniformDirty) | kUniform;
        return true;
    }

    bool uniform = true;
    for (int i = 0; uniform && i < 4; ++i) uniform = !mChildren[i]->HasCallbackEdge();
    for (int i = 0; uniform && i < 4; ++i) uniform = mChildren[i]->Uniform();
    for (int i = 0; uniform && i < 4; ++i) uniform = !mChildren[i]->HasSide0Edge();
    for (int i = 0; uniform && i < 4; ++i) uniform = !mChildren[i]->HasSide1Edge();
    if (uniform) {
        mChildren[0]->ApplyLevelRules(nullptr);
        const uint32_t level = mChildren[0]->LevelBits();
        const float scale = mChildren[0]->FirstLeafCostScale();
        for (int i = 1; uniform && i < 4; ++i) {
            mChildren[i]->ApplyLevelRules(nullptr);
            uniform = mChildren[i]->LevelBits() == level;
        }
        for (int i = 1; uniform && i < 4; ++i) {
            uniform = !(std::fabs(mChildren[i]->FirstLeafCostScale() - scale) > kBorderInset);
        }
    }

    if (uniform) {
        mFlags = (mFlags | kUniform) & ~kUniformDirty;
    } else {
        mFlags &= ~(kUniform | kUniformDirty);
    }
    return uniform;
}

// ---- the tree's queries and links ----

// 0x206820. The segment is clipped side by side (left, right, top, bottom) to the part [enter, leave] of it, as
// fractions of its length, inside the grown square. A side both ends lie outside of (or on) rejects it at once; a side
// the segment crosses moves `enter` up or `leave` down.
bool cQuadTreeCell::ClipSegment(float fromX, float fromY, float toX, float toY, float margin, float *length) const
{
    float enter = 0.0f;
    float leave = 1.0f;
    // `edge` lies across the axis the segment runs along from `from` to `to`; the inside is below it for a far side
    // (right, bottom) and above it for a near one (left, top).
    auto clip = [&](float edge, float from, float to, bool farSide) {
        if (farSide ? (from >= edge && to >= edge) : (from <= edge && to <= edge)) return false;
        const bool rising = edge > from && to > edge;
        const bool falling = edge > to && from > edge;
        if (rising || falling) {
            const float t = (edge - from) / (to - from);
            if (rising != farSide) {
                enter = t > enter ? t : enter;
            } else {
                leave = t < leave ? t : leave;
            }
        }
        return !(enter > leave);
    };
    if (!clip(float(mColumn) * mSize - margin, fromX, toX, false)) return false;
    if (!clip(float(mColumn + 1) * mSize + margin, fromX, toX, true)) return false;
    if (!clip(float(mRow) * mSize - margin, fromY, toY, false)) return false;
    if (!clip(float(mRow + 1) * mSize + margin, fromY, toY, true)) return false;

    const float inside = leave - enter;
    if (inside < kMinClip) return false;
    if (length) *length = Distance(toX - fromX, toY - fromY) * inside;
    return true;
}

// 0x205fe0
void cQuadTreeCell::UnlinkSubtree()
{
    for (fx::CountedRef<cQuadTreeCell> &child : mChildren) {
        if (!child.Get()) continue;
        child->UnlinkAll();
        child->UnlinkSubtree();
    }
}

// 0x206c80
void cQuadTreeCell::MarkLinksDirty()
{
    mFlags |= kLinksDirty;
    for (fx::CountedRef<cQuadTreeCell> &child : mChildren) {
        if (child.Get()) child->MarkLinksDirty();
    }
}

// ---- hook entries ----

cQuadTreeCell *__fastcall cQuadTreeCellAdapters::Construct(void *memory, void *, int32_t depth, int32_t column,
                                                           int32_t row, int32_t level, float size)
{
    return ::new (memory) cQuadTreeCell(depth, column, row, level, size);
}

} // namespace nPathPlanner
