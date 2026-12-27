#pragma once
// nTSSG::cTerrainCutoutObjectManager (lane 261206z, world-lot WL-1): the lot's terrain cutouts. The scene graph system
// (cTSSGSystem, its +0xf8; class 0x31884107, iid 0x31884104) makes it, Inits it, and calls Load when a lot's scene is
// built, Update every frame and Clear when the lot goes. Objects that cut the terrain arrive as messages: each one's
// "dirtPileMask_root_trans_shpe" mask becomes a part of the one cutout geometry node (sg/
// cTerrainCutoutObjectGeometryNode.h), drawn through a shape in a shape ref node of the scene's frame 0.
//
//   +0x00 the cITerrainCutoutObjectManager face (vtable 0xdb8f44, 9 slots)
//   +0x04 the cIGZMessageTarget2 face (vtable 0xdb8f6c)
//   +0x08 a word no body writes or reads
//   +0x0c the message ids, +0x14 Init done, +0x18 the count
//   +0x1c the shape ref node, +0x20 the cutout node's geometry face, +0x24 the cutout node, +0x28 the shape
//   +0x2c the objects to bind (counted), +0x38 the node needs a rebuild
//
// Standalone shape: the factory 0x32ed60 (registered with the COM director by address) is the constructor's only
// caller, and the vtables are referenced only by the constructor and the destructor. Both the factory and the
// constructor are hooked, so every manager carries our vtables and its slots, DoMessage, the helper and the destructors
// are in effect through callers (the originals unreachable, trapped). Init and Shutdown (slots 3, 4) are bodies the image shares with cCurvedPoolManager
// (0x32b940, 0x32c8c0) and AddRef (0x165e30) a library one: none is hooked, ours run through our vtables.
#include "gz/cIGZMessageTarget2.h"
#include "gz/cIGZUnknown.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/MessageIdSet.h"
#include "sg/cTerrainCutoutObjectGeometryNode.h"

#include <cstddef>
#include <cstdint>
#include <vector>

namespace nGZSceneGraph {
class cIGeometryNode;
class cIShape;
class cIShapeRefNode;
} // namespace nGZSceneGraph

namespace nTSSG {

// nTSSG::cITerrainCutoutObjectManager (interface id 0x31884104; names ours, from the callers in cTSSGSystem).
class cITerrainCutoutObjectManager : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0x31884104;

    virtual bool Init() = 0;     // 3 (shared 0x32b940): the message ids subscribed for the +4 face; true
    virtual bool Shutdown() = 0; // 4 (shared 0x32c8c0): after Init, the ids unsubscribed; true
    virtual void Clear() = 0;    // 5 (0x32f180): the lot cleared (cTSSGSystem's lot teardown)
    virtual void Update() = 0;   // 6 (0x32efa0): every frame
    virtual void Load() = 0;     // 7 (0x32e9d0): the lot's scene built (load, and a lot message)
    virtual ~cITerrainCutoutObjectManager() = default; // 8 (deleting destructor 0x32e9b0)
};

class cTerrainCutoutObjectManager : public cITerrainCutoutObjectManager, public cIGZMessageTarget2 {
public:
    static constexpr size_t kSize = 0x3c;
    static constexpr uint32_t kClassId = 0x31884107;
    static constexpr uint32_t kMessageTargetIid = 0x452294aa;
    // The three messages it takes; each carries an object id in its first data word.
    static constexpr uint32_t kCutoutAddedMessage = 0x118853d5;   // a cutout object placed: its mask added
    static constexpr uint32_t kCutoutRemovedMessage = 0x118853d9; // its mask removed
    static constexpr uint32_t kCutoutChangedMessage = 0x318853dc; // its materials bound again at the next Update
    // Update's message per bound object (its object id in the first data word).
    static constexpr uint32_t kCutoutBoundMessage = 0x118ad189;
    // An object is a cutout when its attribute 0x3b, the object type, is 0x9c.
    static constexpr uint32_t kCutoutAttribute = 0x3b;
    static constexpr uint16_t kCutoutKind = 0x9c;
    // UNKNOWN: which game options these bits of the application's option mask are (appinit::HasOptionBits; cTerrain
    // tests the same two). The masks are taken when either is set.
    static constexpr uint32_t kCutoutOptionA = 6;
    static constexpr uint32_t kCutoutOptionB = 10;

