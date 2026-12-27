#include "world/cWallGraph.h"
#include "compgeom/CompGeom.h"
#include "world/WorldStructureQueries.h"
#include "world/WorldWallSnap.h"
#include "ifaces/cIGZIStream.h"
#include "ifaces/cIGZOStream.h"
#include "sg/cLightingManager.h"
#include "world/WorldIterators.h"
#include "world/WorldTileMath.h"
#include "world/WorldTileRects.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <iterator>
#include <new>

namespace nTSWorld {

namespace {

using worldmath::TileQuadrant;

// SetRoomManager's names, by the manager's partition kind.
const char *const kKindNames[] = {"LightBlocking", "LoadBearing", "PlacementBlocking", ""};

// The world-lot walls' room lookup and wall snap.
// The room on the left of the segment {x0, y0, level, x1, y1, level} in a partition of `kind` (0x7f2340).
uint16_t RoomBehindWall(const WallSegment &wall, int32_t kind)
{
    return worldstructure::RoomBehindWall(&wall.from.x, kind);
}
// 0x7e2db0 (__cdecl): the wall segment through a point, written to out; false when there is none.
bool WallSegmentAtPoint(const float *point, WallSegment *out)
{
    return worldwalls::NearestWallSegmentOnGround(point, &out->from.x);
}

// Tile quadrant bit flags: each bit names one quarter-tile edge or diagonal a wall can run along.
enum QuadrantBit : uint8_t {
    kQuadWestEdge = 1,  // (x, y) -> (x, y + 1)
    kQuadSouthEdge = 2, // (x + 1, y) -> (x, y)
    kQuadDiagSWNE = 4,  // (x, y) -> (x + 1, y + 1)
    kQuadDiagNWSE = 8,  // (x, y + 1) -> (x + 1, y)
};
constexpr uint8_t kMaskWestAndSWNE = kQuadWestEdge | kQuadDiagSWNE;   // 5
constexpr uint8_t kMaskSouthAndNWSE = kQuadSouthEdge | kQuadDiagNWSE; // 10
// Composite quadrant patterns seen from CellToQuadrants in IsOutsideOrientation.
constexpr uint8_t kQuadWestAndSouth = kQuadWestEdge | kQuadSouthEdge;   // 3
constexpr uint8_t kQuadSouthAndSWNE = kQuadSouthEdge | kQuadDiagSWNE;   // 6
constexpr uint8_t kQuadWestAndNWSE = kQuadWestEdge | kQuadDiagNWSE;     // 9
constexpr uint8_t kQuadBothDiags = kQuadDiagSWNE | kQuadDiagNWSE;       // 12

// Search direction used by IsOutsideOrientation when counting wall crossings from a quarter edge.
enum class RayDirection : int32_t {
    PlusY = 0,
    MinusX = 2,
    MinusY = 4,
    PlusX = 6,
};

// Positions are {x, y, level}: two floats and the level an int, as LayerVertex.
LayerVertex PositionOf(cIWallVertex *vertex)
{
    LayerVertex p;
    std::memcpy(&p, vertex->Position(), sizeof p);
    return p;
}
LayerVertex PositionOf(const float *pos)
{
    LayerVertex p;
    std::memcpy(&p, pos, sizeof p);
    return p;
}
// Unpack a 6-float segment array {x0, y0, level0, x1, y1, level1} into a typed WallSegment.
WallSegment SegmentOf(const float *segment)
{
    WallSegment wall;
    std::memcpy(&wall, segment, sizeof wall);
    return wall;
}
// The segment an edge runs along, from its vertex to its far vertex.
WallSegment SegmentOf(cIWallEdge *edge) { return {PositionOf(edge->Vertex()), PositionOf(edge->DestVertex())}; }
int32_t LevelOf(const float *pos) { return PositionOf(pos).level; }
// A face's room: the low half of its id (the room manager's ids are 16 bits).
int16_t RoomOf(cIWallVertex *face) { return static_cast<int16_t>(face->Id()); }
// Store the integer level word inside the z slot of a 3-float output point.
void StoreLevel(float &outZ, int32_t level) { std::memcpy(&outZ, &level, sizeof(level)); }
void CopySegment(float *out, const LayerVertex &from, const LayerVertex &to)
{
    const WallSegment wall{from, to};
    std::memcpy(out, &wall, sizeof wall);
}

int32_t Sign(float v)
{
    if (v > 0.0f) return 1;
    if (v == 0.0f) return 0;
    return -1;
}

float SqrtF(float v) { return static_cast<float>(std::sqrt(static_cast<double>(v))); }

// VisibleWalls' floor. Equivalent to the original's 1.5 * 2^23 rounding trick (plus exact-integer fixup) for all
// valid lot coordinates (|v| <= 2^22); NaN and out-of-range floats return INT32_MIN without C++ UB.
int32_t FloorToInt(float v)
{
    const float f = std::floor(v);
    return (f >= -2147483648.0f && f < 2147483648.0f) ? static_cast<int32_t>(f) : INT32_MIN;
}

// The quarter of a tile a wall's edge names (CellBetween, then CellToQuadrants).
TileQuadrant QuadrantOf(const WallSegment &wall)
{
    int32_t cell[5];
    worldrect::CellBetween(cell, &wall.from.x, &wall.to.x);
    TileQuadrant q;
    worldrect::CellToQuadrants(&q, cell);
    return q;
}

// 0x805f50 (__cdecl): one side of a face queued with the room manager under the face's id.
void QueueFaceSegment(cIRoomManager *manager, const WallSegment &side, cIWallVertex *face)
{
    manager->QueueSegment(&side.from.x, static_cast<uint16_t>(RoomOf(face)));
}

// 0x807390 (__stdcall): p turned by a multiple of 45 degrees (the angles a wall can run at); others leave it.
void __stdcall Rotate2D(float *p, int32_t degrees)
{
    constexpr float c = 0.70710677f;
    const float x = p[0];
    const float y = p[1];
    switch (degrees) {
    case 45: p[0] = (x - y) * c; p[1] = (y + x) * c; break;
    case -135: p[0] = (y - x) * c; p[1] = (-x - y) * c; break;
    case -90: p[0] = y; p[1] = -x; break;
    case -45: p[0] = (y + x) * c; p[1] = (y - x) * c; break;
    case 90: p[0] = -y; p[1] = x; break;
    case 135: p[0] = (-x - y) * c; p[1] = (x - y) * c; break;
    case 180: p[0] = -x; p[1] = -y; break;
    default: break;
    }
}

// A wall's own frame: its start moved to the origin (offset = -start), then turned so the wall runs along +x.
struct WallFrame {
    float offsetX, offsetY;
    int32_t angle;

