#pragma once
// Area 2: a lot built through the world database, then asked what it is.
//
//   16 by 16 tiles, levels 0 to 2. The ground is flat but for one raised corner at (13, 5).
//
//   Level 0: the house, tiles 4 to 9 both ways, with a wall along x = 7 between its two rooms;
//            a shed whose third wall is a diagonal: (12, 12), (14, 12), (12, 14).
//   Level 1: one room over the whole house.
//   Level 2: a gable roof over the house.
#include "golden_check.h"
#include "mesh_container.h"
#include "synthetic_lot.h"

#include "sg/cIndexedMeshBuilder.h"
#include "world/RoofGeometryHelpers.h"
#include "world/WorldHeights.h"
#include "world/WorldLotQueries.h"
#include "world/WorldStructureQueries.h"
#include "world/RoofPreview.h"
#include "world/cBaseRoofType.h"
#include "world/cWorldTerrain.h"

namespace golden {

class LotSuite {
public:
    LotSuite(Report &report, SyntheticLot &lot) : mReport(report), mLot(lot), mWorld(lot.World()) {}

    void Run()
    {
        mReport.Suite("lot");
        Bounds();
        Ground();
        Pond();
        Paint();
        Rooms();
        RoomEdits();
        Floors();
        Fences();
        mReport.Suite("roofs");
        Roofs();
        RoofMesh();
        RoundRoofMesh();
    }

private:
    static constexpr int32_t kGableRoof = 4;

    // The rooms of levels 0 and 1, as Map draws them.
    static constexpr const char *kDownstairs =
        "................/"
        "................/"
        "................/"
        "................/"
        "....AAABBB....../"
        "....AAABBB....../"
        "....AAABBB....../"
        "....AAABBB....../"
        "....AAABBB....../"
        "....AAABBB....../"
        "................/"
        "................/"
        "............CC../"
        "............C.../"
        "................/"
        "................/";
    static constexpr const char *kUpstairs =
        "................/"
        "................/"
        "................/"
        "................/"
        "....DDDDDD....../"
        "....DDDDDD....../"
        "....DDDDDD....../"
        "....DDDDDD....../"
        "....DDDDDD....../"
        "....DDDDDD....../"
        "................/"
        "................/"
        "................/"
        "................/"
        "................/"
        "................/";

    void Bounds()
    {
        mWorld.SetBounds(0, 0, 15, 15);
        mWorld.SetLevels(0, 1);
        mWorld.SetLevels(0, 2);
        mReport.Equal("the bounds and levels",
                      Report::List(std::vector<int32_t>{mWorld.GetMinX(), mWorld.GetMinY(), mWorld.GetMaxX(),
                                                        mWorld.GetMaxY(), mWorld.GetMinLevel(), mWorld.GetMaxLevel(),
                                                        mWorld.GetLevelCount()}),
                      "0 0 15 15 0 2 3");
        const WorldTile corner{15, 15, 2, kWholeTile, {}}, outside{16, 3, 0, kWholeTile, {}};
        mReport.Equal("the last tile is inside", mWorld.IsInside(&corner), true);
        mReport.Equal("the tile past it is not", mWorld.IsInside(&outside), false);
        const WorldTile within{14, 14, 2, kWholeTile, {}};
        mReport.Equal("a tile on the edge is not interior", mWorld.IsInterior(&corner), false);
        mReport.Equal("the next one in is", mWorld.IsInterior(&within), true);
    }

    float GroundAt(float x, float y, int32_t level)
    {
        const nTSWorld::WorldPoint point{x, y, level};
        return float(worldheights::GroundHeightAt(&point));
    }

