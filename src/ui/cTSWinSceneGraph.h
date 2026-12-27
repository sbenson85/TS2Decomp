#pragma once
#include "compgeom/CompGeom.h"
#include "gz/PadSlots.h"
#include "gz/cAbstractBehaviorTypeST.h"
#include "gz/cGZEventReflector.h"
#include "gz/cGZWin.h"
#include "gz/cIGZMessageTarget2.h"
#include "gz/cIGZUnknown.h"
#include "gz/cRZAutoRefCount.h"
#include "ifaces/cITSWinCalloutBox.h"
#include "rz/MessageIdSet.h"
#include "rz/cRZRefCount.h"
#include "rz/cRZStopwatch.h"
#include "sg/SGNodeInterfaces.h"
#include "sg/cCurvedPoolGeometryNode.h"   // nTSSG::WallSegment
#include "sg/cFloorManager.h"             // nTSSG::WaterOffsetPoint
#include "sg/cFloorThicknessGeometryNode.h" // nTSSG::FloorEdge
#include "sg/cITSSGSystem.h"
#include "ts/TSBehaviorCopies.h"
#include "ui/cTSUIAcceleratorManager.h" // cITSUIAcceleratorManager
#include "world/WorldIterators.h"         // worlditer::TileCoord
#include "world/cWorldDB.h"               // nTSWorld::WorldPoint

#include <cstddef>
#include <cstdint>
#include <list>
#include <map>
#include <set>

class cIGZBuffer;
class cIGZString;
class cIGZWinBitmap;
class cITSCameraControllerManager;
class cRZString;
namespace nGZSceneGraph {
class cILightRefNode;
class cIViewerRefNode;
} // namespace nGZSceneGraph
namespace nTSSG {
class cIObject;
} // namespace nTSSG

// cTSWinSceneGraph (lanes 261129h, 261219ao; docs/subsystems/scenegraph/ts-win.md):
// Main 3D scene-graph viewport window (COM CLSID 0x854450ff, IID 0x854450ee, factory 0x5b9972).
// Size 0x1b8 bytes, 8-byte aligned, built for size (/O1).
//
// Faces (RTTI order):
//   +0x000 cGZWin (vtable 0xdd89fc, 174 slots: cGZWin 0..172 + UpdateHoverPick at 173; deleting dtor at 170)
//   +0x0f8 cAbstractBehaviorTypeST<cITSWinSceneGraph, ...> (vtable 0xdd8cb8, 51 slots: behavior 0..14,
//          cITSWinSceneGraph 15..49, deleting dtor thunk at 50)
//   +0x100 cIGZMessageTarget2 (vtable 0xdd8d88, 4 slots: QI/AddRef/Release thunks, DoMessage at 3)
//
// Standalone shape: real C++ inheritance with compiler-emitted vtables and adjustor thunks. The factory 0x5b9972 is
// the sole creator of cTSWinSceneGraph, and cTSWinSceneGraph is the sole creator of cTSSceneCostIndicator (vtable
// 0xdd88f4, 0x30 B) and cTSSceneDimensionsIndicator (vtable 0xdd8910, 0x38 B). RVAs are 1.18.0.187.

namespace winsg_detail {

// No class of the game implements this service (0x9c55e5f5, 0x1c55e5ec); DoMessage (0x5b8de0) calls slot 5 (+0x14, ret
// 4) with a 0/1 toggle flag on message 0xecb3b320, which only a cheat's command list names.
class cIUnidentifiedDebugToggleService : public padslots::PadAfter<cIGZUnknown, 2> {
public:
    virtual void UnidentifiedToggle(uint32_t enabled) = 0; // slot 5 (+0x14)
};

// cRZStopwatch member wrapper (mode 4; 0x18 bytes, 8-byte aligned as the original's __int64 fields).
struct alignas(8) OwnedStopwatch {
    union {
        cRZStopwatch w;
    };
    OwnedStopwatch() { w.Construct(4); }
    OwnedStopwatch(const OwnedStopwatch &other) { w = other.w; }
    OwnedStopwatch &operator=(const OwnedStopwatch &) = delete;
    ~OwnedStopwatch() {}
};
static_assert(sizeof(OwnedStopwatch) == 0x18, "OwnedStopwatch layout");

} // namespace winsg_detail

// cITSWinSceneGraph (+0xf8 face, iid 0x854450ee): slots 0..14 from cIAbstractBehavior, slots 15..49 below.
// Deleting destructor (slot 50) is added by cAbstractBehaviorTypeST.
class cITSWinSceneGraph : public nGZEvent::cIAbstractBehavior {
public:
    static constexpr uint32_t kIid = 0x854450ee;

