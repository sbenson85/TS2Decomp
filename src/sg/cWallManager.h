#pragma once
// nTSSG::cWallManager (lane 261212o, world-lot WL-W2c1): the lot's walls. The scene graph system makes it (class
// 0xe989cf03, interface 0xe989cefc), Inits it, Loads it when a lot's scene is built, Updates it every frame and Clears
// it when the lot goes. Per lot level (mLevels, from mMinLevel up) it keeps six wall kinds, each with its own geometry:
//   0  ordinary walls (graph kind 0)      1  graph kind 1 (never raised or lowered)   2  graph kind 2
//   3  graph kind 8 (kind-3 walls)        4  fences (graph kind 10)                   5  graph kind 11 (kind-3 walls
//                                                                                        the kind-11 graph holds)
// It owns the wall cutaway (sg/cWallCutawayManager.h), made in Init, which raises and lowers walls through slots 12-14
// and 26.
//
//   +0x00 cIWallManager face (35 slots, 0xdb7564)     +0x04 cIGZMessageTarget2 face (4 slots, 0xdb75f4)
//   +0x08 mRefCount           +0x0c mMessageIds       +0x14 mCutaway           +0x18 mLoaded
//   +0x1c mSystem             +0x20 mMinLevel         +0x24 mLevels (deque<LevelWalls>, element 0x16c)
//   +0x38 mGraphs[6]          +0x50 mRooms            +0x58 mPatternChanges    +0x60 mCutouts
//   +0x68 mTagSubsetsByRoom
//
// Standalone shape (WL-W2c1): the factory (0x300c70) and the constructor (0x2fdfe0) are hooked, so every manager
// carries our vtables and all 35 + 4 slots, both destructors and the container helpers are in effect through callers.
// WL-W2c2 replaced the private builders (pieces, geometry, materials, cutouts, room refreshes); they and their
// helpers are in effect through those callers too (docs/subsystems/world-lot.md).
#include "gz/cIGZMessageTarget2.h"
#include "gz/cIGZUnknown.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/MessageIdSet.h"
#include "rz/cRZString.h"
#include "world/WorldStructureQueries.h" // WallSegment
#include "world/cVertexLayer.h"          // LayerVertex
#include "world/cWallGraph.h"            // WallSegmentLess

#include <cstddef>
#include <cstdint>
#include <deque>
#include <map>
#include <set>
#include <vector>

namespace nGZSceneGraph {
class cIGeometryNode;
class cIShape;
class cIShapeRefNode;
class cIViewerRefNode;
} // namespace nGZSceneGraph

namespace nTSWorld {
class cIWallGraph;
struct WorldPoint;
} // namespace nTSWorld

namespace nTSSG {

class cILightMapManager;
class cITSSGSystem;
class cIWallGeometryNode;
class cWallCutawayManager;

using nTSWorld::LayerVertex;
using worldstructure::WallSegment;

// One wall piece (0x7c bytes): a side, top or vertex of a wall with its material, mask, room, light-map tile and page.
// Pieces that draw alike share a name, which is their shape subset; every setter rebuilds the name.
struct WallPiece {
    static constexpr int32_t kSide = 0;
    static constexpr int32_t kTop = 1;
    static constexpr int32_t kVertex = 2;

    explicit WallPiece(int32_t part = -1) : mPart(part) {} // 0x2fe430 (the name left empty)
    WallPiece(const WallPiece &) = default;
    WallPiece &operator=(const WallPiece &other); // field by field (cRZString assigns through its string face)

    void SetMaterial(const char *material);   // 0x302ed0
    void SetMask(const char *mask);           // 0x302430
    void SetRoom(const uint16_t *room);       // 0x302f70
    void SetTile(int32_t x, int32_t y);       // 0x302f90
    void SetPage(int32_t page);               // 0x303030
    void SetHighlight(bool highlight);        // 0x302780
    void SetPool();                           // 0x302410
    // 0x3002e0: "<part>_<material>_<mask>_r<room>_sX<x>_sY<y>_h<highlight>_p<page>[PoolWall]".
    void UpdateName();

