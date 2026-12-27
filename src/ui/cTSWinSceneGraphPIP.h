#pragma once
#include "game/owned.h"
#include "gz/cGZWin.h"
#include "gz/cRZAutoRefCount.h"
#include "sg/cIViewerRefNode.h"
#include "ui/cTSWinProcPIP.h" // cITSWinSceneGraphPIP

#include <cstddef>
#include <cstdint>

// cTSWinSceneGraphPIP (COM class 0x6980d81a, 0x114 bytes; RVAs 1.18.0.187): the control that shows a second view of the
// scene in a window, for the live view's picture-in-picture (cTSWinProcPIP places its camera). It has a viewer node of its
// own, which it puts into the scene it is given, and draws through it over its own area.
//   +0x00 cGZWin (the game's vtable 0xde4474)
//   +0xf8 cITSWinSceneGraphPIP (0xde472c)
//
// A real class. The game makes one only through the COM factory, which is hooked, so every slot is in effect.
class cTSWinSceneGraphPIP : public cGZWin, public cITSWinSceneGraphPIP {
public:
    static constexpr uint32_t kSize = 0x114;
    static constexpr uint32_t kOriginalVTable = 0xde4474;
    static constexpr uint32_t kOriginalViewVTable = 0xde472c;
    static const void *OwnVTable();
    static const void *OwnViewVTable();

    static cITSWinSceneGraphPIP *__cdecl Create(); // 0x62a86b: the COM factory

    cTSWinSceneGraphPIP();                    // 0x62a72d
    ~cTSWinSceneGraphPIP() noexcept override; // 0x62a7ea (deleting: slot 170, 0x62a849)
    cTSWinSceneGraphPIP(const cTSWinSceneGraphPIP &) = delete;
    cTSWinSceneGraphPIP &operator=(const cTSWinSceneGraphPIP &) = delete;

    // cIGZUnknown, shared by the two faces.
    bool QueryInterface(uint32_t riid, void **ppv) override; // slot 0, 0x62aafe
    uint32_t AddRef() override { return cGZWin::AddRef(); }
    uint32_t Release() override { return cGZWin::Release(); }

    // cGZWin
    bool Activate() override;                                                        // slot 4, 0x62aae6
    bool Teardown() override;                                                        // slot 5, 0x62acdd
    void SetArea(int32_t left, int32_t top, int32_t right, int32_t bottom) override; // slot 64, folded 0x5c6af5
    bool Draw() override;                                                            // slot 101, 0x62a8b4

    // cITSWinSceneGraphPIP
    cIGZUnknown *AsIGZWin() override { return static_cast<cIGZWin *>(this); }       // slot 3, folded 0x5b8509
    float GetFieldOfView() override { return mFieldOfView; }                        // slot 4, folded 0x2a3870
    bool HasNoTarget() override { return !mTarget; }                                // slot 5, 0x54dd20
    nGZSceneGraph::cIViewerRefNode *GetCamera() override { return mCamera.Get(); } // slot 6, folded
    void SetFlags(uint32_t mask, bool on) override;                                 // slot 7, 0x62ab69
    void SetTarget(nGZSceneGraph::cISceneNode *scene) override;                     // slot 8, 0x62ab87
    void UpdateCamera(const nGZSceneGraph::cRigidTransform *view, const nGZCompGeom::Vec3 *point,
                      float distance) override;                                     // slot 9, 0x62abda
    void SetCameraOffset(float nearClip, float farClip) override;                   // slot 10, 0x62ab50

    cRZAutoRefCount<nGZSceneGraph::cISceneNode> mTarget;     // +0xfc: the scene shown
    cRZAutoRefCount<nGZSceneGraph::cIViewerRefNode> mCamera; // +0x100
    uint32_t mViewFlags = 0;                                 // +0x104: kHideSelected; nothing in the class reads them
    float mFieldOfView = 0.4f;                               // +0x108
    float mNearClip = 0.1f;                                  // +0x10c
    float mFarClip = 500.0f;                                 // +0x110

private:
    void DrawScene();
};
static_assert(sizeof(cTSWinSceneGraphPIP) == cTSWinSceneGraphPIP::kSize, "size");
static_assert(offsetof(cTSWinSceneGraphPIP, mTarget) == 0xfc, "layout");
static_assert(offsetof(cTSWinSceneGraphPIP, mCamera) == 0x100, "layout");
static_assert(offsetof(cTSWinSceneGraphPIP, mViewFlags) == 0x104, "layout");
static_assert(offsetof(cTSWinSceneGraphPIP, mFieldOfView) == 0x108, "layout");
static_assert(offsetof(cTSWinSceneGraphPIP, mFarClip) == 0x110, "layout");

extern "C" const OwnedVTable ts2_cTSWinSceneGraphPIP_vftable;
extern "C" const OwnedVTable ts2_cTSWinSceneGraphPIP_view_vftable;
inline const void *cTSWinSceneGraphPIP::OwnVTable() { return &ts2_cTSWinSceneGraphPIP_vftable; }
inline const void *cTSWinSceneGraphPIP::OwnViewVTable() { return &ts2_cTSWinSceneGraphPIP_view_vftable; }
