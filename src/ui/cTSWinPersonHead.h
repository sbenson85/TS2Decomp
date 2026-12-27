#pragma once
#include "cas/cTSSimOutfitData.h"
#include "game/owned.h"
#include "gz/cDraw2D.h" // cIDraw2DMaterial
#include "gz/cIGZUnknown.h"
#include "gz/cRZAutoRefCount.h"
#include "misc/Quaternion.h"
#include "sg/cNullArrayAttributeEntryIterator.h" // cIArrayAttributeEntryIterator
#include "sg/cTSCameraSmoothValue.h"
#include "ui/cTSWinSceneDBShape.h"

#include <cstddef>
#include <cstdint>

namespace nTSSG {
class cIPerson;
} // namespace nTSSG

// 0x5c2a0a (__stdcall, 64 B): wraps `angle` into [0, 2*pi) using float step 6.2831855f.
float __stdcall WrapHeadAngle(float angle);

// The names of a node's attributes under one id (cIObjectGraphNode::MakeIterator51 fills an empty one).
struct HeadAttrRange {
    cRZAutoRefCount<nGZSceneGraph::cIArrayAttributeEntryIterator> mCursor;
    cRZAutoRefCount<nGZSceneGraph::cIArrayAttributeEntryIterator> mBegin;
    cRZAutoRefCount<nGZSceneGraph::cIArrayAttributeEntryIterator> mEnd;

    void Assign(const HeadAttrRange &other); // 0x5c2455
    void ResetToBegin();                     // 0x5c2a4a
};
static_assert(sizeof(HeadAttrRange) == sizeof(nGZSceneGraph::cArrayAttributeEntryRange), "HeadAttrRange layout");

// 0x5c250a (__cdecl, 26 B): the entry at the cursor.
nGZSceneGraph::cArrayAttributeEntryName __cdecl ReadHeadAttrIdName(nGZSceneGraph::cIArrayAttributeEntryIterator *cursor);

// The brush a round head window is cleared with (in the game an unnamed namespace's class, vtable 0xdd9574): the shape's
// depth goes to the far plane with nothing drawn in it, so that the head shows only inside the shape.
class cViewportBrush : public nGZGraphic4::cIDraw2DMaterial {
public:
    static constexpr uint32_t kVTable = 0xdd9574;
    static const void *OwnVTable();

    cViewportBrush(); // 0x5c23ac

    bool QueryInterface(uint32_t riid, void **out) override; // 0x5c2aae
    uint32_t AddRef() override;                              // 0x148fb0 (folded)
    uint32_t Release() override;                             // 0x2c1170 (folded)
    nGZGraphic4::cIDeviceResource *GetStateBlock(nGZGraphic4::cIDraw2D *draw2d,
                                                 nGZGraphic4::cIDeviceDX *device) override; // 0x6c6a0 (folded): null
    void Draw(nGZGraphic4::cIDraw2D *draw2d, uint32_t kind, uint32_t count, const float *points,
              const float *values) override; // 0x5c2524
    virtual ~cViewportBrush();               // slot 5: 0x5c244e (deleting 0x5c24bf)

private:
    uint32_t mRefCount = 0;
};
static_assert(sizeof(cViewportBrush) == 8, "cViewportBrush size");

// A sim's body, counted through its aggregate (cIPerson has two bases with a count).
class ScenePersonRef {
public:
    ScenePersonRef() = default;
    ScenePersonRef(const ScenePersonRef &) = delete;
    ScenePersonRef &operator=(const ScenePersonRef &) = delete;
    ~ScenePersonRef() { Reset(); }

    void Reset(); // 0x258c70 (folded; eax-ignored: only our code calls ours)
    void **AsPPVoid()
    {
        Reset();
        return &mPerson;
    }
    nTSSG::cIPerson *Get() const { return static_cast<nTSSG::cIPerson *>(mPerson); }
    nTSSG::cIPerson *operator->() const { return Get(); }
    explicit operator bool() const { return mPerson != nullptr; }

private:
    void *mPerson = nullptr;
};
static_assert(sizeof(ScenePersonRef) == 4, "ScenePersonRef size");

// cITSWinPersonHead (iid 0x7c4db521, cTSWinPersonHead's third face at +0x16c, vtable 0xdd952c, 17 slots).
class cITSWinPersonHead : public cIGZUnknown {
public:
    static constexpr uint32_t kIID = 0x7c4db521;