    void Ground()
    {
        const WorldTile raised{13, 5, 0, kWholeTile, {}};
        mWorld.SetFloorElevation(2.0f, &raised);
        mReport.Float("the raised corner", GroundAt(13, 5, 0), 2);
        mReport.Float("half way along an edge to it", GroundAt(12.5f, 5, 0), 1);
        mReport.Float("a quarter of the way in from it", GroundAt(13.25f, 5.25f, 0), 1.125f);
        mReport.Float("the flat ground", GroundAt(2.3f, 9.7f, 0), 0);
        mReport.Float("the storeys above it", GroundAt(2.5f, 9.5f, 2), 6);
        const WorldTile slope{12, 4, 0, kWholeTile, {}}, flat{2, 2, 0, kWholeTile, {}};
        mReport.Equal("a tile at the raised corner is not flat", worldstructure::IsTileFlat(&slope), false);
        mReport.Equal("a tile away from it is", worldstructure::IsTileFlat(&flat), true);
        const float low[3] = {2.5f, 2.5f, 2.9f}, high[3] = {2.5f, 2.5f, 3.1f};
        mReport.Equal("a height under the first storey is level 0's", worldheights::LevelOfGround(low), 0);
        mReport.Equal("a height over it is level 1's", worldheights::LevelOfGround(high), 1);

        Digest heights;
        for (int32_t level = 0; level <= 2; ++level)
            for (int y = 0; y <= 32; ++y)
                for (int x = 0; x <= 32; ++x) heights.Add(GroundAt(float(x) / 2, float(y) / 2, level));
        mReport.Equal("the ground every half tile", heights, "3267:608f33b187729955");
    }

    // ---- the terrain ----

    // Water stands a quarter under the lowest shore of the hole it fills. Under dry ground the water table is a unit
    // down, or next to water a tenth under its surface.
    void Pond()
    {
        mTerrain.SetSize(16, 16);
        mTerrain.ResetHeights();
        mTerrain.MakeWaterFlags();
        mReport.Float("the water table under dry ground", mTerrain.GetHeight(5, 5), -1);
        mReport.Float("under the raised corner", mTerrain.GetHeight(13, 5), 1);
        mReport.Equal("no water on dry ground", mTerrain.IsWater(2, 2), false);

        nTSWorld::TerrainList<nTSWorld::TerrainPoint> hole;
        for (const nTSWorld::TerrainPoint corner : {nTSWorld::TerrainPoint{2, 2}, {3, 2}, {2, 3}, {3, 3}}) {
            Dig(corner, -2);
            hole.push_back(corner);
        }
        nTSWorld::TerrainList<nTSWorld::TerrainHeightChange> changes;
        mTerrain.UpdateWater(hole, false, changes);
        mReport.Equal("the corners the water rose at: the pond's and its shore's", uint32_t(changes.size()), 4 + 12);
        mReport.Float("the pond's surface", mTerrain.GetHeight(3, 3), -0.25f);
        mReport.Float("in the pond's middle", mTerrain.GetHeightAt(2.5f, 2.5f), -0.25f);
        mReport.Float("half way from the shore", mTerrain.GetHeightAt(1.5f, 2), -0.3f);
        mReport.Equal("the pond is water", mTerrain.IsWater(3, 3) && mTerrain.IsAboveGround(3, 3), true);
        mReport.Equal("its shore is not", mTerrain.IsWater(4, 3) || mTerrain.IsAboveGround(4, 3), false);

        // Filled in again: the rest of the suites want a dry garden.
        for (const nTSWorld::TerrainPoint corner : hole) Dig(corner, 0);
        mTerrain.ResetHeights();
        mTerrain.MakeWaterFlags();
        mReport.Equal("a filled pond is dry", mTerrain.IsWater(3, 3), false);
    }
    void Dig(const nTSWorld::TerrainPoint &corner, float elevation)
    {
        const WorldTile tile{corner.x, corner.y, 0, kWholeTile, {}};
        mWorld.SetFloorElevation(elevation, &tile);
    }

