#pragma once
// nTSSG::cRugManager (lane 261207a, world-lot WL-B1a): the lot's rugs. The scene graph system makes it, Inits it, calls
// Load when a lot's scene is built, Update every frame and Clear when the lot goes. It keeps one rug geometry node
// (sg/cRugGeometryNode.h) per lot level, each drawn through a shape in a shape ref node of that level's scene frame.
// Rug objects arrive as messages; Update rebuilds the nodes that changed and gives every part its material.
//
//   +0x00 the cIRugManager face (vtable 0xdb817c, 11 slots)   +0x04 the cIGZMessageTarget2 face (0xdb81ac)
//   +0x08 the levels (a deque, lowest first)                  +0x1c level index -> object waiting for materials
//   +0x24 material name -> object id                          +0x2c object id -> material name
//   +0x34 the message ids   +0x3c the lowest level   +0x40 Init done   +0x44 the count
//
// Standalone shape, as cTerrainCutoutObjectManager: the factory 0x319290 and the constructor 0x318830 are hooked, so
// every manager carries our vtables and the rest, Init, Shutdown and AddRef included, is in effect through callers.
#include "gz/cIGZMessageTarget2.h"
#include "gz/cIGZUnknown.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/MessageIdSet.h"
#include "sg/cRugGeometryNode.h"

#include <cstddef>
#include <cstdint>
#include <deque>
#include <map>
#include <string>

class cRZString;
namespace nGZSceneGraph {
class cIGeometryNode;
class cIShape;
class cIShapeRefNode;
} // namespace nGZSceneGraph

namespace ifaces {
class cTSObject;
}

namespace nTSSG {

// nTSSG::cIRugManager (interface id 0xef5e4e95; method names ours).
class cIRugManager : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0xef5e4e95;

    virtual bool Init() = 0;     // 3: the message ids subscribed for the +4 face; true
    virtual bool Shutdown() = 0; // 4: after Init, the ids unsubscribed; true
    virtual void Clear() = 0;    // 5 (0x31a440)
    virtual void Update() = 0;   // 6 (0x319cf0)
    virtual void SetLevels(int32_t minLevel, int32_t maxLevel) = 0; // 7 (0x319f80)
    virtual void Load() = 0;                                        // 8 (0x318e20)
    virtual ifaces::cTSObject *FindObjectByName(const char *material) = 0; // 9 (0x319c20)
    virtual ~cIRugManager() = default;                              // 10 (deleting destructor 0x318b60)
};

class cRugManager : public cIRugManager, public cIGZMessageTarget2 {
public:
    static constexpr size_t kSize = 0x48;
    static constexpr uint32_t kMessageTargetIid = 0x452294aa;
    // The messages; each carries the rug object (a cTSObject).
    static constexpr uint32_t kRugAddedMessage = 0xaf6129b0;
    static constexpr uint32_t kRugRemovedMessage = 0xaf6129c0;
    static constexpr uint32_t kRugChangedMessage = 0xcf6fb24c;

    struct Level {
        cRZAutoRefCount<nGZSceneGraph::cIShapeRefNode> mShapeRef; // +0x00
        cRZAutoRefCount<nGZSceneGraph::cIGeometryNode> mGeometry; // +0x04: mRugs' geometry face
        cRZAutoRefCount<cIRugGeometryNode> mRugs;                 // +0x08
        cRZAutoRefCount<nGZSceneGraph::cIShape> mShape;           // +0x0c
        bool mDirty = false;                                      // +0x10: needs a rebuild
    };

    cRugManager();                    // 0x318830
    ~cRugManager() noexcept override; // 0x318ad0 (deleting 0x318b60)
    cRugManager(const cRugManager &) = delete;
    cRugManager &operator=(const cRugManager &) = delete;

    // 0x319290 (__cdecl): the COM director's factory.
    static cRugManager *__cdecl Create();

    bool QueryInterface(uint32_t iid, void **out) override; // 0x319e90
    uint32_t AddRef() override { return ++mRefCount; }
    uint32_t Release() override; // 0x319ef0

    bool Init() override;
    bool Shutdown() override;
    // Every level's shape ref node taken out of its frame (frames past the scene's last one skipped); everything emptied.
    void Clear() override;
    // Per changed level: its geometry rebuilt, its waiting objects' materials bound.
    void Update() override;
    // The lot's level range becomes [minLevel, maxLevel]: levels kept where the ranges overlap, others made or dropped.
    // maxLevel must not be below minLevel (not checked).
    void SetLevels(int32_t minLevel, int32_t maxLevel) override;
    // The levels made from the world's level range.
    void Load() override;
    // The object a rug material was made for: the object table's slot 30 answer for its id; 0 when no object has it.
    ifaces::cTSObject *FindObjectByName(const char *material) override;

    // 0x319040: the three messages. Always false.
    bool DoMessage(void *message) override;

    // ---- helpers (no slots) ----
    // 0x318ec0 (thiscall, ret 4): the entry of world level `level` given its shape ref node, shape and rug node.
    void CreateLevel(int32_t level);
    // 0x319330 (thiscall, ret 4): for the objects waiting on level index `index`, each of their parts bound to its rug
    // material and the render groups; then they are dropped from the waiting list.
    void BindLevelMaterials(uint32_t index);

    std::deque<Level> mLevels;                                          // +0x08
    std::multimap<uint32_t, cRZAutoRefCount<cIGZUnknown>> mPending;     // +0x1c
    std::map<std::string, int32_t, cGeometryNameLess> mObjectByName;    // +0x24, ordered without case
    std::map<uint32_t, std::string> mNameByObject;                      // +0x2c: ids sign-extended, ordered unsigned
    MessageIdSet mMessageIds;                                           // +0x34
    int32_t mMinLevel = 0;                                              // +0x3c
    bool mInitialised = false;                                          // +0x40
    uint32_t mRefCount = 0;                                             // +0x44

private:
    // 0x318d00: Clear's body: each level's shape ref out of its scene frame, then the levels, the waiting objects and
    // the material names dropped.
    void ClearLevels();
    void ForgetObjectName(uint32_t id);
};

// The hook's entry point for the constructor; the factory is hooked directly (Create).
struct cRugManagerAdapters {
    static cRugManager *__fastcall Construct(void *memory, void *); // 0x318830
};

} // namespace nTSSG
