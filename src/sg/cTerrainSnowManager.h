#pragma once
// nTSSG::cTerrainSnowManager (lane 261212c, world-lot WL-4Sc): the lot's terrain and light-mapped snow manager.
// The scene graph system creates it (class 0x5224dfdf, interface 0x5224dfdb), calls Init to subscribe to weather
// messages and watch the "showSnowOnGround" setting, updates it every frame (rebuilding dirty snow geometry and
// binding materials), clears it on lot unload, and queries its terrain snow vertex grid for terrain overlays.
//
//   +0x00 cITerrainSnowManager face (12 slots, 0xdb8224)  +0x04 cIGZMessageTarget2 face (4 slots, 0xdb8258)
//   +0x08 mLightSnowLevels (deque<LightSnowLevel>, 0x14)  +0x1c mRefCount           +0x20 mInitialised
//   +0x24 mMinLevel        +0x28 mMessageIds              +0x30 mTerrainShapeRef    +0x34 mTerrainGeometry
//   +0x38 mTerrainSnow     +0x3c mTerrainShape            +0x40 mTerrainDirty
//
// Standalone shape: the factory (0x31b280), constructor (0x31a9c0), and class id getter (0x31b2e0) are hooked, so
// every manager carries our vtables and all slots, destructors, and private helpers are in effect through callers.
#include "gz/cIGZMessageTarget2.h"
#include "gz/cIGZUnknown.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/MessageIdSet.h"
#include "sg/cLightSnowGeometryNode.h"   // cILightSnowGeometryNode
#include "sg/cTerrainSnowGeometryNode.h" // cITerrainSnowGeometryNode, TerrainSnowVertex

#include <cstddef>
#include <cstdint>
#include <deque>

class cIGZString;

namespace nGZSceneGraph {
class cIGeometryNode;
class cIShape;
class cIShapeRefNode;
} // namespace nGZSceneGraph

namespace nTSSG {

// nTSSG::cITerrainSnowManager (interface id 0x5224dfdb; vtable 0xdb8224, 12 slots).
class cITerrainSnowManager : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0x5224dfdb;

    virtual bool Init() = 0;                                         // 3 (0x31b300)
    virtual bool Shutdown() = 0;                                     // 4 (0x31bb50)
    virtual void LoadTerrainSnow() = 0;                              // 5 (0x31aff0)
    virtual void LoadLightSnow() = 0;                                // 6 (0x31adb0)
    virtual void Clear() = 0;                                        // 7 (0x31bb80)
    virtual void Update() = 0;                                       // 8 (0x31b680)
    // 9 (0x31b2f0) eax-ignored: tail-calls cITerrainSnowGeometryNode::GetVertices (no return value).
    virtual void GetGrid(const TerrainSnowVertex **vertices, int32_t *columnStride, int32_t *rowStride) = 0;
    virtual void SetLevels(int32_t minLevel, int32_t maxLevel) = 0;  // 10 (0x31b780)
    virtual ~cITerrainSnowManager() = default;                       // 11 (0x31ab70)
};

class cTerrainSnowManager : public cITerrainSnowManager, public cIGZMessageTarget2 {
public:
    static constexpr size_t kSize = 0x44;
    static constexpr uint32_t kClassId = 0x5224dfdf;
    static constexpr uint32_t kMessageTargetIid = 0x452294aa;

    static constexpr uint32_t kWeatherMessageA = 0x522ced95;
    static constexpr uint32_t kWeatherMessageB = 0xb23b7d6f;
    static constexpr uint32_t kWeatherMessageC = 0x8b;
    static constexpr uint32_t kWeatherMessageD = 0x323a2b18;
    static constexpr uint32_t kShowSnowPropertyMessage = 0xf281925b;

    struct LightSnowLevel {
        cRZAutoRefCount<nGZSceneGraph::cIShapeRefNode> mShapeRef; // +0x00
        cRZAutoRefCount<nGZSceneGraph::cIGeometryNode> mGeometry; // +0x04
        cRZAutoRefCount<cILightSnowGeometryNode> mLightSnow;      // +0x08
        cRZAutoRefCount<nGZSceneGraph::cIShape> mShape;           // +0x0c
        bool mDirty = false;                                      // +0x10
    };