    virtual cGZWin *AsIGZWin() = 0;                                                                          // 15 (0x5b8509, ret 0)
    virtual void DrawDebugPickingRay(int32_t x, int32_t y) = 0;                                              // 16 (0x5bcbcb, ret 8)
    virtual void SetCursor(uint32_t cursorId) = 0;                                                           // 17 (0x5ba203, ret 4)
    virtual void SetCursorAtPriority(uint32_t cursorId, int32_t priority) = 0;                               // 18 (0x5bc7e9, ret 8)
    virtual void SetHoverPickIncludesWalls(bool value) = 0;                                                  // 19 (0x5bc8bb, ret 4)
    virtual uint32_t GetCursorAtPriority(int32_t priority) = 0;                                              // 20 (0x5b8b60, ret 4)
    virtual nGZCompGeom::Ray3 *ScreenToWorldRay(nGZCompGeom::Ray3 *outRay, int32_t x, int32_t y) = 0;        // 21 (0x5bb9f9, ret 0xc)
    virtual int32_t *WorldToScreen(int32_t *outPt, const float *worldPos) = 0;                               // 22 (0x5bd6b6, ret 8)
    virtual nTSSG::cIObject *PickObject(int32_t x, int32_t y, bool allowStructureNear, float *outPoint,
                                        float *outHitDist) = 0;                                              // 23 (0x5bb117, ret 0x14)
    virtual nGZSceneGraph::cICompositionTreeNode *PickPoint(int32_t x, int32_t y, float *outPoint) = 0;      // 24 (0x5b8a24, ret 0xc)
    virtual bool PickFloorOrTerrain(int32_t x, int32_t y, nTSWorld::WorldPoint *outPoint,
                                    bool checkDeckBelow, bool includeUnderground) = 0;                       // 25 (0x5ba590, ret 0x14)
    virtual bool PickFloorAtLevel(int32_t x, int32_t y, int32_t targetLevel, nTSWorld::WorldPoint *outPoint,
                                  bool checkDeckBelow) = 0;                                                  // 26 (0x5ba5bc, ret 0x14)
    virtual bool PickCeiling(int32_t x, int32_t y, bool allowStructure, bool skipVisibility,
                             bool filterLevel, int32_t targetLevel, nTSWorld::WorldPoint *outPoint,
                             float *outHitDist) = 0;                                                         // 27 (0x5b87af, ret 0x20)
    virtual bool PickWall(int32_t x, int32_t y, nTSSG::WallSegment *outSeg, uint32_t *outWallId) = 0;        // 28 (0x5bd694, ret 0x10)
    virtual bool PickFence(int32_t x, int32_t y, nTSSG::FloorEdge *outEdge) = 0;                             // 29 (0x5b978a, ret 0xc)
    virtual bool PickAwning(int32_t x, int32_t y, worlditer::TileCoord *outTile) = 0;                        // 30 (0x5b8777, ret 0xc)
    virtual uint32_t PickFloorOrCeiling(int32_t x, int32_t y, nTSWorld::WorldPoint *outPoint) = 0;           // 31 (0x5b97a6, ret 0xc)
    virtual bool PickSurfaceOrWall(int32_t x, int32_t y, nTSWorld::WorldPoint *outPoint) = 0;                // 32 (0x5ba6a4, ret 0xc)
    virtual uint32_t PickElement(int32_t x, int32_t y, nTSWorld::WorldPoint *outPoint,
                                 nTSSG::WallSegment *outSegment, worlditer::TileCoord *outAwningTile,
                                 nTSSG::cIObject **outObject, uint32_t *outWallId, float *outHitDist) = 0;   // 33 (0x5bb5a6, ret 0x20)
    virtual int32_t PickRoof(int32_t x, int32_t y, float *outPoint, float *outHitDist) = 0;                  // 34 (0x5bc306, ret 0x10)
    virtual nGZSceneGraph::cICompositionTreeNode *GetRootSceneNode() = 0;                                    // 35 (0x169f60, ret 0)
    virtual bool AddTooltip(const float *worldPos, const cIGZString *text, uint32_t durationMs,
                            int32_t style, const char *titleStr, uint32_t iconResId) = 0;                    // 36 (0x5bcb37, ret 0x18)
    virtual void RemoveAllTooltips() = 0;                                                                    // 37 (0x5ba6ff, ret 0)
    virtual void ShowCostIndicator(int32_t amount, uint32_t flags) = 0;                                      // 38 (0x5bca0f, ret 8)
    virtual void HideCostIndicator() = 0;                                                                    // 39 (0x5ba74d, ret 0)
    virtual void ShowLengthDimensions(float length) = 0;                                                     // 40 (0x5bcb1d, ret 4)
    virtual void ShowRectDimensions(int32_t x1, int32_t y1, int32_t x2, int32_t y2, bool diagonal) = 0;      // 41 (0x5bcb0e, ret 0x14)
    virtual void HideDimensionsIndicator() = 0;                                                              // 42 (0x5ba775, ret 0)
    virtual void FloatCostAtScreenPos(int32_t amount, int32_t x, int32_t y) = 0;                             // 43 (0x5bce4c, ret 0xc)
    virtual void FloatCostAtWorldPos(int32_t amount, const float *worldPos) = 0;                             // 44 (0x5bce03, ret 8)
    virtual void FloatCostAtCursor(int32_t amount) = 0;                                                      // 45 (0x5bce92, ret 4)
    virtual void SetAcceleratorTable(uint32_t resId) = 0;                                                    // 46 (0x5bc8e5, ret 4)
    virtual void SetUseFrozenCursor(bool freeze) = 0;                                                        // 47 (0x5b9965, ret 4)
    virtual void GetCursorPos(int32_t *outX, int32_t *outY) = 0;                                             // 48 (0x5ba251, ret 8)
    virtual void SetWaitCursor() = 0;                                                                        // 49 (0x5bc8d7, ret 0)
};