    // Four paint vertices to a tile, up to three paints on each.
    void Paint()
    {
        mTerrain.mPaint.Resize(mTerrain.mPaintWidth, mTerrain.mPaintHeight);
        const auto layerOf = [&](const char *name) { return mTerrain.GetPaintLayer(cRZString(name)); };
        const uint8_t cliff = layerOf("cliff"), grass = layerOf("grass"), sand = layerOf("sand"),
                      stone = layerOf("stone"), moss = layerOf("moss");
        mReport.Equal("the paint layers", mTerrain.GetPaintLayerCount(), 5);
        mReport.Equal("a paint's layer is found again", layerOf("sand"), sand);
        const auto weights = [&] {
            std::vector<int32_t> values;
            for (const uint8_t layer : {cliff, grass, sand, stone, moss})
                values.push_back(mTerrain.GetPaintWeight(layer, 4, 4));
            values.push_back(mTerrain.GetPaintTotal(4, 4));
            return Report::List(values);
        };
        mTerrain.AddPaint(grass, 4, 4, 200, 0);
        mReport.Equal("grass", weights(), "0 200 0 0 0 200");
        mTerrain.AddPaint(sand, 4, 4, 100, 50);
        mReport.Equal("sand over it", weights(), "0 150 100 0 0 250");
        mTerrain.AddPaint(stone, 4, 4, 100, 0);
        mReport.Equal("stone too: the total stops at 255", weights(), "0 150 100 100 0 255");
        mTerrain.NormalizePaint({4, 4, 4, 4});
        mReport.Equal("shared out to 255", weights(), "0 109 72 72 0 253"); // 150 and 100 times 255 / 350
        mTerrain.SetPaint(stone, 4, 4, 40);
        mTerrain.AddPaint(moss, 4, 4, 90, 0);
        mReport.Equal("a fourth paint takes the weakest's place", weights(), "0 109 72 0 90 255");
        mTerrain.RemovePaint(grass, 4, 4, 255);
        mReport.Equal("the grass scraped off", weights(), "0 0 72 0 90 162");
        mTerrain.ClearPaint(4, 4);
        mReport.Equal("all of it", weights(), "0 0 0 0 0 0");
    }

    // The map of one level: a letter per tile for the room at the tile's first quarter, '.' for the outside.
    std::string Map(int32_t level, int32_t kind = 0)
    {
        std::string map;
        for (int32_t y = mWorld.GetMinY(); y <= mWorld.GetMaxY(); ++y) {
            for (int32_t x = mWorld.GetMinX(); x <= mWorld.GetMaxX(); ++x)
                map += Letter(mLot.RoomAt(x, y, level, 1, kind));
            map += '/';
        }
        return map;
    }
    static char Letter(int16_t room) { return room <= 0 ? '.' : char('A' + room - 1); }

    uint32_t RoomCount(int32_t kind)
    {
        nTSWorld::RoomIdSet rooms;
        mLot.Partitions().GetRooms(kind, &rooms);
        return uint32_t(rooms.size());
    }
    uint32_t QuarterCount(int16_t room)
    {
        nTSWorld::QuadrantList tiles;
        mLot.Partitions().GetTiles(room, &tiles, 0);
        uint32_t quarters = 0;
        for (const TileQuadrant &tile : tiles) quarters += uint32_t(std::popcount(tile.quadrant));
        return quarters;
    }

    void Rooms()
    {
        const uint32_t emptyRooms = RoomCount(0);
        mReport.Equal("an empty lot's rooms", emptyRooms, 0);
        mReport.Equal("the walls go up",
                      mLot.BuildRoom(4, 4, 10, 10, 0) && mLot.BuildWall(7, 4, 7, 10, 0) &&
                          mLot.BuildWall(12, 12, 14, 12, 0) && mLot.BuildWall(12, 12, 12, 14, 0) &&
                          mLot.BuildWall(14, 12, 12, 14, 0) && mLot.BuildRoom(4, 4, 10, 10, 1),
                      true);
        mLot.Partitions().BroadcastRoomChanges();
        mReport.Equal("the wall segments", mLot.Partitions().SegmentCount(), 60); // 24 + 6 + 6 + 24
        mReport.Equal("the rooms", RoomCount(0), 4);
        mReport.Equal("level 0's rooms", Map(0), kDownstairs);
        mReport.Equal("level 1's rooms", Map(1), kUpstairs);

        const int16_t left = mLot.RoomAt(5, 5, 0), right = mLot.RoomAt(8, 5, 0), shed = mLot.RoomAt(12, 12, 0);
        mReport.Equal("the left room's quarters", QuarterCount(left), 72);   // 18 tiles
        mReport.Equal("the right room's quarters", QuarterCount(right), 72); // 18 tiles
        mReport.Equal("the shed's quarters", QuarterCount(shed), 8);         // a tile and two halves
        mReport.Equal("a halved tile's quarters: in, out, out, in",
                      Report::List(std::vector<int32_t>{
                          mLot.RoomAt(13, 12, 0, 1) == shed, mLot.RoomAt(13, 12, 0, 2) == shed,
                          mLot.RoomAt(13, 12, 0, 4) == shed, mLot.RoomAt(13, 12, 0, 8) == shed}),
                      "1 0 0 1");
        mReport.Equal("a solid wall leaves the rooms no neighbours", AreNeighbours(), false);

        const float wall[6] = {7, 5, 0, 7, 6, 0}, open[6] = {5, 5, 0, 5, 6, 0};
        mReport.Equal("a wall stands between the rooms", worldlot::HasRoomDividingWall(wall), true);
        mReport.Equal("no wall stands inside one", worldlot::HasRoomDividingWall(open), false);
    }

