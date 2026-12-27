// cTSNHoodOccupantManager: roads traced into groups and fitted to the terrain, and the occupants re-heighted around a terrain
// vertex that changed. The rest of the class is in cTSNHoodOccupantManager.cpp.
#include "ts/cTSNHoodOccupantManager.h"

#include "rz/Singleton_20ddfb.h"
#include "ts/cITSGlobals.h"
#include "ts/cTSNHoodOccupant.h"
#include "ts/cTSNHoodRoadOccupant.h"
#include "ts/cTSNHoodTerrain.h"
#include "ts/cTSNeighborhood.h"

#include <algorithm>

namespace {
// FindOccupantsInRect's type mask: the occupant type bits.
constexpr uint8_t kRoadTypes = 2;
constexpr uint8_t kFreeStandingTypes = 1 | 8; // flora and props
constexpr uint8_t kSnappedTypes = kRoadTypes | kFreeStandingTypes;

constexpr uint32_t kMessageOccupantChanged = 0x4c095286; // posted for every occupant re-heighted, the occupant as its object

// The neighbouring tile across each side of a road tile.
constexpr int kSides = 4;
constexpr int32_t kSideX[kSides] = {-1, 0, 1, 0};
constexpr int32_t kSideY[kSides] = {0, 1, 0, -1};

constexpr float kTilesPerUnit = 0.1f;      // a tile is 10 units wide
constexpr size_t kMaxGroupTiles = 220;     // a trace stops here
constexpr uint8_t kMaxTracesPerRoad = 4;   // a road already passed this often is not entered again

constexpr float kMaxStep = 1.1f;           // the height difference allowed between neighbouring vertices of a road
constexpr float kRelaxation = 0.3f;        // the part of the excess each of the two vertices gives way in one pass
constexpr int kRelaxationPasses = 20;
constexpr float kMaxHeightChange = 10.0f;  // how far a free vertex may move from the terrain

using RoadRef = cRZAutoRefCount<cITSNHoodRoadOccupant>;

// The occupants a FindOccupantsInRect call answers, held for one scope.
class FoundOccupants {
public:
    FoundOccupants() = default;
    FoundOccupants(const FoundOccupants &) = delete;
    FoundOccupants &operator=(const FoundOccupants &) = delete;
    ~FoundOccupants() { mOccupants.ReleaseAndFree(); }

    ServiceRefVector *Out() { return &mOccupants; }
    size_t size() const { return mOccupants.Size(); }
    cITSNHoodOccupant *operator[](size_t index) const { return static_cast<cITSNHoodOccupant *>(mOccupants.mFirst[index]); }

private:
    ServiceRefVector mOccupants{};
};

// One vertex along the edge of a straight run of road.
struct RoadVertex {
    float height;
    float max;
    float min;

    void Pin(float at) { height = max = min = at; }
    void AllowChange(float at)
    {
        height = at;
        max = at + kMaxHeightChange;
        min = at - kMaxHeightChange;
    }
};

// Evens out the steps between neighbouring vertices that are steeper than a road may be: the higher one sinks and the lower
// one rises, each within its own limits.
void RelaxSlope(std::vector<RoadVertex> &vertices)
{
    const int32_t last = static_cast<int32_t>(vertices.size()) - 1;
    if (last < 1) return;
    for (int pass = 0; pass < kRelaxationPasses; ++pass) {
        for (int32_t i = 0; i <= last; ++i) {
            for (int32_t j : {i - 1, i + 1}) {
                if (j < 0 || j > last) continue;
                RoadVertex &high = vertices[i];
                RoadVertex &low = vertices[j];
                const float difference = high.height - low.height;
                if (difference > kMaxStep) {
                    const float move = (difference - kMaxStep) * kRelaxation;
                    high.height = std::max(high.height - move, high.min);
                    low.height = std::min(move + low.height, low.max);
                }
            }
        }
    }
}
} // namespace