using cTSWinSceneGraphBehaviorBase = nGZEvent::cAbstractBehaviorTypeST<
    cITSWinSceneGraph,
    nTS::behavior_copies::CopyTraits<ts2_rva_10dc090, &nGZEvent::cAbstractBehaviorType::Registry>>;

class cTSWinSceneGraph;

// 3D world-anchored floating tooltip entry (0x38 bytes, 8-byte aligned; stored in cTSWinSceneGraph::mTooltips).
struct cTSWinSceneGraphTooltipEntry {
    uint32_t mUnused00;                                         // +0x00 (unwritten in ctor 0x5b7fc2, copied in 0x5b7f5f)
    float mWorldPos[3];                                         // +0x04
    uint32_t mDurationMs;                                       // +0x10 (4-byte alignment gap before mStopwatch)
    winsg_detail::OwnedStopwatch mStopwatch;                    // +0x18 (0x18 B, 8-byte aligned)
    cRZAutoRefCount<cIGZUnknown> mBubbleWin;                    // +0x30 (cITSWinCalloutBox, 0xc9b432cf)
    cTSWinSceneGraph *mOwner;                                   // +0x34 (not counted)

    cTSWinSceneGraphTooltipEntry(cTSWinSceneGraph *owner, uint32_t durationMs); // 0x5b7fc2
    cTSWinSceneGraphTooltipEntry(const cTSWinSceneGraphTooltipEntry &other);    // 0x5b7f5f
    cTSWinSceneGraphTooltipEntry &operator=(const cTSWinSceneGraphTooltipEntry &) = delete;
    ~cTSWinSceneGraphTooltipEntry();                                            // 0x5b82d6

    bool IsExpired();                                                           // 0x5b9651
    bool Init(cIGZUnknown *bgImg, const cIGZString *text, const float *worldPos, int32_t borderX, int32_t borderY,
              uint32_t iconResId, const char *titleStr);                        // 0x5baa68
    bool Shutdown();                                                            // 0x5bcf2a
    void UpdatePosition();                                                      // 0x5bd3d2
};
static_assert(sizeof(cTSWinSceneGraphTooltipEntry) == 0x38, "cTSWinSceneGraphTooltipEntry size");
static_assert(offsetof(cTSWinSceneGraphTooltipEntry, mWorldPos) == 0x04 &&
                  offsetof(cTSWinSceneGraphTooltipEntry, mDurationMs) == 0x10 &&
                  offsetof(cTSWinSceneGraphTooltipEntry, mStopwatch) == 0x18 &&
                  offsetof(cTSWinSceneGraphTooltipEntry, mBubbleWin) == 0x30 &&
                  offsetof(cTSWinSceneGraphTooltipEntry, mOwner) == 0x34,
              "cTSWinSceneGraphTooltipEntry layout");

// Floating / cursor-attached Simoleon cost label (0x30 bytes, vtable 0xdd88f4, derives from cRZUnknown).
class cTSSceneCostIndicator : public cRZUnknown {
public:
    static constexpr uint32_t kOriginalVTable = 0xdd88f4;
    static constexpr uint32_t kSize = 0x30;
    static constexpr uint32_t kCalloutClassId = 0xc9b432d0;
    static constexpr uint32_t kCalloutIid = 0xc9b432cf;

    cTSSceneCostIndicator();                    // 0x5b7ecf
    ~cTSSceneCostIndicator() noexcept override; // 0x5b821c; deleting 0x5b8488 (slot 3)

    cTSSceneCostIndicator(const cTSSceneCostIndicator &) = delete;
    cTSSceneCostIndicator &operator=(const cTSSceneCostIndicator &) = delete;

    bool Init(cTSWinSceneGraph *owner);                // 0x5ba780
    bool Detach();                                     // 0x5bceee
    void Show(int32_t amount, uint32_t flags);         // 0x5bc9b7
    void Hide();                                       // 0x5ba72c
    void StartFloat();                                 // 0x5b8793
    void SetStartPos(const int32_t *pos);              // 0x5bc8c5
    void SetOpacity(uint8_t alpha);                    // 0x5bc7c1
    void ShowWindow();                                 // 0x5bc98d
    void HideWindow();                                 // 0x5ba6ed
    bool IsFinished() const;                           // 0x5b9636
    void Redraw();                                     // 0x5bbeb2
    void Update(float dtSec);                          // 0x5bd138

