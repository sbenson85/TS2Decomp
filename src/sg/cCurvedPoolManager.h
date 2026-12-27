#pragma once
// nTSSG::cCurvedPoolManager (lane 261207b, world-lot WL-B2a): the lot's curved pools. The scene graph system
// (cTSSGSystem, its +0xec; class 0xd16de942, iid 0xd16de93f) makes it. Each curved pool becomes parts of the one curved
// pool geometry node (sg/cCurvedPoolGeometryNode.h), drawn through a shape in a shape ref node of the scene's frame -1,
// plus one scene node per pool for its wall.
//
//   +0x00 the cICurvedPoolManager face (vtable 0xdb8b88, 13 slots), +0x04 the cIGZMessageTarget2 face (0xdb8bc0)
//   +0x08 a word no body writes or reads (its first byte is cleared by the original's constructor)
//   +0x0c the message ids, +0x14 Init done, +0x18 the count
//   +0x1c the shape ref node, +0x20 the pool node's geometry face, +0x24 the pool node, +0x28 the shape
//   +0x2c the wall extensions by pool, +0x34 the pools by wall segment
//   +0x3c wall patterns waiting, +0x44 wall mask flags waiting, +0x4c the materials bound by subset
//   +0x54 the pools, +0x5c the node needs a rebuild
//
// Standalone shape: the factory 0x32b8d0 is the constructor's only caller, and the vtables are referenced only by the
// constructor and the destructor. Both are hooked, so every manager carries our vtables and its slots, DoMessage, the
// helpers and the destructors are in effect through callers. Init and Shutdown (0x32b940, 0x32c8c0) are the image's one
// copy shared with cTerrainCutoutObjectManager and AddRef (0x165e30) a library one: none is hooked here.
#include "gz/cIGZMessageTarget2.h"
#include "gz/cIGZUnknown.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/MessageIdSet.h"
#include "rz/cRZString.h"
#include "sg/cCurvedPoolGeometryNode.h"
#include "sg/cExtension.h"

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <map>
#include <set>

namespace nGZSceneGraph {
class cICompositionTreeNode;
class cIGeometryNode;
class cIShape;
class cIShapeRefNode;
} // namespace nGZSceneGraph

namespace nTSSG {

// The face of a pool's wall extension that the manager keeps (cICurvedPoolDataExtension, iid 0xd181a9c0).
class cICurvedPoolWall : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0xd181a9c0;
    virtual nGZSceneGraph::cIExtension *AsExtension() = 0;                                             // 3
    // 4 (ret 4): the wall's segment into `segment`; returns the scene node added for it (null when none).
    virtual nGZSceneGraph::cICompositionTreeNode *GetWall(WallSegment *segment) = 0;
    // 5 (ret 8): stores the wall's segment and scene node (uncounted).
    virtual void SetWall(const WallSegment &segment, nGZSceneGraph::cICompositionTreeNode *node) = 0;
};

#pragma warning(push)
#pragma warning(disable : 4250) // cExtension's bodies override cIExtension's slots through the virtual base
class cCurvedPoolDataExtension : public nGZSceneGraph::cExtension, public cICurvedPoolWall {
public:
    cCurvedPoolDataExtension() = default;
    cCurvedPoolDataExtension(const cCurvedPoolDataExtension &) = delete;
    cCurvedPoolDataExtension &operator=(const cCurvedPoolDataExtension &) = delete;
    ~cCurvedPoolDataExtension() override = default; // deleting 0x32adb0

    bool QueryInterface(uint32_t iid, void **out) override; // 0x32c520
    uint32_t AddRef() override { return cExtension::AddRef(); }
    uint32_t Release() override { return cExtension::Release(); }

    // ---- cICurvedPoolWall (+0x18) ----
    nGZSceneGraph::cIExtension *AsExtension() override { return this; }
    nGZSceneGraph::cICompositionTreeNode *GetWall(WallSegment *segment) override;
    void SetWall(const WallSegment &segment, nGZSceneGraph::cICompositionTreeNode *node) override;

    // ---- cIExtension ----
    nGZSceneGraph::cIExtension *Clone() override; // 15: no copy (folded 0x6c6b0)
    bool IsKindOf(uint32_t iid) override;         // 23: 0x32c8e7
    bool IsPersistent() override;                 // 24: not written with the node (folded 0x147480)
    const char *GetTypeName() override;           // 25: 0x32b8b8

    WallSegment mSegment{{-1.0f, -1.0f, 0}, {-1.0f, -1.0f, 0}}; // +0x1c
    nGZSceneGraph::cICompositionTreeNode *mNode = nullptr;      // +0x34 uncounted
};
#pragma warning(pop)

// nTSSG::cICurvedPoolManager (interface id 0xd16de93f; names ours).
class cICurvedPoolManager : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0xd16de93f;

    virtual bool Init() = 0;      // 3 (shared 0x32b940)
    virtual bool Shutdown() = 0;  // 4 (shared 0x32c8c0)
    virtual void Clear() = 0;     // 5 (0x32c910): the lot cleared
    virtual void Update() = 0;    // 6 (0x32be60): every frame
    virtual void Load() = 0;      // 7 (0x32b500): the scene made, once, before its first frame
    virtual void LoadPools() = 0; // 8 (0x32bc60): every curved pool of the lot added
    // 9 (0x32c850, ret 8): for a curved pool's wall (level below 0), the pattern applied at the next Update; true.
    virtual bool SetWallPattern(const uint32_t *patternId, const WallSegment *segment) = 0;
    // 10 (0x32c720, ret 8): likewise whether the wall is highlighted
    // (cIWallManager::BuildWallMaterial's `highlight`); true.
    virtual bool SetWallMaskFlag(const WallSegment *segment, bool flag) = 0;
    virtual ~cICurvedPoolManager() = default; // 11 (deleting destructor 0x32ae00)
    virtual void CreateScene() = 0;           // 12 (0x32b380)
};

