// Differential tests for the three rules of wallplacement::CanPlaceWall (src/world/WallPlacementRules.h) and what they ask:
// the site (0x79484c), the objects round it (0x794cf4) and the ground (0x79438f); also the catalogue's four queries and the
// road query that came with them (src/world/WorldCatalog.h, WorldHeights.h).
//
// The rules call each other for real on each side. The world is tests/wall_placement_fx.h's with a graph of walls, the parts'
// placement rules and objects that go through walls. Compared: the answer, the wall afterwards (one rule writes over it) and
// the reports filed.
//
// Narrowings (docs/verification.md):
// 0x79438f narrowed: there is a report when a fence that divides rooms stands on a deck foundation, 0x7943d1 files it
//   unchecked.
#include "fuzz_helpers.h"
#include "wall_placement_fx.h"

#include <cmath>
#include <cstdint>
#include <initializer_list>
#include <map>
#include <string>

using namespace wallfx;
using wallplacement::TileLine;

namespace {

constexpr int kNeighbours = 3;
constexpr int kDecks = 5; // the deck foundations' ids; the last has no entry

struct Site {
    Plain post, end[kNeighbours], edge[kNeighbours]; // the post that was asked for last, and its walls
    Plain deck[kDecks];
    Plain solidWalls;
    int walls;
    // Bit (hash):
    uint32_t noPost, diagonalWalls, diagonalFences, through, supported, buried, segmentDecks, decks;
    uint32_t straightOnly, supports, solid, dividers; // of the parts: bit the number
    uint32_t excludedOnEdge[kParts + 2], excludedAtEnds[kParts + 2];
    uint32_t atEdge, overWalls, overHalfWalls; // of the objects: bit the number
    uint32_t steepness;
    bool unlocked;
};
Site gPlace;

int PartIndex(const Product *part)
{
    for (int i = 0; i < 2; ++i) {
        if (part == &gWalls.special[i]) return kParts + i;
    }
    return int(part - gWalls.part);
}

struct PlaceTables {
    Table database = WallT().database, catalog = WallT().catalog, walling = WallT().walling, graph = WallT().graph;
    Table toolbar = WallT().toolbar, part = WallT().part, fence = WallT().fence;
    Table solidWalls, post, edge, deck, object;