    // Unused: zeroed by the ctor 0x5b7ecf and touched by no other of the class's 15 functions.
    uint32_t mUnidentified08 = 0;                      // +0x08
    int32_t mAmount = 0;                               // +0x0c
    int32_t mState = 0;                                // +0x10 (0 = hidden, 1 = cursor-attached, 2 = floating)
    uint32_t mColorMode = 0;                           // +0x14 (0 = yellow, 1 = red, 2 = white)
    float mTimeLeftMs = 0.0f;                          // +0x18
    int32_t mStartX;                                   // +0x1c (unwritten in ctor)
    int32_t mStartY;                                   // +0x20 (unwritten in ctor)
    cRZAutoRefCount<cIGZBuffer> mBuffer;               // +0x24
    cRZAutoRefCount<cIGZWinBitmap> mBitmapWin;         // +0x28
    cTSWinSceneGraph *mOwner = nullptr;                // +0x2c (not counted)
};
static_assert(sizeof(cTSSceneCostIndicator) == cTSSceneCostIndicator::kSize, "cTSSceneCostIndicator size");
static_assert(offsetof(cTSSceneCostIndicator, mUnidentified08) == 0x08 &&
                  offsetof(cTSSceneCostIndicator, mAmount) == 0x0c &&
                  offsetof(cTSSceneCostIndicator, mState) == 0x10 &&
                  offsetof(cTSSceneCostIndicator, mColorMode) == 0x14 &&
                  offsetof(cTSSceneCostIndicator, mTimeLeftMs) == 0x18 &&
                  offsetof(cTSSceneCostIndicator, mStartX) == 0x1c &&
                  offsetof(cTSSceneCostIndicator, mStartY) == 0x20 &&
                  offsetof(cTSSceneCostIndicator, mBuffer) == 0x24 &&
                  offsetof(cTSSceneCostIndicator, mBitmapWin) == 0x28 &&
                  offsetof(cTSSceneCostIndicator, mOwner) == 0x2c,
              "cTSSceneCostIndicator layout");

// Cursor-attached length / rectangle dimensions label (0x38 bytes, vtable 0xdd8910, derives from cRZUnknown).
class cTSSceneDimensionsIndicator : public cRZUnknown {
public:
    static constexpr uint32_t kOriginalVTable = 0xdd8910;
    static constexpr uint32_t kSize = 0x38;

    cTSSceneDimensionsIndicator();                    // 0x5b7f14
    ~cTSSceneDimensionsIndicator() noexcept override; // 0x5b8279; deleting 0x5b84a7 (slot 3)

    cTSSceneDimensionsIndicator(const cTSSceneDimensionsIndicator &) = delete;
    cTSSceneDimensionsIndicator &operator=(const cTSSceneDimensionsIndicator &) = delete;

    bool Init(cTSWinSceneGraph *owner);                                                      // 0x5ba8f4
    void ShowLength(float length);                                                           // 0x5bcac8
    void ShowRect(int32_t x1, int32_t y1, int32_t x2, int32_t y2, bool diagonal);            // 0x5bca1a
    void Hide();                                                                             // 0x5ba758
    void ShowWindow();                                                                       // 0x5bc9a2
    void Redraw();                                                                           // 0x5bc0c5
    void Update();                                                                           // 0x5bd307

    int32_t mLengthMode = 0;                           // +0x08 (0 = rect "%d x %d %s", 1 = length "%.0f"/"%.1f")
    float mLength = 0.0f;                              // +0x0c
    uint32_t mDiagonal = 0;                            // +0x10
    int32_t mWidth = 0;                                // +0x14
    int32_t mHeight = 0;                               // +0x18
    int32_t mState = 0;                                // +0x1c (0 = hidden, 1 = visible)
    uint32_t mColorMode = 0;                           // +0x20 (0 = light blue-white 0xf8/0xf8/0xff)
    // Unused: the ctor (0x5b7f14) leaves both unwritten and nothing reads them.
    int32_t mUnidentified24;                           // +0x24
    int32_t mUnidentified28;                           // +0x28
    cRZAutoRefCount<cIGZBuffer> mBuffer;               // +0x2c
    cRZAutoRefCount<cIGZWinBitmap> mBitmapWin;         // +0x30
    cTSWinSceneGraph *mOwner = nullptr;                // +0x34 (not counted)
};
static_assert(sizeof(cTSSceneDimensionsIndicator) == cTSSceneDimensionsIndicator::kSize,
              "cTSSceneDimensionsIndicator size");