    int32_t mPart = -1;          // +0x00 kSide, kTop or kVertex
    cRZString mMaterial;         // +0x04
    cRZString mMask;             // +0x24
    uint16_t mRoom = 0xffff;     // +0x44 the room behind the side
    int32_t mTileX = -1;         // +0x48 the light-map tile of the wall's middle
    int32_t mTileY = -1;         // +0x4c
    bool mHighlight = false;     // +0x50
    int32_t mPage = -1;          // +0x54 the light-map page (sides only)
    bool mPool = false;          // +0x58 a pool wall (below ground)
    cRZString mName;             // +0x5c the piece's subset name
};

// The order of a kind's piece maps: by name.
struct WallPieceLess {
    bool operator()(const WallPiece &a, const WallPiece &b) const;
};

// One wall kind on one level (0x3c bytes): its shape-ref node in the level's scene frame, its geometry node (two faces
// of one object), its shape, and what the builders track.
struct WallKindSet {
    cRZAutoRefCount<nGZSceneGraph::cIShapeRefNode> mShapeRef;                    // +0x00
    cRZAutoRefCount<nGZSceneGraph::cIGeometryNode> mGeometry;                    // +0x04
    cRZAutoRefCount<cIWallGeometryNode> mWallGeometry;                           // +0x08
    cRZAutoRefCount<nGZSceneGraph::cIShape> mShape;                              // +0x0c
    using SegmentSet = std::set<WallSegment, nTSWorld::WallSegmentLess>;

    std::map<WallSegment, WallPiece, nTSWorld::WallSegmentLess> mSegments[2]; // +0x10 each wall's side and top piece
    std::map<WallPiece, SegmentSet, WallPieceLess> mPieces[2];                // +0x20 the walls each piece is on
    std::set<WallPiece, WallPieceLess> mPieceSet;                             // +0x30 pieces new since the last finish
    bool mNeedRebuildA = false;                                               // +0x38 pieces changed: rebuild
    bool mNeedRebuild = false;                                                // +0x39 heights moved: rebuild
    bool mSegmentsChanged = false;                                            // +0x3a lighting changes passed on
    bool mVertexMaterialAdded = false;                                        // +0x3b the "vertex" subset is bound
};

// One level's walls (0x16c bytes).
struct LevelWalls {
    static constexpr int32_t kKindCount = 6;
    int32_t mRaisedState = 0;            // +0x00 0 never set, 1 raised, 2 lowered (SetLevelRaised)
    WallKindSet mKinds[kKindCount];      // +0x04
};

// A queued pattern change (0x20 bytes): Update applies them in this order.
struct WallPatternChange {
    WallSegment mSegment{};              // +0x00
    bool mFence = false;                 // +0x18
    const char *mPattern = nullptr;      // +0x1c the pattern's interned name
};

// 0x2feb70: the segment order (nTSSG::cLightingManager::SegmentLess); the same segment (ends within 4 ulps, levels
// equal) orders walls before fences.
struct WallPatternChangeLess {
    bool operator()(const WallPatternChange &a, const WallPatternChange &b) const;
};

// nTSSG::cIWallManager (interface id 0xe989cefc; vtable 0xdb7564, 35 slots).
class cIWallManager : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0xe989cefc;

