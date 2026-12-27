#pragma once
// What the rules for laying floors and the object tool's changes round an object ask for besides the floors of
// tests/user_tool_floor_fx.h: pools, uneven tiles, rooms, decks, walls across tiles, posts.
//
// A test holds GroundServices for its whole length and calls Reset at the start of each run.
#include "user_tool_floor_fx.h"

#include "world/WorldLotQueries.h"

namespace groundfx {

using namespace floorfx;

struct Ground {
    Plain curvedPools;
    bool uneven; // the world lets uneven tiles have floors
    // Bit (hash of the place):
    uint32_t pools, interior, listed, buried, decks1, decks2, decks4, grounds, diagonals, posts, noBestPosts;
};
inline Ground gGround;
inline Ground &G() { return gGround; }

inline uint32_t QuadrantHash(const worldmath::TileQuadrant *tile)
{
    return uint32_t(tile->x * 3 + tile->y * 5 + tile->level * 7 + tile->quadrant);
}

struct GroundTables {
    Table database = FloorT().database, walling = FloorT().walling, curvedPools;

    GroundTables()
    {
        database
            .On(20, [](Plain *, void *, uint32_t visible, const Tile *tile) -> void {
                Log("floor at %d %d %d/%d is visible: %u", tile->x, tile->y, tile->level, tile->segments, visible & 0xff);
            })
            .On(38, [](Plain *, void *) -> void * { return &G().curvedPools; })
            .On(50, [](Plain *, void *, const Tile *tile, int32_t mask, bool visible) -> bool {
                return Bit(F().floors, TileHash(tile) + uint32_t(int8_t(mask)) + (visible ? 0 : 9));
            })
            .On(52, [](Plain *, void *, const Tile *tile, int32_t mask, bool visible) -> bool {
                return Bit(G().grounds, TileHash(tile) + uint32_t(int8_t(mask)) + (visible ? 0 : 9));
            })
            .On(73, [](Plain *, void *, const Tile *tile) -> bool { return Bit(G().interior, TileHash(tile)); })
            .On(97, [](Plain *, void *) -> uint8_t { return G().uneven; });
        curvedPools.On(14, [](Plain *, void *, float x, float y, int32_t *id) -> bool {
            if (id) Die("pool at", "id");
            const float at[3] = {x, y, 0.0f};
            return Bit(G().pools, PointHash(at));
        });
        walling
            .On(47, [](Plain *, void *, const int32_t *cell) -> bool {
                return Bit(G().diagonals, uint32_t(cell[0] * 3 + cell[1] * 5 + cell[2] * 7));
            })
            .On(59, [](Plain *, void *, const LayerVertex *v) -> bool { return Bit(G().posts, PointHash(&v->x)); })
            .On(63, [](Plain *, void *, const LayerVertex *v) -> uint32_t {
                return Bit(G().noBestPosts, PointHash(&v->x)) ? 0u : PointHash(&v->x) + 1;
            });
    }
};

struct GroundStands {
    static bool __cdecl RoomListed(const worldmath::TileQuadrant *tile, const std::vector<int32_t> *rooms)
    {
        if (rooms != &Tool()->mDisabledObjectIds) Die("rooms", Name(rooms).c_str());
        return Bit(G().listed, QuadrantHash(tile));
    }
    static bool __cdecl Buried(const Tile *tile) { return Bit(G().buried, TileHash(tile)); }
    static bool __cdecl Deck1(const Tile *tile) { return Bit(G().decks1, TileHash(tile)); }
    static bool __cdecl Deck2(const Tile *tile) { return Bit(G().decks2, TileHash(tile)); }
    static bool __cdecl Deck4(const worldmath::TileQuadrant *tile) { return Bit(G().decks4, QuadrantHash(tile)); }
};

struct GroundServices {
    FloorServices floors;
    shape::StandIn roomListed{0x7dd770, &worldlot::TileRoomIsListed, &GroundStands::RoomListed};
    shape::StandIn buried{0x7e2400, &worldheights::AnyCornerAboveGround, &GroundStands::Buried};
    shape::StandIn deck1{0x7dfa70, &worldheights::TileHasDeckKind1, &GroundStands::Deck1};
    shape::StandIn deck2{0x7dfc00, &worldheights::TileHasDeckKind2, &GroundStands::Deck2};
    shape::StandIn deck4{0x7e0920, &worldheights::IsDeckFoundationKind4Tile, &GroundStands::Deck4};

