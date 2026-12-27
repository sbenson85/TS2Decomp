#pragma once
// golden_build's lot: our world database with its layers and the services the build tools' rules and undo records ask
// for, and short names for what the tests do to it. The services find each other through pointers the engine keeps,
// so the program has one lot, which every test clears before it builds.
#include "tests/build_lot/products.h"
#include "tests/build_lot/record_store.h"
#include "tests/build_lot/toolbar.h"
#include "tests/core/harness.h"

#include "ts/cTSBaseLotInfo.h"
#include "ts/cTSLotInfo.h"
#include "world/SnapState.h"
#include "world/WorldTileMath.h"
#include "world/cWorldCurvedPool.h"
#include "world/cWorldDB.h"
#include "world/cWorldPool.h"
#include "world/cWorldRoof.h"

#include <cstdint>
#include <initializer_list>
#include <string>

namespace golden {

// The areas, one per file of this folder.
Area ShapeTests();
Area WallRuleTests();
Area FloorRuleTests();
Area RoomTests();
Area StairsTests();
Area DeckAndPoolTests();
Area RoofTests();
Area UndoTests();
Area SavingTests();

} // namespace golden

namespace golden::build {

using nTSWorld::LayerVertex;
using nTSWorld::WorldName;
using nTSWorld::WorldTile;
using ObjectPlacement::SnapState;
using worldmath::TileQuadrant;
using worldstructure::WallSegment;

inline constexpr int8_t kWest = 1, kNorth = 2, kEast = 4, kSouth = 8, kWhole = 0xf; // a tile's quarters; north is +y

class GameState final : public lotstandins::GameStateController {
public:
    // Without a family on the lot nothing built costs anything.
    bool hasFamily = true;
    // Only asked for: no code reached here looks into the family.
    ifaces::cITSFamily *GetActiveFamily() override
    {
        return hasFamily ? reinterpret_cast<ifaces::cITSFamily *>(&hasFamily) : nullptr;
    }
};

class Lot {
public:
    static constexpr int32_t kSize = 24; // tiles each way

    Lot(const lotworld::ClassMaker &makeClass, lotstandins::ObjectTable &objects);
    lotworld::Framework &GetFramework() { return mFramework; }
    // The caller holds a FrameworkGlobals from before Start until after Shutdown.
    bool Start();
    bool Shutdown();

    // An empty, flat lot of kSize by kSize tiles: the ground (0) and the storeys above it up to `maxLevel`, and
    // `minLevel` -1 for a cellar. Settings, records and money are put back too.
    void Clear(int32_t minLevel = 0, int32_t maxLevel = 2);

    nTSWorld::cWorldDB &World() { return *mWorld; }
    nTSWorld::cIPartitionManager &Partitions() { return *mWorld->GetPartitions(); }
    nTSWorld::cIWorldTerrain &Terrain() { return *mWorld->GetTerrain(); }
    nTSWorld::cIWorldRoof &Roofs() { return *static_cast<nTSWorld::cIWorldRoof *>(mWorld->GetRoofs()); }
    nTSWorld::cIWorldPool &Pools() { return *static_cast<nTSWorld::cIWorldPool *>(mWorld->GetPools()); }
    nTSWorld::cIWorldCurvedPool &CurvedPools()
    {
        return *static_cast<nTSWorld::cIWorldCurvedPool *>(mWorld->GetCurvedPools());
    }
    cITSUserToolUndoManager &Undo() { return *mToolbar.GetUndoManager(); }

    Toolbar &Settings() { return mToolbar; }
    RecordStore &Records() { return mRecords; }
    GameState &State() { return mGameState; }
    cITSLotInfo &Info() { return *mInfo; }
    // The lot has a street on it: its first twenty tiles, by y.
    void PutRoadOnLot();

    // ---- building without asking the rules ----