    virtual bool Init() = 0;                                                                          // 3 (0x300eb0)
    virtual bool Shutdown() = 0;                                                                      // 4 (0x3032f0)
    virtual void AddWall(const WallSegment *segment, const uint32_t *wallId, const char *const *front,
                         const char *const *back) = 0;                                                // 5 (0x2fede0)
    virtual bool RemoveWall(const WallSegment *segment, bool fence) = 0;                              // 6 (0x3020c0)
    virtual bool SetWallPattern(const char *const *pattern, const WallSegment *segment, bool fence) = 0; // 7 (0x302d30)
    virtual bool HighlightWall(const WallSegment *segment, bool highlight) = 0;                       // 8 (0x302710)
    virtual void SetLevelRange(int32_t minLevel, int32_t maxLevel) = 0;                               // 9 (0x302790)
    virtual void Load() = 0;                                                                          // 10 (0x301350)
    virtual void Clear() = 0;                                                                         // 11 (0x303340)
    virtual void SetLevelRaised(int32_t level, bool raised) = 0;                                      // 12 (0x302b50)
    virtual void SetVertexRaised(const LayerVertex *vertex, bool raised) = 0;                         // 13 (0x303100)
    virtual void SetSegmentRaised(const WallSegment *segment, bool raised) = 0;                       // 14 (0x302fb0)
    virtual void AddCutawayPoint(const nTSWorld::WorldPoint *point) = 0;                              // 15 (0x2fedd0)
    virtual void ClearCutawayPoints() = 0;                                                            // 16 (0x301fb0)
    virtual void SetSegmentCutout(const WallSegment *segment, const char *name, bool deferred) = 0;   // 17 (0x302450)
    virtual void SetWallParamA(float value) = 0;                                                      // 18 (0x303040)
    virtual void SetSnowHeight(int32_t level, float height) = 0;                                      // 19 (0x303180)
    virtual void SetWallParamC(float value) = 0;                                                      // 20 (0x302630)
    virtual void SetUseCutawayPoints(bool use) = 0;                                                   // 21 (0x302420)
    virtual void ResetCutaway(int32_t level) = 0;                                                     // 22 (0x302400)
    virtual void Update() = 0;                                                                        // 23 (0x301ae0)
    virtual void UpdateWithCamera(nGZSceneGraph::cIViewerRefNode *camera) = 0;                        // 24 (0x301b10)
    virtual void PassWallChanges(const std::vector<WallSegment> *changes) = 0;                        // 25 (0x3017d0)
    virtual void UpdateObjectsOnWall(const WallSegment *segment, bool on) = 0;                        // 26 (0x300ce0)
    virtual const char *PatternMaterialName(const char *const *pattern) = 0;                          // 27 (0x303a20)
    virtual uint32_t BuildWallMaterial(const char *wallpaper, const char *mask, bool highlight, int32_t page,
                                       bool pool, bool curved) = 0;                                   // 28 (0x2ffeb0)
    virtual bool UsesCutawayPoints() = 0;                                                             // 29 (0x301330)
    virtual bool CanAddWalls(int32_t level, uint32_t count) = 0;                                      // 30 (0x2ff3e0)
    virtual bool GetLevelBounds(int32_t level, float *box) = 0;                                       // 31 (0x2ff330)
    virtual bool IsWallRunClear(const LayerVertex *from, const LayerVertex *to) = 0;                  // 32 (0x2ff520)
    virtual ~cIWallManager() = default;                                                               // 33 (0x2fecf0)
    virtual bool ApplyWallPattern(const char *const *pattern, const WallSegment *segment, bool fence) = 0; // 34 (0x302ef0)
};

class cWallManager : public cIWallManager, public cIGZMessageTarget2 {
public:
    static constexpr size_t kSize = 0x6c;
    static constexpr uint32_t kClassId = 0xe989cf03;
    static constexpr int32_t kKindCount = LevelWalls::kKindCount;

    cWallManager();                    // 0x2fdfe0
    ~cWallManager() noexcept override; // 0x2fe6e0 (deleting 0x2fecf0)
    cWallManager(const cWallManager &) = delete;
    cWallManager &operator=(const cWallManager &) = delete;

    // 0x300c70 (__cdecl): COM director factory.
    static cWallManager *__cdecl Create();

    // cIGZUnknown (both faces share QueryInterface/AddRef/Release).
    bool QueryInterface(uint32_t iid, void **out) override; // 0x301b40 (+4 thunk 0x301b6a)
    uint32_t AddRef() override { return ++mRefCount; }      // 0x145260 folded; not re-hooked
    uint32_t Release() override;                            // 0x301f90 (+4 thunk 0x301fa8)