// 0x4a8930: follows the road from tile to tile, at each one taking a random way on that leaves the road it came from, or
// turning back at a dead end.
void cTSNHoodOccupantManager::TraceRoadGroup(cITSNHoodRoadOccupant *road, cTSNHoodRoadTileVector *group)
{
    FoundOccupants found;
    RoadRef candidates[kSides];
    cITSNHoodRoadOccupant *previous = nullptr;
    group->clear();
    while (road) {
        cITSNHoodRoadOccupant *const current = road;
        float position[3];
        current->AsOccupant()->GetPosition(position);
        const cTSNHoodRoadTile tile = {static_cast<int32_t>(position[0] * kTilesPerUnit),
                                       static_cast<int32_t>(position[1] * kTilesPerUnit)};
        group->push_back(tile);
        current->IncrementGroupMark();
        if (group->size() >= kMaxGroupTiles) break;

        uint32_t candidateCount = 0;
        uint32_t connections = 0;
        for (int side = 0; side < kSides; ++side) {
            if (!current->HasRoadConnection(side)) continue;
            const int32_t x = tile.x + kSideX[side];
            const int32_t y = tile.y + kSideY[side];
            const int32_t neighbour[4] = {x, y, x + 1, y + 1};
            ++connections;
            if (!FindOccupantsInRect(neighbour, kRoadTypes, found.Out())) continue;
            RoadRef &candidate = candidates[candidateCount];
            if (found[0]->QueryInterface(cITSNHoodRoadOccupant::kIid, candidate.AsPPVoid()) && candidate.Get() != previous &&
                candidate->GetGroupMark() < kMaxTracesPerRoad)
                ++candidateCount;
        }

        if (candidateCount != 0)
            road = candidates[mRandom.RandomUint32Uniform(candidateCount)].Get();
        else if (connections == 1 && previous && previous->GetGroupMark() < kMaxTracesPerRoad)
            road = previous;
        else
            road = nullptr;
        previous = current;
    }
}

// 0x4a8e10
bool cTSNHoodOccupantManager::HasMarkedRoadInRect(const int32_t *rect)
{
    FoundOccupants found;
    FindOccupantsInRect(rect, kRoadTypes, found.Out());
    for (size_t i = 0; i < found.size(); ++i) {
        RoadRef road;
        if (found[i]->QueryInterface(cITSNHoodRoadOccupant::kIid, road.AsPPVoid()) && road->GetGroupMark()) return true;
    }
    return false;
}

// 0x4a8640: a road joined on both axes, or on neither, is a run of its own.
void cTSNHoodOccupantManager::CollectStraightRoadRun(cITSNHoodRoadOccupant *road, cTSNHoodRoadVector *run, int32_t *rect)
{
    FoundOccupants found;
    run->clear();
    run->push_back(RoadRef(road));
    road->AsOccupant()->GetTileBounds(rect);
    const int32_t startX = rect[0];
    const int32_t startY = rect[1];

    bool joinedAlongX = false;
    bool joinedAlongY = false;
    for (int side = 0; side < kSides; ++side) {
        if (!road->HasRoadConnection(side)) continue;
        if (side % 2 == 0) joinedAlongX = true;
        else joinedAlongY = true;
    }
    if (joinedAlongX == joinedAlongY) return;

    // Both ways along the axis, up to the first intersection.
    int side = joinedAlongX ? 0 : 3;
    for (int way = 0; way < 2; ++way, side = (side + 2) % kSides) {
        RoadRef current(road);
        int32_t x = startX;
        int32_t y = startY;
        while (current && current->HasRoadConnection(side)) {
            x += kSideX[side];
            y += kSideY[side];
            void **const next = current.AsPPVoid();
            const int32_t tile[4] = {x, y, x + 1, y + 1};
            if (FindOccupantsInRect(tile, kRoadTypes, found.Out()) &&
                found[0]->QueryInterface(cITSNHoodRoadOccupant::kIid, next) && current->IsIntersection())
                current = nullptr;
            if (!current) break;
            const bool known = std::any_of(run->begin(), run->end(), [&](const RoadRef &held) { return held.Get() == current.Get(); });
            if (known) continue;
            run->push_back(current);
            rect[0] = std::min(rect[0], tile[0]);
            rect[1] = std::min(rect[1], tile[1]);
            rect[2] = std::max(rect[2], tile[2]);
            rect[3] = std::max(rect[3], tile[3]);
        }
    }
}