static_assert(offsetof(cTSSceneDimensionsIndicator, mLengthMode) == 0x08 &&
                  offsetof(cTSSceneDimensionsIndicator, mLength) == 0x0c &&
                  offsetof(cTSSceneDimensionsIndicator, mDiagonal) == 0x10 &&
                  offsetof(cTSSceneDimensionsIndicator, mWidth) == 0x14 &&
                  offsetof(cTSSceneDimensionsIndicator, mHeight) == 0x18 &&
                  offsetof(cTSSceneDimensionsIndicator, mState) == 0x1c &&
                  offsetof(cTSSceneDimensionsIndicator, mColorMode) == 0x20 &&
                  offsetof(cTSSceneDimensionsIndicator, mBuffer) == 0x2c &&
                  offsetof(cTSSceneDimensionsIndicator, mBitmapWin) == 0x30 &&
                  offsetof(cTSSceneDimensionsIndicator, mOwner) == 0x34,
              "cTSSceneDimensionsIndicator layout");

class cTSWinSceneGraph : public cGZWin, public cTSWinSceneGraphBehaviorBase, public cIGZMessageTarget2 {
public:
    static constexpr uint32_t kSize = 0x1b8;
    static constexpr uint32_t kClassId = 0x854450ff;
    static constexpr uint32_t kIidMessage2Standard = 0x65297976;
    static constexpr uint32_t kLightRefNodeClassId = 0x253d2018;
    static constexpr uint32_t kLightRefNodeIid = 0x053d200a;
    static constexpr uint32_t kDrawStateLightClassId = 0xac06a676;
    static constexpr uint32_t kDrawStateLightIid = 0x0c069ecb;
    static constexpr uint32_t kUIResType = 0x20732180;
    static constexpr uint32_t kUIResGroup = 0x499db772;
    static constexpr uint32_t kTooltipBgAResId = 0x14416191;
    static constexpr uint32_t kTooltipBgBResId = 0x14416190;
    static constexpr uint32_t kCalloutClassId = 0xc9b432d0;
    static constexpr uint32_t kCalloutIid = 0xc9b432cf;

    static constexpr uint32_t kMsgDemoEffect = 0x4cb3b26b;
    static constexpr uint32_t kMsgRelayAction = 0xccb3b274;
    static constexpr uint32_t kMsgDebugDrawStateB = 0x0cb3b285;
    static constexpr uint32_t kMsgDebugDrawStateA = 0x2cb3b586;
    static constexpr uint32_t kMsgServiceToggle = 0xecb3b320;
    static constexpr uint32_t kMsgFloatingCost = 0xd6;
    static constexpr uint32_t kMsgFocusTick = 0xad07f2ce;
    static constexpr uint32_t kMsgEdgeScrollingProp = 0x0bd68837;
    static constexpr uint32_t kMsgHorzScrollRateProp = 0x0d796a1e;
    static constexpr uint32_t kMsgVertScrollRateProp = 0x0d796a22;

    cTSWinSceneGraph();                    // 0x5b7fff
    ~cTSWinSceneGraph() noexcept override; // 0x5b8320; deleting 0x5b84c6 (+0[170]), thunk 0x5b845e (+248[50])

    cTSWinSceneGraph(const cTSWinSceneGraph &) = delete;
    cTSWinSceneGraph &operator=(const cTSWinSceneGraph &) = delete;

    // 0x5b9972 (__cdecl, COM factory): new cTSWinSceneGraph, returns cITSWinSceneGraph face (+0xf8) or null.
    static cITSWinSceneGraph *__cdecl Create();

    // ---- cIGZUnknown (all three faces; compiler emits -0xf8 and -0x100 thunks) ----
    bool QueryInterface(uint32_t riid, void **ppv) override; // 0x5bbc7a (+248: 0x5bbcd2, +256: 0x5bbcc7)
    uint32_t AddRef() override;                              // 0x5b84e8 (+248: 0x5b84fe, +256: 0x5b84f3)
    uint32_t Release() override;                             // 0x5bbe91 (+248: 0x5bbea7, +256: 0x5bbe9c)

    // ---- cGZWin (+0) overrides ----
    bool DoMessage(cGZMessage *message) override;                                 // 3 0x5b8c9b
    bool Activate() override;                                                     // 4 0x5bac11
    bool Teardown() override;                                                     // 5 0x5bcf5f
    void SetArea(int32_t l, int32_t t, int32_t r, int32_t b) override;            // 64 0x5bc6e7
    bool Draw() override;                                                         // 101 0x5b9c09
    void SetBackgroundColor(uint8_t red, uint8_t green, uint8_t blue) override;   // 120 0x5bc888
    bool OnKeyDown(uint32_t key, uint32_t modifiers) override;                    // 151 0x5b99bb
    bool OnMouseEnter(uint32_t keys) override;                                    // 162 0x5b99f6
    bool OnMouseExit(uint32_t keys) override;                                     // 163 0x5b9a98
    bool OnTick(uint32_t arg) override;                                           // 164 0x5b9b3a
    bool IsBufferPixelTransparent(int32_t x, int32_t y) override;                 // 171 0x5bd7ab
    virtual void UpdateHoverPick();                                               // 173 0x5bb92e