    cTerrainSnowManager();                    // 0x31a9c0
    ~cTerrainSnowManager() noexcept override; // 0x31aac0 (deleting 0x31ab70)
    cTerrainSnowManager(const cTerrainSnowManager &) = delete;
    cTerrainSnowManager &operator=(const cTerrainSnowManager &) = delete;

    // 0x31b280 (__cdecl): COM director factory.
    static cTerrainSnowManager *__cdecl Create();

    // cIGZUnknown (both faces share QueryInterface/AddRef/Release).
    bool QueryInterface(uint32_t iid, void **out) override; // 0x31b700 (+4 thunk 0x31b74d)
    uint32_t AddRef() override { return ++mRefCount; }      // 0x18e960 folded (+4 thunk 0x31ab90 folded); not hooked
    uint32_t Release() override;                            // 0x31b760 (+4 thunk 0x31b775)

    // cITerrainSnowManager slots 3..10.
    bool Init() override;                                                                                // 3 (0x31b300)
    bool Shutdown() override;                                                                            // 4 (0x31bb50)
    void LoadTerrainSnow() override;                                                                     // 5 (0x31aff0)
    void LoadLightSnow() override;                                                                       // 6 (0x31adb0)
    void Clear() override;                                                                               // 7 (0x31bb80)
    void Update() override;                                                                              // 8 (0x31b680)
    void GetGrid(const TerrainSnowVertex **vertices, int32_t *columnStride, int32_t *rowStride) override; // 9 (0x31b2f0)
    void SetLevels(int32_t minLevel, int32_t maxLevel) override;                                         // 10 (0x31b780)

    // cIGZMessageTarget2 slot 3 (0x31b190).
    bool DoMessage(void *message) override;

    // ---- helpers (no slots) ----
    // 0x31b660: returns the light-snow level entry at `level`.
    LightSnowLevel &LevelAt(int32_t level);
    // 0x31acf0: removes each light-snow shape ref node from its scene frame and clears mLightSnowLevels.
    void ClearLightSnowLevels();
    // 0x31ae50: creates shape ref, shape, and cLightSnowGeometryNode for `level`, generates it, and marks it dirty.
    void CreateLightSnowLevel(int32_t level);
    // 0x31b3e0: binds "TerrainSnowMaterial" to all named subsets of mTerrainGeometry on mTerrainShape.
    void BindTerrainSnowMaterials();
    // 0x31b400: binds "RoadSnowMaterial" or "LightSnowMaterial_<page>" to each subset of `level`'s light-snow node.
    void BindLightSnowMaterials(int32_t level);
    // 0x31aba0 (__cdecl): formats "LightSnowMaterial_<page>" into `outName`, cloning and registering it if unloaded.
    static void __cdecl EnsureLightSnowMaterial(int32_t page, cIGZString *outName);
    // 0x31bd30: refreshes light snow, heavy terrain snow, "useSnowForShadows", and wall snow height from weather info.
    void UpdateSnow();

    std::deque<LightSnowLevel> mLightSnowLevels;                     // +0x08
    uint32_t mRefCount = 0;                                          // +0x1c
    bool mInitialised = false;                                       // +0x20
    int32_t mMinLevel = 0;                                           // +0x24
    MessageIdSet mMessageIds;                                        // +0x28
    cRZAutoRefCount<nGZSceneGraph::cIShapeRefNode> mTerrainShapeRef; // +0x30
    cRZAutoRefCount<nGZSceneGraph::cIGeometryNode> mTerrainGeometry; // +0x34
    cRZAutoRefCount<cITerrainSnowGeometryNode> mTerrainSnow;         // +0x38
    cRZAutoRefCount<nGZSceneGraph::cIShape> mTerrainShape;           // +0x3c
    bool mTerrainDirty = false;                                      // +0x40
};

// 0x31b2e0 (__cdecl): returns cTerrainSnowManager::kClassId (0x5224dfdf).
uint32_t __cdecl TerrainSnowManagerClassId();

// Hook entry point for the constructor; Create and TerrainSnowManagerClassId are hooked directly.
struct cTerrainSnowManagerAdapters {
    static cTerrainSnowManager *__fastcall Construct(void *memory, void *); // 0x31a9c0
};

} // namespace nTSSG