    PlaceTables()
    {
        database.On(58, [](Plain *, void *, const Tile *tile) -> uint32_t {
            const uint32_t hash = TileHash(tile);
            return Bit(gPlace.decks, hash) ? hash % kDecks : kNone;
        });
        toolbar.On(55, [](Plain *, void *) -> uint32_t { return fuzz::DirtyBool(gPlace.unlocked); });
        catalog.On(39, [](Plain *, void *, uint32_t key) -> void * { return key < kDecks - 1 ? &gPlace.deck[key] : nullptr; });
        deck.On(12, [](Plain *self, void *) -> uint32_t { return 2 + uint32_t(self->index); });
        part.On(31, [](Product *self, void *) -> uint32_t { return fuzz::DirtyBool(!Bit(gPlace.straightOnly, PartIndex(self))); })
            .On(33, [](Product *self, void *) -> uint32_t { return gPlace.excludedOnEdge[PartIndex(self)]; })
            .On(34, [](Product *self, void *) -> uint32_t { return gPlace.excludedAtEnds[PartIndex(self)]; })
            .On(35, [](Product *self, void *) -> uint32_t { return fuzz::DirtyBool(Bit(gPlace.solid, PartIndex(self))); })
            .On(43, [](Product *self, void *) -> uint32_t { return fuzz::DirtyBool(Bit(gPlace.supports, PartIndex(self))); });
        fence.On(11, [](Product::Face *self, void *) -> uint32_t {
            return fuzz::DirtyBool(Bit(gPlace.dividers, PartIndex(self->of)));
        });
        walling
            .On(40, [](Plain *, void *, int32_t kind) -> void * {
                if (kind != 5 && kind != 6 && kind != 7) Die("wall graph", std::to_string(kind).c_str());
                F().graph.index = kind;
                return kind == 5 ? &gPlace.solidWalls : &F().graph;
            })
            .On(47, [](Plain *, void *, const Tile *tile) -> uint32_t {
                return fuzz::DirtyBool(Bit(gPlace.diagonalWalls, TileHash(tile)));
            })
            .On(48, [](Plain *, void *, const Tile *tile) -> uint32_t {
                return fuzz::DirtyBool(Bit(gPlace.diagonalFences, TileHash(tile)));
            });
        // A post with walls to some of the corners round it.
        graph.On(10, [](Plain *self, void *, const float *at) -> void * {
            const uint32_t hash = PointHash(at) + uint32_t(self->index);
            if (Bit(gPlace.noPost, hash)) return nullptr;
            gPlace.walls = 1 + int(hash % kNeighbours);
            for (int i = 0; i < gPlace.walls; ++i) {
                const wallplacement::Step step = wallplacement::StepOf(int32_t(hash + 3 * i) % 8);
                float *const to = gPlace.end[i].position;
                to[0] = at[0] + step.x, to[1] = at[1] + step.y, to[2] = at[2];
            }
            return &gPlace.post;
        });
        solidWalls.On(20, [](Plain *, void *, const float *rect, int32_t level, float *found) -> uint32_t {
            const uint32_t hash = Bits(rect[0]) / 0x8000 + Bits(rect[1]) / 0x10000 + Bits(rect[2]) / 0x4000 +
                                  Bits(rect[3]) / 0x20000 + uint32_t(level);
            if (!Bit(gPlace.through, hash)) return fuzz::DirtyBool(false);
            const WallSegment wall{{rect[0], rect[1], level}, {rect[0] + 1.0f, rect[1], level}};
            std::memcpy(found, &wall, sizeof(wall));
            return fuzz::DirtyBool(true);
        });
        post.On(5, [](Plain *self, void *) -> float * { return self->position; }).On(7, [](Plain *, void *) -> void * {
            return &gPlace.edge[0];
        });
        edge.On(13, [](Plain *self, void *) -> void * { return &gPlace.edge[(self->index + 1) % gPlace.walls]; })
            .On(36, [](Plain *self, void *) -> void * { return &gPlace.end[self->index]; });
    }
};
PlaceTables &PlaceT()
{
    static PlaceTables tables;
    return tables;
}

struct PlaceStands {
    static bool __cdecl Supported(const float *segment)
    {
        return Bit(gPlace.supported, SegmentHash(reinterpret_cast<const WallSegment *>(segment)));
    }
    static bool __cdecl OnDeck(const float *segment)
    {
        return Bit(gPlace.segmentDecks, SegmentHash(reinterpret_cast<const WallSegment *>(segment)));
    }
    static bool __cdecl Buried(const Tile *tile) { return Bit(gPlace.buried, TileHash(tile)); }
    // Differences about the steepest that a wall may go, along the tiles and across them.
    static float *__cdecl GroundHeight(float *out, const float *in)
    {
        static constexpr float kRises[] = {0.0f, 1.0f, 1.7320507f, 1.7320508f, 1.7320509f, 2.4494896f, 2.4494898f, 2.45f, -1.8f};
        const uint32_t pick = PointHash(in) * gPlace.steepness;
        const float at[3] = {in[0], in[1], gPlace.steepness ? kRises[pick % std::size(kRises)] : 0.0f};
        std::memcpy(out, at, sizeof(at));
        return out;
    }
    // Some differ by less than a float can tell.
    static double __cdecl GroundHeightAt(const WorldPoint *point)
    {
        static constexpr double kHeights[] = {3.0, 3.0, 3.0, 3.000000000001, 3.0, 3.25};
        return kHeights[PointHash(&point->x) % std::size(kHeights)];
    }
};

// What an object answers that the shared fake does not: a table of its own, with three slots more.
void AnswerForWalls(FakeObject &object)
{
    constexpr size_t kInterfaceSlots = 359;
    constexpr int kSiteFlag12 = 145, kKeepsWallOff = 158, kPlacementSegments = 160;
    static void *table[kInterfaceSlots];
    if (!table[0]) {
        std::memcpy(table, *static_cast<const void *const *>(static_cast<const void *>(&object)), sizeof(table));
        Table slots;
        slots
            .On(0, [](FakeObject *self, void *) -> uint32_t { return fuzz::DirtyBool(Bit(gPlace.overHalfWalls, self->id)); })
            .On(1, [](FakeObject *self, void *) -> int32_t { return Bit(gPlace.atEdge, self->id) ? 1 + self->id % 2 : 0; });
        slots.On(2, [](FakeObject *self, void *, const WallSegment *wall) -> uint32_t {
            return fuzz::DirtyBool(Bit(self->hangsOn, SegmentHash(wall) + 3));
        });
        table[kSiteFlag12] = slots.Slots()[0];
        table[kKeepsWallOff] = slots.Slots()[2];
        table[kPlacementSegments] = slots.Slots()[1];
    }
    void **const slots = table;
    std::memcpy(static_cast<void *>(&object), &slots, sizeof(slots));
}

struct PlaceServices {
    WallWorld walls;
    shape::StandIn supported{0x7e09d0, &worldstructure::IsSegmentSupported, &PlaceStands::Supported};
    shape::StandIn onDeck{0x7e2050, &worldheights::SegmentOnDeckFoundation, &PlaceStands::OnDeck};
    shape::StandIn buried{0x7e2400, &worldheights::AnyCornerAboveGround, &PlaceStands::Buried};

