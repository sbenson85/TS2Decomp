#pragma once
#include "game/owned.h"
#include "gz/cIGZUnknown.h"
#include "gz/cRZAutoRefCount.h"
#include "ui/cTSWinSceneDBShape.h"

#include <cstddef>
#include <cstdint>

namespace nGZSceneDBAnim {
class cIChoreoQueue;
} // namespace nGZSceneDBAnim

// 0x3ad940 (__cdecl): applies fat and (for ages 0x13..0x32) pregnant morph weights to choreoQueue and its owner
// composition-tree node's topmorphs/botmorphs named pairs.
void __cdecl ApplyOutfitMorphs(int32_t ageAttr, uint32_t morphFlags, nGZSceneDBAnim::cIChoreoQueue *choreoQueue);

// cITSWinSimView (iid 0xa8e291d3, cTSWinSimView's third face at +0x16c, vtable 0xde2b40, 15 slots).
class cITSWinSimView : public cIGZUnknown {
public:
    static constexpr uint32_t kIID = 0xa8e291d3;

    virtual cGZWin *AsWindow() = 0;                                                                   // slot 3 (0x5c24f8 -> 0x1c04e0, folded)
    virtual cTSWinSceneDBShape *AsShape() = 0;                                                        // slot 4 (0x5c2503, folded)
    virtual int32_t LoadProperties() = 0;                                                             // slot 5 (0x627a83)
    virtual void SetSim(cIGZUnknown *sim, uint32_t category, uint32_t outfitFlags) = 0;               // slot 6 (0x62866b)
    virtual void SetOutfit(cIGZUnknown *outfit, uint32_t category, uint32_t outfitFlags,
                           bool rotateHalfPi) = 0;                                                    // slot 7 (0x627e26)
    virtual void ApplyBodyMorphs() = 0;                                                               // slot 8 (0x627958)
    virtual bool QueryOutfitInterface(uint32_t riid, void **ppv) = 0;                                 // slot 9 (0x6279f7, folded)
    virtual void ApplySpeciesSettings() = 0;                                                          // slot 10 (0x6287a3)
    virtual bool SetCameraAngle(float degrees) = 0;                                                   // slot 11 (0x5c2b6c, folded)
    virtual bool SetZoomFactor(float factor) = 0;                                                     // slot 12 (0x627dcc)
    virtual bool SetCameraTilt(float zoom, float tilt, bool updateNow) = 0;                           // slot 13 (0x627ddc)
    virtual void RotateYaw(float delta) = 0;                                                          // slot 14 (0x627a1b -> 0x627a07)
};

// cTSWinSimView (0x194 bytes, /O1): a scene window displaying a full Sim or pet outfit, with property-driven
// lighting/camera setup, pose animation selection, dynamics attachment, and pelvis-centered bounds framing.
//
// Faces (RTTI order):
//   +0x000 cITSWinSceneDBShape (game vtable 0xde2800, 33 slots)
//   +0x004 cGZWin (game vtable 0xde2888, 173 slots)
//   +0x16c cITSWinSimView (game vtable 0xde2b40, 15 slots)
class cTSWinSimView : public cTSWinSceneDBShape, public cITSWinSimView {
public:
    static constexpr uint32_t kSize = 0x194;
    static constexpr uint32_t kVTable = 0xde2800;
    static constexpr uint32_t kWinVTable = 0xde2888;
    static constexpr uint32_t kSimViewVTable = 0xde2b40;

    static const void *OwnVTable();
    static const void *OwnWinVTable();
    static const void *OwnSimViewVTable();

    static cITSWinSimView *__cdecl Create(); // 0x62797c (factory; returns +0x16c face)

    cTSWinSimView();                    // 0x627835
    ~cTSWinSimView() noexcept override; // 0x6278bd (deleting 0x62792b)
    // 0x62792b (__thiscall, primary face): +4 slot 170 thunk (0x627923) adjusts ecx by -4 before jumping here.
    static cTSWinSimView *__fastcall DeletingDestructor(cTSWinSimView *self, void *, uint32_t flags);

    cTSWinSimView(const cTSWinSimView &) = delete;
    cTSWinSimView &operator=(const cTSWinSimView &) = delete;

    // cIGZUnknown (all three faces; +4 thunk 0x627d6e, +364 thunk 0x627d76)
    bool QueryInterface(uint32_t riid, void **ppv) override; // 0x627d2b
    uint32_t AddRef() override { return cGZWin::AddRef(); }
    uint32_t Release() override { return cGZWin::Release(); }