    // ---- cITSWinSceneGraph (+0xf8) overrides ----
    cGZWin *AsIGZWin() override { return static_cast<cGZWin *>(this); }           // 15 shared_vf_5b8509
    void DrawDebugPickingRay(int32_t x, int32_t y) override;                      // 16 0x5bcbcb
    void SetCursor(uint32_t cursorId) override;                                   // 17 0x5ba203
    void SetCursorAtPriority(uint32_t cursorId, int32_t priority) override;       // 18 0x5bc7e9
    void SetHoverPickIncludesWalls(bool value) override;                          // 19 0x5bc8bb
    uint32_t GetCursorAtPriority(int32_t priority) override;                      // 20 0x5b8b60
    nGZCompGeom::Ray3 *ScreenToWorldRay(nGZCompGeom::Ray3 *outRay, int32_t x,
                                        int32_t y) override;                      // 21 0x5bb9f9
    int32_t *WorldToScreen(int32_t *outPt, const float *worldPos) override;       // 22 0x5bd6b6
    nTSSG::cIObject *PickObject(int32_t x, int32_t y, bool allowStructureNear,
                                float *outPoint, float *outHitDist) override;     // 23 0x5bb117
    nGZSceneGraph::cICompositionTreeNode *PickPoint(int32_t x, int32_t y,
                                                    float *outPoint) override;    // 24 0x5b8a24
    bool PickFloorOrTerrain(int32_t x, int32_t y, nTSWorld::WorldPoint *outPoint,
                            bool checkDeckBelow, bool includeUnderground) override; // 25 0x5ba590
    bool PickFloorAtLevel(int32_t x, int32_t y, int32_t targetLevel,
                          nTSWorld::WorldPoint *outPoint, bool checkDeckBelow) override; // 26 0x5ba5bc
    bool PickCeiling(int32_t x, int32_t y, bool allowStructure, bool skipVisibility,
                     bool filterLevel, int32_t targetLevel,
                     nTSWorld::WorldPoint *outPoint, float *outHitDist) override; // 27 0x5b87af
    bool PickWall(int32_t x, int32_t y, nTSSG::WallSegment *outSeg,
                  uint32_t *outWallId) override;                                  // 28 0x5bd694
    bool PickFence(int32_t x, int32_t y, nTSSG::FloorEdge *outEdge) override;     // 29 0x5b978a
    bool PickAwning(int32_t x, int32_t y, worlditer::TileCoord *outTile) override; // 30 0x5b8777
    uint32_t PickFloorOrCeiling(int32_t x, int32_t y,
                                nTSWorld::WorldPoint *outPoint) override;         // 31 0x5b97a6
    bool PickSurfaceOrWall(int32_t x, int32_t y,
                           nTSWorld::WorldPoint *outPoint) override;              // 32 0x5ba6a4
    uint32_t PickElement(int32_t x, int32_t y, nTSWorld::WorldPoint *outPoint,
                         nTSSG::WallSegment *outSegment, worlditer::TileCoord *outAwningTile,
                         nTSSG::cIObject **outObject, uint32_t *outWallId,
                         float *outHitDist) override;                             // 33 0x5bb5a6
    int32_t PickRoof(int32_t x, int32_t y, float *outPoint,
                     float *outHitDist) override;                                 // 34 0x5bc306
    nGZSceneGraph::cICompositionTreeNode *GetRootSceneNode() override { return mRootSceneNode.Get(); } // 35 shared_vf_169f60
    bool AddTooltip(const float *worldPos, const cIGZString *text, uint32_t durationMs, int32_t style,
                    const char *titleStr, uint32_t iconResId) override;           // 36 0x5bcb37
    void RemoveAllTooltips() override;                                            // 37 0x5ba6ff
    void ShowCostIndicator(int32_t amount, uint32_t flags) override;              // 38 0x5bca0f
    void HideCostIndicator() override;                                            // 39 0x5ba74d
    void ShowLengthDimensions(float length) override;                             // 40 0x5bcb1d
    void ShowRectDimensions(int32_t x1, int32_t y1, int32_t x2, int32_t y2,
                            bool diagonal) override;                              // 41 0x5bcb0e
    void HideDimensionsIndicator() override;                                      // 42 0x5ba775
    void FloatCostAtScreenPos(int32_t amount, int32_t x, int32_t y) override;     // 43 0x5bce4c
    void FloatCostAtWorldPos(int32_t amount, const float *worldPos) override;     // 44 0x5bce03
    void FloatCostAtCursor(int32_t amount) override;                              // 45 0x5bce92
    void SetAcceleratorTable(uint32_t resId) override;                            // 46 0x5bc8e5
    void SetUseFrozenCursor(bool freeze) override { mUseFrozenCursor = freeze; }  // 47 shared_vf_5b9965
    void GetCursorPos(int32_t *outX, int32_t *outY) override;                     // 48 0x5ba251 eax-ignored: scratch outY in eax, callers discard return
    void SetWaitCursor() override;                                                // 49 0x5bc8d7

