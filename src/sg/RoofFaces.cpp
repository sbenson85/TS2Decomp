// The gable roofs' open callees (lane 261116i, row LT3e2; src/sg/RoofFaces.h). Built for speed (/O2), as the
// originals.
#include "sg/RoofFaces.h"

#include "game/vtable.h"
#include "gz/cIGZUnknown.h"
#include "ifaces/cIWorldRoof.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters.h"
#include "sg/RoofCover.h"
#include "simantics/ServiceRefVector.h"
#include "world/cWorldDB.h"

#include <cstring>
#include <new>
#include <vector>
#include <xmmintrin.h>

namespace nTSSG {

namespace {
constexpr float kLean = 0.1f;          // 0xda74f0 (0x3dcccccd)
constexpr float kMinusLean = -0.1f;    // 0xdbe750 (0xbdcccccd)
constexpr float kThird = 0.33333334f;  // 0xdb8548: the centroid's scale
constexpr uint32_t kNoRoof = 10000000; // 0x3f0380's lowest open neighbour before any is seen
constexpr uint32_t kMarked = 4;        // flags bit 2: another roof meets the corner at the same height
constexpr uint32_t kRoofIdsAll = 1;    // slot 26's third word as 0x3f14f0 passes it

using ifaces::cIWorldRoof;
using nTSWorld::cIWorldDB;

// addss a, b in the original's operand order: of two NaNs the first one's (quieted). The compiler may swap the operands
// of a plain + and of the intrinsic, so a NaN `a` is returned quieted before the add.
float AddSs(float a, float b)
{
    if (a != a) {
        uint32_t bits;
        std::memcpy(&bits, &a, sizeof bits);
        bits |= 0x400000u;
        std::memcpy(&a, &bits, sizeof bits);
        return a;
    }
    return _mm_cvtss_f32(_mm_add_ss(_mm_set_ss(a), _mm_set_ss(b)));
}

// The world database for the call's length: acquired from the framework service, released (no count kept) at the end.
struct WorldRef : ScopedRef {
    WorldRef() { AcquireWorldDBRef(this); }
    ~WorldRef() { ReleaseObject(); }
    WorldRef(const WorldRef &) = delete;
    WorldRef &operator=(const WorldRef &) = delete;
    cIWorldDB *Db() const { return static_cast<cIWorldDB *>(mObject); }
};

// The roof manager (cIWorldDB slot 36), counted while held: AddRef when non-null, Release at the end (the original
// releases unchecked; a null manager would already have faulted on its first call).
struct RoofsRef {
    // The manager's cIWorldRoof face starts with cIGZUnknown's slots, which the generated interface does not name: the
    // one object pointer is viewed as each.
    explicit RoofsRef(void *roofs) : mObject(roofs)
    {
        if (mObject) As<cIGZUnknown>(mObject)->AddRef();
    }
    ~RoofsRef() { As<cIGZUnknown>(mObject)->Release(); }
    RoofsRef(const RoofsRef &) = delete;
    RoofsRef &operator=(const RoofsRef &) = delete;
    cIWorldRoof *operator->() const { return As<cIWorldRoof>(mObject); }
    void *mObject;
};

// The level's roof ids (uint32 each), filled by the roof manager in an allocator-service block.
struct IdList : ServiceBlockVector {
    IdList() { mFirst = mLast = mEnd = nullptr; }
    ~IdList() { FreeBlock(); }
    IdList(const IdList &) = delete;
    IdList &operator=(const IdList &) = delete;
    const uint32_t *begin() const { return static_cast<const uint32_t *>(mFirst); }
    const uint32_t *end() const { return static_cast<const uint32_t *>(mLast); }
};

// A float's bits on one ordered integer line: negatives as 0 minus their magnitude.
int32_t Ordered(float f)
{
    uint32_t bits;
    std::memcpy(&bits, &f, 4);
    return (bits & 0x80000000u) ? static_cast<int32_t>(0u - (bits & 0x7fffffffu)) : static_cast<int32_t>(bits);
}
// Whether a is within -32 .. 31 units in the last place of b (the difference wraps as the original's does).
bool Near(float a, float b)
{
    const int32_t d = static_cast<int32_t>(static_cast<uint32_t>(Ordered(a)) - static_cast<uint32_t>(Ordered(b)));
    return (d >> 5) == (d >> 31);
}

// The level's roof ids start, relative to the world's lowest level (cIWorldDB slot 88), wrapping.
int32_t LevelIndex(cIWorldDB *db, int32_t level)
{
    return static_cast<int32_t>(static_cast<uint32_t>(level) - static_cast<uint32_t>(db->GetMinLevel()));
}

// 0x3f0380's last word when every shared neighbour is closed on both sides: best1 / best0 the counts of the
// neighbour it kept (bit 1 / bit 0 corners), c1 / c0 the triangle's own roof's.
bool ClosedNeighbourDecides(uint32_t best1, uint32_t best0, uint32_t c1, uint32_t c0)
{
    if (best1 == 1 && (c1 > 1 || c0 != 0)) {
        if (best0 != 1 && best0 != 2) return c0 != 3;
    } else {
        if (best0 != 1 || c1 < 2) return false;
        if (c0 == 1 && c1 == 2 && best1 == 2) return false;
    }
    if (c0 != best0) return c0 != 3;
    if (c1 == 1) return best1 != 1;
    return true;
}

} // namespace

bool NormalLeansNegX(const float *normal) { return kMinusLean > normal[0]; }
bool NormalLeansNegY(const float *normal) { return kMinusLean > normal[1]; }
bool NormalLeansPosX(const float *normal) { return normal[0] > kLean; }
bool NormalLeansPosY(const float *normal) { return normal[1] > kLean; }

uint8_t RoofNormalSide(const float *normal)
{
    if (NormalLeansNegX(normal)) return 2;
    if (NormalLeansNegY(normal)) return 8;
    if (NormalLeansPosX(normal)) return 1;
    return NormalLeansPosY(normal) ? 4 : 0;
}

uint32_t RoofCountMarkedEdges(const RoofEdgeRecord *edges)
{
    uint32_t count = (edges[0].flags >> 2) & 1;
    if ((edges[1].flags >> 2) & 1) ++count;
    if ((edges[2].flags >> 2) & 1) ++count;
    return count;
}

bool RoofKindIsGreenhouse(int32_t kind)
{
    return kind == 15;
}

bool RoofKindIsDiagonal(uint32_t kind)
{
    switch (kind) {
    case 10: case 11: case 12: case 13: case 14:
    case 19: case 20: case 21:
        return true;
    default:
        return false;
    }
}


uint32_t RoofCountMarkedVertices(const RoofVertexRecord *records)
{
    uint32_t count = (records[0].flags >> 2) & 1;
    if ((records[1].flags >> 2) & 1) ++count;
    if ((records[2].flags >> 2) & 1) ++count;
    return count;
}

uint32_t RoofCountRecordsWithId(const RoofVertexRecord *records, uint32_t id)
{
    uint32_t count = 0;
    for (int i = 0; i < 3; ++i)
        if (records[i].ids.find(id) != records[i].ids.end()) ++count;
    return count;
}

bool RoofAnyNeighbourEdge(RoofVertexRecord *records, uint32_t id)
{
    for (int i = 0; i < 3; ++i) {
        const RoofNeighbourEdge &edge = records[i].edges[id]; // made when missing, as the original's operator[]
        if (edge.bits.test(1) || edge.bits.test(0)) return true;
    }
    return false;
}

uint32_t RoofCountNeighbourEdgeBit(RoofVertexRecord *records, uint32_t id, uint32_t bit)
{
    uint32_t count = 0;
    for (int i = 0; i < 3; ++i) {
        RoofVertexRecord &record = records[i];
        if (record.ids.find(id) == record.ids.end()) continue;
        if (record.edges[id].bits.test(bit)) ++count; // the entry is made first; test throws past bit 2
    }
    return count;
}

void RoofRecheckEdges(uint32_t id, int32_t level, const float *a, const float *b, const float *c,
                      RoofEdgeRecord *edges, const std::set<uint32_t> *touching, uint8_t side)
{
    WorldRef world;
    RoofsRef roofs(world.Db()->GetRoofs());
    const float points[6] = {a[0], a[1], b[0], b[1], c[0], c[1]};
    for (int i = 0; i < 3; ++i) {
        const float x = points[2 * i], y = points[2 * i + 1];
        const float own = roofs->RoofHeightAt(id, x, y, level, 0);
        uint32_t &flags = edges[i].flags;
        flags = 0;
        if (roofs->RidgeEdgesAt(id, x, y, level)) flags |= 1;
        if (roofs->HipEdgesAt(id, x, y, level)) flags |= 2;
        for (const uint32_t other : *touching) {
            if (other == id) continue;
            if (!Near(own, roofs->RoofHeightAt(other, x, y, level, 0))) continue;
            const uint8_t ridgeSides = roofs->RidgeEdgesAt(other, x, y, level);
            if (ridgeSides != 0 && (side & ridgeSides) != 0) continue;
            const uint8_t hipSides = roofs->HipEdgesAt(other, x, y, level);
            if (hipSides != 0 && (side & hipSides) != 0) continue;
            flags |= kMarked;
        }
    }
}

bool RoofTriangleSharedEdges(uint32_t id, std::set<uint32_t> *touching, RoofVertexRecord *records,
                             RoofEdgeRecord *edges, uint8_t side, const float *centroid, int32_t level)
{
    bool result = false;
    uint32_t lowestOpen = kNoRoof; // the lowest neighbour met on every corner with no slot answer at any
    bool anyClosed = false;
    uint32_t best1 = 3, best0 = 3;
    std::vector<uint32_t> drop;
    if (RoofCountMarkedVertices(records) == 3) {
        for (const uint32_t other : *touching) {
            if (RoofCountRecordsWithId(records, other) != 3) continue;
            const bool closed = RoofAnyNeighbourEdge(records, other);
            if (!result) result = !closed;
            if (closed) {
                anyClosed = true;
                const uint32_t c1 = RoofCountNeighbourEdgeBit(records, other, 1);
                const uint32_t c0 = RoofCountNeighbourEdgeBit(records, other, 0);
                if ((c1 == 1 && (best1 > 1 || best0 != 0)) || (c0 == 1 && best1 > 1)) {
                    best0 = c0;
                    best1 = c1;
                }
            } else if (other < lowestOpen) {
                lowestOpen = other;
            }
            for (int i = 0; i < 3; ++i) {
                records[i].ids.erase(other);
                if (records[i].ids.size() == 1) records[i].flags &= ~kMarked;
            }
            drop.push_back(other);
        }
    } else {
        for (const uint32_t other : *touching) {
            for (int i = 0; i < 3; ++i) {
                RoofVertexRecord &record = records[i];
                if (record.ids.find(other) == record.ids.end()) continue;
                const RoofNeighbourEdge &edge = record.edges[other];
                if ((edge.bits.test(1) && (edge.hipSides & side) != 0) || (edge.bits.test(0) && (edge.ridgeSides & side) != 0)) {
                    drop.push_back(other);
                    break;
                }
            }
        }
    }
    for (const uint32_t other : drop) touching->erase(other);

    const uint32_t marked = RoofCountMarkedVertices(records);
    if (marked > 1 && drop.empty()) {
        // ORIGINAL-BUG: with the set empty this reads the head node's unused value word (never the case from 0x3f14f0,
        // where a marked corner always put its neighbour in the set).
        const uint32_t first = *touching->begin();
        bool found = false;
        for (const uint32_t other : *touching) {
            if (RoofCountRecordsWithId(records, other) == marked) {
                found = true;
                break;
            }
        }
        if (!found) {
            for (int i = 0; i < 3; ++i) {
                records[i].flags &= ~kMarked;
                if (records[i].ids.find(first) != records[i].ids.end()) records[i].flags |= kMarked;
            }
        }
    }
    for (int i = 0; i < 3; ++i) edges[i].flags = records[i].flags;

    const bool selfClosed = RoofAnyNeighbourEdge(records, id);
    if (result) {
        if (selfClosed || lowestOpen < id) {
            float height;
            result = !IsRoofEdgeCovered(lowestOpen, centroid, level, &height, 0);
        } else {
            result = false;
        }
    } else if (anyClosed && selfClosed) {
        const uint32_t c1 = RoofCountNeighbourEdgeBit(records, id, 1);
        const uint32_t c0 = RoofCountNeighbourEdgeBit(records, id, 0);
        result = ClosedNeighbourDecides(best1, best0, c1, c0);
    }
    return result;
}

bool RoofTriangleOpen(uint32_t id, int32_t level, const float *a, const float *b, const float *c,
                      RoofEdgeRecord *edges, uint32_t sideWord)
{
    const auto side = static_cast<uint8_t>(sideWord);
    WorldRef world;
    RoofsRef roofs(world.Db()->GetRoofs());
    IdList ids;
    RoofVertexRecord records[3];
    roofs->GetRoofIdsOnLevel(&ids, LevelIndex(world.Db(), level), kRoofIdsAll);
    std::set<uint32_t> touching;
    const float points[6] = {a[0], a[1], b[0], b[1], c[0], c[1]};
    const float centroid[2] = {AddSs(AddSs(a[0], b[0]), c[0]) * kThird, AddSs(AddSs(a[1], b[1]), c[1]) * kThird};
    for (int i = 0; i < 3; ++i) {
        RoofVertexRecord &record = records[i];
        const float x = points[2 * i], y = points[2 * i + 1];
        const float own = roofs->RoofHeightAt(id, x, y, level, 0);
        record.ids.insert(id);
        if (roofs->RidgeEdgesAt(id, x, y, level)) {
            record.flags |= 1;
            record.edges[id].bits.set(0);
        }
        if (roofs->HipEdgesAt(id, x, y, level)) {
            record.flags |= 2;
            record.edges[id].bits.set(1);
        }
        for (const uint32_t other : ids) {
            if (other == id) continue;
            if (!Near(own, roofs->RoofHeightAt(other, x, y, level, 0))) continue;
            RoofNeighbourEdge &edge = record.edges[other];
            edge.bits.reset();
            edge.hipSides = 0;
            edge.ridgeSides = 0;
            if (const uint8_t sides = roofs->RidgeEdgesAt(other, x, y, level)) {
                edge.ridgeSides = sides;
                edge.bits.set(0);
            }
            if (const uint8_t sides = roofs->HipEdgesAt(other, x, y, level)) {
                edge.hipSides = sides;
                edge.bits.set(1);
            }
            record.flags |= kMarked;
            record.ids.insert(other);
            touching.insert(other);
        }
    }
    const size_t before = touching.size();
    if (RoofTriangleSharedEdges(id, &touching, records, edges, side, centroid, level)) return false;
    if (touching.size() != before) RoofRecheckEdges(id, level, a, b, c, edges, &touching, side);
    return true;
}

const char *__cdecl GreenhousePreviewMaterialName(int32_t kind)
{
    switch (kind) {
    case 0x18: return "greenhouse_preview_metal";
    case 0x19: return "greenhouse_preview_white";
    default: return "greenhouse_preview_green";
    }
}

} // namespace nTSSG