// 0x4aaf80: the vertices on the two long edges of the run get one height per step along it, even with the terrain where a
// lot or an already snapped road touches them.
void cTSNHoodOccupantManager::SnapRoad(cITSNHoodRoadOccupant *road)
{
    cITSGlobals *const globals = TSGlobals();
    cTSNHoodRoadVector run;
    cITSNHoodTerrain *const terrain = globals->GetNeighborhoodTerrain();
    cITSNeighborhood *const neighborhood = globals->GetNeighborhood();
    int32_t rect[4];
    CollectStraightRoadRun(road, &run, rect);

    const bool alongX = rect[3] - rect[1] == 1;
    const int32_t length = alongX ? rect[2] - rect[0] : rect[3] - rect[1];
    const int32_t stepX = alongX ? 1 : 0;
    const int32_t stepY = alongX ? 0 : 1;
    std::vector<RoadVertex> vertices(length + 1);

    int32_t x = rect[0];
    int32_t y = rect[1];
    for (int32_t i = 0; i <= length; ++i, x += stepX, y += stepY) {
        // The vertex across the road.
        const int32_t acrossX = x + stepY;
        const int32_t acrossY = y + stepX;
        const int32_t around[4] = {x - 1, y - 1, x + 1, y + 1};
        const int32_t aroundAcross[4] = {acrossX - 1, acrossY - 1, acrossX + 1, acrossY + 1};
        RoadVertex &vertex = vertices[i];
        if (neighborhood->FindLotOverlapping(around)) {
            vertex.Pin(terrain->GetHeightAt(x, y));
        } else if (neighborhood->FindLotOverlapping(aroundAcross)) {
            vertex.Pin(terrain->GetHeightAt(acrossX, acrossY));
        } else if (HasMarkedRoadInRect(around)) {
            vertex.Pin(terrain->GetHeightAt(x, y));
        } else if (HasMarkedRoadInRect(aroundAcross)) {
            vertex.Pin(terrain->GetHeightAt(acrossX, acrossY));
        } else if (i == 0 || i == length) {
            vertex.Pin(terrain->GetHeightAt(x, y));
        } else {
            vertex.AllowChange(terrain->GetHeightAt(x, y));
        }
    }

    RelaxSlope(vertices);

    x = rect[0];
    y = rect[1];
    for (const RoadVertex &vertex : vertices) {
        terrain->SetHeightAt(x, y, vertex.height, true);
        terrain->SetHeightAt(x + stepY, y + stepX, vertex.height, true);
        x += stepX;
        y += stepY;
    }
}

// 0x4a9850
void cTSNHoodOccupantManager::SnapOccupantsAtVertex(uint32_t x, uint32_t y, cTSNHoodOccupantSet *done)
{
    int32_t rect[4] = {static_cast<int32_t>(x - 1), static_cast<int32_t>(y - 1), static_cast<int32_t>(x + 1),
                       static_cast<int32_t>(y + 1)};
    ClampToTerrain(rect);
    FoundOccupants found;
    if (!FindOccupantsInRect(rect, kSnappedTypes, found.Out())) return;
    cITSGlobals *const globals = TSGlobals();
    for (size_t i = 0; i < found.size(); ++i) {
        cITSNHoodOccupant *const occupant = found[i];
        if (!done->insert(occupant).second) continue;
        const uint8_t type = occupant->GetOccupantType();
        if (type & kFreeStandingTypes) {
            float position[3];
            occupant->GetPosition(position);
            position[2] = globals->GetNeighborhoodTerrain()->GetInterpolatedHeight(position[0], position[1]);
            occupant->SetPosition(position);
        } else if (type & kRoadTypes) {
            RoadRef road;
            if (occupant->QueryInterface(cITSNHoodRoadOccupant::kIid, road.AsPPVoid())) road->SnapToTerrain();
        }
        PostOccupantMessage(kMessageOccupantChanged, occupant);
    }
}

// ---- adapters (the RVA hooks) ----

using Adapters = cTSNHoodOccupantManagerAdapters;
using Self = cTSNHoodOccupantManager;

void __fastcall Adapters::TraceRoadGroup(Self *self, void *, cITSNHoodRoadOccupant *road, cTSNHoodRoadTileVector *group)
{
    [[msvc::forceinline_calls]] return self->Self::TraceRoadGroup(road, group);
}
bool __fastcall Adapters::HasMarkedRoadInRect(Self *self, void *, const int32_t *rect)
{
    [[msvc::forceinline_calls]] return self->Self::HasMarkedRoadInRect(rect);
}
void __fastcall Adapters::CollectStraightRoadRun(Self *self, void *, cITSNHoodRoadOccupant *road, cTSNHoodRoadVector *run,
                                                 int32_t *rect)
{
    [[msvc::forceinline_calls]] return self->Self::CollectStraightRoadRun(road, run, rect);
}
void __fastcall Adapters::SnapRoad(Self *self, void *, cITSNHoodRoadOccupant *road)
{
    [[msvc::forceinline_calls]] return self->Self::SnapRoad(road);
}
void __fastcall Adapters::SnapOccupantsAtVertex(Self *self, void *, uint32_t x, uint32_t y, cTSNHoodOccupantSet *done)
{
    [[msvc::forceinline_calls]] return self->Self::SnapOccupantsAtVertex(x, y, done);
}
