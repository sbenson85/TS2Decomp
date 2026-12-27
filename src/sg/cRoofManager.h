#pragma once
// nTSSG::cRoofManager (lane 261208x, world-lot WL-R1): the lot's roofs in the scene graph, the sibling of
// cAwningManager. The scene graph system makes it, Inits it, calls ResetLevels / SetLevels with the lot's size and level
// range and Load when a lot's scene is built, and Clear when the lot goes. Per lot level it keeps a composition node in
// that level's scene frame with a shape ref node under it; each roof of the world's roof layer is a scene roof object
// (cISGRoof) under its id, and while it snows heavily a second, snow covered one under id + kSnowRoofIdBase. The roof
// types' face builders ask it for the level's shape ref node (GetLevelNode) and for the noise.
//
//   +0x00 the cIRoofManager face (16 slots)   +0x04 the cIGZMessageTarget2 face
//   +0x08 the count   +0x0c the message ids   +0x14 id -> roof   +0x34 the levels' shape ref nodes
//   +0x48 the levels' frame nodes   +0x5c the noise   +0x60 the world's roof layer   +0x64 the lowest level
//
// Standalone shape, as cAwningManager: the factory 0x313030 and the constructor 0x3115a0 are hooked, so every manager
// carries our vtables and the rest is in effect through callers.
#include "gz/cIGZMessageTarget2.h"
#include "gz/cIGZUnknown.h"
#include "gz/cRZAutoRefCount.h"
#include "numerics/PerlinNoise.h"
#include "rz/MessageIdSet.h"
#include "sg/cBaseSGRoof.h"

#include <cstddef>
#include <cstdint>
#include <deque>
#include <unordered_map>

namespace nGZSceneGraph {
class cICompositionTreeNode;
class cIGeometryNode;
class cIShapeRefNode;
} // namespace nGZSceneGraph

namespace nTSWorld {
class cIWorldRoof;
struct tRoofCorner;
} // namespace nTSWorld

namespace nTSSG {

using cISGRoof = cBaseSGRoof;

// nTSSG::cIRoofManager (interface id 0x0b940c0e; method names ours).
class cIRoofManager : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0x0b940c0e;

    virtual bool Init() = 0;     // 3 (0x3130d0)
    virtual bool Shutdown() = 0; // 4 (0x313c10)
    virtual void Clear() = 0;    // 5 (0x313c40)
    virtual void Load() = 0;     // 6 (0x313130)
    virtual void SetLevels(int32_t minLevel, int32_t maxLevel) = 0;       // 7 (0x313720)
    virtual void ResetLevels(int32_t sizeX, int32_t sizeY) = 0;           // 8 (0x3139e0)
    virtual nGZSceneGraph::cIShapeRefNode *GetLevelNode(int32_t level) = 0; // 9 (0x313be0): not counted
    virtual int32_t FindRoofId(nGZSceneGraph::cIGeometryNode *node) = 0;  // 10 (0x313640): -1 when no roof has it
    virtual nGZNumerics::cIPerlinNoise *GetNoise() = 0;                   // 11: not counted
    virtual ~cIRoofManager() = default;                                   // 12 (deleting destructor 0x3118a0)
    // 13 (0x3118c0): the roof of `type` between the corners made, built and kept under `id`.
    virtual void AddRoof(uint32_t id, const nTSWorld::tRoofCorner *corner0, const nTSWorld::tRoofCorner *corner1,
                         int32_t type) = 0;
    virtual bool RemoveRoof(int32_t id) = 0;  // 14 (0x313490): whether there was one
    virtual bool RebuildRoof(int32_t id) = 0; // 15 (0x313d30): the roof and its snow roof; whether the roof exists
};

class cRoofManager : public cIRoofManager, public cIGZMessageTarget2 {
public:
    static constexpr size_t kSize = 0x6c;
    static constexpr uint32_t kClassId = 0x2b940c24;
    static constexpr int32_t kSnowRoofIdBase = 100000;
    // The messages after which the snow roofs are looked at again.
    static constexpr uint32_t kWeatherMessageA = 0x522ced95;
    static constexpr uint32_t kWeatherMessageB = 0xb23b7d6f;
    static constexpr uint32_t kWeatherMessageC = 0x8b;
    static constexpr uint32_t kWeatherMessageD = 0x323a2b18;

    using Roofs = std::unordered_map<int32_t, cRZAutoRefCount<cISGRoof>>;

    cRoofManager();                    // 0x3115a0
    ~cRoofManager() noexcept override; // 0x3117f0 (deleting 0x3118a0)
    cRoofManager(const cRoofManager &) = delete;
    cRoofManager &operator=(const cRoofManager &) = delete;

    // 0x313030 (__cdecl): the COM director's factory.
    static cRoofManager *__cdecl Create();
    // 0x313090 (__cdecl): the class id the director registers the factory under.
    static uint32_t __cdecl ClassId();

    bool QueryInterface(uint32_t iid, void **out) override; // 0x3132c0
    uint32_t AddRef() override { return ++mRefCount; }
    uint32_t Release() override;

