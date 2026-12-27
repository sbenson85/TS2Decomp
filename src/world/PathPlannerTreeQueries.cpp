#include "world/PathPlannerTree.h"

#include <cfloat>
#include <cmath>
#include <vector>

// The quad tree's queries and links (lane 261213b, row WL-P1e): finding the cell at a point, costing and testing a
// straight walk, pushing a point out of blocking cells, and keeping the graph links between neighbouring cells (and
// the planner's marker nodes) that the search walks.

namespace nPathPlanner {

namespace {

// The walks below keep their own stack of cells still being looked through and the next child of each to look at.
struct WalkFrame {
    cQuadTreeCell *cell;
    int32_t next;
};

// The depth of the fixed walk stack; a walk needing more stops there (SegmentBlocked, SegmentUniformCost, PushOut).
constexpr int32_t kWalkDepth = 16;
// Costs above this are "cannot pass" (0xda7504, FLT_MAX / 2).
constexpr float kUnreachable = 1.7014117e38f;
// How far PathCost's cells reach past their squares (0x3a83126f).
constexpr float kCostMargin = 0.001f;
// How far apart two leaves' costs may be and still count as the same (0xda20dc).
constexpr float kSameCost = 0.001f;
// How far from a marker node, along each diagonal, LinkNode also looks for cells (0xda7698).
constexpr float kNodeReach = 0.0625f;

// Whether a leaf stops a walk: the search's level rules applied (recomputing the cell first if needed), it is left at
// level 2 or more (inlined in 0x208cc0, 0x208ec0 and 0x209560).
bool Blocking(cQuadTreeCell *leaf, cSearchParams *params)
{
    leaf->ApplyLevelRules(params);
    return !(leaf->mFlags & cQuadTreeCell::kLevelRuled) &&
           leaf->LevelBits() > (1u << cQuadTreeCell::kLevelShift);
}

// Adds `to` to `from`'s links unless it is there already; whether it was added.
bool AddMissingLink(cAStarGraphNode *from, cAStarGraphNode *to)
{
    if (from->HasNeighbor(to)) return false;
    from->AddNeighbor(to);
    return true;
}

// The neighbour a child of the cell beside sees: that cell's child `child` when it has one and is not uniform, else
// the cell itself (inlined in 0x20a420).
cQuadTreeCell *FacingCell(cQuadTreeCell *beside, int32_t child)
{
    if (!beside) return nullptr;
    if (!beside->mChildren[child].Get() || beside->Uniform()) return beside;
    return beside->mChildren[child].Get();
}

} // namespace

// 0x2085f0. A point outside the bounds, or NaN, finds no cell. The children are chosen by the cell's centre: at or
// right of it the right column, at or below it the bottom row.
cQuadTreeCell *cQuadTree::CellAt(float x, float y)
{
    if (!(x >= mBounds[0] && x <= mBounds[1] && y >= mBounds[2] && y <= mBounds[3])) return nullptr;
    cQuadTreeCell *cell = mRoot.Get();
    while (cell && !cell->Uniform()) {
        cCellEdge square;
        cell->Square(&square);
        const float half = cell->mSize * 0.5f;
        const int32_t column = x < square.mBounds[0] + half ? 0 : 1;
        const int32_t row = y < square.mBounds[1] + half ? 0 : 2;
        cell = cell->mChildren[column + row].Get();
    }
    return cell;
}

// 0x207fc0. The same cell may turn up more than once; its links are then already in place.
bool cQuadTree::LinkNode(cAStarGraphNode *node)
{
    if (!node) return false;
    const float x = node->mX;
    const float y = node->mY;
    cQuadTreeCell *const cells[5] = {CellAt(x, y), CellAt(x - kNodeReach, y - kNodeReach),
                                     CellAt(x - kNodeReach, y + kNodeReach), CellAt(x + kNodeReach, y - kNodeReach),
                                     CellAt(x + kNodeReach, y + kNodeReach)};
    bool linked = false;
    for (cQuadTreeCell *cell : cells) {
        if (!cell) continue;
        if (AddMissingLink(cell, node)) linked = true;
        if (AddMissingLink(node, cell)) linked = true;
    }
    return linked;
}

// 0x208440. Each cell's reach is grown by kCostMargin, so a walk along a border counts in the cells on both sides.
float cQuadTree::PathCost(cSearchParams *params, float fromX, float fromY, float toX, float toY)
{
    Lock();
    std::vector<WalkFrame> stack(mMaxDepth);
    stack[0] = {mRoot.Get(), 0};
    int32_t depth = 1;
    float cost = 0.0f;
    while (depth > 0) {
        WalkFrame &top = stack[depth - 1];
        if (top.next > 3) {
            --depth;
            continue;
        }
        cQuadTreeCell *cell = top.cell->mChildren[top.next++].Get();
        float length = 0.0f;
        if (!cell || !cell->ClipSegment(fromX, fromY, toX, toY, kCostMargin, &length)) continue;
        if (!cell->HasChildren() || cell->Uniform()) {
            const float scale = cell->CostScale(params);
            if (scale > kUnreachable) {
                cost = FLT_MAX;
                break;
            }
            cost += scale * length;
        } else {
            if (depth >= mMaxDepth) break;
            stack[depth++] = {cell, 0};
        }
    }
    Unlock();
    return cost;
}

// 0x208cc0
bool cQuadTree::SegmentBlocked(cSearchParams *params, float fromX, float fromY, float toX, float toY, float margin)
{
    Lock();
    WalkFrame stack[kWalkDepth];
    stack[0] = {mRoot.Get(), 0};
    int32_t depth = 1;
    bool blocked = false;
    while (depth > 0) {
        WalkFrame &top = stack[depth - 1];
        if (top.next > 3) {
            --depth;
            continue;
        }
        cQuadTreeCell *cell = top.cell->mChildren[top.next++].Get();
        if (!cell || !cell->ClipSegment(fromX, fromY, toX, toY, margin, nullptr)) continue;
        if (cell->HasChildren()) {
            if (depth >= kWalkDepth) {
                blocked = true;
                break;
            }
            stack[depth++] = {cell, 0};
        } else if (Blocking(cell, params)) {
            blocked = true;
            break;
        }
    }
    Unlock();
    return blocked;
}

// 0x208ec0
bool cQuadTree::SegmentUniformCost(cSearchParams *params, float fromX, float fromY, float toX, float toY, float margin,
                                   float *cost)
{
    Lock();
    WalkFrame stack[kWalkDepth];
    stack[0] = {mRoot.Get(), 0};
    int32_t depth = 1;
    bool uniform = true;
    bool found = false;
    float firstCost = 0.0f;
    while (depth > 0) {
        WalkFrame &top = stack[depth - 1];
        if (top.next > 3) {
            --depth;
            continue;
        }
        cQuadTreeCell *cell = top.cell->mChildren[top.next++].Get();
        if (!cell || !cell->ClipSegment(fromX, fromY, toX, toY, margin, nullptr)) continue;
        if (cell->HasChildren()) {
            if (depth >= kWalkDepth) {
                uniform = false;
                break;
            }
            stack[depth++] = {cell, 0};
            continue;
        }
        // The cost scale is asked for twice, once to test and once to compare.
        if (Blocking(cell, params) || cell->CostScale(params) > kUnreachable) {
            uniform = false;
            break;
        }
        const float scale = cell->CostScale(params);
        if (!found) {
            found = true;
            firstCost = scale;
        } else if (std::fabs(firstCost - scale) > kSameCost) {
            uniform = false;
            break;
        }
    }
    if (uniform && cost) *cost = found ? firstCost : FLT_MAX;
    Unlock();
    return uniform;
}

// 0x209560. The diagonals split a square into four; the point leaves across the side of the quarter it is in. Each
// axis keeps the furthest push either way (right and down as the largest positive, left and up as the most negative).
bool cQuadTree::PushOut(cSearchParams *params, float x, float y, float *outX, float *outY, float radius)
{
    Lock();
    WalkFrame stack[kWalkDepth];
    stack[0] = {mRoot.Get(), 0};
    int32_t depth = 1;
    float pushX = 0.0f;
    float pushY = 0.0f;
    bool pushed = false;
    while (depth > 0) {
        WalkFrame &top = stack[depth - 1];
        if (top.next > 3) {
            --depth;
            continue;
        }
        cQuadTreeCell *cell = top.cell->mChildren[top.next++].Get();
        if (!cell) continue;
        const float reach = cell->mSize * 0.5f + radius;
        const float dx = x - float((cell->mColumn + 0.5) * cell->mSize);
        const float dy = y - float((cell->mRow + 0.5) * cell->mSize);
        if (!(std::fabs(dx) < reach) || !(std::fabs(dy) < reach)) continue;
        if (cell->HasChildren()) {
            if (depth >= kWalkDepth) {
                pushed = true;
                break;
            }
            stack[depth++] = {cell, 0};
            continue;
        }
        if (!Blocking(cell, params)) continue;
        pushed = true;
        if (dy + dx >= 0.0f) {
            if (dx - dy >= 0.0f) {
                const float right = reach - dx;
                pushX = right > pushX ? right : pushX;
            } else {
                const float down = reach - dy;
                pushY = down > pushY ? down : pushY;
            }
        } else if (dx - dy >= 0.0f) {
            const float up = -(reach + dy);
            pushY = up < pushY ? up : pushY;
        } else {
            const float left = -(reach + dx);
            pushX = left < pushX ? left : pushX;
        }
    }
    *outX = pushX + x;
    *outY = pushY + y;
    Unlock();
    return pushed;
}

// 0x20a400
void cQuadTree::LinkAllCells()
{
    cQuadTreeCell *const none[4] = {};
    LinkCells(none, mRoot.Get());
}

// 0x20a420. A cell whose uniformity changed since its last pass is relinked; one that stopped being uniform first
// marks its subtree, whose cells it stood in for. A cell with children unlinks itself (they take its place) and hands
// each child its neighbours: its siblings inside, and the facing cells beside outside. A leaf or uniform cell drops its
// subtree's links and links along its sides.
void cQuadTree::LinkCells(cQuadTreeCell *const neighbours[4], cQuadTreeCell *cell)
{
    const bool uniform = cell->Uniform();
    const bool wasUniform = (cell->mFlags & cQuadTreeCell::kLinkedUniform) != 0;
    if (wasUniform != uniform) {
        if (wasUniform) cell->MarkLinksDirty();
        cell->mFlags = (cell->mFlags ^ cQuadTreeCell::kLinkedUniform) | cQuadTreeCell::kLinksDirty;
    }
    if (!(cell->mFlags & cQuadTreeCell::kLinksDirty)) return;

    cQuadTreeCell *const right = neighbours[0];
    cQuadTreeCell *const below = neighbours[1];
    cQuadTreeCell *const left = neighbours[2];
    cQuadTreeCell *const above = neighbours[3];
    if (cell->HasChildren() && !cell->Uniform()) {
        cell->UnlinkAll();
        cQuadTreeCell *const topLeft[4] = {cell->mChildren[1].Get(), cell->mChildren[2].Get(), FacingCell(left, 1),
                                           FacingCell(above, 2)};
        LinkCells(topLeft, cell->mChildren[0].Get());
        cQuadTreeCell *const topRight[4] = {FacingCell(right, 0), cell->mChildren[3].Get(), cell->mChildren[0].Get(),
                                            FacingCell(above, 3)};
        LinkCells(topRight, cell->mChildren[1].Get());
        cQuadTreeCell *const bottomLeft[4] = {cell->mChildren[3].Get(), FacingCell(below, 0), FacingCell(left, 3),
                                              cell->mChildren[0].Get()};
        LinkCells(bottomLeft, cell->mChildren[2].Get());
        cQuadTreeCell *const bottomRight[4] = {FacingCell(right, 2), FacingCell(below, 1), cell->mChildren[2].Get(),
                                               cell->mChildren[1].Get()};
        LinkCells(bottomRight, cell->mChildren[3].Get());
    } else {
        if (cell->HasChildren()) cell->UnlinkSubtree();
        LinkAlongSide(cell, right, 0, 2);
        LinkAlongSide(cell, below, 0, 1);
        LinkAlongSide(cell, left, 1, 3);
        LinkAlongSide(cell, above, 2, 3);
    }
    cell->mFlags &= ~cQuadTreeCell::kLinksDirty;
}

// 0x2091d0. The side is followed down to its leaves (or uniform cells), the near child's half by recursion and the far
// child's in the loop.
void cQuadTree::LinkAlongSide(cAStarGraphNode *node, cQuadTreeCell *cell, int32_t nearChild, int32_t farChild)
{
    if (!cell) return;
    while (cell->HasChildren() && !cell->Uniform()) {
        LinkAlongSide(node, cell->mChildren[nearChild].Get(), nearChild, farChild);
        cell = cell->mChildren[farChild].Get();
        if (!cell) return;
    }
    AddMissingLink(node, cell);
    AddMissingLink(cell, node);
}

} // namespace nPathPlanner