    void Reset(Rng &rng)
    {
        walls.Reset(rng);
        PlaceTables &t = PlaceT();
        Site &site = gPlace;
        W().worldDb.vt = t.database.Slots();
        S().toolbar.vt = t.toolbar.Slots();
        F().catalog.vt = t.catalog.Slots();
        F().walling.vt = t.walling.Slots();
        F().graph.vt = t.graph.Slots();
        for (Product *const part : {gWalls.part, gWalls.special}) {
            const int count = part == gWalls.part ? kParts : int(std::size(gWalls.special));
            for (int i = 0; i < count; ++i) part[i].vt = t.part.Slots(), part[i].fence.vt = t.fence.Slots();
        }
        Place(site.solidWalls, t.solidWalls, "solid walls");
        Place(site.post, t.post, "post");
        for (int i = 0; i < kNeighbours; ++i) {
            Place(site.end[i], t.post, "end", i);
            Place(site.edge[i], t.edge, "edge", i);
        }
        for (int i = 0; i < kDecks; ++i) Place(site.deck[i], t.deck, "deck", i);
        for (FakeObject &object : W().object) AnswerForWalls(object);

        // Few faults at a time, or none: most rules have to pass for the later ones to be seen.
        const auto mask = [&rng] { return rng.Next() ^ (rng.Next() << 12); };
        const auto few = [&] { return rng.Chance(65) ? 0u : mask() & mask(); };
        site.walls = 1;
        site.noPost = mask() | mask();
        site.diagonalWalls = few();
        site.diagonalFences = few();
        site.through = mask();
        site.supported = ~few();
        site.buried = rng.Chance(65) ? 0u : mask() | mask();
        site.segmentDecks = few();
        site.decks = few();
        site.straightOnly = few();
        site.supports = mask();
        site.solid = mask() | mask();
        site.dividers = mask();
        const bool excludes = rng.Chance(75);
        for (uint32_t &kinds : site.excludedOnEdge) kinds = excludes ? rng.Below(64) : 0;
        for (uint32_t &kinds : site.excludedAtEnds) kinds = excludes && rng.Chance(80) ? rng.Below(64) : 0;
        site.atEdge = mask() | mask();
        site.overWalls = mask() | mask();
        site.overHalfWalls = mask();
        for (FakeObject &object : W().object) object.wide = Bit(site.overWalls, uint32_t(object.id));
        site.steepness = rng.Chance(50) ? 0 : 1 + rng.Below(30);
        site.unlocked = rng.Chance(60);
        if (rng.Chance(50)) {
            for (FakeObject &object : W().object) object.hangsOn = 0;
        }
        if (rng.Chance(50)) gWalls.vertexObjects = 0;
        F().submersible = rng.Chance(50) ? ~0u : mask();
        // Where fences and walls reach the lot's edge.
        if (rng.Chance(30)) F().inside = mask() | mask();
    }
};

// Stand in inside a run, over the ones that tests/user_tool_object_fx.h sets for a whole test.
struct Heights {
    shape::StandIn groundHeight{0x7dddc0, &worldmath::WithGroundHeight, &PlaceStands::GroundHeight};
    shape::StandIn groundHeightAt{0x7e4680, &worldheights::GroundHeightAt, &PlaceStands::GroundHeightAt};
};

template <class Ours, class Body>
void ComparePlace(difftest::Context &ctx, uint32_t rva, Ours ours, size_t outcomes, Body body)
{
    PlaceServices services;
    Compare(ctx, rva, ours, outcomes, fuzz::SeedCount(4000), [&](Rng &rng, auto call) {
        rng.state += fuzz::SeedOffset() * 2246822519u;
        services.Reset(rng);
        const Kinds kinds;
        const Heights heights;
        body(rng, call);
    });
}
// A rule about a wall and a part. Each of the faults has to be reported now and then, and nothing at all.
void ComparePartRule(difftest::Context &ctx, uint32_t rva,
                     bool(__cdecl *ours)(const WallSegment *, const uint32_t *, SnapState *), size_t outcomes,
                     std::initializer_list<wallplacement::Fault> faults)
{
    std::map<int32_t, uint64_t> reported;
    uint64_t clean = 0;
    ComparePlace(ctx, rva, ours, outcomes, [&](Rng &rng, auto call) {
        WallSegment wall = AnyWall(rng);
        const uint32_t id = AnyWallId(rng);
        SnapState *report = StateOrNull(rng);
        // Only the ground's rule needs it, but there both sides have to have one.
        if (worldcatalog::FenceDividesRoomKind1(&id) && PlaceStands::OnDeck(&wall.from.x)) report = State();
        Log("answer %d", call(&wall, &id, report));
        Log("wall %s", Words(&wall, 6).c_str());
        if (gSide) return;
        for (const ObjectPlacement::SnapErrorReport &fault : State()->Reports()) ++reported[fault.Code()];
        clean += report && State()->Reports().empty();
    });
    for (const wallplacement::Fault fault : faults) {
        fuzz::RequireOccurred(ctx, ("fault " + std::to_string(fault)).c_str(), reported[fault], 10);
    }
    fuzz::RequireOccurred(ctx, "no fault", clean, 100);
}
PartitionKind AnyKind(Rng &rng) { return PartitionKind(rng.Below(6)); }

} // namespace

