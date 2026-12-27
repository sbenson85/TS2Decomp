#pragma once
#include <cstddef>
#include <cstdint>

#include "rz/TopCallersA.h"
#include "world/WorldStructureQueries.h" // WallSegment

// The world database's message data classes (nTSWorld::c*Change, c*Spec, c*Data; RVAs 1.18.0.187). Each derives
// from nTSWorld::cWorldDBMessageData (reference count at +4; src/rz/TopCallersA.h) and overrides QueryInterface (slot
// 0); AddRef (slot 1) and Release (slot 2, 0x5449e0) are the base's. The game builds these objects inline where it
// posts the messages (only the wall pattern change, the awning update and one use of the support change have a constructor function), so the hooked QueryInterface runs on objects carrying the game's
// vtables.
//
// Every QueryInterface is the same body (cWorldDBMessageData::QueryInterfaceAs) with the class's own interface id
// (__thiscall, ret 8, bool in al):
//   riid == the class's id: *ppv = this, AddRef through slot 1, true (ppv is not checked for null);
//   else a null ppv: false;
//   else riid == 1 (cIGZUnknown): *ppv = this, AddRef, true; anything else false.
// The speed-built ones (57 bytes) return from each branch; the two size-built ones (48 bytes, WorldMessageData.size.cpp)
// share one AddRef tail.