    cTerrainCutoutObjectManager();                    // 0x32e850
    ~cTerrainCutoutObjectManager() noexcept override; // 0x32e910 (deleting 0x32e9b0)
    cTerrainCutoutObjectManager(const cTerrainCutoutObjectManager &) = delete;
    cTerrainCutoutObjectManager &operator=(const cTerrainCutoutObjectManager &) = delete;

    // 0x32ed60 (__cdecl): the COM director's factory: a new manager, uncounted (null when new failed).
    static cTerrainCutoutObjectManager *__cdecl Create();

    // ---- cIGZUnknown (both faces) ----
    bool QueryInterface(uint32_t iid, void **out) override; // 0x32f100; +4 thunk 0x32f14d
    uint32_t AddRef() override { return ++mRefCount; }      // library body 0x165e30; +4 0x165e38
    uint32_t Release() override;                            // 0x32f160; +4 thunk 0x32f175

    // ---- cITerrainCutoutObjectManager ----
    bool Init() override;
    bool Shutdown() override;
    // The shape ref node taken out of the scene's frame 0 (when there is a scene manager), then the node, the geometry
    // face, the cutout node and the shape released in that order; no rebuild pending. The objects stay.
    void Clear() override;
    // With a rebuild pending, the cutout node rebuilt. With objects waiting: their materials bound (BindMaterials);
    // with a rebuild pending also a kCutoutBoundMessage sent per object (its id); then all of them released.
    void Update() override;
    // Before the scene's first frame and only once: the shape ref node and shape made, the shape added to the node, the
    // node to the scene's frame 0, its flags 0x80; the cutout node made and its geometry face added to the shape.
    void Load() override;

    // ---- cIGZMessageTarget2 (+4) ----
    // 0x32eb70: the three cutout messages (a standard message's type; its first data word the object id, looked up in
    // the object table). Always false.
    bool DoMessage(void *message) override;

    // ---- the helper (thiscall, no slot) ----
    // 0x32edd0: per waiting object, its subset names asked of the cutout node into one list kept across the objects,
    // then every entry of the list bound: the material "dirtPileMask_<attribute 0>" to the entry's name, and the entry's
    // name to the "Practical" render group.
    void BindMaterials();

    uint32_t mUnidentified08;                                    // +0x08 UNKNOWN: never written or read
    MessageIdSet mMessageIds;                                    // +0x0c the three cutout messages
    bool mInitialised = false;                                   // +0x14 Init sets, Shutdown clears
    uint32_t mRefCount = 0;                                      // +0x18
    cRZAutoRefCount<nGZSceneGraph::cIShapeRefNode> mShapeRef;    // +0x1c class 0x65245517
    cRZAutoRefCount<nGZSceneGraph::cIGeometryNode> mGeometry;    // +0x20 mCutout's geometry face
    cRZAutoRefCount<cITerrainCutoutObjectGeometryNode> mCutout;  // +0x24 class 0x71883050
    cRZAutoRefCount<nGZSceneGraph::cIShape> mShape;              // +0x28 class 0xfc6eb1f7
    std::vector<cRZAutoRefCount<cIGZUnknown>> mObjects;          // +0x2c objects (ifaces::cTSObject) to bind
    bool mDirty = false;                                         // +0x38 the node needs a rebuild
};

// The hook's entry point for the constructor (placement new of ours); the factory is hooked directly (Create).
struct cTerrainCutoutObjectManagerAdapters {
    static cTerrainCutoutObjectManager *__fastcall Construct(void *memory, void *); // 0x32e850
};

} // namespace nTSSG
