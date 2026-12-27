#pragma once
// nTSSG::cPoolManager (lane 261207h, world-lot WL-B2b): the lot's straight pools. The one pool geometry node
// (sg/cPoolGeometryNode.h) is drawn through a shape in a shape ref node of the scene. With shaders and caustics on, an
// extra viewer renders the water's caustics from the sun into a texture, and a lot above ground level gets a viewer for
// the water's reflections. Class 0xac7486ae; method names are ours.
//
//   +0x00 the cIPoolManager face (vtable 0xdb7a4c, 11 slots), +0x04 the cIGZMessageTarget2 face (0xdb7a7c)
//
// Standalone shape: the constructor is called by the factory 0x30c060 (and by 0x30bbf0, which nothing references), and
// the vtables are referenced only by the constructor and the destructor. The original's Release (shared_vf_23d140) is a
// body folded across classes and its AddRef a library body: neither RVA is hooked; our vtables hold ours.
#include "gz/cIGZMessageTarget2.h"
#include "gz/cIGZUnknown.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/MessageIdSet.h"
#include "rz/cRZRefCount.h"
#include "sg/SGNodeInterfaces.h"
#include "sg/cIPoolGeometryNode.h"
#include "sg/cTextureManager.h" // cTextureHandle

#include <cstddef>
#include <cstdint>

namespace nGZSceneGraph {
class cIGeometryNode;
class cIShape;
class cIShapeRefNode;
class cIViewerRefNode;
class cIViewerRefNodeRecursive;
} // namespace nGZSceneGraph

namespace nTSSG {

class cIPoolManager : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0x8c748697;

    virtual bool Init() = 0;                // 3
    virtual bool Shutdown() = 0;            // 4
    virtual void Update(float seconds) = 0; // 5: every frame
    virtual void Clear() = 0;               // 6: the lot cleared
    virtual void MarkDirty() = 0;           // 7
    virtual void UpdateViewers() = 0;       // 8: the viewers placed from the sun and the lot
    virtual bool CausticsEnabled() = 0;     // 9
    virtual ~cIPoolManager() = default;     // 10
};

// The caustics viewer draws only nodes without flag 8. The manager's local class (0xc bytes).
class cViewersVisibilityQueryFilter : public cRZUnknown, public nGZSceneGraph::cIVisibilityQueryFilter {
public:
    bool QueryInterface(uint32_t iid, void **out) override; // folded 0x263950
    uint32_t AddRef() override { return cRZUnknown::AddRef(); }
    uint32_t Release() override { return cRZUnknown::Release(); }
    bool Accept(nGZSceneGraph::cIBoundedNode *node, void *viewer) override; // 0x30c970
    // slot 3 (0x30bcc0): the compiler's scalar deleting destructor of cRZUnknown's virtual one
};
static_assert(sizeof(cViewersVisibilityQueryFilter) == 0xc, "cViewersVisibilityQueryFilter");

// The reflection viewer's: not nodes with any of the flags 0x7440100, nor ones in the render groups of mMask.
class cReflectionViewerVisibilityQueryFilter : public cRZUnknown, public nGZSceneGraph::cIVisibilityQueryFilter {
public:
    explicit cReflectionViewerVisibilityQueryFilter(uint32_t mask) : mMask(mask) {}
    bool QueryInterface(uint32_t iid, void **out) override; // folded 0x263950
    uint32_t AddRef() override { return cRZUnknown::AddRef(); }
    uint32_t Release() override { return cRZUnknown::Release(); }
    bool Accept(nGZSceneGraph::cIBoundedNode *node, void *viewer) override; // 0x30c8c0
    // slot 3 (0x30bc90): likewise

    uint32_t mMask; // +0xc render group bits
};
static_assert(sizeof(cReflectionViewerVisibilityQueryFilter) == 0x10, "cReflectionViewerVisibilityQueryFilter");

class cPoolManager : public cIPoolManager, public cIGZMessageTarget2 {
public:
    static constexpr size_t kSize = 0x44;
    static constexpr uint32_t kClassId = 0xac7486ae;
    static constexpr uint32_t kMessageTargetIid = 0x452294aa;
    static constexpr uint32_t kDisturbMessage = 0x4c8edbe5; // x, y, amount (hundredths) and the level

    cPoolManager();                    // 0x30ba30
    ~cPoolManager() noexcept override; // 0x30bb00 (deleting 0x30bc70)
    cPoolManager(const cPoolManager &) = delete;
    cPoolManager &operator=(const cPoolManager &) = delete;

    static cPoolManager *__cdecl Create();    // 0x30c060: the factory (uncounted)
    static uint32_t __cdecl DirectorClassId(); // 0x30c0c0

    bool QueryInterface(uint32_t iid, void **out) override; // 0x30c3d0; +4 thunk 0x30c41d
    uint32_t AddRef() override { return ++mRefCount; }
    uint32_t Release() override;

    bool Init() override;                // 0x30c0e0: the textures and whether caustics are drawn
    bool Shutdown() override;            // 0x30c850
    void Update(float seconds) override; // 0x30cae0
    void Clear() override;               // 0x30c990: the scene nodes taken out and released
    void MarkDirty() override;           // 0x30c3b0
    void UpdateViewers() override;       // 0x30ce40
    bool CausticsEnabled() override { return mCausticsEnabled; } // 0x30c0d0

    bool DoMessage(void *message) override; // 0x30bed0 (+4): the water disturbed; always false

    void BuildScene();             // 0x30cba0: the scene nodes made once, then the node loaded and materials bound
    void CreateCausticsViewer();   // 0x30c630
    void RenderCaustics();         // 0x30bcf0
    void UpdateReflectionViewer(float height); // 0x30c430

    bool mInitialised = false;      // +0x08
    uint32_t mRefCount = 0;         // +0x0c
    MessageIdSet mMessageIds;       // +0x10
    nGZSceneGraph::cTextureHandle mCausticsTarget; // +0x18 "poolRenderTarget"
    // UNKNOWN: +0x1c. A texture handle only constructed (0x30ba30) and destroyed (0x30bb00); no use seen.
    nGZSceneGraph::cTextureHandle mUnidentifiedTexture;
    cRZAutoRefCount<nGZSceneGraph::cIViewerRefNode> mCausticsViewer;            // +0x20
    cRZAutoRefCount<nGZSceneGraph::cIViewerRefNodeRecursive> mReflectionViewer; // +0x24
    cRZAutoRefCount<cIGZUnknown> mUnidentified28;                   // +0x28 UNKNOWN: only released (0x30c990, 0x30bb00)
    cRZAutoRefCount<cIGZUnknown> mUnidentified2c;                   // +0x2c UNKNOWN: only released (0x30bb00)
    cRZAutoRefCount<nGZSceneGraph::cIShapeRefNode> mShapeRef;       // +0x30
    cRZAutoRefCount<cIPoolGeometryNode> mNode;                      // +0x34
    cRZAutoRefCount<nGZSceneGraph::cIGeometryNode> mGeometry;       // +0x38 mNode's geometry face
    cRZAutoRefCount<nGZSceneGraph::cIShape> mShape;                 // +0x3c
    bool mDirty = false;            // +0x40
    bool mMatrixPending = false;    // +0x41 the caustics texture matrix wants setting after the next render
    bool mCausticsEnabled = false;  // +0x42
};

struct cPoolManagerAdapters {
    static cPoolManager *__fastcall Construct(void *memory, void *); // 0x30ba30
};

} // namespace nTSSG