namespace nTSWorld {

#define TS2_WORLD_MESSAGE_DATA(Name, Iid, Rva)                                                                         \
    class Name : public cWorldDBMessageData {                                                                          \
    public:                                                                                                            \
        static constexpr uint32_t kIid = Iid;                                                                          \
        static constexpr uint32_t kQueryInterfaceRva = Rva;                                                            \
        bool QueryInterface(uint32_t riid, void **ppv) override; /* slot 0, ret 8 */                                   \
    };                                                                                                                 \
    static_assert(sizeof(Name) == 8, "layout: the base's fields only (the rest is not touched by slot 0)");

// The wall pattern change also names what changed (read by nTSSG::cCurvedPoolManager).
class cWallPatternChange : public cWorldDBMessageData {
public:
    static constexpr uint32_t kIid = 0x4ab81933u;
    static constexpr uint32_t kQueryInterfaceRva = 0x816cc0;
    bool QueryInterface(uint32_t riid, void **ppv) override; /* slot 0, ret 8 */
    // 0x813da0 (ret 12).
    cWallPatternChange(const uint32_t &patternId, const worldstructure::WallSegment &segment, bool fence)
        : mPatternId(patternId), mSegment(segment), mFence(fence)
    {
    }
    uint32_t mPatternId;  // +0x08
    worldstructure::WallSegment mSegment; // +0x0c
    bool mFence;          // +0x24 the change is to a fence (the wall manager keys its queue on it, 0x3006b0)
};
static_assert(offsetof(cWallPatternChange, mPatternId) == 8, "layout");
static_assert(offsetof(cWallPatternChange, mSegment) == 0xc, "layout");
static_assert(offsetof(cWallPatternChange, mFence) == 0x24, "layout");
static_assert(sizeof(cWallPatternChange) == 0x28, "layout: the constructor writes through +0x24");

// The data of the roof layer's messages (nTSWorld::cWorldRoof, src/world/cWorldRoof.cpp): the roof's id, its two
// corners (x, y, level) and its type, as the layer was asked for them.
class cRoofAddSpec : public cWorldDBMessageData {
public:
    static constexpr uint32_t kIid = 0xcb994ee1u;
    static constexpr uint32_t kQueryInterfaceRva = 0x80f2b0;
    bool QueryInterface(uint32_t riid, void **ppv) override; /* slot 0, ret 8 */
    cRoofAddSpec(int32_t id, float ax, float ay, int32_t aLevel, float bx, float by, int32_t bLevel, int32_t type)
        : mId(id), mAX(ax), mAY(ay), mALevel(aLevel), mBX(bx), mBY(by), mBLevel(bLevel), mType(type)
    {
    }
    int32_t mId;      // +0x08
    float mAX, mAY;   // +0x0c
    int32_t mALevel;  // +0x14
    float mBX, mBY;   // +0x18
    int32_t mBLevel;  // +0x20
    int32_t mType;    // +0x24
};
static_assert(sizeof(cRoofAddSpec) == 0x28 && offsetof(cRoofAddSpec, mId) == 8 && offsetof(cRoofAddSpec, mBX) == 0x18 &&
                  offsetof(cRoofAddSpec, mType) == 0x24,
              "layout");

// The roof changed message's data: which roof.
class cRoofRemoveSpec : public cWorldDBMessageData {
public:
    static constexpr uint32_t kIid = 0xcb994ef3u;
    static constexpr uint32_t kQueryInterfaceRva = 0x80f2f0;
    bool QueryInterface(uint32_t riid, void **ppv) override; /* slot 0, ret 8 */
    explicit cRoofRemoveSpec(int32_t id) : mId(id) {}
    int32_t mId; // +0x08
};
static_assert(sizeof(cRoofRemoveSpec) == 0xc && offsetof(cRoofRemoveSpec, mId) == 8, "layout");

// The roof visibility message's data: whether roofs are now shown.
class cRoofVisibilityChange : public cWorldDBMessageData {
public:
    static constexpr uint32_t kIid = 0x8c6c2fb4u;
    static constexpr uint32_t kQueryInterfaceRva = 0x80f330;
    bool QueryInterface(uint32_t riid, void **ppv) override; /* slot 0, ret 8 */
    explicit cRoofVisibilityChange(bool visible) : mVisible(visible) {}
    bool mVisible; // +0x08
};
static_assert(sizeof(cRoofVisibilityChange) == 0xc && offsetof(cRoofVisibilityChange, mVisible) == 8, "layout");

// The support changed message's data: a tile that something now holds up, or no longer does. The roof layer posts it
// (not added, kRoof, all four segments and no object) for each tile under a removed roof of type 6; objects post it
// through PostObjectSupportChange (world/WorldSupportChange.h) for the tile above them.
class cSupportChanged : public cWorldDBMessageData {
public:
    static constexpr uint32_t kIid = 0x6c7065acu;
    static constexpr uint32_t kQueryInterfaceRva = 0x544380;
    bool QueryInterface(uint32_t riid, void **ppv) override; /* slot 0, ret 8 */
    // What holds the tile up (named from the two posters; no reader is known).
    enum Supporter : int32_t { kObject = 1, kRoof = 2 };
    static constexpr uint8_t kAllSegments = 0xf;
    // 0x6b5965 (ret 0x10): about the tile and the segments of it that `tile` names.
    cSupportChanged(bool added, int32_t supporter, const WorldTile *tile, int32_t objectId);
    cSupportChanged(bool added, int32_t supporter, int32_t x, int32_t y, int32_t level, uint8_t segments,
                    int32_t objectId)
        : mAdded(added), mSupporter(supporter), mX(x), mY(y), mLevel(level), mSegments(segments), mObjectId(objectId)
    {
    }
    // cFloorManager's DoMessage (0x30e470) reads the tile, mSegments and mObjectId (which it looks up in the object
    // table; -1 finds none).
    bool mAdded;            // +0x08 the support appeared (an object placed) rather than went away
    int32_t mSupporter;     // +0x0c Supporter
    int32_t mX, mY, mLevel; // +0x10 the tile
    uint8_t mSegments;      // +0x1c the tile's segment mask
    int32_t mObjectId;      // +0x20 the object taken away, or -1
};
static_assert(sizeof(cSupportChanged) == 0x24 && offsetof(cSupportChanged, mX) == 0x10 &&
                  offsetof(cSupportChanged, mSegments) == 0x1c && offsetof(cSupportChanged, mObjectId) == 0x20,
              "layout");

// The fields below are those nTSSG::cFloorManager's DoMessage (0x30e470) reads; the posting sides build the objects
// inline in the game, so the rest of each layout is not ours yet.
#define TS2_WORLD_MESSAGE_DATA_HEAD(Name, Iid, Rva)                                                                    \
public:                                                                                                                \
    static constexpr uint32_t kIid = Iid;                                                                              \
    static constexpr uint32_t kQueryInterfaceRva = Rva;                                                                \
    bool QueryInterface(uint32_t riid, void **ppv) override; /* slot 0, ret 8 */

// A wall added: its catalog id, its two pattern names and its segment.
class cWallAddSpec : public cWorldDBMessageData {
    TS2_WORLD_MESSAGE_DATA_HEAD(cWallAddSpec, 0x2ab8190cu, 0x816c80)
    uint32_t mId;                         // +0x08
    const char *mNameA;                   // +0x0c
    const char *mNameB;                   // +0x10
    worldstructure::WallSegment mSegment; // +0x14
};
static_assert(sizeof(cWallAddSpec) == 0x2c && offsetof(cWallAddSpec, mSegment) == 0x14, "layout");

// A wall removed: its catalog id and segment.
class cWallRemoveSpec : public cWorldDBMessageData {
    TS2_WORLD_MESSAGE_DATA_HEAD(cWallRemoveSpec, 0x4ab8192eu, 0x816d00)
    uint32_t mId;                         // +0x08
    worldstructure::WallSegment mSegment; // +0x0c
};
static_assert(sizeof(cWallRemoveSpec) == 0x24 && offsetof(cWallRemoveSpec, mSegment) == 0xc, "layout");

// A floor corner's new height.
class cFloorElevationChange : public cWorldDBMessageData {
    TS2_WORLD_MESSAGE_DATA_HEAD(cFloorElevationChange, 0x6ab8193du, 0xd11260)
    static constexpr uint32_t kOriginalVTable = 0xebb6dc;
    cFloorElevationChange() = default;
    cFloorElevationChange(float height, int32_t x, int32_t y, int32_t level)
        : mHeight(height), mX(x), mY(y), mLevel(level)
    {
    }
    float mHeight = 0.0f;                 // +0x08
    int32_t mX = 0, mY = 0, mLevel = 0;   // +0x0c the corner
};
static_assert(sizeof(cFloorElevationChange) == 0x18 && offsetof(cFloorElevationChange, mLevel) == 0x14, "layout");

// A tile's floor or ceiling pattern changed: the new pattern's name and the tile.
class cFloorPatternChange : public cWorldDBMessageData {
    TS2_WORLD_MESSAGE_DATA_HEAD(cFloorPatternChange, 0x6ab81938u, 0xd112a0)
    static constexpr uint32_t kOriginalVTable = 0xebb6cc;
    cFloorPatternChange() = default;
    cFloorPatternChange(const char *name, const WorldTile &tile) : mName(name), mTile(tile) {}
    const char *mName = nullptr; // +0x08
    WorldTile mTile{};           // +0x0c
};
static_assert(sizeof(cFloorPatternChange) == 0x1c && offsetof(cFloorPatternChange, mTile) == 0xc, "layout");

// A tile's floor visibility changed.
class cFloorVisibilityChange : public cWorldDBMessageData {
    TS2_WORLD_MESSAGE_DATA_HEAD(cFloorVisibilityChange, 0x0abaa824u, 0xd112e0)
    static constexpr uint32_t kOriginalVTable = 0xebb6fc;
    cFloorVisibilityChange() = default;
    explicit cFloorVisibilityChange(const WorldTile &tile) : mTile(tile) {}
    WorldTile mTile{}; // +0x08
};
static_assert(sizeof(cFloorVisibilityChange) == 0x18 && offsetof(cFloorVisibilityChange, mTile) == 0x8, "layout");

// A terrain corner's new height.
class cTerrainElevationChange : public cWorldDBMessageData {
    TS2_WORLD_MESSAGE_DATA_HEAD(cTerrainElevationChange, 0x6b6afdd1u, 0xd11320)
    static constexpr uint32_t kOriginalVTable = 0xebb6ec;
    cTerrainElevationChange() = default;
    cTerrainElevationChange(int32_t x, int32_t y, float height) : mX(x), mY(y), mHeight(height) {}
    int32_t mX = 0, mY = 0; // +0x08
    float mHeight = 0.0f;   // +0x10
};
static_assert(sizeof(cTerrainElevationChange) == 0x14 && offsetof(cTerrainElevationChange, mHeight) == 0x10, "layout");

// A water corner's new height (the terrain reads it, nTSSG::cTerrain::DoMessage 0x295300).
class cWaterElevationChange : public cWorldDBMessageData {
    TS2_WORLD_MESSAGE_DATA_HEAD(cWaterElevationChange, 0x4b70433eu, 0x8032a0)
    cWaterElevationChange() = default;
    cWaterElevationChange(int32_t x, int32_t y, float height) : mX(x), mY(y), mHeight(height) {}
    int32_t mX = 0, mY = 0; // +0x08
    float mHeight = 0.0f;   // +0x10
};
static_assert(sizeof(cWaterElevationChange) == 0x14 && offsetof(cWaterElevationChange, mHeight) == 0x10, "layout");

// Ground corners changed their height: the corners, the ends included (posted by cTSUserToolUndoableTerrainSculpt).
class cTerrainRectElevationChange : public cWorldDBMessageData {
    TS2_WORLD_MESSAGE_DATA_HEAD(cTerrainRectElevationChange, 0x2ba81065u, 0x6b955c)
    static constexpr uint32_t kOriginalVTable = 0xdebe1c;
    explicit cTerrainRectElevationChange(const TerrainRect &corners) : mCorners(corners) {}
    TerrainRect mCorners; // +0x08
};
static_assert(sizeof(cTerrainRectElevationChange) == 0x18 && offsetof(cTerrainRectElevationChange, mCorners) == 8, "layout");

// The awnings of a level changed: the tiles they are, or were, on.
class cAwningUpdateData : public cWorldDBMessageData {
public:
    static constexpr uint32_t kIid = 0xf057cc9eu;
    static constexpr uint32_t kQueryInterfaceRva = 0x6bce47;
    static constexpr uint32_t kOriginalVTable = 0xdec188;
    bool QueryInterface(uint32_t riid, void **ppv) override; /* slot 0, ret 8 */
    // 0x6bcc4d (ret 4): the tiles copied.
    // ORIGINAL-BUG: the copy is never freed. The last Release is the base class's (0x5449e0, from slot 2 at 0x6bce8a),
    // which gives back the object alone.
    explicit cAwningUpdateData(const WorldCellList *tiles) : mTiles(*tiles) {}
    WorldCellList mTiles; // +0x08
};
static_assert(sizeof(cAwningUpdateData) == 0x14 && offsetof(cAwningUpdateData, mTiles) == 8, "layout");

#undef TS2_WORLD_MESSAGE_DATA_HEAD

// Speed-built (WorldMessageData.cpp).
TS2_WORLD_MESSAGE_DATA(cPoolSpec, 0xec9108d4u, 0x811dc0)
TS2_WORLD_MESSAGE_DATA(cFencePostAddSpec, 0x4b4bcfd9u, 0x816c00)

#undef TS2_WORLD_MESSAGE_DATA

} // namespace nTSWorld