// ==== the ground ====

DIFF_TEST(WallCanPlace_SuitsGround, 0x79438f)
{
    using namespace wallplacement;
    ComparePartRule(ctx, 0x79438f, &SuitsGround, 200, {kFenceOnFoundation, kTooSteep, kObjectInTheWay, kBelowGround});
}

// ==== the site ====

DIFF_TEST(WallCanPlace_FitsSite, 0x79484c)
{
    using namespace wallplacement;
    ComparePartRule(ctx, 0x79484c, &FitsSite, 500,
                    {kOutsideLot, kAlreadyBuilt, kDiagonal, kTooNearLotEdge, kGroundNotLevel, kNoSupport, kInsideFoundation,
                     kInWater, kOnRoad, kUnreported, kFenceArchAtEnd, kWallAtArchEnd});
}
DIFF_TEST(WallCanPlace_ConflictsWithWalls, 0x792539)
{
    using namespace wallplacement;
    ComparePartRule(ctx, 0x792539, &ConflictsWithWalls, 300,
                    {kAlreadyBuilt, kDiagonal, kUnreported, kFenceArchAtEnd, kWallAtArchEnd});
}
DIFF_TEST(WallCanPlace_CrossesDiagonal, 0x794ecd)
{
    ComparePlace(ctx, 0x794ecd, &wallplacement::CrossesDiagonal, 20, [](Rng &rng, auto call) {
        const WallSegment wall = AnyWall(rng);
        SnapState *const report = StateOrNull(rng);
        Log("answer %d", call(&wall, report, rng.Chance(50)));
    });
}
DIFF_TEST(WallCanPlace_HasKindOnSegment, 0x7926af)
{
    ComparePlace(ctx, 0x7926af, &wallplacement::HasKindOnSegment, 20, [](Rng &rng, auto call) {
        for (int n = 0; n < 6; ++n) {
            const WallSegment wall = AnyWall(rng);
            Log("answer %d", call(AnyKind(rng), &wall));
        }
    });
}
DIFF_TEST(WallCanPlace_HasKindAtVertex, 0x791393)
{
    ComparePlace(ctx, 0x791393, &wallplacement::HasKindAtVertex, 100, [](Rng &rng, auto call) {
        const LayerVertex vertex = AnyVertex(rng);
        WallSegment found{};
        Log("answer %d", call(AnyKind(rng), &vertex, rng.Chance(80) ? &found : nullptr));
        Log("found %s", Words(&found, 6).c_str());
    });
}

// ==== the objects round it ====