    // cIWallManager slots 3..32, 34.
    bool Init() override;
    bool Shutdown() override;
    void AddWall(const WallSegment *segment, const uint32_t *wallId, const char *const *front,
                 const char *const *back) override;
    bool RemoveWall(const WallSegment *segment, bool fence) override;
    bool SetWallPattern(const char *const *pattern, const WallSegment *segment, bool fence) override;
    bool HighlightWall(const WallSegment *segment, bool highlight) override;
    void SetLevelRange(int32_t minLevel, int32_t maxLevel) override;
    void Load() override;
    void Clear() override;
    void SetLevelRaised(int32_t level, bool raised) override;
    void SetVertexRaised(const LayerVertex *vertex, bool raised) override;
    void SetSegmentRaised(const WallSegment *segment, bool raised) override;
    void AddCutawayPoint(const nTSWorld::WorldPoint *point) override;
    void ClearCutawayPoints() override;
    void SetSegmentCutout(const WallSegment *segment, const char *name, bool deferred) override;
    void SetWallParamA(float value) override;
    void SetSnowHeight(int32_t level, float height) override;
    void SetWallParamC(float value) override;
    void SetUseCutawayPoints(bool use) override;
    void ResetCutaway(int32_t level) override;
    void Update() override;
    void UpdateWithCamera(nGZSceneGraph::cIViewerRefNode *camera) override;
    void PassWallChanges(const std::vector<WallSegment> *changes) override;
    void UpdateObjectsOnWall(const WallSegment *segment, bool on) override;
    const char *PatternMaterialName(const char *const *pattern) override;
    uint32_t BuildWallMaterial(const char *wallpaper, const char *mask, bool highlight, int32_t page, bool pool,
                               bool curved) override;
    bool UsesCutawayPoints() override;
    bool CanAddWalls(int32_t level, uint32_t count) override;
    bool GetLevelBounds(int32_t level, float *box) override;
    bool IsWallRunClear(const LayerVertex *from, const LayerVertex *to) override;
    bool ApplyWallPattern(const char *const *pattern, const WallSegment *segment, bool fence) override;

    // cIGZMessageTarget2 slot 3 (0x3006b0).
    bool DoMessage(void *message) override;

    // ---- helpers (ours) ----
    // 0x3039a0: the kind's set on `level` (not range checked).
    WallKindSet &KindAt(int32_t level, int32_t kind);
    // 0x303800: ResetRooms, RebuildChanged, then the private finish (0x300fc0).
    void Flush();
    // 0x303370: applies every deferred cutout, then forgets them.
    void ApplyCutouts();
    // 0x303940: applies every queued pattern change (slot 34), then forgets them.
    void ApplyPatternChanges();
    // 0x303750: refreshes every changed room when mTagSubsetsByRoom is set, then forgets them.
    void ResetRooms();
    // 0x303420: rebuilds every kind whose heights moved; tells the others their lighting changes were taken.
    void RebuildChanged();
    // 0x2ffdd0: takes every level's shape-ref nodes out of their scene frames, then drops the levels.
    void RemoveLevelsFromScene();
    // 0x302220: removes a wall's geometry, its pieces and its lighting from kind `kind`.
    void RemoveWallGeometry(const WallSegment *segment, int32_t kind);