    void Reset(Rng &rng)
    {
        floors.Reset(rng);
        static GroundTables tables;
        W().worldDb.vt = tables.database.Slots();
        F().walling.vt = tables.walling.Slots();
        Place(gGround.curvedPools, tables.curvedPools, "curvedpools");

        const auto mask = [&rng] { return rng.Next() ^ (rng.Next() << 12); };
        // Most rules have to pass for the later ones to be seen.
        const auto few = [&] { return rng.Chance(60) ? 0u : mask() & mask() & mask(); };
        Ground &g = gGround;
        g.uneven = rng.Chance(50);
        g.pools = mask();
        g.interior = ~few();
        g.listed = ~few();
        g.buried = few();
        g.decks1 = mask() & mask();
        g.decks2 = mask() & mask();
        g.decks4 = mask() & mask();
        g.grounds = mask();
        g.diagonals = mask();
        g.posts = mask() & mask();
        g.noBestPosts = mask() & mask();
        F().structures = ~few();
        // Flat ground, more often than not.
        if (rng.Chance(60)) {
            for (auto &column : F().elevation) {
                for (auto &corner : column) {
                    for (int level = 0; level < kLevels; ++level) corner[level] = float(level + kLowest) * 3.0f;
                }
            }
        }
        for (FakeObject &object : W().object) {
            if (rng.Chance(60)) object.attribute[0x2a] |= 0x203;
        }
        Tool()->mAptSubLotToolsDisabled = rng.Chance(40);
    }
};

// A quarter, or all of a tile.
inline Tile AnyQuarters(Rng &rng)
{
    static constexpr int8_t kQuarters[] = {1, 2, 4, 8, 0xf};
    Tile tile = AnyCorner(rng);
    tile.segments = rng.Pick(kQuarters);
    return tile;
}

// ---- the tool's records ----

// Has the tool hold the record.
template <class Ref> void Give(Ref &ref, int index)
{
    ref.~Ref();
    HoldRecord(ref, index);
}
// All of its records, and an object that is active.
inline FakeObject *GiveRecords(Rng &rng)
{
    cTSUserToolObject *const tool = Tool();
    Give(tool->mUndoable, 0);
    Give(tool->mLinkedUndoable, 1);
    Give(tool->mFloorUndoable, 2);
    Give(tool->mHeightUndoable, 3);
    Give(tool->mWallUndoable, 4);
    Give(tool->mStairsUndoable, 6);
    for (int record = 0; record < 2; ++record) SetRecordObject(record, &W().object[rng.Below(kObjects)]);
    return static_cast<FakeObject *>(tool->ActiveObject());
}

// The records' children, which it takes from them again.
inline void LogChildren()
{
    for (int i = 0; i < kRecords; ++i) {
        cTSUserToolUndoableObject *const record = W().record[i].Object();
        for (auto *const list : {&record->mPreChildren, &record->mPostChildren}) {
            for (const auto &child : *list) {
                Log("record%d has %s %s", i, list == &record->mPreChildren ? "first" : "last", Name(child.Get()).c_str());
            }
            list->clear();
            list->shrink_to_fit();
        }
    }
}

// One function, its world reset before each run: `body(rng, call)`.
template <class Ours, class Body>
void CompareGround(difftest::Context &ctx, uint32_t rva, Ours ours, size_t outcomes, Body body)
{
    GroundServices services;
    Compare(ctx, rva, ours, outcomes, 4000, [&](Rng &rng, auto call) {
        services.Reset(rng);
        body(rng, call);
    });
}

} // namespace groundfx