    // Whether a sim can step from the left room into the right one: AdjacentRooms goes by the rooms of kind 2.
    bool AreNeighbours()
    {
        const nTSWorld::RoomIdSet *const beside = mLot.Partitions().AdjacentRooms(mLot.RoomAt(5, 5, 0, 1, 2));
        return beside->contains(mLot.RoomAt(8, 5, 0, 1, 2));
    }

    void RoomEdits()
    {
        // The wall between the rooms goes, comes back as an arch, then as itself.
        mReport.Equal("the wall between the rooms goes", mLot.RemoveWall(7, 4, 7, 10, 0), true);
        mLot.Partitions().BroadcastRoomChanges();
        mReport.Equal("one room is left", mLot.RoomAt(5, 5, 0) == mLot.RoomAt(8, 5, 0), true);
        mReport.Equal("of both rooms' quarters", QuarterCount(mLot.RoomAt(5, 5, 0)), 144);

        mReport.Equal("an arch goes up", mLot.BuildWall(7, 4, 7, 10, 0, kArchProduct), true);
        mLot.Partitions().BroadcastRoomChanges();
        for (const int kind : {0, 1, 2})
            mReport.Equal(("an arch divides rooms of kind " + std::to_string(kind)).c_str(),
                          mLot.RoomAt(5, 5, 0, 1, kind) != mLot.RoomAt(8, 5, 0, 1, kind), kind != 0);

        mReport.Equal("the rooms on either side of the arch are next to each other", AreNeighbours(), true);
        mReport.Equal("the wall comes back",
                      mLot.RemoveWall(7, 4, 7, 10, 0) && mLot.BuildWall(7, 4, 7, 10, 0), true);
        mLot.Partitions().BroadcastRoomChanges();
        mReport.Equal("two rooms again", Map(0), kDownstairs);
        mReport.Equal("as many segments as before", mLot.Partitions().SegmentCount(), 60);
    }

    void Floors()
    {
        mLot.LayFloor(4, 4, 7, 10, 0, "tiles");
        mLot.LayFloor(7, 4, 10, 10, 0, "carpet");
        mLot.LayFloor(4, 4, 10, 10, 1, "tiles");
        const WorldTile left{5, 5, 0, kWholeTile, {}}, right{8, 5, 0, kWholeTile, {}}, garden{1, 1, 0, kWholeTile, {}},
            air{1, 1, 1, kWholeTile, {}}, storey{5, 5, 1, kWholeTile, {}};
        mReport.Equal("the left room's floor", mWorld.GetFloorPatternName(&left).text, "tiles");
        mReport.Equal("the right room's floor", mWorld.GetFloorPatternName(&right).text, "carpet");
        mReport.Equal("the garden has no floor", mWorld.HasFloor(&garden, kWholeTile, false), false);
        mReport.Equal("but it has ground", mWorld.HasFloorOrGround(&garden, kWholeTile, false), true);
        mReport.Equal("the air over it has neither", mWorld.HasFloorOrGround(&air, kWholeTile, false), false);
        mReport.Equal("the storey has a floor", mWorld.HasFloor(&storey, kWholeTile, false), true);
        float cost = 0;
        worldlot::GetTileRouteCost(&left, &cost);
        mReport.Float("walking on tiles costs half", cost, 0.5f);
        worldlot::GetTileRouteCost(&right, &cost);
        mReport.Float("walking on carpet costs twice", cost, 2);

        uint32_t floors = 0;
        Digest names;
        for (int32_t level = 0; level <= 2; ++level)
            for (int32_t y = 0; y < 16; ++y)
                for (int32_t x = 0; x < 16; ++x) {
                    const WorldTile tile{x, y, level, kWholeTile, {}};
                    floors += mWorld.HasFloor(&tile, kWholeTile, false);
                    const char *const name = mWorld.GetFloorPatternName(&tile).text;
                    for (const char *c = name ? name : "-"; *c; ++c) names.Add(uint32_t(*c));
                }
        mReport.Equal("the tiles with a floor", floors, 72);
        mReport.Equal("the floors of the whole lot", names, "1074:1bb3f8f356c8ec05");
    }