    // One-tile walls from (x0, y0) to (x1, y1), along an axis or a diagonal. Whether every one was added.
    bool BuildWall(int x0, int y0, int x1, int y1, int level = 0, uint32_t part = kWall);
    bool RemoveWall(int x0, int y0, int x1, int y1, int level = 0);
    // The four walls round the tiles from (x0, y0) up to but without (x1, y1).
    bool BuildRoom(int x0, int y0, int x1, int y1, int level = 0);
    // Those tiles' floors; and the corners from (x0, y0) to (x1, y1), both included, at the height.
    void LayFloor(int x0, int y0, int x1, int y1, int level, const char *pattern = "tiles");
    void SetHeight(int x0, int y0, int x1, int y1, float height, int level = 0);
    void SetDeck(int x0, int y0, int x1, int y1, int level, uint32_t deck);

    // ---- asking ----

    float Height(int x, int y, int level = 0);
    // The floor pattern of the quarter, "" for none.
    std::string FloorAt(int x, int y, int level, int8_t quarter = kWest);
    uint32_t DeckAt(int x, int y, int level, int8_t quarter = kWest);
    // Room 0 is the outside of the ground and up. Kinds: 0 what light does not pass, 1 what bears the storey above, 2
    // what nothing is placed across.
    int16_t RoomAt(int x, int y, int level = 0, int8_t quarter = kWest, int kind = 0);
    size_t RoomCount(int level, int kind = 0);
    size_t RoomSize(int16_t room, int kind = 0); // tiles, also those that are in it in part

private:
    template <class Service> bool AddService(Service *object);

    lotstandins::Products mProducts;
    lotworld::Framework mFramework;
    Toolbar mToolbar;
    RecordStore mRecords;
    Catalogue mCatalogue;
    lotstandins::ConfigurationChangeManager mConfiguration;
    GameState mGameState;
    lotstandins::NeighborhoodInfo mNeighbourhoodInfo;
    lotstandins::Neighborhood mNeighbourhood;
    lotstandins::ObjectTable &mObjects;
    lotstandins::Simulator mSimulator;
    cITSLotInfo *mInfo = nullptr;
    nTSWorld::cWorldDB *mWorld = nullptr;
};

// The program's lot, cleared (Lot::Clear).
Lot &ClearedLot(int32_t minLevel = 0, int32_t maxLevel = 2);
void SetProgramsLot(Lot *lot);

// ---- short names ----

inline WallSegment Segment(float x0, float y0, float x1, float y1, int32_t level = 0)
{
    return {{x0, y0, level}, {x1, y1, level}};
}
inline WorldTile TileAt(int32_t x, int32_t y, int32_t level = 0, int8_t quarters = kWhole)
{
    return {x, y, level, quarters, {}};
}

// The reported faults' codes in hexadecimal, the worst (highest) first: "45 1c", or "none".
std::string CodesOf(const SnapState &report);

// A rule's answer: "yes", or "no" with its faults. The rule is asked twice, without a report, when it stops at the
// first fault, and with one; "?" says that the two answers differ.
template <class Rule> std::string Ask(Rule rule)
{
    SnapState report;
    const bool quick = rule(static_cast<SnapState *>(nullptr));
    const bool full = rule(&report);
    if (quick != full) return "?";
    return full ? "yes" : "no " + CodesOf(report);
}

// `actual` is within `tolerance` of `expected`; for results of roots and chains of roundings.
void Near(Test &test, const std::string &what, double actual, double expected, double tolerance = 1e-5);

// A record of the undo tools, made by the undo manager as the tools make theirs, and released at the end of the scope.
template <class Record> class RecordRef {
public:
    explicit RecordRef(Lot &lot)
    {
        cITSUserToolUndoable *record = nullptr;
        lot.Undo().CreateUndoable(Record::kClassId, &record);
        mRecord = static_cast<Record *>(record);
    }
    ~RecordRef() { mRecord->Release(); }
    RecordRef(const RecordRef &) = delete;
    RecordRef &operator=(const RecordRef &) = delete;
    Record *operator->() const { return mRecord; }
    Record *Get() const { return mRecord; }

private:
    Record *mRecord;
};

} // namespace golden::build