    // ---- builders ----
    // Not inlined: the callers' tests stand them in at their own bodies (docs/lane/test/shape-classes.md).
    // 0x2fee00: files a wall's pieces on its level (kind from the id) and adds them to the kind's geometry; `now`
    // also re-pieces the walls that meet it, else only its two ends get vertex pieces.
    __declspec(noinline) void AddWallGeometry(const WallSegment *segment, const uint32_t *wallId,
                                              const char *const *front, const char *const *back, bool now);
    // 0x300350: makes a level's six kinds (shape-ref, shape, wall geometry) and attaches them to its scene frame.
    __declspec(noinline) void BuildLevel(int32_t level);
    // 0x300fc0: binds every new piece's material and render groups in its kind's shape, then the vertex subset.
    __declspec(noinline) void FinishFlush();
    // 0x301e10: re-pieces every wall of kind `kind` after a parameter change.
    __declspec(noinline) void RefreshKind(int32_t kind);
    // 0x302250: takes a wall's two sides and top out of kind `kind`'s geometry.
    __declspec(noinline) void RemoveSegmentPieces(const WallSegment *segment, int32_t kind);
    // 0x3022e0: forgets a wall's two sides and top (and its side's light-map faces).
    __declspec(noinline) void RemoveSegmentRecords(const WallSegment *segment, int32_t kind);
    // 0x301b80: re-pieces the walls that meet a wall at either end, and both ends' vertices; `flags` 0 leaves the
    // wall itself out of their joins (it is going).
    __declspec(noinline) void RemoveSegmentLighting(const WallSegment *segment, int32_t kind, int32_t flags);
    // 0x2ff200: adds a wall's two sides and top to kind `kind`'s geometry.
    __declspec(noinline) void AddSegmentPieces(const WallSegment *segment, int32_t kind, uint8_t flag);
    // 0x2ffbd0: changes one piece of a wall (side 0 or top 1): each non-null argument replaces its field.
    __declspec(noinline) void UpdateWallSide(const WallSegment *segment, int32_t kind, int32_t side,
                                             const char *material, const char *mask, const uint16_t *room,
                                             const bool *highlight);
    // 0x302560: gives both sides of a wall (kinds 0 and 2) the cutout mask `name` (null: solid).
    __declspec(noinline) void ApplyCutout(const WallSegment *segment, const char *name);
    // 0x303820: re-pieces a wall whose floor corner moved, on every kind that has it.
    __declspec(noinline) void RefreshWallHeights(const WallSegment *segment);
    // 0x3034c0: moves every wall side facing room `room` onto that room.
    __declspec(noinline) void RefreshRoom(uint16_t room);

private:
    // 0x2ff030: a new piece of `part` for the wall (room behind it, middle tile, light-map page for sides), filed.
    void MakePiece(const WallSegment &segment, const char *material, WallKindSet &set, int32_t part);
    // 0x2ff2a0: the wall's front side, back side and top.
    void MakePieces(const WallSegment &segment, int32_t kind, const char *front, const char *back);
    // 0x2fed10: files `piece` as the wall's [part] piece.
    static void FilePiece(WallKindSet &set, const WallPiece &piece, const WallSegment &segment);
    // 0x301fc0: unfiles the wall's [side] piece; a side gives its light-map face back.
    void ForgetSegment(const WallSegment &segment, WallKindSet &set, int32_t side);
    // 0x302370: takes the wall's [side] piece out of the geometry.
    static void RemovePiece(const WallSegment &segment, WallKindSet &set, int32_t side);
    // 0x2fefe0: adds the wall's [side] piece to the geometry.
    static void AddPiece(const WallSegment &segment, WallKindSet &set, int32_t side, int32_t flag,
                         const WallSegment *ignored);
    // 0x301250: binds the "vertex" subset's material and render groups.
    void AddVertexMaterial(WallKindSet &set);
    // The scene graph system's light-map manager (slot 48).
    cILightMapManager *LightMaps();

public:

    uint32_t mRefCount = 0;                                                       // +0x08
    MessageIdSet mMessageIds;                                                     // +0x0c
    cRZAutoRefCount<cWallCutawayManager> mCutaway;                                // +0x14 made in Init
    bool mLoaded = false;                                                         // +0x18
    cRZAutoRefCount<cITSSGSystem> mSystem;                                        // +0x1c
    int32_t mMinLevel = 0;                                                        // +0x20
    std::deque<LevelWalls> mLevels;                                               // +0x24
    cRZAutoRefCount<nTSWorld::cIWallGraph> mGraphs[kKindCount];                   // +0x38 graph kinds 0, 1, 2, 8, 10, 11
    std::set<int16_t> mRooms;                                                     // +0x50 rooms changed since Flush
    std::set<WallPatternChange, WallPatternChangeLess> mPatternChanges;           // +0x58
    std::map<WallSegment, const char *, nTSWorld::WallSegmentLess> mCutouts;      // +0x60 deferred cutouts
    // Subsets are tagged with their room's sky sample key instead of room 0's (FinishFlush), and changed rooms refreshed
    // (ResetRooms, 0x303750). The constructor clears it and nothing sets it.
    bool mTagSubsetsByRoom = false;                                                 // +0x68
};

// Hook entry point for the constructor; Create is hooked directly.
struct cWallManagerAdapters {
    static cWallManager *__fastcall Construct(void *memory, void *); // 0x2fdfe0
};

} // namespace nTSSG