class cCurvedPoolManager : public cICurvedPoolManager, public cIGZMessageTarget2 {
public:
    static constexpr size_t kSize = 0x60;
    static constexpr uint32_t kClassId = 0xd16de942;
    static constexpr uint32_t kMessageTargetIid = 0x452294aa;
    static constexpr uint32_t kPoolAddedMessage = 0xec910cbc;   // its first data word the pool id
    static constexpr uint32_t kPoolRemovedMessage = 0xec910cc2; // likewise
    static constexpr uint32_t kWallPatternMessage = 0x2b4cf31e; // carries nTSWorld::cWallPatternChange

    struct SubsetNameLess {
        bool operator()(const cRZString &a, const cRZString &b) const { return _stricmp(a.ToChar(), b.ToChar()) < 0; }
    };

    cCurvedPoolManager();                    // 0x32a960
    ~cCurvedPoolManager() noexcept override; // 0x32abe0 (deleting 0x32ae00)
    cCurvedPoolManager(const cCurvedPoolManager &) = delete;
    cCurvedPoolManager &operator=(const cCurvedPoolManager &) = delete;

    // 0x32b8d0 (__cdecl): the factory: a new manager, uncounted (null when new failed).
    static cCurvedPoolManager *__cdecl Create();

    // ---- cIGZUnknown (both faces) ----
    bool QueryInterface(uint32_t iid, void **out) override; // 0x32c570; +4 thunk 0x32c5bd
    uint32_t AddRef() override { return ++mRefCount; }      // library body 0x165e30; +4 0x165e38
    uint32_t Release() override;                            // 0x32c5d0; +4 thunk 0x32c5e5

    // ---- cICurvedPoolManager ----
    bool Init() override;
    bool Shutdown() override;
    // The shape ref node taken out of the scene (only while the scene's first frame is -1), the pools' walls and
    // materials and the waiting patterns dropped, then the node, geometry face, pool node and shape released. The
    // waiting mask flags and the pool ids stay.
    void Clear() override;
    // With a rebuild pending, the geometry rebuilt and the materials applied. Then the waiting patterns and mask flags
    // bound to their walls' subsets.
    void Update() override;
    void Load() override;
    void LoadPools() override;
    bool SetWallPattern(const uint32_t *patternId, const WallSegment *segment) override;
    bool SetWallMaskFlag(const WallSegment *segment, bool flag) override;
    // The shape ref node and shape made, the shape added to the node, the node to the scene's frame -1, its flags 0x80;
    // the pool node made and its geometry face added to the shape.
    void CreateScene() override;

    // ---- cIGZMessageTarget2 (+4) ----
    bool DoMessage(void *message) override; // 0x32b5a0: the three messages; always false

    // ---- helpers (thiscall, no slots) ----
    // 0x32b970: every pool's subsets bound to their materials and put in their render groups.
    void ApplyMaterials();
    // 0x32c5f0 (ret 4): pool `id`'s wall node taken from the shape ref node and its extension dropped; false when the
    // pool has none or its extension has no node.
    bool RemoveWall(int32_t id);
    // 0x32ae20: pool `id`'s wall extension made, added to the scene and filed in mWalls and mPoolByWall.
    void CreateWall(int32_t id);

    bool mUnidentified08 = false;                                // +0x08 UNKNOWN: cleared, never read
    MessageIdSet mMessageIds;                                    // +0x0c
    bool mInitialised = false;                                   // +0x14
    uint32_t mRefCount = 0;                                      // +0x18
    cRZAutoRefCount<nGZSceneGraph::cIShapeRefNode> mShapeRef;    // +0x1c class 0x65245517
    cRZAutoRefCount<nGZSceneGraph::cIGeometryNode> mGeometry;    // +0x20 mNode's geometry face
    cRZAutoRefCount<cICurvedPoolGeometryNode> mNode;             // +0x24 class 0x916df106
    cRZAutoRefCount<nGZSceneGraph::cIShape> mShape;              // +0x28 class 0xfc6eb1f7
    std::map<int32_t, cRZAutoRefCount<cICurvedPoolWall>> mWalls; // +0x2c pool id -> extension
    std::map<WallSegment, int32_t, CurvedWallSegmentLess> mPoolByWall;       // +0x34
    std::map<WallSegment, const char *, CurvedWallSegmentLess> mPendingPatterns; // +0x3c
    std::map<WallSegment, bool, CurvedWallSegmentLess> mPendingMaskFlags;    // +0x44
    std::map<cRZString, cRZString, SubsetNameLess> mSubsetMaterials;         // +0x4c subset -> material
    std::set<int32_t> mPools;                                                // +0x54
    bool mDirty = false;                                                     // +0x5c
};

struct cCurvedPoolManagerAdapters {
    static cCurvedPoolManager *__fastcall Construct(void *memory, void *);            // 0x32a960
    static void __fastcall CreateWall(cCurvedPoolManager *self, void *, int32_t id);  // 0x32ae20
};

} // namespace nTSSG