    virtual cGZWin *AsWindow() = 0;                                                  // slot 3 (0x5c24f8, folded)
    virtual cTSWinSceneDBShape *AsShape() = 0;                                       // slot 4 (0x5c2503, folded)
    // Slot 5 (0x5c2de9): the head of `person` in its stored outfit (SetOutfitData's, when given): the clothes of an
    // outfit category (0: everyday), those parts of them (0: all).
    virtual bool SetPersonHead(cIGZUnknown *person, uint32_t category, uint32_t parts) = 0;
    // Slot 6 (0x5c2ba8): the head of `person` in the skins it wears on the lot, those outfit parts of them (0: the
    // head's), with its glasses and hat.
    virtual bool SetPersonOutfit(cIGZUnknown *person, uint32_t parts) = 0;
    virtual bool SetLightingMode(bool full) = 0;                                     // slot 7 (0x5c29bf)
    virtual bool SetTrackMouse(bool track) = 0;                                      // slot 8 (0x5c32d5)
    virtual bool SetLookAtPoint(int32_t x, int32_t y) = 0;                           // slot 9 (0x5c32e7)
    virtual bool SetCameraAngle(float degrees) = 0;                                  // slot 10 (0x5c2b6c, folded)
    virtual bool SetRoundClip(bool round) = 0;                                       // slot 11 (0x5c2b60)
    virtual bool SetZoomScale(float scale) = 0;                                      // slot 12 (0x5c2b50)
    virtual void SetNeedsUpdate(bool value) = 0;                                     // slot 13 (0x5c2b30)
    virtual void GetBaseRotation(math::Quaternion *out) = 0;                         // slot 14 (0x5c29ad, folded)
    virtual void SetBaseRotation(const math::Quaternion *q) = 0;                     // slot 15 (0x5c2b3e, folded)
    // Slot 16 (0x5c3314): the outfit the next SetPersonHead shows, copied; the other two arguments are not used.
    virtual void SetOutfitData(nTSCASCore::cITSSimOutfitData *outfit, uint32_t unused1, uint32_t unused2) = 0;
};

// cTSWinPersonHead (0x1e0 bytes, /O1): a scene window showing a Sim's head, with cursor tracking,
// smooth yaw/pitch interpolation, optional circular 2D clip mask, and outfit/head attachment.
//
// Faces (RTTI order):
//   +0x000 cITSWinSceneDBShape (game vtable 0xdd91e8, 34 slots; slot 33 UpdateHeadOrientation)
//   +0x004 cGZWin (game vtable 0xdd9274, 173 slots)
//   +0x16c cITSWinPersonHead (game vtable 0xdd952c, 17 slots)
class cTSWinPersonHead : public cTSWinSceneDBShape, public cITSWinPersonHead {
public:
    static constexpr uint32_t kSize = 0x1e0;
    static constexpr uint32_t kIid = 0xfc4f8bf7;
    static constexpr uint32_t kVTable = 0xdd91e8;
    static constexpr uint32_t kWinVTable = 0xdd9274;
    static constexpr uint32_t kHeadVTable = 0xdd952c;

    static const void *OwnVTable();
    static const void *OwnWinVTable();
    static const void *OwnHeadVTable();

    static cITSWinPersonHead *__cdecl Create(); // 0x5c2686 (factory; returns the +0x16c face)

    cTSWinPersonHead();                    // 0x5c224f
    ~cTSWinPersonHead() noexcept override; // 0x5c23b9 (deleting 0x5c249d)

    cTSWinPersonHead(const cTSWinPersonHead &) = delete;
    cTSWinPersonHead &operator=(const cTSWinPersonHead &) = delete;

    // cIGZUnknown (all three faces; +4 thunk 0x5c2a9b, +364 thunk 0x5c2aa3)
    bool QueryInterface(uint32_t riid, void **out) override; // 0x5c2a6d
    uint32_t AddRef() override { return cGZWin::AddRef(); }
    uint32_t Release() override { return cGZWin::Release(); }

    // Primary face (+0) new slot 33
    virtual void UpdateHeadOrientation(); // 0x5c3b16

    // cGZWin (+4) overrides
    bool Activate() override;                                                        // slot 4, 0x5c29ee
    bool Teardown() override;                                                        // slot 5, 0x5c3af6
    void SetArea(int32_t left, int32_t top, int32_t right, int32_t bottom) override; // slot 64, 0x5c2af8
    bool Draw() override;                                                            // slot 101, 0x5c26cf

    // cITSWinPersonHead (+364)
    cGZWin *AsWindow() override { return static_cast<cGZWin *>(this); }                  // slot 3 (0x5c24f8)
    cTSWinSceneDBShape *AsShape() override { return static_cast<cTSWinSceneDBShape *>(this); } // slot 4 (0x5c2503)
    bool SetPersonHead(cIGZUnknown *person, uint32_t category, uint32_t parts) override; // slot 5, 0x5c2de9
    bool SetPersonOutfit(cIGZUnknown *person, uint32_t parts) override;                  // slot 6, 0x5c2ba8
    bool SetLightingMode(bool full) override;                                            // slot 7, 0x5c29bf
    bool SetTrackMouse(bool track) override;                                             // slot 8, 0x5c32d5
    bool SetLookAtPoint(int32_t x, int32_t y) override;                                  // slot 9, 0x5c32e7
    bool SetCameraAngle(float degrees) override;                                         // slot 10, 0x5c2b6c
    bool SetRoundClip(bool round) override;                                              // slot 11, 0x5c2b60
    bool SetZoomScale(float scale) override;                                             // slot 12, 0x5c2b50
    void SetNeedsUpdate(bool value) override;                                            // slot 13, 0x5c2b30
    void GetBaseRotation(math::Quaternion *out) override;                                // slot 14, 0x5c29ad
    void SetBaseRotation(const math::Quaternion *q) override;                            // slot 15, 0x5c2b3e
    void SetOutfitData(nTSCASCore::cITSSimOutfitData *outfit, uint32_t, uint32_t) override; // slot 16, 0x5c3314

