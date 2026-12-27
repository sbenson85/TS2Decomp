#pragma once
// nTSSG::cFloorManager: the lot's floors. The scene graph system makes it (class
// 0xe9945f8d), Inits it, Loads it when a lot's scene is built, Updates it every frame and Clears it when the lot goes.
// It keeps one floor (sg/cFloor.h) per lot level, lowest first, each in its level's scene frame, and turns the world's
// floor and ceiling patterns into the floors' tiles: changes come in as messages (a pattern painted, a wall moved, a
// room changed, a pool built), are queued (the pattern maps, the dirty tiles, the tiles and corners to rebuild) and
// applied at the next Update.
//
//   +0x00 the cIFloorManager face (24 slots)   +0x04 the cIGZMessageTarget2 face   +0x08 the count
//   +0x0c the message ids        +0x14 the scene graph system   +0x18 the floors (a deque, lowest level first)
//   +0x2c the terrain            +0x30 loaded   +0x31 the grid shown
//   +0x34 the tiles to rebuild   +0x3c the corners to rebuild   +0x44 / +0x48 the water canvas offset's level, set
//   +0x4c..+0x6b the queued floor / ceiling patterns and rotations   +0x6c the dirty tiles
//   +0x74 the camera is above the toolbar level   +0x75 ceilings included   +0x76 the ceiling setting to read again
//
// Standalone shape, as cAwningManager: the factory 0x30ef90 and the constructor 0x30db70 are hooked, so every manager
// carries our vtables and the rest is in effect through callers.
#include "gz/cIGZMessageTarget2.h"
#include "gz/cIGZUnknown.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/MessageIdSet.h"
#include "world/WorldIterators.h" // TileCoord
#include "world/cWorldDB.h"       // WorldTile

#include <cstddef>
#include <cstdint>
#include <deque>
#include <map>
#include <set>
#include <tuple>
#include <vector>

namespace nTSSG {

class cIFloor;
struct DiffusionTile; // sg/cFloorColorGrid.h

// Where the water canvas sits: a position on a level (the level word is an int, passed through unconverted).
struct WaterOffsetPoint {
    float x;
    float y;
    int32_t level;
};

// The cells the rebuild sets keep, ordered by level, then x, then y.
struct FloorCellLess {
    bool operator()(const worlditer::TileCoord &a, const worlditer::TileCoord &b) const
    {
        return std::tie(a.level, a.x, a.y) < std::tie(b.level, b.x, b.y);
    }
};
// The queued tiles, ordered by level, x, y, then the (signed) segment mask.
struct FloorTileLess {
    bool operator()(const nTSWorld::WorldTile &a, const nTSWorld::WorldTile &b) const
    {
        return std::tie(a.level, a.x, a.y, a.segments) < std::tie(b.level, b.x, b.y, b.segments);
    }
};

// nTSSG::cIFloorManager (interface id 0xe9945f87). The slot names are ours.
class cIFloorManager : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0xe9945f87;

    virtual bool Init() = 0;                                     // 3 (0x30f090)
    virtual bool Shutdown() = 0;                                 // 4 (0x310cb0)
    virtual void Load(int32_t width, int32_t height) = 0;        // 5 (0x30e0f0)
    virtual void SetLevels(int32_t minLevel, int32_t maxLevel) = 0; // 6 (0x3106c0)
    virtual void SetFloorPattern(const char *const *name, const nTSWorld::WorldTile *tile, uint16_t rotation) = 0;   // 7 (0x3104b0)
    virtual void SetCeilingPattern(const char *const *name, const nTSWorld::WorldTile *tile, uint16_t rotation) = 0; // 8 (0x3103f0)
    virtual void ShowActiveLevel(int32_t level) = 0;             // 9 (0x310870)
    virtual void ShowGrid(bool show, bool local, float scale) = 0; // 10 (0x310ba0)
    virtual void RebuildAll() = 0;                               // 11 (0x30f4a0)
    virtual void Clear() = 0;                                    // 12 (0x310ef0)
    virtual void RefreshAll() = 0;                               // 13 (0x30ff50)
    virtual void RefreshTile(const nTSWorld::WorldTile *tile, void *object) = 0; // 14 (0x30fe40)
    virtual void Update() = 0;                                   // 15 (0x30f860)
    virtual void SetWaterOffset(const WaterOffsetPoint *point) = 0;  // 16 (0x310450)
    virtual void ResetWaterOffset() = 0;                         // 17 (0x310160)
    virtual void MarkTilesChanged(const std::vector<DiffusionTile> *tiles) = 0; // 18 (0x30f570)
    virtual cIFloor *GetFloor(int32_t level) = 0;                // 19 (0x30eeb0)
    virtual ~cIFloorManager() = default;                         // 20 (deleting destructor 0x30df70)
    virtual void ShowCeilings(bool show) = 0;                    // 21 (0x310510)
    virtual void ShowLevelCeiling(int32_t level, bool show) = 0; // 22 (0x310630)
    virtual void HideLevelCeiling(int32_t level, bool hide) = 0; // 23 (0x30f000)
};

