#pragma once
// nTSSG::cAwningManager (lane 261207g, world-lot WL-B1d): the lot's awnings. The scene graph system makes it, Inits it,
// calls Load and RebuildAll when a lot's scene is built, Update every frame and Clear when the lot goes. It keeps one
// awning geometry node (sg/cAwningGeometryNode.h) per lot level, drawn through a shape in a shape ref node of that
// level's scene frame, and one bounded node per awning tile, which carries the tile as an extension
// (sg/cAwningDataExtension.h).
//
//   +0x00 the cIAwningManager face (12 slots)   +0x04 the cIGZMessageTarget2 face
//   +0x08 the levels (a deque, lowest first)    +0x1c the tiles of the last update, waiting for materials
//   +0x28 loaded   +0x2c the message ids   +0x34 the lowest level   +0x38 Init done   +0x3c the count
//   +0x40 tile -> its node's extension           +0x48 the weather light is on
//
// Standalone shape, as cRugManager: the factory 0x334310 and the constructor 0x3335a0 are hooked, so every manager
// carries our vtables and the rest is in effect through callers.
#include "gz/cIGZMessageTarget2.h"
#include "gz/cIGZUnknown.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/MessageIdSet.h"
#include "sg/cAwningGeometryNode.h"

#include <cstddef>
#include <cstdint>
#include <deque>
#include <map>

namespace nGZSceneGraph {
class cIGeometryNode;
class cIShape;
class cIShapeRefNode;
} // namespace nGZSceneGraph

namespace nTSSG {

// nTSSG::cIAwningManager (interface id 0x504d1930; method names ours).
class cIAwningManager : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0x504d1930;

    virtual bool Init() = 0;     // 3 (0x3343c0): the message ids subscribed for the +4 face; true
    virtual bool Shutdown() = 0; // 4 (0x335050): after Init, the ids unsubscribed; true
    virtual void Clear() = 0;    // 5 (0x3350a0)
    virtual void Update() = 0;   // 6 (0x334980)
    virtual void SetLevels(int32_t minLevel, int32_t maxLevel) = 0;          // 7 (0x334c40)
    virtual void Load() = 0;                                                 // 8 (0x334140)
    virtual void UpdateLevel(uint32_t level, const AwningCells *tiles) = 0;  // 9 (0x333e00)
    virtual void RebuildAll() = 0;                                           // 10 (0x334620)
    virtual ~cIAwningManager() = default;                                    // 11 (deleting destructor 0x333900)
};

class cAwningManager : public cIAwningManager, public cIGZMessageTarget2 {
public:
    static constexpr size_t kSize = 0x4c;
    static constexpr uint32_t kMessageTargetIid = 0x452294aa;
    // The level view changed: data 1 the level, data 3 the wall mode, data 4 the viewed level.
    static constexpr uint32_t kViewChangedMessage = 0xcb46c21d;
    // The messages after which the weather light is looked at again.
    static constexpr uint32_t kWeatherMessageA = 0x522ced95;
    static constexpr uint32_t kWeatherMessageB = 0xb23b7d6f;
    static constexpr uint32_t kWeatherMessageC = 0x8b;
    static constexpr uint32_t kWeatherMessageD = 0x323a2b18;

    struct Level {
        cRZAutoRefCount<nGZSceneGraph::cIShapeRefNode> mShapeRef; // +0x00
        cRZAutoRefCount<nGZSceneGraph::cIGeometryNode> mGeometry; // +0x04: mAwnings' geometry face
        cRZAutoRefCount<cIAwningGeometryNode> mAwnings;           // +0x08
        cRZAutoRefCount<nGZSceneGraph::cIShape> mShape;           // +0x0c
        bool mDirty = false;                                      // +0x10: needs a rebuild
    };

    cAwningManager();                    // 0x3335a0
    ~cAwningManager() noexcept override; // 0x3337e0 (deleting 0x333900)
    cAwningManager(const cAwningManager &) = delete;
    cAwningManager &operator=(const cAwningManager &) = delete;

    // 0x334310 (__cdecl): the COM director's factory.
    static cAwningManager *__cdecl Create();

    bool QueryInterface(uint32_t iid, void **out) override; // 0x334a40
    uint32_t AddRef() override { return ++mRefCount; }
    uint32_t Release() override; // 0x334ab0

    bool Init() override;
    bool Shutdown() override;
    // The levels dropped and the tile nodes' extensions forgotten.
    void Clear() override;
    // Once loaded, per changed level: its geometry rebuilt and its materials bound.
    void Update() override;
    // The lot's level range becomes [minLevel, maxLevel]: levels kept where the ranges overlap, others made or dropped.
    void SetLevels(int32_t minLevel, int32_t maxLevel) override;
    // The levels made from the world's level range.
    void Load() override;
    // The awnings on `tiles` of level index `level` brought up to date.
    void UpdateLevel(uint32_t level, const AwningCells *tiles) override;
    // Every level made again from the world's awnings; the manager is loaded afterwards.
    void RebuildAll() override;

    // 0x3341f0: the view and weather messages. Always false.
    bool DoMessage(void *message) override;

    // ---- helpers (no slots) ----
    // 0x333ef0: every level's shape ref node taken out of its frame (frames past the scene's last one skipped), then
    // the levels dropped.
    void DropLevels();
    // 0x333fc0 (ret 4): the entry of world level `level` given its shape ref node, shape and awning node.
    void CreateLevel(int32_t level);
    // 0x319f10 (ret 4): the entry of world level `level` (not checked).
    Level *LevelAt(int32_t level);
    // 0x3343f0 (ret 4): each part of the waiting tiles bound to its material, the render groups and its room's light;
    // then the waiting tiles are dropped.
    void BindLevelMaterials(uint32_t index);
    // 0x333920 (ret 4): the tile's node made from the world's awning on it, or removed when there is none.
    void PlaceTile(const AwningCell *tile);
    // 0x334ad0 (ret 4): the tile's node taken out of its level and its extension forgotten.
    void RemoveTile(const AwningCell *tile);
    // 0x335010 (ret 8): the level's shape ref hidden or shown.
    void SetLevelHidden(int32_t level, bool hidden);
    // 0x3350e0: the "WeatherLight" render group given to the outdoor awnings while it snows, taken away otherwise.
    void UpdateWeatherLight();

    std::deque<Level> mLevels;     // +0x08
    AwningCells mTiles;            // +0x1c
    bool mLoaded = false;          // +0x28
    MessageIdSet mMessageIds;      // +0x2c
    int32_t mMinLevel = 0;         // +0x34
    bool mInitialised = false;     // +0x38
    uint32_t mRefCount = 0;        // +0x3c
    std::map<AwningCell, cRZAutoRefCount<cIAwningDataExtension>, AwningTileLess> mExtensions; // +0x40
    bool mWeatherLit = false;      // +0x48
};

// The hook's entry point for the constructor; the factory is hooked directly (Create).
struct cAwningManagerAdapters {
    static cAwningManager *__fastcall Construct(void *memory, void *); // 0x3335a0
};

} // namespace nTSSG
