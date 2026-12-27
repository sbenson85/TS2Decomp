#pragma once
// cTSWinProcPIP (0x60 bytes; RVAs 1.18.0.187): the window procedure of the live view's picture-in-picture window: a
// small second view (cTSWinSceneGraphPIP) that follows an object out of the main view, or keeps the place the main view
// left when the player swapped the two. The window sits in the main window's lower right corner, above the options panel,
// until the player drags it by its frame.
//
// Faces: cRZWinProc4 (the game's vtable 0xdf9828, 28 slots) and cITSWinProcPIP (0xdf989c at +8, 8 slots). The main toolbar
// makes the only one (its message 0xd1) and keeps the +8 face at +0xdc.
#include "compgeom/CompGeom.h"
#include "gz/cRZAutoRefCount.h"
#include "ifaces/GscObjectTable.h"
#include "ifaces/cIGZWin.h"
#include "misc/Quaternion.h"
#include "rz/cRZWinProc4.h"
#include "sg/cIViewerRefNode.h"

#include <cstddef>
#include <cstdint>

// cTSWinSceneGraphPIP's face (iid 0x8980d835, 11 slots, vtable 0xde472c): docs/subsystems/scenegraph/ts-win-pip.md.
class cITSWinSceneGraphPIP : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0x8980d835;
    static constexpr uint32_t kHideSelected = 1; // SetFlags: set when the setting "livePIP" is off (name tentative)

    virtual cIGZUnknown *AsIGZWin() = 0;                         // slot 3
    virtual float GetFieldOfView() = 0;                          // slot 4
    virtual bool HasNoTarget() = 0;                              // slot 5, 0x54dd20
    virtual nGZSceneGraph::cIViewerRefNode *GetCamera() = 0;     // slot 6
    virtual void SetFlags(uint32_t mask, bool on) = 0;           // slot 7, 0x62ab69
    virtual void SetTarget(nGZSceneGraph::cISceneNode *scene) = 0; // slot 8, 0x62ab87: the scene shown, null for none
    // slot 9, 0x62abda: the camera `distance` away from `point`, turned as `view` is.
    virtual void UpdateCamera(const nGZSceneGraph::cRigidTransform *view, const nGZCompGeom::Vec3 *point, float distance) = 0;
    virtual void SetCameraOffset(float nearClip, float farClip) = 0; // slot 10, 0x62ab50
};

class cITSWinProcPIP : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0x6cbf8d2e;

    virtual bool Load() = 0;                    // slot 3, 0x76d766: the window's script loaded, with this as its procedure
    virtual bool Unload() = 0;                  // slot 4, 0x76e2de: the window destroyed; false when there is none
    virtual void Follow(uint32_t objectId) = 0; // slot 5, 0x76e09f: shown, unless the object is in the main view (0: hidden)
    virtual void StopFollowing() = 0;           // slot 6, 0x76d622: hidden
    virtual ifaces::cIGZWin *GetWindow() = 0;   // slot 7, folded 0x147a30
};

class cTSWinProcPIP : public cRZWinProc4, public cITSWinProcPIP {
public:
    static constexpr uint32_t kSize = 0x60;
    static constexpr uint32_t kOriginalVTable = 0xdf9828;
    static constexpr uint32_t kOriginalFaceVTable = 0xdf989c;

    cTSWinProcPIP();           // 0x76cfc2
    ~cTSWinProcPIP() noexcept override; // 0x76d03c; deleting, slot 5: 0x76d0e0
    cTSWinProcPIP(const cTSWinProcPIP &) = delete;
    cTSWinProcPIP &operator=(const cTSWinProcPIP &) = delete;

    bool QueryInterface(uint32_t riid, void **out) override; // 0x76dfac: false for a null `out`
    uint32_t AddRef() override { return cRZWinProc4::AddRef(); }
    uint32_t Release() override { return cRZWinProc4::Release(); }