class cFloorManager : public cIFloorManager, public cIGZMessageTarget2 {
public:
    static constexpr size_t kSize = 0x78;
    static constexpr uint32_t kClassId = 0xe9945f8d;
    static constexpr uint32_t kMessageTargetIid = 0x452294aa;

    cFloorManager();                    // 0x30db70
    ~cFloorManager() noexcept override; // 0x30dea0 (deleting 0x30df70)
    cFloorManager(const cFloorManager &) = delete;
    cFloorManager &operator=(const cFloorManager &) = delete;

    // 0x30ef90 (__cdecl): the COM director's factory.
    static cFloorManager *__cdecl Create();

    bool QueryInterface(uint32_t iid, void **out) override; // 0x30f8c0
    uint32_t AddRef() override { return ++mRefCount; }
    uint32_t Release() override;

    // The message ids subscribed for the +4 face, and the grid, reflection and ceiling settings watched. True.
    bool Init() override;
    // The terrain dropped, the ids and settings unsubscribed, the water offset forgotten. True.
    bool Shutdown() override;
    // A floor of `width` by `height` tiles made for each world level, the terrain taken from the system and the floors
    // put in their scene frames; the manager is loaded afterwards.
    void Load(int32_t width, int32_t height) override;
    // The floors become those of [minLevel, maxLevel]: floors kept where the ranges overlap, others made or dropped.
    void SetLevels(int32_t minLevel, int32_t maxLevel) override;
    // Once loaded, the tile's floor (ceiling) pattern queued for the next Update.
    void SetFloorPattern(const char *const *name, const nTSWorld::WorldTile *tile, uint16_t rotation) override;
    void SetCeilingPattern(const char *const *name, const nTSWorld::WorldTile *tile, uint16_t rotation) override;
    // The upper floors' grids drawn white, `level`'s as the active level.
    void ShowActiveLevel(int32_t level) override;
    // Every floor's grid shown or hidden at `scale` (the ground's black, or the local grid's).
    void ShowGrid(bool show, bool local, float scale) override;
    // Every level's tiles and corners made again from the world; the ceiling setting is read again at the next Update.
    void RebuildAll() override;
    // The queued changes flushed, then the floors dropped and the terrain let go.
    void Clear() override;
    // RefreshTile for every quadrant of every level.
    void RefreshAll() override;
    // The tile's named quadrants brought up to date from the world (`object` is what changed there, or null).
    void RefreshTile(const nTSWorld::WorldTile *tile, void *object) override;
    // Once loaded, the queued changes applied and every floor updated.
    void Update() override;
    // The water canvas of level position[2] offset to (position[0], position[1]); another level's offset reset first.
    void SetWaterOffset(const WaterOffsetPoint *point) override;
    // The offset water canvas moved away again.
    void ResetWaterOffset() override;
    // The light diffusion's changed tiles handed to their floors, grouped by level.
    void MarkTilesChanged(const std::vector<DiffusionTile> *tiles) override;
    // World level `level`'s floor, or null outside the floors.
    cIFloor *GetFloor(int32_t level) override;
    // Every level's ceiling shown or hidden, and the scene told whether ceilings are drawn.
    void ShowCeilings(bool show) override;
    void ShowLevelCeiling(int32_t level, bool show) override;
    // Level `level`'s ceiling hidden (shown) and its frame's bound flag set to match.
    void HideLevelCeiling(int32_t level, bool hide) override;

    // 0x30e470: the settings, pattern, wall, room, corner, object and pool messages. False only without a message.
    bool DoMessage(void *message) override;