    // cITSWinSceneDBShape (+0) / cITSWinSimView (+364 slot 14 thunk 0x627a1b)
    void RotateYaw(float delta) override; // +0 slot 26 (0x627a07)

    // cGZWin (+4) overrides
    bool Activate() override;                       // slot 4 (0x627a26)
    bool Teardown() override;                       // slot 5 (0x62877e)
    void SetAreaRect(const int32_t *rect) override; // slot 63 (0x627d8c)
    bool Draw() override;                           // slot 101 (0x6279c5)

    // cITSWinSimView (+364)
    cGZWin *AsWindow() override { return static_cast<cGZWin *>(this); }                  // slot 3 (0x5c24f8)
    cTSWinSceneDBShape *AsShape() override { return static_cast<cTSWinSceneDBShape *>(this); } // slot 4 (0x5c2503)
    int32_t LoadProperties() override;                                                   // slot 5 (0x627a83)
    void SetSim(cIGZUnknown *sim, uint32_t category, uint32_t outfitFlags) override;     // slot 6 (0x62866b)
    void SetOutfit(cIGZUnknown *outfit, uint32_t category, uint32_t outfitFlags,
                   bool rotateHalfPi) override;                                          // slot 7 (0x627e26)
    void ApplyBodyMorphs() override;                                                     // slot 8 (0x627958)
    bool QueryOutfitInterface(uint32_t riid, void **ppv) override;                       // slot 9 (0x6279f7)
    void ApplySpeciesSettings() override;                                                // slot 10 (0x6287a3)
    bool SetCameraAngle(float degrees) override;                                         // slot 11 (0x5c2b6c)
    bool SetZoomFactor(float factor) override;                                           // slot 12 (0x627dcc)
    bool SetCameraTilt(float zoom, float tilt, bool updateNow) override;                 // slot 13 (0x627ddc)

    cRZAutoRefCount<cIGZUnknown> mSim;    // +0x170 (QI 0x5a69d3d5; released second in dtor)
    cRZAutoRefCount<cIGZUnknown> mOutfit; // +0x174 (released first in dtor)
    int32_t mPersonAgeAttr = -1;          // +0x178 (person data 0x3a)
    uint32_t mAgeCode = 3u;               // +0x17c (mapped via 0xb5b660)
    uint32_t mGender = 0u;                // +0x180 (mapped via 0x701be0)
    uint32_t mSpecies = 0u;               // +0x184 (mapped via 0xb5b700)
    int32_t mPersonDataAttr = -1;         // +0x188 (person data 0x51)
    float mZoomFactor = 1.0f;             // +0x18c
    float mCameraTilt = 0.0f;             // +0x190
};

static_assert(sizeof(cTSWinSimView) == cTSWinSimView::kSize, "cTSWinSimView size");
static_assert(offsetof(cTSWinSimView, mSim) == 0x170, "mSim offset");
static_assert(offsetof(cTSWinSimView, mOutfit) == 0x174, "mOutfit offset");
static_assert(offsetof(cTSWinSimView, mPersonAgeAttr) == 0x178, "mPersonAgeAttr offset");
static_assert(offsetof(cTSWinSimView, mAgeCode) == 0x17c, "mAgeCode offset");
static_assert(offsetof(cTSWinSimView, mGender) == 0x180, "mGender offset");
static_assert(offsetof(cTSWinSimView, mSpecies) == 0x184, "mSpecies offset");
static_assert(offsetof(cTSWinSimView, mPersonDataAttr) == 0x188, "mPersonDataAttr offset");
static_assert(offsetof(cTSWinSimView, mZoomFactor) == 0x18c, "mZoomFactor offset");
static_assert(offsetof(cTSWinSimView, mCameraTilt) == 0x190, "mCameraTilt offset");

extern "C" const OwnedVTable ts2_cTSWinSimView_vftable;
extern "C" const OwnedVTable ts2_cTSWinSimView_win_vftable;
extern "C" const OwnedVTable ts2_cTSWinSimView_simview_vftable;
inline const void *cTSWinSimView::OwnVTable() { return &ts2_cTSWinSimView_vftable; }
inline const void *cTSWinSimView::OwnWinVTable() { return &ts2_cTSWinSimView_win_vftable; }
inline const void *cTSWinSimView::OwnSimViewVTable() { return &ts2_cTSWinSimView_simview_vftable; }