    // The message ids subscribed for the +4 face and the noise made and seeded; true.
    bool Init() override;
    // The ids unsubscribed and the levels' frame nodes dropped; true.
    bool Shutdown() override;
    // The roofs, the shape ref nodes and the frame nodes (taken out of their frames) dropped.
    void Clear() override;
    // A shape ref node per level of the world, the roof pattern's materials and every roof of the world.
    void Load() override;
    // The lot's level range becomes [minLevel, maxLevel]: levels kept where the ranges overlap, others made or dropped.
    void SetLevels(int32_t minLevel, int32_t maxLevel) override;
    // Room for the world's levels and a fresh node in every scene frame. The size is not used.
    void ResetLevels(int32_t sizeX, int32_t sizeY) override;
    nGZSceneGraph::cIShapeRefNode *GetLevelNode(int32_t level) override;
    int32_t FindRoofId(nGZSceneGraph::cIGeometryNode *node) override;
    nGZNumerics::cIPerlinNoise *GetNoise() override { return mNoise.Get(); }
    void AddRoof(uint32_t id, const nTSWorld::tRoofCorner *corner0, const nTSWorld::tRoofCorner *corner1,
                 int32_t type) override;
    bool RemoveRoof(int32_t id) override;
    bool RebuildRoof(int32_t id) override;

    // 0x312ce0: the world's roof messages and the weather messages.
    bool DoMessage(void *message) override;

    // ---- helpers (no slots) ----
    // 0x311f40 (ret 0x10): the snow roof matching a roof of `type`, kept under id + kSnowRoofIdBase.
    void AddSnowRoof(uint32_t id, const nTSWorld::tRoofCorner *corner0, const nTSWorld::tRoofCorner *corner1,
                     int32_t type);
    // 0x311f10 / 0x312560 (ret 4): the world's roof `id` added (AddRoof) or given its snow roof (AddSnowRoof).
    void AddWorldRoof(int32_t id);
    void AddWorldSnowRoof(int32_t id);
    // 0x312590: a snow roof for every roof of the world.
    void BuildSnowRoofs();
    // 0x312690: every frame node's children removed.
    void EmptyLevelNodes();
    // 0x3128c0: the frame nodes replaced by one new node for each of the scene's frames.
    void RemakeFrameNodes();
    // 0x312710 (ret 8): a frame node for world level `level`, at the back or the front, with its shape ref node.
    void CreateLevel(bool back, int32_t level);
    // 0x312ae0 (ret 4): the shape ref node of world level `level` made under its frame node.
    void AddLevelShape(int32_t level);
    // 0x3130a0 / 0x313510: whether there are snow roofs; the snow roofs detached and forgotten.
    bool HasSnowRoofs() const;
    void RemoveSnowRoofs();
    // 0x313320: every roof detached and forgotten.
    void ClearRoofs();
    // 0x313350 (ret 4): the last or first level's two nodes dropped.
    void PopLevel(bool back);
    // 0x313b10 (ret 4): the roof materials given the textures of the catalogue's roof pattern `key`; false without one.
    bool ApplyRoofPattern(uint32_t key);
    // 0x313e00: the snow roofs made again: present only under heavy snow in the toolbar's panel mode 2.
    void UpdateSnow();

    uint32_t mRefCount = 0;                                                     // +0x08
    MessageIdSet mMessageIds;                                                   // +0x0c
    Roofs mRoofs;                                                               // +0x14
    std::deque<cRZAutoRefCount<nGZSceneGraph::cIShapeRefNode>> mShapeRefs;      // +0x34
    std::deque<cRZAutoRefCount<nGZSceneGraph::cICompositionTreeNode>> mFrameNodes; // +0x48
    cRZAutoRefCount<nGZNumerics::cIPerlinNoise> mNoise;                         // +0x5c
    nTSWorld::cIWorldRoof *mWorldRoof = nullptr;                                // +0x60: not counted
    int32_t mMinLevel = 0;                                                      // +0x64
    // +0x68: set by Load (0x313130) and by DoMessage (0x312ce0) after the roofs added, removed and refresh messages; the
    // class never reads or clears it.
    bool mRoofsChanged = false;
};

// 0x313690 (__cdecl): sets flag 10 of the tree under `node`, and the bound flag when it has one, to `value`. The
// caller defines what it means: the roof manager passes its visibility, cAwningManager its hidden state.
void __cdecl SetTreeFlag10(cIGZUnknown *node, bool value);

// The hook's entry point for the constructor; the factory and the class id are hooked directly.
struct cRoofManagerAdapters {
    static cRoofManager *__fastcall Construct(void *memory, void *); // 0x3115a0
};

// 0x311420 (__cdecl): packs an object pointer and an 8-byte member-function pointer {code, thisDelta} into `out`
// (leaving +0x04 untouched) and returns `out`.
struct BoundRoofMemberFunc {
    void *mObject;      // +0x00
    uint32_t mPad;      // +0x04 (untouched by BindRoofMemberFunc)
    void *mCode;        // +0x08
    int32_t mThisDelta; // +0x0c
};
static_assert(sizeof(BoundRoofMemberFunc) == 0x10, "BoundRoofMemberFunc size");
BoundRoofMemberFunc *__cdecl BindRoofMemberFunc(BoundRoofMemberFunc *out, void *object, void *code, int32_t thisDelta);

} // namespace nTSSG