    // ---- helpers (no slots) ----
    // 0x30df90: each floor's node added to its level's scene frame.
    void AddFloorsToFrames();
    // 0x310260: each floor's node taken out of its frame (frames past the scene's last one skipped).
    void RemoveFloorsFromFrames();
    // 0x30e050 (ret 4): the camera stands above `level`.
    static bool IsCameraAboveLevel(int32_t level);
    // 0x30e2e0 (ret 0x10): a floor for `level` made and added at the back (top) or front (bottom), put in its frame and
    // built from the world.
    void AddFloorLevel(bool back, int32_t level, int32_t width, int32_t height);
    // 0x310330 (ret 4): the top (back) or bottom floor dropped.
    void RemoveFloorLevel(bool back);
    // 0x30f200 (ret 4): every quadrant of `level` and its corner heights made again from the world.
    void RebuildLevel(int32_t level);
    // 0x30f530 / 0x30f550 (ret 4): a tile (corner) queued for the next Update's rebuild of its neighbourhood.
    void QueueTileRebuild(const worlditer::TileCoord *tile);
    void QueueCornerRebuild(const worlditer::TileCoord *corner);
    // 0x30f920 (ret 8): RefreshTile for the eight tiles around `tile` on its level.
    void RefreshNeighbours(const nTSWorld::WorldTile *tile, void *object);
    // 0x30fa60: the queued tiles and corners turned into the cells around them, each refreshed; the queues cleared.
    void FlushRebuildCells();
    // 0x30ffe0 (ret 8): the tiles of room *id refreshed (with `above`, those of the level above).
    void RefreshRoom(const uint16_t *id, int32_t above);
    // 0x3101a0 (ret 0x10): a tile with no surfaces: empty shaders when a structure is near, else removed.
    void SetEmptyTile(cIFloor *floor, const nTSWorld::WorldTile *tile, uint16_t rotation, void *object);
    // 0x310920 (ret 0x1c): the tile set on its floor from both patterns' materials, or SetEmptyTile without one.
    void ApplyTile(const nTSWorld::WorldTile *tile, const char *const *floorPattern, const uint16_t *floorRotation,
                   const char *const *ceilingPattern, const uint16_t *ceilingRotation, bool pool, void *object);
    // 0x310a00 (ret 0x18): the tile applied from the given patterns as the world shows them, and the ground's terrain
    // triangles under it made or cleared.
    void UpdateTile(const nTSWorld::WorldTile *tile, const char *const *floorPattern, const uint16_t *floorRotation,
                    const char *const *ceilingPattern, const uint16_t *ceilingRotation, void *object);
    // 0x310e20 (ret 8): the tile shows the pool's empty floor (no pattern where the pool is open).
    bool IsEmptyPool(const char *const *name, const nTSWorld::WorldTile *tile);
    // 0x310f60: the ceiling setting read again when asked; with ceilings included, the level above the toolbar's level
    // hidden when the camera is above it.
    void UpdateCeilings();
    // 0x3110d0: the queued patterns applied to their tiles (a missing side filled from the world); the queues cleared.
    void FlushDirtyTiles();

    uint32_t mRefCount = 0;                                    // +0x08
    MessageIdSet mMessageIds;                                  // +0x0c
    cRZAutoRefCount<cIGZUnknown> mSystem;                      // +0x14: the scene graph system
    std::deque<cRZAutoRefCount<cIFloor>> mFloors;              // +0x18
    cRZAutoRefCount<cIGZUnknown> mTerrain;                     // +0x2c: the system's terrain (slot 39)
    bool mLoaded = false;                                      // +0x30
    bool mGridShown = false;                                   // +0x31
    std::set<worlditer::TileCoord, FloorCellLess> mRebuildTiles;   // +0x34
    std::set<worlditer::TileCoord, FloorCellLess> mRebuildCorners; // +0x3c
    int32_t mWaterOffsetLevel = 0;                             // +0x44
    bool mWaterOffsetSet = false;                              // +0x48
    std::map<nTSWorld::WorldTile, const char *, FloorTileLess> mFloorPatterns;    // +0x4c
    std::map<nTSWorld::WorldTile, uint16_t, FloorTileLess> mFloorRotations;       // +0x54
    std::map<nTSWorld::WorldTile, const char *, FloorTileLess> mCeilingPatterns;  // +0x5c
    std::map<nTSWorld::WorldTile, uint16_t, FloorTileLess> mCeilingRotations;     // +0x64
    std::set<nTSWorld::WorldTile, FloorTileLess> mDirty;       // +0x6c
    bool mCeilingsAbove = false;                               // +0x74
    bool mIncludeCeilings = false;                             // +0x75
    bool mCeilingsPending = false;                             // +0x76
};

// 0x30ef50 (__cdecl): the material of the catalog's floor pattern *name; a copy of FloorPatternMaterial (sg/cFloor.h).
const char *__cdecl FloorManagerPatternMaterial(const char *const *name);
// 0x30eff0: the class id.
uint32_t __cdecl FloorManagerClassId();
// 0x3adf40 (__cdecl): toggles reflection floors ("1"/"0", ratioW=1, ratioH=1) via ConfigureReflectionFloors.
void __cdecl SetReflectionFloorsEnabled(bool enabled);
// 0x3adf80 (__cdecl): sets ratioW, ratioH, useReflectionFloors on the material parser and reloads FloorReflective materials.
void __cdecl ConfigureReflectionFloors(const char *useReflectionValue, float ratioW, float ratioH);

// The hook's entry point for the constructor; the factory is hooked directly (Create).
struct cFloorManagerAdapters {
    static cFloorManager *__fastcall Construct(void *memory, void *); // 0x30db70
};

} // namespace nTSSG