    // ---- cRZWinProc4 ----
    bool DoWinProcMessage(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 3, 0x76d0ff
    bool OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message) override;    // slot 6, 0x76e309: attached to `window`
    bool OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message) override;    // slot 7, 0x76e896: detached
    bool OnGenMessage3(ifaces::cIGZWin *window, int32_t param1) override;            // slot 8, 0x76e8c7: the screen changed size
    bool OnCommand(ifaces::cIGZWin *window, WindowMessage *message) override;        // slot 13, 0x76e69a

    // The class's own slots.
    virtual bool OnButtonClick(ifaces::cIGZWin *window, WindowMessage *message);   // slot 25, 0x76e45d
    virtual bool OnButtonPressed(ifaces::cIGZWin *window, WindowMessage *message); // slot 26, 0x76e5ff
    // slot 27, 0x76d487: the centre of the largest thing drawn under `model`, raised by half its height above the ground.
    virtual nGZCompGeom::Vec3 GetCenter(nGZSceneGraph::cICompositionTreeNode *model);

    // ---- cITSWinProcPIP ----
    bool Load() override;
    bool Unload() override;
    void Follow(uint32_t objectId) override;
    void StopFollowing() override;
    ifaces::cIGZWin *GetWindow() override { return mWindow.Get(); }

private:
    friend struct cTSWinProcPIPLayout;

    // 0x76deb6: the window back to its corner, unless the player has placed it; `post`: with a message, not at once.
    void MoveToCorner(bool post);
    bool IsInMainView(uint32_t objectId); // 0x76dd8a: true without a camera to ask
    void KeepInside(ifaces::cIGZWin *main);
    void DragToPointer();
    void UpdateCamera();
    void SwapWithMainView();
    ifaces::GscObjectTable *ObjectTable() const;
    // An object that moves about by itself (a person or a car, by its type) is followed; any other keeps the centre it had.
    static bool MovesAbout(ifaces::cTSObject *object);
    static nGZCompGeom::Vec3 GroundPosition(ifaces::cTSObject *object);

    cRZAutoRefCount<ifaces::cIGZWin> mWindow;               // +0x0c
    cRZAutoRefCount<cITSWinSceneGraphPIP> mView;            // +0x10 the window's control 0xa1
    cRZAutoRefCount<cIGZUnknown> mObjectTable;              // +0x14
    cRZAutoRefCount<nGZSceneGraph::cIViewerRefNode> mCamera; // +0x18 the main view's
    // DEVIATION(init): 0x76cfc2 leaves +0x1c and +0x24..+0x33 unwritten; each is stored before it is read.
    uint32_t mFollowedObject = 0;                           // +0x1c 0: mPosition is shown
    bool mDragging = false;                                 // +0x20
    bool mPlacedByUser = false;                             // +0x21
    int32_t mDragX = 0, mDragY = 0;     // +0x24 the pointer's place in the window when the drag began
    int32_t mMarginX = 0, mMarginY = 0; // +0x2c the window's place from the main window's right and bottom edges
    float mDistance = 0.0f;             // +0x34 the camera's from what it shows
    nGZCompGeom::Vec3 mPosition{};      // +0x38 what is shown when nothing is followed
    nGZCompGeom::Vec3 mCenter{};        // +0x44 the followed object's centre, when it cannot move
    math::Quaternion mRotation{0.0f, 0.0f, 0.0f, 1.0f}; // +0x50 the camera's
};
static_assert(sizeof(cTSWinProcPIP) == cTSWinProcPIP::kSize, "cTSWinProcPIP size");

struct cTSWinProcPIPLayout {
    using Self = cTSWinProcPIP;
    static_assert(offsetof(Self, mWindow) == 0xc && offsetof(Self, mView) == 0x10, "windows");
    static_assert(offsetof(Self, mObjectTable) == 0x14 && offsetof(Self, mCamera) == 0x18, "game objects");
    static_assert(offsetof(Self, mFollowedObject) == 0x1c && offsetof(Self, mDragging) == 0x20, "state");
    static_assert(offsetof(Self, mPlacedByUser) == 0x21 && offsetof(Self, mDragX) == 0x24, "drag");
    static_assert(offsetof(Self, mMarginX) == 0x2c && offsetof(Self, mDistance) == 0x34, "margins");
    static_assert(offsetof(Self, mPosition) == 0x38 && offsetof(Self, mCenter) == 0x44, "places");
    static_assert(offsetof(Self, mRotation) == 0x50, "rotation");
};