    void Fences()
    {
        mReport.Equal("a fence goes up", mLot.BuildWall(1, 12, 5, 12, 0, kFenceProduct), true);
        mLot.Partitions().BroadcastRoomChanges();
        mReport.Equal("its segments", mLot.Partitions().FenceCount(), 4);
        const nTSWorld::LayerVertex middle{3, 12, 0}, end{1, 12, 0};
        mReport.Equal("two of them meet in its middle", mLot.Partitions().FenceEdgeCount(&middle), 2);
        mReport.Equal("one ends it", mLot.Partitions().FenceEdgeCount(&end), 1);
    }

    // ---- roofs ----

    void Roofs()
    {
        const nTSWorld::tRoofCorner from{4, 4, 2}, to{10, 10, 2};
        nTSWorld::cIWorldRoof &roofs = mLot.Roofs();
        mRoof = roofs.AddRoof(&from, &to, kGableRoof, 0.5f, 0, -1);
        mReport.Equal("a gable's id", mRoof, 1);
        mReport.Equal("the roofs", roofs.GetRoofCount(), 1);
        mReport.Equal("a type there is not", roofs.AddRoofQuietly(&from, &to, 23, 0, -1), -1);

        Digest heights;
        float ridge[3] = {roofs.RoofHeightAt(mRoof, 7, 7, 2, true), roofs.RoofHeightAt(mRoof, 5.5f, 7, 2, true),
                          roofs.RoofHeightAt(mRoof, 7, 5.5f, 2, true)};
        mReport.Floats("the gable's middle, and a tile and a half off it both ways", ridge, {9.08f, 9.08f, 7.58f});
        for (int y = 14; y <= 42; ++y)
            for (int x = 14; x <= 42; ++x) {
                const nTSWorld::WorldPoint point{float(x) / 4, float(y) / 4, 2};
                heights.Add(roofs.HasRoofAt(&point, true));
                heights.Add(roofs.RoofHeightAt(mRoof, point.x, point.y, 2, true));
                heights.Add(uint32_t(roofs.RidgeEdgesAt(mRoof, point.x, point.y, 2)));
            }
        mReport.Equal("the gable every quarter tile", heights, "2523:3c24e7fcfc2946f5");
        int32_t level = 0;
        const float top = roofs.TopRoofHeight(7, 7, &level, false);
        mReport.Float("the highest roof over the house", top, 9.08f);
        mReport.Equal("is on level 2", level, 2);
        const nTSWorld::WorldPoint garden{1.5f, 1.5f, 2};
        mReport.Equal("the garden has no roof", roofs.HasRoofAt(&garden, true), false);

        roofs.SetRoofPitch(mRoof, 1.0f);
        mReport.Float("twice as steep", roofs.RoofHeightAt(mRoof, 7, 7, 2, true), 12.58f);
        roofs.SetRoofPitch(mRoof, 0.5f);

        // Every type there is, on a lot corner to corner.
        std::string kinds;
        Digest everyRoof;
        for (int32_t type = 1; type <= 22; ++type) {
            const bool diagonal = type >= 10 && type <= 14;
            const nTSWorld::tRoofCorner a{4, 4, 2}, b{diagonal ? 12.0f : 10.0f, diagonal ? 4.0f : 12.0f, 2};
            const int32_t id = roofs.AddRoofQuietly(&a, &b, type, 0, -1);
            kinds += id > 0 ? 'y' : 'n';
            for (int y = 0; y <= 32; ++y)
                for (int x = 0; x <= 32; ++x)
                    everyRoof.Add(roofs.RoofHeightAt(id, float(x) / 2, float(y) / 2, 2, true));
            roofs.DeleteRoof(id);
        }
        mReport.Equal("the types that make a roof", kinds, "yyyyyyyyyyyyyyyyyyyyyy");
        mReport.Equal("every type every half tile", everyRoof, "23958:41fa4a6effc52530");
        mReport.Equal("the gable alone is left", roofs.GetRoofCount(), 1);
    }