    // 0x806ae0: a direction back from the frame.
    void RotateBack(float *p) const { Rotate2D(p, angle == 180 ? 180 : -angle); }
    // 0x806b10: a point back from the frame.
    void ToWorld(float *p) const
    {
        RotateBack(p);
        p[0] -= offsetX;
        p[1] -= offsetY;
    }
};

// 0x809d40: the segment a..b (in a wall's frame) against the wall, the x axis from 0 to `length`; outT the x where
// it crosses (an end that lies on the wall when it runs along it), outNormalY the side a starts on.
bool SegmentCrossesAxis(const float *a, const float *b, float length, float *outT, float *outNormalY)
{
    // Negated <= comparisons reject NaN (unlike >).
    const float minX = (a[0] <= b[0]) ? a[0] : b[0];
    if (!(minX <= length)) return false;
    const float maxX = (b[0] <= a[0]) ? a[0] : b[0];
    if (!(0.0f <= maxX)) return false;
    const float minY = (a[1] <= b[1]) ? a[1] : b[1];
    if (!(minY <= 0.0f)) return false;
    const float maxY = (b[1] <= a[1]) ? a[1] : b[1];
    if (!(0.0f <= maxY)) return false;

    const float dy = b[1] - a[1];
    if (dy == 0.0f) {
        if (outT) {
            if (a[0] < 0.0f || length < a[0]) {
                if (b[0] < 0.0f || length < b[0]) return false;
                *outT = b[0];
            } else {
                *outT = a[0];
            }
        }
    } else {
        const float num = a[0] * dy - (b[0] - a[0]) * a[1];
        const bool outsideRising = dy <= 0.0f || num < 0.0f || dy * length < num;
        const bool outsideFalling = 0.0f <= dy || 0.0f < num || num < dy * length;
        if (outsideRising && outsideFalling) return false;
        if (outT) *outT = num / dy;
    }
    if (outNormalY) *outNormalY = static_cast<float>(0.0f < a[1] ? 1 : -1);
    return true;
}

} // namespace

bool WallSegmentLess::operator()(const WallSegment &a, const WallSegment &b) const
{
    return nTSSG::cLightingManager::SegmentLess(&a.from.x, &b.from.x);
}

// ---- lifetime ----

cWallGraph::cWallGraph() { SetDefaultName(); }

cWallGraph::~cWallGraph() noexcept { Clear(); }

cWallGraph *__cdecl cWallGraph::Create() { return new cWallGraph; }

cWallGraph *__fastcall cWallGraphAdapters::Construct(void *memory, void *) { return ::new (memory) cWallGraph; }

// ---- cIGZUnknown ----

bool cWallGraph::QueryInterface(uint32_t iid, void **out)
{
    if (out == nullptr) return false;
    if (iid == 1 || iid == kIid) {
        *out = static_cast<cIWallGraph *>(this);
    } else if (iid == kSerializableIid) {
        *out = static_cast<cIGZSerializable *>(this);
    } else {
        return false;
    }
    AddRef();
    return true;
}

uint32_t cWallGraph::Release()
{
    if (--mRefCount == 0) {
        delete this;
        return 0;
    }
    return mRefCount;
}

// ---- helpers: lifetime and lookups ----

// The original frees vertices, sections and faces with a sized operator delete and no destructor call; their
// destructors have no effects, so ours deletes them normally.
void cWallGraph::Clear()
{
    for (cIWallSection *section : mSections) delete section;
    for (cIWallVertex *vertex : mVertices) delete vertex;
    for (cIWallVertex *face : mFaces) delete face;
    mSections.clear();
    mVertices.clear();
    mFaces.clear();
    mGrid = nullptr;
}

void cWallGraph::SetDefaultName()
{
    AddFace();
    mName.FromChar("TSWorldWallGraph");
}

cIWallVertex *cWallGraph::AddFace()
{
    cIWallVertex *face = new cWallVertex();
    // The first id the sorted faces leave free.
    int32_t id = 0;
    const int32_t count = static_cast<int32_t>(mFaces.size());
    while (id < count && id >= mFaces[id]->Id()) ++id;
    face->SetId(id);
    mFaces.insert(mFaces.begin() + id, face);
    return face;
}

cIWallVertex *cWallGraph::FindVertex(const float *pos) { return FindVertex(PositionOf(pos)); }

cIWallVertex *cWallGraph::FindVertex(const LayerVertex &key)
{
    auto it = std::lower_bound(mVertices.begin(), mVertices.end(), key,
                               [](cIWallVertex *v, const LayerVertex &k) { return LayerVertexLess()(PositionOf(v), k); });
    if (it == mVertices.end()) return nullptr;
    const LayerVertex found = PositionOf(*it);
    if (found.level != key.level || !nGZCompGeom::NearlyEqual(found.x, key.x) ||
        !nGZCompGeom::NearlyEqual(found.y, key.y))
        return nullptr;
    return *it;
}

cIWallVertex *cWallGraph::FindOrAddVertex(const float *pos) { return FindOrAddVertex(PositionOf(pos)); }

cIWallVertex *cWallGraph::FindOrAddVertex(const LayerVertex &key)
{
    auto it = std::lower_bound(mVertices.begin(), mVertices.end(), key,
                               [](cIWallVertex *v, const LayerVertex &k) { return LayerVertexLess()(PositionOf(v), k); });
    if (it != mVertices.end()) {
        const LayerVertex found = PositionOf(*it);
        if (found.level == key.level && nGZCompGeom::NearlyEqual(found.x, key.x) &&
            nGZCompGeom::NearlyEqual(found.y, key.y))
            return *it;
    }
    cIWallVertex *vertex = new cWallVertex(&key.x);
    vertex->SetId(mNextVertexId++);
    mVertices.insert(it, vertex);
    return vertex;
}

cIWallVertex *cWallGraph::VertexById(int32_t id)
{
    for (cIWallVertex *vertex : mVertices)
        if (vertex->Id() == id) return vertex;
    return nullptr;
}

cIWallVertex *cWallGraph::FaceById(int32_t id)
{
    for (cIWallVertex *face : mFaces)
        if (face->Id() == id) return face;
    return nullptr;
}

cIWallSection *cWallGraph::FindWall(const float *segment)
{
    const WallSegment wall = SegmentOf(segment);
    cIWallVertex *from = FindVertex(wall.from);
    if (!from) return nullptr;
    cIWallVertex *to = FindVertex(wall.to);
    if (!to) return nullptr;
    cIWallEdge *first = from->FirstEdge();
    cIWallEdge *edge = first;
    do {
        if (edge->DestVertex() == to) return edge->Owner();
        edge = edge->OnextC();
    } while (edge != first);
    return nullptr;
}

// ---- cIWallGraph: setup ----

void cWallGraph::Reset()
{
    Clear();
    SetDefaultName();
}

void cWallGraph::SetRoomManager(cIRoomManager *manager)
{
    if (manager != mRoomManager.Get()) mRoomManager = manager;
    // ORIGINAL-BUG: the kind's name is appended, not assigned: "TSWorldWallGraphLoadBearing" after Reset, and a
    // second call grows it again ("...LoadBearingLoadBearing"). Only the name changes; nothing reads it back.
    if (!mRoomManager) return;
    // The kind is 0..2 (the room managers a partition manager makes), indexing the table of four names; the original
    // does not check it either (0x807610).
    mName += kKindNames[mRoomManager->GetKind()];
}

void cWallGraph::Init(int32_t x0, int32_t y0, int32_t level0, int32_t x1, int32_t y1, int32_t level1)
{
    mOriginX = x0;
    mOriginY = y0;
    mOriginZ = level0;
    mGrid = new WallTileGrid;
    mGrid->Resize(x1 - x0 + 2, y1 - y0 + 2, level1 - level0 + 1);
    mGrid->Fill(WallTile{0});
}

void cWallGraph::ShiftLevels(int32_t delta, bool top)
{
    if (delta == 0) return;
    mGrid->ShiftLevels(delta, top);
    if (!top) mOriginZ -= delta;
}

void cWallGraph::ClearFlags()
{
    for (cIWallSection *section : mSections) {
        section->EdgeAtC(0)->SetFlag(0);
        section->EdgeAtC(2)->SetFlag(0);
    }
}

// ---- cIWallGraph: walls ----

void cWallGraph::AddWall(const float *segment)
{
    const WallSegment wall = SegmentOf(segment);
    cIWallVertex *from = FindOrAddVertex(wall.from);
    cIWallVertex *to = FindOrAddVertex(wall.to);
    cIWallSection *section = new cWallSection;
    section->SetId(mNextSectionId++);
    cIWallEdge *edge = section->EdgeAtC(0);
    edge->SetVertex(from);
    edge->SetDestVertex(to);
    LinkSection(section, true);
    mSections.push_back(section);
    MarkTile(section);
}

void cWallGraph::RemoveWall(const float *segment)
{
    const WallSegment wall = SegmentOf(segment);
    cIWallVertex *from = FindVertex(wall.from);
    cIWallVertex *to = FindVertex(wall.to);
    if (!from || !to) return;
    cIWallEdge *edge = from->FirstEdge();
    while (edge->DestVertex() != to) {
        edge = edge->OnextC();
        if (edge == from->FirstEdge()) return;
    }
    cIWallSection *section = edge->Owner();
    if (!section) return;
    ToggleTile(section);
    UnlinkSection(section);
    auto it = std::find(mSections.begin(), mSections.end(), section);
    if (it != mSections.end()) mSections.erase(it);
    delete section;
}

void cWallGraph::Splice(cIWallEdge *a, cIWallEdge *b)
{
    cIWallEdge *aNext = a->OnextC();
    cIWallEdge *bNext = b->OnextC();
    cIWallEdge *alpha = aNext->RotC();
    cIWallEdge *beta = bNext->RotC();
    cIWallEdge *betaNext = beta->OnextC();
    cIWallEdge *alphaNext = alpha->OnextC();
    a->SetOnext(bNext);
    b->SetOnext(aNext);
    alpha->SetOnext(betaNext);
    beta->SetOnext(alphaNext);
}

void cWallGraph::LinkSection(cIWallSection *section, bool split)
{
    cIWallEdge *edge = section->EdgeAtC(0);
    cIWallVertex *from = edge->Vertex();
    cIWallVertex *to = edge->DestVertex();
    if (from->EdgeCount() > 0) Splice(from->EdgeForAngle(edge->Angle()), edge);
    from->AddEdge(edge);
    if (to->EdgeCount() > 0) Splice(to->EdgeForAngle(edge->SymC()->Angle()), edge->SymC());
    to->AddEdge(edge->SymC());
    if (split) SplitFaces(section);
}

void cWallGraph::UnlinkSection(cIWallSection *section)
{
    cIWallEdge *edge = section->EdgeAt(0);
    cIWallVertex *from = edge->Vertex();
    cIWallVertex *to = edge->DestVertex();
    MergeFaces(section);
    from->RemoveEdge(edge);
    if (from->EdgeCount() > 0) Splice(edge, edge->RotOnextRotC());
    to->RemoveEdge(edge->SymC());
    if (to->EdgeCount() > 0) Splice(edge->SymC(), edge->SymC()->RotOnextRotC());
    if (from->EdgeCount() == 0) {
        auto it = std::find(mVertices.begin(), mVertices.end(), from);
        if (it != mVertices.end()) mVertices.erase(it);
        delete from;
    }
    if (to->EdgeCount() == 0) {
        auto it = std::find(mVertices.begin(), mVertices.end(), to);
        if (it != mVertices.end()) mVertices.erase(it);
        delete to;
    }
}

bool cWallGraph::IsOutsideOrientation(cIWallEdge *e)
{
    const WallSegment wall = SegmentOf(e);
    const TileQuadrant q = QuadrantOf(wall);
    // Which way to look from the wall's quarter and which quarters of the other walls count.
    RayDirection direction = RayDirection::PlusY;
    uint8_t mask = 0;
    switch (q.quadrant) {
    case kQuadWestEdge:
        direction = RayDirection::PlusX;
        mask = kMaskWestAndSWNE;
        break;
    case kQuadSouthEdge:
    case kQuadWestAndNWSE:
    case kQuadBothDiags:
        direction = RayDirection::MinusY;
        mask = kMaskSouthAndNWSE;
        break;
    case kQuadWestAndSouth:
    case kQuadSouthAndSWNE:
    case kQuadDiagNWSE:
        direction = RayDirection::PlusY;
        mask = kMaskSouthAndNWSE;
        break;
    case kQuadDiagSWNE:
        direction = RayDirection::MinusX;
        mask = kMaskWestAndSWNE;
        break;
    default:
        // ORIGINAL-BUG (0x807ef0): another quarter leaves direction and mask uninitialised; ours counts nothing
        // (no wall's cell maps to one).
        break;
    }
    int32_t count = 0;
    for (cIWallEdge *w = e->RotOnextInvRotC(); w != e; w = w->RotOnextInvRotC()) {
        const WallSegment side = SegmentOf(w);
        const TileQuadrant q2 = QuadrantOf(side);
        if (!(mask & q2.quadrant)) continue;
        switch (direction) {
        case RayDirection::PlusY:
            if (q2.x == q.x) {
                if (q.y < q2.y)
                    ++count;
                else if (q2.y == q.y && (q.quadrant == kQuadDiagNWSE || (q.quadrant & q2.quadrant)))
                    ++count;
            }
            break;
        case RayDirection::MinusX:
            if (q2.y == q.y && q2.x <= q.x) ++count;
            break;
        case RayDirection::MinusY:
            if (q2.x == q.x) {
                if (q2.y < q.y)
                    ++count;
                else if (q2.y == q.y && (q.quadrant == kQuadSouthEdge || (q.quadrant & q2.quadrant)))
                    ++count;
            }
            break;
        case RayDirection::PlusX:
            if (q2.y == q.y && q.x <= q2.x) ++count;
            break;
        }
    }
    return (count & 1) == 0;
}

void cWallGraph::SplitFaces(cIWallSection *section)
{
    if (!section) return;
    cIWallEdge *edge = section->EdgeAt(0);
    if (!edge) return;

    // The wall already has the same face on both sides: it does not close a ring.
    bool sameFace = false;
    cIWallEdge *sym = edge->SymC();
    cIWallEdge *walk = edge;
    do {
        if (walk == sym) sameFace = true;
        walk = walk->RotOnextInvRotC();
    } while (walk != edge);

    const WallSegment wall = SegmentOf(edge);
    TileQuadrant quadrant = QuadrantOf(wall);

    cIWallVertex *face = nullptr;
    if (!mRoomManager) {
        face = mFaces[0];
    } else {
        const int16_t room = mRoomManager->RoomAt(&quadrant, false);
        for (cIWallVertex *f : mFaces) {
            if (f->Id() == room) {
                face = f;
                break;
            }
        }
        if (!sameFace) {
            cIWallVertex *newFace = AddFace();
            cIWallEdge *start;
            cIWallEdge *first;
            if (face && RoomOf(face) == 0 && IsOutsideOrientation(edge)) {
                start = edge->SymC();
                first = edge->RotC();
            } else {
                start = edge;
                first = edge->InvRotC();
            }
            first->SetVertex(face);
            walk = start;
            do {
                walk->RotC()->SetVertex(newFace);
                const WallSegment side = SegmentOf(walk);
                QueueFaceSegment(mRoomManager.Get(), side, newFace);
                walk = walk->RotOnextInvRotC();
            } while (walk != start);
            mRoomManager->ApplyChanges();
            AssignFaceSides(newFace);
            return;
        }
    }
    edge->RotC()->SetVertex(face);
    edge->InvRotC()->SetVertex(face);
}

void cWallGraph::AssignFaceSides(cIWallVertex *face)
{
    const int32_t id = face->Id();
    const int32_t kind = mRoomManager->GetKind();
    const uint32_t count = SectionCount();
    for (uint32_t i = 0; i < count; ++i) {
        cIWallSection *section = SectionAt(i);
        if (!section) continue;
        cIWallEdge *edge = section->EdgeAt(0);
        if (!edge) continue;
        const WallSegment wall = SegmentOf(edge);
        if (static_cast<int16_t>(RoomBehindWall(wall, kind)) == id) edge->RotC()->SetVertex(face);
        const WallSegment reversed{wall.to, wall.from};
        if (static_cast<int16_t>(RoomBehindWall(reversed, kind)) == id) edge->InvRotC()->SetVertex(face);
    }
}

void cWallGraph::MergeFaces(cIWallSection *section)
{
    if (!mRoomManager || !section) return;
    cIWallEdge *edge = section->EdgeAt(0);
    cIWallEdge *sym = edge->SymC();
    // The same face on both sides: nothing to merge.
    cIWallEdge *walk = edge;
    do {
        if (walk == sym) return;
        walk = walk->RotOnextInvRotC();
    } while (walk != edge);

    cIWallVertex *right = edge->InvRotC()->Vertex();
    cIWallVertex *left = edge->RotC()->Vertex();
    if (right->Id() == left->Id()) return;

    // The outside (face 0) survives; otherwise the face on the right.
    cIWallVertex *keep;
    cIWallVertex *drop;
    cIWallEdge *start;
    if (RoomOf(left) == 0) {
        keep = left;
        drop = right;
        start = edge->SymC();
    } else {
        keep = right;
        drop = left;
        start = edge;
    }
    walk = start;
    do {
        walk->RotC()->SetVertex(keep);
        const WallSegment side = SegmentOf(walk);
        QueueFaceSegment(mRoomManager.Get(), side, keep);
        walk = walk->RotOnextInvRotC();
    } while (walk != start);
    mRoomManager->ApplyChanges();
    AssignFaceSides(keep);

    // Quarters still filed under the dropped room take the room behind the wall at their centre.
    if (mRoomManager->FirstQuadrant(RoomOf(drop)).quadrant != 0xff) {
        QuadrantList quadrants;
        mRoomManager->QuadrantsOf(RoomOf(drop), &quadrants);
        for (const TileQuadrant &entry : quadrants) {
            for (uint8_t bit = 1; bit <= 8; bit <<= 1) {
                if (!(entry.quadrant & bit)) continue;
                TileQuadrant quarter = entry;
                quarter.quadrant = entry.quadrant & bit;
                WallSegment wall;
                float centre[3];
                worldmath::QuadrantCentreOnGround(centre, &quarter);
                if (WallSegmentAtPoint(centre, &wall)) {
                    const uint16_t room = RoomBehindWall(wall, mRoomManager->GetKind());
                    mRoomManager->SetRoom(room, &quarter);
                }
            }
        }
    }
    auto it = std::find(mFaces.begin(), mFaces.end(), drop);
    if (it != mFaces.end()) mFaces.erase(it);
    delete drop;
}

bool cWallGraph::CheckRooms(bool fix)
{
    if (!mRoomManager) return true;
    bool result = true;
    for (uint32_t i = 0; i < SectionCount(); ++i) {
        cIWallEdge *edge = SectionAt(i)->EdgeAtC(0);
        const int32_t left = edge->RotC()->Vertex()->Id();
        const int32_t right = edge->InvRotC()->Vertex()->Id();
        const WallSegment wall = SegmentOf(edge);
        TileQuadrant leftQuadrant;
        TileQuadrant rightQuadrant;
        worldrect::SegmentToQuadrants(&leftQuadrant, &wall.from.x);
        worldrect::ReversedSegmentToQuadrants(&rightQuadrant, &wall.from.x);
        const int16_t leftRoom = mRoomManager->RoomAt(&leftQuadrant, false);
        const int16_t rightRoom = mRoomManager->RoomAt(&rightQuadrant, false);
        if (leftRoom != left) {
            if (!fix) return false;
            edge->RotC()->SetVertex(FaceById(leftRoom));
            result = false;
        }
        if (rightRoom != right) {
            if (!fix) return false;
            edge->InvRotC()->SetVertex(FaceById(rightRoom));
            result = false;
        }
    }
    return result;
}

void cWallGraph::Validate()
{
    // Every face's ring walked both ways, marking its edges; nothing is kept but the flags of the second walk. (The
    // original also reads every wall's ends and every vertex's ring first, a debug check with no effect.)
    const uint32_t vertices = VertexCount();
    ClearFlags();
    // ORIGINAL-BUG: the original walks faces 0 .. VertexCount() - 1 from each face's first edge, which a face never
    // has (null): with any vertex it crashes. Ours walks only faces that exist and have one.
    for (uint32_t i = 0; i < vertices && i < mFaces.size(); ++i) {
        cIWallEdge *first = mFaces[i]->FirstEdge();
        if (!first || first->Flag()) continue;
        cIWallEdge *edge = first;
        do {
            edge->SetFlag(1);
            edge = edge->InvRotOnextRotC();
        } while (edge != mFaces[i]->FirstEdge());
    }
    ClearFlags();
    for (uint32_t i = 0; i < vertices && i < mFaces.size(); ++i) {
        cIWallEdge *first = mFaces[i]->FirstEdge();
        if (!first || first->Flag()) continue;
        cIWallEdge *edge = first;
        do {
            edge->SetFlag(1);
            edge = edge->RotOnextInvRotC();
        } while (edge != mFaces[i]->FirstEdge());
    }
}

// ---- the wall-bit grid ----

void cWallGraph::SegmentTile(const WallSegment &wall, int32_t *x, int32_t *y, int32_t *z, uint32_t *bits)
{
    const float x0 = wall.from.x;
    const float y0 = wall.from.y;
    const float x1 = wall.to.x;
    const float y1 = wall.to.y;
    if (x1 > x0) {
        *x = static_cast<int32_t>(x0);
        if (y1 > y0) {
            *y = static_cast<int32_t>(y0);
            *bits = 4;
        } else if (y0 > y1) {
            *y = static_cast<int32_t>(y1);
            *bits = 8;
        } else {
            *y = static_cast<int32_t>(y0);
            *bits = 2;
        }
    } else if (x0 > x1) {
        *x = static_cast<int32_t>(x1);
        if (y0 > y1) {
            *y = static_cast<int32_t>(y1);
            *bits = 4;
        } else if (y1 > y0) {
            *y = static_cast<int32_t>(y0);
            *bits = 8;
        } else {
            *y = static_cast<int32_t>(y1);
            *bits = 2;
        }
    } else {
        if (y1 > y0) {
            *x = static_cast<int32_t>(x0);
            *y = static_cast<int32_t>(y0);
        } else {
            *x = static_cast<int32_t>(x1);
            *y = static_cast<int32_t>(y1);
        }
        *bits = 1;
    }
    *x -= mOriginX;
    *y -= mOriginY;
    *z = wall.from.level - mOriginZ;
}

void cWallGraph::SectionTile(cIWallSection *section, int32_t *x, int32_t *y, int32_t *z, uint32_t *bits)
{
    cIWallEdge *edge = section->EdgeAt(0);
    const WallSegment wall = SegmentOf(edge);
    SegmentTile(wall, x, y, z, bits);
}

void cWallGraph::MarkTile(cIWallSection *section)
{
    if (!mGrid) return;
    int32_t x, y, z;
    uint32_t bits;
    SectionTile(section, &x, &y, &z, &bits);
    mGrid->At(x, y, z).bits |= static_cast<uint8_t>(bits);
}

void cWallGraph::ToggleTile(cIWallSection *section)
{
    if (!mGrid) return;
    int32_t x, y, z;
    uint32_t bits;
    SectionTile(section, &x, &y, &z, &bits);
    mGrid->At(x, y, z).bits ^= static_cast<uint8_t>(bits);
}

bool cWallGraph::TileHasBits(const int32_t *tile, uint8_t bits)
{
    return (mGrid->At(tile[0] - mOriginX, tile[1] - mOriginY, tile[2] - mOriginZ).bits & bits) != 0;
}

WallSegment *__stdcall cWallGraph::QuadrantSegment(WallSegment *out, const int32_t *tile, uint32_t bit)
{
    const float x = static_cast<float>(tile[0]);
    const float y = static_cast<float>(tile[1]);
    const int32_t level = tile[2];
    switch (bit) {
    case 1: *out = {{x, y, level}, {x, y + 1.0f, level}}; break;
    case 2: *out = {{x + 1.0f, y, level}, {x, y, level}}; break;
    case 4: *out = {{x, y, level}, {x + 1.0f, y + 1.0f, level}}; break;
    case 8: *out = {{x, y + 1.0f, level}, {x + 1.0f, y, level}}; break;
    default: *out = WallSegment{}; break;
    }
    return out;
}

// ---- crossing tests ----

bool cWallGraph::SectionCrossesSegment(cIWallSection *section, const float *a, const float *b, float *outSegment,
                                       float *outHit, float *outNormal)
{
    cIWallEdge *edge = section->EdgeAt(0);
    const float *p0 = edge->Vertex()->Position();
    if (LevelOf(p0) != LevelOf(a)) return false;
    const int32_t degrees = edge->AngleDegrees();
    if (static_cast<uint32_t>(degrees + 179) >= 360 || degrees % 45 != 0)
        return SectionCrossesSegmentGeneral(section, a, b, outSegment, outHit, outNormal);

    // A wall at a multiple of 45 degrees: the segment in the wall's frame against the x axis.
    const float *p1 = edge->DestVertex()->Position();
    const WallFrame frame{-p0[0], -p0[1], degrees == 180 ? 180 : -degrees};
    float end[2] = {frame.offsetX + p1[0], frame.offsetY + p1[1]};
    Rotate2D(end, frame.angle);
    float localA[2] = {frame.offsetX + a[0], a[1] + frame.offsetY};
    Rotate2D(localA, frame.angle);
    float localB[2] = {b[0] + frame.offsetX, b[1] + frame.offsetY};
    Rotate2D(localB, frame.angle);
    float t = -1.0f;
    float normalY = 0.0f;
    const bool hit = SegmentCrossesAxis(localA, localB, end[0], outHit ? &t : nullptr, outNormal ? &normalY : nullptr);
    if (hit) {
        if (outSegment) CopySegment(outSegment, PositionOf(p0), PositionOf(p1));
        if (outHit) {
            float q[2] = {t, 0.0f};
            frame.ToWorld(q);
            outHit[0] = q[0];
            outHit[1] = q[1];
            StoreLevel(outHit[2], LevelOf(p0));
        }
        if (outNormal) {
            float q[2] = {0.0f, normalY};
            frame.RotateBack(q);
            outNormal[0] = q[0];
            outNormal[1] = q[1];
            outNormal[2] = 0.0f;
        }
    }
    return hit;
}

bool cWallGraph::SectionCrossesSegmentGeneral(cIWallSection *section, const float *a, const float *b,
                                              float *outSegment, float *outHit, float *outNormal)
{
    cIWallEdge *edge = section->EdgeAt(0);
    const float *p0 = edge->Vertex()->Position();
    if (LevelOf(p0) != LevelOf(a)) return false;
    const float *p1 = edge->DestVertex()->Position();

    // The boxes of the wall and the segment overlap.
    const float maxSegX = (a[0] < b[0]) ? b[0] : a[0];
    const float minWallX = (p1[0] < p0[0]) ? p1[0] : p0[0];
    if (!(minWallX <= maxSegX)) return false;
    const float maxWallX = (p0[0] < p1[0]) ? p1[0] : p0[0];
    const float minSegX = (b[0] < a[0]) ? b[0] : a[0];
    if (!(minSegX <= maxWallX)) return false;
    const float maxSegY = (a[1] < b[1]) ? b[1] : a[1];
    const float minWallY = (p1[1] < p0[1]) ? p1[1] : p0[1];
    if (!(minWallY <= maxSegY)) return false;
    const float maxWallY = (p0[1] < p1[1]) ? p1[1] : p0[1];
    const float minSegY = (b[1] < a[1]) ? b[1] : a[1];
    if (!(minSegY <= maxWallY)) return false;

    // The wall's ends on either side of the segment's line (or on it), and the segment's ends strictly either side of
    // the wall's.
    const float dx = p1[0] - p0[0];
    const float dy = p1[1] - p0[1];
    const float sx = b[0] - a[0];
    const float sy = b[1] - a[1];
    const int32_t s0 = Sign((p0[1] - a[1]) * sx - (p0[0] - a[0]) * sy);
    const int32_t s1 = Sign((p1[1] - a[1]) * sx - (p1[0] - a[0]) * sy);
    if (!(s0 == 0 || s1 == 0 || s0 == -s1)) return false;
    const float toAX = a[0] - p0[0];
    const float toAY = a[1] - p0[1];
    const float crossA = toAY * dx - toAX * dy;
    const int32_t s2 = Sign(crossA);
    const int32_t s3 = Sign(dx * (b[1] - p0[1]) - dy * (b[0] - p0[0]));
    if (s2 == 0 || s3 == 0 || s2 == s3) return false;

    if (outSegment) CopySegment(outSegment, PositionOf(p0), PositionOf(p1));
    if (outHit) {
        const float den = (-sy) * dx + sx * dy;
        const float u = (den == 0.0f) ? 0.0f : crossA / den;
        outHit[0] = a[0] + sx * u;
        outHit[1] = a[1] + sy * u;
        StoreLevel(outHit[2], LevelOf(p0));
    }
    if (outNormal) {
        // The wall's normal, turned to face a.
        const float nx = p1[0] - p0[0];
        const float ny = p0[1] - p1[1];
        const float inverse = 1.0f / SqrtF(nx * nx + ny * ny);
        float normalX = inverse * ny;
        float normalY = inverse * nx;
        if (normalX * toAX + normalY * toAY < 0.0f) {
            normalX = -normalX;
            normalY = -normalY;
        }
        outNormal[0] = normalX;
        outNormal[1] = normalY;
        outNormal[2] = 0.0f; // the original negates its whole 3-vector, giving -0.0 here when it turns: equal as a value
    }
    return true;
}

bool cWallGraph::SegmentHitsSection(cIWallSection *section, const float *point, float radius, float *outSegment,
                                    float *outHit, float *outNormal)
{
    cIWallEdge *edge = section->EdgeAt(0);
    const float *p0 = edge->Vertex()->Position();
    if (LevelOf(p0) != LevelOf(point)) return false;
    const float *p1 = edge->DestVertex()->Position();
    const int32_t degrees = edge->AngleDegrees();
    if (static_cast<uint32_t>(degrees + 179) >= 360 || degrees % 45 != 0) {
        // Another angle: the diameter across the wall through the point, as a segment.
        const float dx = p1[0] - p0[0];
        const float ny = p0[1] - p1[1];
        const float inverse = 1.0f / SqrtF(dx * dx + ny * ny);
        const float offX = inverse * ny * radius;
        const float offY = dx * inverse * radius;
        const int32_t level = LevelOf(point);
        const LayerVertex a{point[0] - offX, point[1] - offY, level};
        const LayerVertex b{point[0] + offX, point[1] + offY, level};
        return SectionCrossesSegment(section, &a.x, &b.x, outSegment, outHit, outNormal);
    }

    const WallFrame frame{-p0[0], -p0[1], degrees == 180 ? 180 : -degrees};
    float end[2] = {frame.offsetX + p1[0], frame.offsetY + p1[1]};
    Rotate2D(end, frame.angle);
    float local[2] = {point[0] + frame.offsetX, point[1] + frame.offsetY};
    Rotate2D(local, frame.angle);
    if (0.0f > local[0] || local[0] > end[0]) return false;
    if (local[1] - radius > 0.0f) return false;
    if (0.0f > local[1] + radius) return false;
    if (outHit) {
        float q[2] = {local[0], 0.0f};
        frame.ToWorld(q);
        outHit[0] = q[0];
        outHit[1] = q[1];
        StoreLevel(outHit[2], LevelOf(p0));
    }
    if (outNormal) {
        float q[2] = {0.0f, static_cast<float>(local[1] > 0.0f ? 1 : -1)};
        frame.RotateBack(q);
        outNormal[0] = q[0];
        outNormal[1] = q[1];
        outNormal[2] = 0.0f;
    }
    return true; // outSegment is not written here
}

bool cWallGraph::AnyWallCrosses(const float *a, const float *b, float *outSegment, float *outHit, float *outNormal)
{
    for (cIWallSection *section : mSections)
        if (SectionCrossesSegment(section, a, b, outSegment, outHit, outNormal)) return true;
    return false;
}

bool cWallGraph::AnyWallNear(const float *point, float radius, float *outSegment, float *outHit, float *outNormal)
{
    for (cIWallSection *section : mSections)
        if (SegmentHitsSection(section, point, radius, outSegment, outHit, outNormal)) return true;
    return false;
}

bool cWallGraph::WallInRect(const float *rect, int32_t level, float *outSegment)
{
    if (!mGrid) return false;
    if (!(rect[0] < rect[2] && rect[1] < rect[3])) return false;
    const float levelF = static_cast<float>(level);
    if (!(static_cast<float>(mOriginZ) <= levelF && levelF <= static_cast<float>(mGrid->mSizeZ + mOriginZ - 1)))
        return false;

    // The rectangle pulled in by 0.001 and clamped to the grid.
    const float originX = static_cast<float>(mOriginX);
    const float maxX = static_cast<float>(mGrid->mSizeX - 1 + mOriginX);
    const float hiX = rect[2] - 0.001f;
    const float loX = rect[0] + 0.001f;
    const float clampedHiX = (originX <= hiX) ? hiX : originX;
    const float clampedLoX = (originX <= loX) ? loX : originX;
    const float highX = (clampedHiX <= maxX) ? clampedHiX : maxX;
    const float lowX = (clampedLoX <= maxX) ? clampedLoX : maxX;
    const float originY = static_cast<float>(mOriginY);
    const float maxY = static_cast<float>(mGrid->mSizeY - 1 + mOriginY);
    const float loY = rect[1] + 0.001f;
    const float clampedLoY = (originY <= loY) ? loY : originY;
    const float lowY = (clampedLoY <= maxY) ? clampedLoY : maxY;
    const float hiY = rect[3] - 0.001f;
    const float clampedHiY = (originY <= hiY) ? hiY : originY;
    const float highY = (clampedHiY <= maxY) ? clampedHiY : maxY;

    const LayerVertex low{lowX, lowY, level};
    const LayerVertex high{highX, highY, level};
    TileQuadrant lowTile;
    TileQuadrant highTile;
    worldmath::PositionToTileQuadrant(&lowTile, &low.x);
    worldmath::PositionToTileQuadrant(&highTile, &high.x);
    // Whether the corner tiles are entered past their middle.
    const bool lowFarX = 0.5f < lowX - static_cast<float>(lowTile.x);
    const bool lowFarY = 0.5f < lowY - static_cast<float>(lowTile.y);
    const bool highNearX = highX - static_cast<float>(highTile.x) < 0.5f;
    const bool highNearY = highY - static_cast<float>(highTile.y) < 0.5f;

    const worlditer::TileCoord first{lowTile.x, lowTile.y, lowTile.level};
    const worlditer::TileCoord last{highTile.x, highTile.y, highTile.level};
    worlditer::TileBoxIterator it;
    it.Construct(&first, &last);
    while (!it.Done()) {
        worlditer::TileCoord t;
        it.Get(&t);
        // The quarters of the tile inside the rectangle: the low column and row lose their outer sides, the corners
        // their diagonals when the rectangle starts or ends past the middle.
        uint8_t bits = (t.x == lowTile.x) ? 0xe : 0xf;
        if (t.y == lowTile.y) bits ^= 2;
        if (t.x == lowTile.x && t.y == lowTile.y && lowFarX && lowFarY) bits ^= 8;
        if (t.x == highTile.x && t.y == highTile.y && highNearX && highNearY) bits ^= 8;
        if (t.x == lowTile.x && t.y == highTile.y && lowFarX && highNearY) bits ^= 4;
        if (t.x == highTile.x && t.y == lowTile.y && highNearX && lowFarY) bits ^= 4;
        const int32_t tile[3] = {t.x, t.y, t.level};
        if (TileHasBits(tile, bits)) {
            if (outSegment) {
                for (uint32_t i = 0; i < 4; ++i) {
                    const uint8_t bit = static_cast<uint8_t>(1u << i);
                    if ((bits & bit) && TileHasBits(tile, bit)) {
                        WallSegment segment;
                        QuadrantSegment(&segment, tile, bit);
                        std::memcpy(outSegment, &segment, sizeof segment);
                        break;
                    }
                }
            }
            return true;
        }
        it.Next();
    }
    return false;
}

bool cWallGraph::VisibleWalls(const LightSet *lights, const float *target, int32_t level, WallSegmentSet *out)
{
    const int32_t sizeX = mGrid->mSizeX;
    const int32_t sizeY = mGrid->mSizeY;
    std::vector<bool> visited(static_cast<size_t>(sizeX * sizeY), false);
    // ORIGINAL-BUG: 0x808f30 indexes the visited tiles by the absolute tile (x * sizeY + y), not relative to the
    // grid's origin, and the walk below reads them back as absolute tiles 0 .. size - 1. With a non-zero origin a tile
    // past sizeY in y aliases onto (x + 1, y - sizeY): the grid read lands on the same cell, but its walls come out at
    // the aliased tile, as in the original. A tile whose index leaves the vector is written past it in the original
    // (undefined); ours skips that write.
    auto mark = [&](int32_t x, int32_t y) {
        const int32_t index = x * sizeY + y;
        if (index >= 0 && static_cast<size_t>(index) < visited.size()) visited[static_cast<size_t>(index)] = true;
    };
    auto seen = [&](int32_t x, int32_t y) {
        const int32_t index = x * sizeY + y;
        return index >= 0 && static_cast<size_t>(index) < visited.size() && visited[static_cast<size_t>(index)];
    };

    bool found = false;
    for (const LightPoint &light : *lights) {
        // The ray from the light towards the target, cut to at most 3 units of fall.
        const float fall = target[2] - light.z;
        float dX = target[0] - light.x;
        float dY = target[1] - light.y;
        float endX = target[0];
        float endY = target[1];
        if (3.0f < fall) {
            const float f = 3.0f / fall;
            dX *= f;
            dY *= f;
            endX = light.x + dX;
            endY = light.y + dY;
        }
        int32_t cx = FloorToInt(light.x);
        const int32_t cy0 = FloorToInt(light.y);
        const int32_t ex = FloorToInt(endX);
        const int32_t ey = FloorToInt(endY);
        const int32_t stepX = Sign(dX);
        const int32_t stepY = Sign(dY);
        if (stepX < 0) --cx;
        int32_t cy = (stepY >= 0) ? cy0 : cy0 - 1;
        const float absX = std::fabs(dX);
        const float absY = std::fabs(dY);

        // Bresenham over the tiles: the major axis steps every time, the minor when the error has built up.
        int32_t *major = &cy;
        int32_t majorEnd = ey;
        int32_t majorStep = stepY;
        int32_t *minor = &cx;
        int32_t minorStep = stepX;
        float majorAbs = absY;
        float minorAbs = absX;
        if (absY < absX) {
            major = &cx;
            majorEnd = ex;
            majorStep = stepX;
            minor = &cy;
            minorStep = stepY;
            majorAbs = absX;
            minorAbs = absY;
        }
        float error = minorAbs;
        for (;;) {
            if (majorStep < 1 ? *major <= majorEnd : majorEnd <= *major) break;
            if (cx < mOriginX || cx > sizeX - 1 + mOriginX || cy < mOriginY || cy > sizeY - 1 + mOriginY) break;
            mark(cx, cy);
            if (majorAbs <= error) {
                *minor += minorStep;
                error -= majorAbs;
            } else {
                *major += majorStep;
                error += minorAbs;
            }
        }
    }

    // The walls of the visited tiles: both diagonals, and the low sides unless the tile before was visited too.
    for (int32_t x = 0; x < sizeX; ++x) {
        for (int32_t y = 0; y < sizeY; ++y) {
            if (!seen(x, y)) continue;
            const int32_t tile[3] = {x, y, level};
            auto add = [&](uint8_t bit) {
                if (!TileHasBits(tile, bit)) return;
                WallSegment segment;
                QuadrantSegment(&segment, tile, bit);
                out->insert(segment);
                found = true;
            };
            add(8);
            add(4);
            if (x <= mOriginX || seen(x - 1, y)) add(1);
            if (y <= mOriginY || seen(x, y - 1)) add(2);
        }
    }
    return found;
}

// ---- cIGZSerializable ----

bool cWallGraph::Write(ifaces::cIGZOStream *stream)
{
    stream->SetUint32(GetGZCLSID());
    stream->SetUint32(kVersion);
    cRZString className("cWallGraph");
    stream->SetGZStr(&className);
    stream->SetSint32(mOriginX);
    stream->SetSint32(mOriginY);
    stream->SetSint32(mOriginZ);
    stream->SetSint32(mGrid->mSizeX);
    stream->SetSint32(mGrid->mSizeY);
    stream->SetSint32(mGrid->mSizeZ);
    stream->SetSint32(mNextVertexId);
    stream->SetSint32(mNextSectionId);

    stream->SetSint32(static_cast<int32_t>(mVertices.size()));
    for (cIWallVertex *vertex : mVertices) {
        const LayerVertex p = PositionOf(vertex);
        stream->SetSint32(vertex->Id());
        stream->SetFloat32(p.x);
        stream->SetFloat32(p.y);
        stream->SetSint32(p.level);
    }
    stream->SetSint32(static_cast<int32_t>(mFaces.size()));
    for (cIWallVertex *face : mFaces) stream->SetSint32(face->Id());
    stream->SetSint32(static_cast<int32_t>(mSections.size()));
    for (cIWallSection *section : mSections) {
        stream->SetSint32(section->Id());
        cIWallEdge *edge = section->EdgeAtC(0);
        stream->SetSint32(edge->Vertex()->Id());
        stream->SetSint32(edge->RotC()->Vertex()->Id());
        stream->SetSint32(edge->DestVertex()->Id());
        stream->SetSint32(edge->RotC()->DestVertex()->Id());
    }
    return true;
}

bool cWallGraph::Read(ifaces::cIGZIStream *stream)
{
    uint32_t classId = 0;
    stream->GetUint32(&classId);
    if (classId != GetGZCLSID()) return false;
    uint32_t version = 0;
    stream->GetUint32(&version);
    if (version - 1 >= 3) return false;
    cRZString className; // not checked
    stream->GetGZStr(&className);

    if (version >= 2) {
        stream->GetSint32(&mOriginX);
        stream->GetSint32(&mOriginY);
        stream->GetSint32(&mOriginZ);
        int32_t sizeX = 0, sizeY = 0, sizeZ = 0;
        stream->GetSint32(&sizeX);
        stream->GetSint32(&sizeY);
        stream->GetSint32(&sizeZ);
        if (version == 2) {
            // Version 2 sizes are not trusted: the grid keeps its own.
            sizeX = mGrid->mSizeX;
            sizeY = mGrid->mSizeY;
            sizeZ = mGrid->mSizeZ;
        }
        mGrid->Resize(sizeX, sizeY, sizeZ);
    }

    int32_t nextVertexId = 0;
    int32_t nextSectionId = 0;
    int32_t vertexCount = 0;
    stream->GetSint32(&nextVertexId);
    stream->GetSint32(&nextSectionId);
    stream->GetSint32(&vertexCount);
    // ORIGINAL-BUG: vertices already in the graph are overwritten without being freed (Read runs on a new graph).
    mVertices.resize(static_cast<size_t>(vertexCount));
    for (int32_t i = 0; i < vertexCount; ++i) {
        int32_t id = 0;
        stream->GetSint32(&id);
        LayerVertex p;
        stream->GetFloat32(&p.x);
        stream->GetFloat32(&p.y);
        stream->GetSint32(&p.level);
        mVertices[i] = new cWallVertex(&p.x);
        mVertices[i]->SetId(id);
    }

    int32_t faceCount = 0;
    stream->GetSint32(&faceCount);
    for (cIWallVertex *face : mFaces) delete face;
    mFaces.resize(static_cast<size_t>(faceCount));
    for (int32_t i = 0; i < faceCount; ++i) {
        int32_t id = 0;
        stream->GetSint32(&id);
        mFaces[i] = new cWallVertex();
        mFaces[i]->SetId(id);
    }

    int32_t sectionCount = 0;
    stream->GetSint32(&sectionCount);
    // ORIGINAL-BUG: as the vertices, sections already in the graph are overwritten without being freed.
    mSections.resize(static_cast<size_t>(sectionCount));
    for (int32_t i = 0; i < sectionCount; ++i) {
        int32_t id = 0;
        stream->GetSint32(&id);
        cIWallSection *section = new cWallSection;
        mSections[i] = section;
        section->SetId(id);
        // The four edges' origins: the wall's two ends (edges 0 and 2) and the faces on its sides (1 and 3).
        for (uint32_t j = 0; j < 4; ++j) {
            int32_t vertexId = 0;
            stream->GetSint32(&vertexId);
            cIWallEdge *edge = section->EdgeAtC(j);
            edge->SetVertex((j & 1) ? FaceById(vertexId) : VertexById(vertexId));
        }
        LinkSection(section, false);
        MarkTile(section);
    }
    mNextVertexId = nextVertexId;
    mNextSectionId = nextSectionId;
    return true;
}

} // namespace nTSWorld
