#include "tests/build_lot/lot.h"

#include "game/owned.h"

#include <cmath>
#include <cstdio>

// GetWallPartitions' cache (rz/StaticGetters.h), which would go on naming the partitions of the lot before.
TS2_OWNED_STATIC(void *, 10cc2b0);

namespace golden::build {
namespace {

constexpr uint32_t kHasRoad = 0x80; // of the base lot's flags

Lot *gLot = nullptr;

// Calls action(segment) for each one-tile segment of the line, until one answers false.
template <class Action> bool ForEachSegment(int x0, int y0, int x1, int y1, int level, Action action)
{
    const auto step = [](int from, int to) { return (to > from) - (to < from); };
    const int stepX = step(x0, x1), stepY = step(y0, y1);
    for (int x = x0, y = y0; x != x1 || y != y1; x += stepX, y += stepY) {
        const WallSegment segment = Segment(float(x), float(y), float(x + stepX), float(y + stepY), level);
        if (!action(segment)) return false;
    }
    return true;
}

} // namespace

Lot::Lot(const lotworld::ClassMaker &makeClass, lotstandins::ObjectTable &objects)
    : mProducts(""), mFramework(makeClass), mNeighbourhood(&mNeighbourhoodInfo), mObjects(objects)
{
    mFramework.Options().SetProducts(&mProducts);
    mToolbar.AddRef();
    mRecords.AddRef();
}

template <class Service> bool Lot::AddService(Service *object)
{
    void *face = nullptr;
    if (!object->QueryInterface(cIGZSystemService::kIID, &face) || !face) return false;
    auto *const service = static_cast<cIGZSystemService *>(face);
    if (!mFramework.AddSystemService(service) || !service->Init()) return false;
    service->SetServiceRunning(true);
    return true;
}

// What is made with `new` lives until the process ends, as in the game.
bool Lot::Start()
{
    auto *const settings = new cGZPropertyManagerString;
    if (!AddService(nGZEvent::cEventSystemService::Create()) || !AddService(cGZMessageServer2::Create()) ||
        !AddService(settings))
        return false;
    for (const char *const name : {"enableLotImpostersInLot", "enableNeighborhoodOccupantsInLot"}) {
        const GZServiceString key(name);
        gz::AnyBoolean off(0);
        static_cast<cIGZPropertySetString *>(settings)->SetProperty(&key, &off);
    }
    auto *const globals = new lotstandins::LotGlobals(&mCatalogue, &mConfiguration, &mGameState, &mNeighbourhood,
                                                      &mObjects, &mSimulator);
    globals->SetSimulator(nullptr); // the records then move no money, only add up what they cost
    mInfo = cTSLotInfo::Create();
    mInfo->AddRef();
    mInfo->SetLotNumber(0); // so that loading paints no terrain of a lot in a neighbourhood
    mGameState.SetLotInfo(mInfo);
    mWorld = lotworld::NewWorld();
    return AddService(static_cast<cITSGlobals *>(globals)) && AddService(&mToolbar) && AddService(&mRecords) &&
           AddService(mWorld);
}

bool Lot::Shutdown()
{
    mToolbar.GetUndoManager()->ClearAll();
    bool stopped = true;
    const std::vector<cIGZSystemService *> services = mFramework.Services();
    for (auto it = services.rbegin(); it != services.rend(); ++it) stopped = (*it)->Shutdown() && stopped;
    return stopped;
}

void Lot::Clear(int32_t minLevel, int32_t maxLevel)
{
    Undo().ClearAll();
    mToolbar.constrainsFloors = true;
    mToolbar.tilesUnlocked = false;
    mGameState.hasFamily = true;
    static_cast<cITSBaseLotInfo *>(mInfo->GetBaseLotInfo())->ClearFlags(kHasRoad);
    mRecords.records.clear();
    mRecords.unfinished = 0;

    mWorld->SetLevels(0, 0);
    mWorld->Reset(); // which keeps the bounds and the number of levels, but makes its parts anew
    ts2_rva_10cc2b0 = nullptr;
    mWorld->SetBounds(0, 0, kSize - 1, kSize - 1);
    Terrain().SetSize(kSize, kSize);
    Terrain().Load(nullptr, nullptr); // nothing is recorded: the water table is a level below flat, unpainted ground
    for (int32_t level = 1; level <= maxLevel; ++level) mWorld->SetLevels(0, level);
    if (minLevel < 0) mWorld->SetLevels(minLevel, maxLevel);
}

void Lot::PutRoadOnLot()
{
    auto *const base = static_cast<cITSBaseLotInfo *>(mInfo->GetBaseLotInfo());
    base->SetRotation(1);
    base->MarkChanged(kHasRoad);
}

bool Lot::BuildWall(int x0, int y0, int x1, int y1, int level, uint32_t part)
{
    const WorldName blank{"blank"};
    return ForEachSegment(x0, y0, x1, y1, level, [&](const WallSegment &segment) {
        if (part == kStageWall) return Partitions().AddFence(part, &blank, &blank, &segment);
        if (part == kGate) return Partitions().AddUnnamedWall(part, &segment);
        return Partitions().AddWall(part, &blank, &blank, &segment);
    });
}

bool Lot::RemoveWall(int x0, int y0, int x1, int y1, int level)
{
    return ForEachSegment(x0, y0, x1, y1, level,
                          [&](const WallSegment &segment) { return Partitions().RemoveWall(&segment); });
}

bool Lot::BuildRoom(int x0, int y0, int x1, int y1, int level)
{
    return BuildWall(x0, y0, x1, y0, level) && BuildWall(x1, y0, x1, y1, level) &&
           BuildWall(x0, y1, x1, y1, level) && BuildWall(x0, y0, x0, y1, level);
}

void Lot::LayFloor(int x0, int y0, int x1, int y1, int level, const char *pattern)
{
    const WorldName name{pattern};
    for (int y = y0; y < y1; ++y)
        for (int x = x0; x < x1; ++x) {
            const WorldTile tile = TileAt(x, y, level);
            mWorld->SetFloorPattern(&name, &tile);
        }
}

void Lot::SetHeight(int x0, int y0, int x1, int y1, float height, int level)
{
    for (int y = y0; y <= y1; ++y)
        for (int x = x0; x <= x1; ++x) {
            const WorldTile corner = TileAt(x, y, level);
            mWorld->SetFloorElevation(height, &corner);
        }
}

void Lot::SetDeck(int x0, int y0, int x1, int y1, int level, uint32_t deck)
{
    for (int y = y0; y < y1; ++y)
        for (int x = x0; x < x1; ++x) {
            const WorldTile tile = TileAt(x, y, level);
            mWorld->SetDeckFoundation(&deck, &tile);
        }
}

float Lot::Height(int x, int y, int level)
{
    const WorldTile corner = TileAt(x, y, level);
    return mWorld->GetElevation(&corner);
}

std::string Lot::FloorAt(int x, int y, int level, int8_t quarter)
{
    const WorldTile tile = TileAt(x, y, level, quarter);
    const char *const name = mWorld->GetFloorPatternName(&tile).text;
    return name ? name : "";
}

uint32_t Lot::DeckAt(int x, int y, int level, int8_t quarter)
{
    const WorldTile tile = TileAt(x, y, level, quarter);
    return mWorld->GetDeckFoundation(&tile);
}

int16_t Lot::RoomAt(int x, int y, int level, int8_t quarter, int kind)
{
    const TileQuadrant tile{x, y, level, static_cast<uint8_t>(quarter)};
    return Partitions().GetRoomAtTile(&tile, kind, false);
}

size_t Lot::RoomCount(int level, int kind)
{
    nTSWorld::RoomIdSet rooms;
    Partitions().GetRoomsOnLevel(level, kind, &rooms);
    return rooms.size();
}

size_t Lot::RoomSize(int16_t room, int kind)
{
    nTSWorld::QuadrantList tiles;
    Partitions().GetTiles(room, &tiles, kind);
    return tiles.size();
}

void SetProgramsLot(Lot *lot) { gLot = lot; }

Lot &ClearedLot(int32_t minLevel, int32_t maxLevel)
{
    gLot->Clear(minLevel, maxLevel);
    return *gLot;
}

std::string CodesOf(const SnapState &report)
{
    std::string codes;
    for (const auto &entry : report.ReportsByCode()) {
        char code[16];
        std::snprintf(code, sizeof(code), "%x", static_cast<unsigned>(entry.first));
        codes += (codes.empty() ? "" : " ") + std::string(code);
    }
    return codes.empty() ? "none" : codes;
}

void Near(Test &test, const std::string &what, double actual, double expected, double tolerance)
{
    if (std::fabs(actual - expected) <= tolerance) test.True(what, true);
    else test.Equal(what, std::to_string(actual) + " (not close)", std::to_string(expected));
}

} // namespace golden::build