    // ---- cIGZMessageTarget2 (+0x100) override ----
    bool DoMessage(void *message) override;                                       // 3 0x5b8de0

    // ---- Internal helpers (no vtable slots) ----
    void EdgeScroll();                                                            // 0x5b9225
    void SpawnFloatingCostAtWorldPos(int32_t amount, const float *worldPos);      // 0x5bbcdd
    void SpawnFloatingCostAtCursor(int32_t amount);                               // 0x5bbd93
    void TickCostIndicators(float dtSec);                                         // 0x5bd298
    void TickDimensionsIndicator(float dtSec);                                    // 0x5bd3c4
    bool PickFloorHelper(int32_t x, int32_t y, bool useIsPositionSupported, bool allowStructure,
                         bool skipVisibility, bool filterLevel, bool checkDeckBelow, int32_t targetLevel,
                         bool includeUnderground, nTSWorld::WorldPoint *outPoint, float *outHitDist); // 0x5ba299
    bool PickWallRay(int32_t x, int32_t y, float *outHitPos, float *outHitDist1, float *outHitDist2); // 0x5baf58
    bool PickWallHelper(int32_t x, int32_t y, nTSSG::WallSegment *outSeg, float *outHitDist1,
                        float *outHitDist2, uint32_t *outWallId);                 // 0x5bd467
    bool PickCurvedPool(int32_t x, int32_t y, nTSSG::WallSegment *outSeg);        // 0x5b8b7f
    bool PickFenceHelper(int32_t x, int32_t y, nTSSG::FloorEdge *outEdge, float *outHitDist); // 0x5b9665
    bool PickAwningHelper(int32_t x, int32_t y, worlditer::TileCoord *outTile, float *outHitDist); // 0x5b8652
    bool PickSurfaceOrWallHelper(int32_t x, int32_t y, bool includeWalls,
                                 nTSWorld::WorldPoint *outPoint);                 // 0x5ba5f2
    bool PickHoverPoint(nTSSG::WaterOffsetPoint *outPoint);                       // 0x5bbc15

    // ---- Data members (+0x104..+0x1b7) ----
    cRZAutoRefCount<nTSSG::cITSSGSystem> mSGSystem;                       // +0x104
    MessageIdSet mMessageIds;                                             // +0x108
    bool mActivated = false;                                              // +0x110
    float mEdgeScrollVelX = 0.0f;                                         // +0x114
    float mEdgeScrollVelY = 0.0f;                                         // +0x118
    float mHorzEdgeScrollRate = 1.25f;                                    // +0x11c
    float mVertEdgeScrollRate = 1.25f;                                    // +0x120
    int32_t mRequestedArea[4];                                            // +0x124
    bool mShowStatus;                                                     // +0x134 (unwritten in ctor)
    bool mEdgeScrollingActive = false;                                    // +0x135
    uint8_t mEdgeScrollingEnabled = 1;                                    // +0x136
    bool mHoverPickIncludesWalls = false;                                 // +0x137
    bool mWaitCursorPending = false;                                      // +0x138
    std::map<int32_t, uint32_t> mCursorStack;                             // +0x13c
    cRZAutoRefCount<nGZSceneGraph::cICompositionTreeNode> mRootSceneNode; // +0x144
    cRZAutoRefCount<nGZSceneGraph::cILightRefNode> mDebugAxesNode;        // +0x148
    uint32_t mLastMouseMoveMsg[4] = {};                                   // +0x14c
    uint32_t mFrameCount = 0;                                             // +0x15c
    std::list<cTSWinSceneGraphTooltipEntry> mTooltips;                    // +0x160
    cRZAutoRefCount<cIGZUnknown> mTooltipBgA;                             // +0x168
    cRZAutoRefCount<cIGZUnknown> mTooltipBgB;                             // +0x16c
    std::list<cRZAutoRefCount<cTSSceneCostIndicator>> mFloatingCosts;     // +0x170
    cRZAutoRefCount<cTSSceneCostIndicator> mCostIndicator;                // +0x178
    cRZAutoRefCount<cTSSceneDimensionsIndicator> mDimensionsIndicator;    // +0x17c
    uint32_t mLastTickMs = 0;                                             // +0x180
    bool mUseFrozenCursor = false;                                        // +0x184
    int32_t mCursorX;                                                     // +0x188 (unwritten in ctor)
    int32_t mCursorY;                                                     // +0x18c (unwritten in ctor)
    winsg_detail::OwnedStopwatch mStopwatch;                              // +0x190
    bool mHasKeyboardFocus = false;                                       // +0x1a8
    cRZAutoRefCount<cIGZUnknown> mAcceleratorTable;                       // +0x1ac
    uint32_t mAcceleratorTableId = 0;                                     // +0x1b0
};

