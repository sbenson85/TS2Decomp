#pragma once
#include "game/owned.h"
#include "gz/cIGZUnknown.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/cRZWinProc4.h"

#include <cstddef>
#include <cstdint>

class cIGZWinGen;

// cITSWinProcCameraCtrl (iid 0x10907051, 3 slots): the +8 face, with nothing of its own.
class cITSWinProcCameraCtrl : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0x10907051;
};

// cTSWinProcCameraCtrl (0x30 bytes; vtables 0xe03184, 29 slots, and 0xe031fc; RVAs 1.18.0.187): the buttons that turn
// and zoom a view of a Sim. While one is held down it keeps a speed; the view's owner asks for the speeds each frame.
class cTSWinProcCameraCtrl : public cRZWinProc4, public cITSWinProcCameraCtrl {
public:
    static constexpr uint32_t kSize = 0x30;
    static constexpr uint32_t kOriginalVTable = 0xe03184;
    static constexpr uint32_t kOriginalFaceVTable = 0xe031fc;

    static constexpr int32_t kCommandButtonHeld = 0x287259f8; // the third parameter: whether it is down

    enum Control : uint32_t {
        kPropertyHost = 0x9098034a,
        kTurnLeft = 0x2cafb772,
        kTurnRight = 0x4cafb7aa,
        kZoomOut = 0x2d486ac2,
        kZoomIn = 0x2d486acd,
    };

    static const void *OwnVTable();
    static const void *OwnFaceVTable();

    explicit cTSWinProcCameraCtrl(cIGZWinGen *window); // 0x7d9fc5: attached to `window` unless it is null
    ~cTSWinProcCameraCtrl() noexcept override;                 // 0x7da04b (deleting: 0x7da09c)
    cTSWinProcCameraCtrl(const cTSWinProcCameraCtrl &) = delete;
    cTSWinProcCameraCtrl &operator=(const cTSWinProcCameraCtrl &) = delete;

    bool QueryInterface(uint32_t riid, void **ppv) override; // slot 0, 0x7da105
    uint32_t AddRef() override { return cRZWinProc4::AddRef(); }
    uint32_t Release() override { return cRZWinProc4::Release(); }

    // cRZWinProc4
    bool OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 6, 0x7da14a: attached
    bool OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 7, 0x7da2ea: detached
    bool OnCommand(ifaces::cIGZWin *window, WindowMessage *message) override;     // slot 13, 0x7da25e

    virtual float GetZoomSpeed() { return mZoomSpeed; }           // slot 25, folded 0x410160: 0 with no button held
    virtual float GetTurnSpeed() { return mTurnSpeed; }           // slot 26, folded 0x164260: the same
    virtual float GetVerticalOffset() { return mVerticalOffset; } // slot 27, folded 0x450b70
    virtual float GetZoom(bool advance); // slot 28, 0x7da0bb: with `advance` a held button's speed is added first

    // 0x7c4c87: makes this the window's procedure; false without one.
    bool AttachTo(cIGZWinGen *window);

    float mTurnSpeed = 0.0f;                  // +0x0c
    float mUpAxisRotationSpeed = 0.01f;       // +0x10
    float mZoomSpeed = 0.0f;                  // +0x14
    float mZoomStep = 0.01f;                  // +0x18
    float mZoomMin = 0.1f;                    // +0x1c
    float mZoomMax = 10.0f;                   // +0x20
    float mZoom = 1.0f;                       // +0x24
    float mVerticalOffset = 0.0f;             // +0x28
    cRZAutoRefCount<ifaces::cIGZWin> mWindow; // +0x2c
};
static_assert(sizeof(cTSWinProcCameraCtrl) == cTSWinProcCameraCtrl::kSize, "size");
static_assert(offsetof(cTSWinProcCameraCtrl, mTurnSpeed) == 0x0c, "layout");
static_assert(offsetof(cTSWinProcCameraCtrl, mZoom) == 0x24, "layout");
static_assert(offsetof(cTSWinProcCameraCtrl, mWindow) == 0x2c, "layout");

// The game's RVA 0x7c4c87 (src/hook/tables/BusinessUI.cpp): runs the member. The original 0x6f891b calls it on a grid of another
// class (folded); both classes have their window procedure at +0, and the member uses nothing else of the object.
struct cTSWinProcCameraCtrlAdapters {
    static bool __fastcall AttachTo(cTSWinProcCameraCtrl *self, void *, cIGZWinGen *window);
};

extern "C" const uint8_t cTSWinProcCameraCtrl_Constructor; // 0x7d9fc5
extern "C" const uint8_t cTSWinProcCameraCtrl_Destructor;  // 0x7da04b
extern "C" const OwnedVTable ts2_cTSWinProcCameraCtrl_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcCameraCtrl_face_vftable;
inline const void *cTSWinProcCameraCtrl::OwnVTable() { return &ts2_cTSWinProcCameraCtrl_vftable; }
inline const void *cTSWinProcCameraCtrl::OwnFaceVTable() { return &ts2_cTSWinProcCameraCtrl_face_vftable; }