    // What a mesh builder made: its container's groups and vertices, and the digest of all of it.
    void CheckMesh(const std::string &name, nGZSceneGraph::cIIndexedMeshBuilder &mesh, uint32_t vertices,
                   uint32_t indices, const char *summary)
    {
        mReport.Equal((name + ": positions").c_str(), mesh.CountPositions(), vertices);
        MeshContainer &container = NewContainer();
        mesh.Finish();
        mesh.Build(&container);
        uint32_t built = 0;
        for (const auto &group : container.mGroups) built += uint32_t(group.mVertexIndices.size());
        mReport.Equal((name + ": indices").c_str(), built, indices);
        mReport.Equal((name + ": the mesh").c_str(), gmdcsum::Summarize(container).Line(), summary);
        ReleaseContainer(container);
    }

    static nGZSceneGraph::cIIndexedMeshBuilder &NewMesh()
    {
        void *face = nullptr;
        nGZSceneGraph::cIndexedMeshBuilder::Create()->QueryInterface(nGZSceneGraph::cIIndexedMeshBuilder::kIid, &face);
        return *static_cast<nGZSceneGraph::cIIndexedMeshBuilder *>(face);
    }

    void RoofMesh()
    {
        const auto &roof = *static_cast<nTSWorld::cBaseRoofType *>(mLot.Roofs().GetRoof(mRoof));
        const auto xs = uint32_t(roof.XVertexCount()), ys = uint32_t(roof.YVertexCount());
        mReport.Equal("the gable's grid", Report::List(std::vector<uint32_t>{xs, ys}), "15 15");
        nGZSceneGraph::cIIndexedMeshBuilder &mesh = NewMesh();
        roofgeometry::AddStraightVertices(&roof.mHeights, &mesh, xs, ys, roof.GetMinX(), roof.GetMinY(), 0, 0, 0, 0.5f);
        for (const auto &normal : {Vec3{-1, 0, 1}, Vec3{1, 0, 1}}) mesh.AddNormal(&normal.x);
        roofpreview::AddTextureCorners(&mesh);
        mesh.SetGroupName("subset0");
        roofgeometry::AddGableFaces(&roof.mHeights, &mesh, xs, ys, false, false, 0, 0, false);
        CheckMesh("the gable", mesh, xs * ys, (xs - 1) * (ys - 1) * 6,
                  "E8:b8982d52dfd0bd36 L1:6085748d0ebefb3a G1:daeb9366981c3d56 "
                  "T0:cbf29ce484222325 N0:cbf29ce484222325 S0:cbf29ce484222325 "
                  "B0:994f76653e2a3951 all:4d92600c90947db0");
        mesh.Release();
    }

    void RoundRoofMesh()
    {
        nGZSceneGraph::cIIndexedMeshBuilder &cone = NewMesh();
        roofgeometry::BuildCone(2, 3, &cone, 8, 8, 6, 12, 1.5f);
        CheckMesh("a cone", cone, 180, 1008,
                  "E8:47354487e01e34a4 L1:ff32ddcc4367c516 G1:9732769928fd459c "
                  "T0:cbf29ce484222325 N0:cbf29ce484222325 S0:cbf29ce484222325 "
                  "B0:994f76653e2a3951 all:9c3c092b4a3f9389");
        cone.Release();
        nGZSceneGraph::cIIndexedMeshBuilder &dome = NewMesh();
        roofgeometry::BuildDome(2, &dome, 8, 8, 6, 12);
        CheckMesh("a dome", dome, 132, 720,
                  "E8:fb5816c207bce367 L1:01d7eed96ebaeb16 G1:5d2c17294d1b0c82 "
                  "T0:cbf29ce484222325 N0:cbf29ce484222325 S0:cbf29ce484222325 "
                  "B0:994f76653e2a3951 all:a2ed19085e91487a");
        dome.Release();
    }

    using Vec3 = nGZCompGeom::Vec3;

    Report &mReport;
    SyntheticLot &mLot;
    nTSWorld::cWorldDB &mWorld;
    nTSWorld::cWorldTerrain &mTerrain = *static_cast<nTSWorld::cWorldTerrain *>(mWorld.GetTerrain());
    int32_t mRoof = 0;
};

} // namespace golden