static_assert(sizeof(cTSWinSceneGraph) == cTSWinSceneGraph::kSize, "cTSWinSceneGraph size");
static_assert(offsetof(cTSWinSceneGraph, mSGSystem) == 0x104, "mSGSystem offset");
static_assert(offsetof(cTSWinSceneGraph, mMessageIds) == 0x108, "mMessageIds offset");
static_assert(offsetof(cTSWinSceneGraph, mActivated) == 0x110, "mActivated offset");
static_assert(offsetof(cTSWinSceneGraph, mHorzEdgeScrollRate) == 0x11c, "mHorzEdgeScrollRate offset");
static_assert(offsetof(cTSWinSceneGraph, mRequestedArea) == 0x124, "mRequestedArea offset");
static_assert(offsetof(cTSWinSceneGraph, mShowStatus) == 0x134, "mShowStatus offset");
static_assert(offsetof(cTSWinSceneGraph, mEdgeScrollingActive) == 0x135, "mEdgeScrollingActive offset");
static_assert(offsetof(cTSWinSceneGraph, mEdgeScrollingEnabled) == 0x136, "mEdgeScrollingEnabled offset");
static_assert(offsetof(cTSWinSceneGraph, mHoverPickIncludesWalls) == 0x137, "mHoverPickIncludesWalls offset");
static_assert(offsetof(cTSWinSceneGraph, mWaitCursorPending) == 0x138, "mWaitCursorPending offset");
static_assert(offsetof(cTSWinSceneGraph, mCursorStack) == 0x13c, "mCursorStack offset");
static_assert(offsetof(cTSWinSceneGraph, mRootSceneNode) == 0x144, "mRootSceneNode offset");
static_assert(offsetof(cTSWinSceneGraph, mDebugAxesNode) == 0x148, "mDebugAxesNode offset");
static_assert(offsetof(cTSWinSceneGraph, mLastMouseMoveMsg) == 0x14c, "mLastMouseMoveMsg offset");
static_assert(offsetof(cTSWinSceneGraph, mFrameCount) == 0x15c, "mFrameCount offset");
static_assert(offsetof(cTSWinSceneGraph, mTooltips) == 0x160, "mTooltips offset");
static_assert(offsetof(cTSWinSceneGraph, mTooltipBgA) == 0x168, "mTooltipBgA offset");
static_assert(offsetof(cTSWinSceneGraph, mTooltipBgB) == 0x16c, "mTooltipBgB offset");
static_assert(offsetof(cTSWinSceneGraph, mFloatingCosts) == 0x170, "mFloatingCosts offset");
static_assert(offsetof(cTSWinSceneGraph, mCostIndicator) == 0x178, "mCostIndicator offset");
static_assert(offsetof(cTSWinSceneGraph, mDimensionsIndicator) == 0x17c, "mDimensionsIndicator offset");
static_assert(offsetof(cTSWinSceneGraph, mLastTickMs) == 0x180, "mLastTickMs offset");
static_assert(offsetof(cTSWinSceneGraph, mUseFrozenCursor) == 0x184, "mUseFrozenCursor offset");
static_assert(offsetof(cTSWinSceneGraph, mCursorX) == 0x188, "mCursorX offset");
static_assert(offsetof(cTSWinSceneGraph, mCursorY) == 0x18c, "mCursorY offset");
static_assert(offsetof(cTSWinSceneGraph, mStopwatch) == 0x190, "mStopwatch offset");
static_assert(offsetof(cTSWinSceneGraph, mHasKeyboardFocus) == 0x1a8, "mHasKeyboardFocus offset");
static_assert(offsetof(cTSWinSceneGraph, mAcceleratorTable) == 0x1ac, "mAcceleratorTable offset");
static_assert(offsetof(cTSWinSceneGraph, mAcceleratorTableId) == 0x1b0, "mAcceleratorTableId offset");

// ---- Shared UI helpers (implemented in src/ui/cTSWinSceneGraphSlots.size.cpp) ----

// 0x5bb46c (__cdecl): finds the first object on `point`'s tile whose kind bit 0 is set and returns its cIObject face.
bool __cdecl FindTileObjectAtPoint(const nTSWorld::WorldPoint *point, nTSWorld::cIWorldDB *worldDB,
                                   void *objectTable, nTSSG::cIObject **outObject);

// 0x74376f (__cdecl): loads a localized (or default) key-accelerator resource and registers it into a new
// cIGZWinKeyAccelerator instance returned in *outSlot.
bool __cdecl LoadAcceleratorResource(uint32_t resId, void **outSlot);

// 0x743483 (__cdecl): sets `out` to the UTF-8 Simoleon currency symbol ("\xc2\xa7").
void __cdecl SetSimoleonCurrencySymbol(cIGZString *out);

// 0x743c47 (__cdecl): formats `amount` as a Simoleon currency string into a function-local static cRZString.
cRZString *__cdecl UIMakeMoneyString(int32_t amount);