    // 0x5c435c: the person and its model let go; always true.
    bool ClearPerson();
    // 0x5c3362: shows `model`, the person's skeleton in its skins and `stretch` times as tall, posed, with the head's
    // surroundings in the middle of the view. False without a person or a "head" node.
    bool AttachHead(nGZSceneGraph::cICompositionTreeNode *model, float stretch);

    cRZAutoRefCount<nGZSceneGraph::cITransformNode> mHeadNode;        // +0x170: the "head" node in mShapeNode
    ScenePersonRef mPerson;                                           // +0x174
    cRZAutoRefCount<nGZSceneGraph::cICompositionTreeNode> mShapeNode; // +0x178: the skeleton
    math::Quaternion mBaseRotation{};        // +0x17c
    bool mTrackMouse = false;                // +0x18c
    bool mUnidentified18D = false;           // +0x18d
    bool mNeedsUpdate = false;               // +0x18e (DEVIATION(init): zeroed here; original leaves uninitialized)
    bool mUseRoundClip = false;              // +0x18f
    bool mSmoothSnapPending = false;         // +0x190
    uint8_t mAlignmentAfterSnap[3]{};        // +0x191..+0x193 alignment padding (DEVIATION(init): zeroed here)
    int32_t mLookAtX = -1;                   // +0x194
    int32_t mLookAtY = -1;                   // +0x198
    float mZoomScale = 1.0f;                 // +0x19c: FrameShapeZoom's
    cTSCameraSmoothFloat mYawSmooth{};       // +0x1a0 (DEVIATION(init): mUnidentified00 zeroed here)
    cTSCameraSmoothFloat mPitchSmooth{};     // +0x1bc (DEVIATION(init): mUnidentified00 zeroed here)
    uint32_t mLastTickMs = 0;                // +0x1d8 (DEVIATION(init): zeroed here; original leaves uninitialized)
    cRZAutoRefCount<nTSCASCore::cITSSimOutfitData> mOutfitData; // +0x1dc

private:
    void PoseModel(nGZSceneDBAnim::cIChoreoQueue *queue, float stretch);
    void CenterHead();
};

static_assert(sizeof(cTSWinPersonHead) == cTSWinPersonHead::kSize, "cTSWinPersonHead size");
static_assert(offsetof(cTSWinPersonHead, mHeadNode) == 0x170, "mHeadNode offset");
static_assert(offsetof(cTSWinPersonHead, mPerson) == 0x174, "mPerson offset");
static_assert(offsetof(cTSWinPersonHead, mShapeNode) == 0x178, "mShapeNode offset");
static_assert(offsetof(cTSWinPersonHead, mBaseRotation) == 0x17c, "mBaseRotation offset");
static_assert(offsetof(cTSWinPersonHead, mTrackMouse) == 0x18c, "mTrackMouse offset");
static_assert(offsetof(cTSWinPersonHead, mNeedsUpdate) == 0x18e, "mNeedsUpdate offset");
static_assert(offsetof(cTSWinPersonHead, mUseRoundClip) == 0x18f, "mUseRoundClip offset");
static_assert(offsetof(cTSWinPersonHead, mSmoothSnapPending) == 0x190, "mSmoothSnapPending offset");
static_assert(offsetof(cTSWinPersonHead, mLookAtX) == 0x194, "mLookAtX offset");
static_assert(offsetof(cTSWinPersonHead, mLookAtY) == 0x198, "mLookAtY offset");
static_assert(offsetof(cTSWinPersonHead, mZoomScale) == 0x19c, "mZoomScale offset");
static_assert(offsetof(cTSWinPersonHead, mYawSmooth) == 0x1a0, "mYawSmooth offset");
static_assert(offsetof(cTSWinPersonHead, mPitchSmooth) == 0x1bc, "mPitchSmooth offset");
static_assert(offsetof(cTSWinPersonHead, mLastTickMs) == 0x1d8, "mLastTickMs offset");
static_assert(offsetof(cTSWinPersonHead, mOutfitData) == 0x1dc, "mOutfitData offset");

extern "C" const OwnedVTable ts2_cViewportBrush_vftable;
inline const void *cViewportBrush::OwnVTable() { return &ts2_cViewportBrush_vftable; }

extern "C" const OwnedVTable ts2_cTSWinPersonHead_vftable;
extern "C" const OwnedVTable ts2_cTSWinPersonHead_win_vftable;
extern "C" const OwnedVTable ts2_cTSWinPersonHead_head_vftable;
inline const void *cTSWinPersonHead::OwnVTable() { return &ts2_cTSWinPersonHead_vftable; }
inline const void *cTSWinPersonHead::OwnWinVTable() { return &ts2_cTSWinPersonHead_win_vftable; }
inline const void *cTSWinPersonHead::OwnHeadVTable() { return &ts2_cTSWinPersonHead_head_vftable; }