DIFF_TEST(WallCanPlace_IsClearOfObjects, 0x794cf4)
{
    using namespace wallplacement;
    ComparePartRule(ctx, 0x794cf4, &IsClearOfObjects, 300, {kPersonInTheWay, kObjectInTheWay});
}
DIFF_TEST(WallCanPlace_IsWallSideClear, 0x7920cf)
{
    using namespace wallplacement;
    ComparePartRule(ctx, 0x7920cf, &IsWallSideClear, 300, {kPersonInTheWay, kObjectInTheWay});
}
DIFF_TEST(WallCanPlace_IsClearOfAwnings, 0x79207a)
{
    ComparePlace(ctx, 0x79207a, &wallplacement::IsClearOfAwnings, 20, [](Rng &rng, auto call) {
        for (int n = 0; n < 6; ++n) {
            const WallSegment wall = AnyWall(rng);
            Log("answer %d", call(&wall));
        }
    });
}
DIFF_TEST(WallCanPlace_CutsThroughObject, 0x791537)
{
    ComparePlace(ctx, 0x791537, &wallplacement::CutsThroughObject, 20, [](Rng &rng, auto call) {
        for (FakeObject &object : W().object) {
            const WallSegment wall = AnyWall(rng);
            Log("answer %d", call(&wall, static_cast<ifaces::cTSObject *>(&object)));
        }
    });
}
DIFF_TEST(WallCanPlace_FindTileLine, 0x792c22)
{
    ComparePlace(ctx, 0x792c22, &wallplacement::FindTileLine, 4, [](Rng &rng, auto call) {
        const WallSegment wall = AnyWall(rng);
        TileLine line{};
        call(&wall, &line);
        Log("line %u", static_cast<uint32_t>(line));
    });
}
DIFF_TEST(WallCanPlace_CoversTileLine, 0x791057)
{
    ComparePlace(ctx, 0x791057, &wallplacement::CoversTileLine, 200, [](Rng &rng, auto call) {
        // Edges on the tiles' lines and middles, and a little off them.
        const auto edge = [&rng](float from, uint32_t steps) {
            static constexpr float kOff[] = {0.0f, 0.0f, 0.001f, -0.001f, 0.0005f, 0.002f, -0.002f, 0.1f};
            return from + float(rng.Below(steps)) * 0.25f + rng.Pick(kOff);
        };
        FootprintRect rect;
        rect.x1 = edge(3.0f, 5);
        rect.y1 = edge(3.0f, 5);
        rect.x2 = rect.x1 + edge(0.0f, 10);
        rect.y2 = rect.y1 + edge(0.0f, 10);
        for (uint8_t lines = 0; lines < 16; ++lines) Log("%u: %d", lines, call(&rect, &lines, int32_t(rng.Below(3))));
    });
}

// ==== the queries ====

DIFF_TEST(WorldCatalog_RequiresSupportUnderneath, 0x7ef880)
{
    ComparePlace(ctx, 0x7ef880, &worldcatalog::RequiresSupportUnderneath, 2, [](Rng &rng, auto call) {
        const uint32_t id = AnyWallId(rng);
        Log("answer %d", call(&id));
    });
}
DIFF_TEST(WorldCatalog_MayPlaceDiagonally, 0x7ef960)
{
    ComparePlace(ctx, 0x7ef960, &worldcatalog::MayPlaceDiagonally, 2, [](Rng &rng, auto call) {
        const uint32_t id = AnyWallId(rng);
        Log("answer %d", call(&id));
    });
}
DIFF_TEST(WorldCatalog_KindsExcludedOnEdge, 0x7ef9f0)
{
    ComparePlace(ctx, 0x7ef9f0, &worldcatalog::KindsExcludedOnEdge, 60, [](Rng &rng, auto call) {
        const uint32_t id = AnyWallId(rng);
        Log("answer %u", call(&id));
    });
}
DIFF_TEST(WorldCatalog_KindsExcludedAtEnds, 0x7ef3d0)
{
    ComparePlace(ctx, 0x7ef3d0, &worldcatalog::KindsExcludedAtEnds, 60, [](Rng &rng, auto call) {
        const uint32_t id = AnyWallId(rng);
        Log("answer %u", call(&id));
    });
}
DIFF_TEST(WorldHeights_IsSegmentInLotRoadZone, 0x7e1560)
{
    ComparePlace(ctx, 0x7e1560, &worldheights::IsSegmentInLotRoadZone, 2, [](Rng &rng, auto call) {
        F().roads = rng.Next() ^ (rng.Next() << 12);
        const WallSegment wall = AnyWall(rng);
        Log("answer %d", call(&wall.from.x, 7u));
    });
}
