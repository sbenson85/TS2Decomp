#pragma once
// The tools that move the camera with the mouse, on a lot and in a neighbourhood. They do not move it themselves: they send
// the active camera controller events (nGZEvent::cEventAttribute), and only a cITSCameraSmoothSims1Controller takes them.
// RVAs are 1.18.0.187.
#include "game/owned.h"
#include "gz/cRZAutoRefCount.h"
#include "ts/UserTools.h"
#include "ui/cIGZWinBitmap.h"

#include <cstddef>
#include <cstdint>

TS2_OWNED_STATIC(void *, d9a0a0); // the import slot of SetDIBits (as in game/import_slots.h)

class cIGZScriptableControlSet;
class cIGZWinMgr;
class cITSCameraControllerManager;
class cTSCursorDynamicW32;
class cIGZWin;
namespace nGZEvent {
class cIEventHeader;
struct cEventAttribute;
} // namespace nGZEvent

// cTSUserToolCameraBase (vtable 0xde87bc, 38 slots; 0x2c bytes).
class cTSUserToolCameraBase : public cTSUserToolBase {
public:
    static constexpr uint32_t kVTable = 0xde87bc;

    cTSUserToolCameraBase();                    // 0x682db7
    ~cTSUserToolCameraBase() noexcept override; // 0x682e81 (deleting 0x682f36)

    // Looks up the camera controllers too.
    bool SetSceneGraphWin(cIGZUnknown *win) override; // 6: 0x68436b

    cITSCameraControllerManager *mCameras; // +0x1c (uncounted)
    int32_t mStartX;                       // +0x20: where the button went down
    int32_t mStartY;                       // +0x24
    bool mMoved;                           // +0x28: the mouse has left the place where it went down
    bool mDragging;                        // +0x29

protected:
    // The original has these inline.
    cIGZWin *SceneWindow() const;
    cIGZWinMgr *WindowManager() const; // the scene window's
    void CaptureInput() const;
    void ReleaseInput() const;
    void SendToCamera(const nGZEvent::cEventAttribute &event, nGZEvent::cIEventHeader *data) const;
    void MoveCameraBy(float x, float y) const; // the camera's speed, until it is told another
    static void CentreWindowAt(cIGZWin *window, int32_t x, int32_t y);
};
static_assert(offsetof(cTSUserToolCameraBase, mCameras) == 0x1c, "mCameras offset");
static_assert(offsetof(cTSUserToolCameraBase, mStartX) == 0x20, "mStartX offset");
static_assert(offsetof(cTSUserToolCameraBase, mStartY) == 0x24, "mStartY offset");
static_assert(offsetof(cTSUserToolCameraBase, mMoved) == 0x28, "mMoved offset");
static_assert(offsetof(cTSUserToolCameraBase, mDragging) == 0x29, "mDragging offset");
static_assert(sizeof(cTSUserToolCameraBase) == 0x2c, "cTSUserToolCameraBase size");

// cTSUserToolCameraRightClick (vtable 0xde8858, 38 slots; 0x434 bytes). A click moves the camera to what is under the
// mouse. With the button held the camera drifts, faster the further the mouse is from where it went down, and the cursor is
// an arrow that points the way.
class cTSUserToolCameraRightClick : public cTSUserToolCameraBase {
public:
    static constexpr uint32_t kClassId = 0x692ee7ee;
    static constexpr uint32_t kVTable = 0xde8858;
    static constexpr int32_t kArrowSide = 32;

    cTSUserToolCameraRightClick();                    // 0x682e06
    ~cTSUserToolCameraRightClick() noexcept override; // 0x682ed3 (deleting 0x682f93)

    static cIGZUnknown *__cdecl Create(); // 0x683689: the COM director's factory: new, uncounted

    bool Init(uint32_t a1) override;          // 4: 0x683730
    bool Shutdown() override;                 // 5: 0x6845af
    bool SetActive(uint32_t active) override; // 7: 0x6830b8
    uint32_t OnMouseEvent(uint32_t flags, uint32_t eventType, const int32_t *pos,
                          uint32_t modifiers) override; // 8: 0x683cb7
    uint32_t UnidentifiedSlot15() override;             // 15: 0x6836ca: the class id

    // 0x6834a5 (ret 8): the picture of the place where the button went down. 0x6845e9 takes it away.
    void ShowStartMark(int32_t x, int32_t y);
    void HideStartMark();
    // 0x68351d (ret 8): the camera drifts by the distance to where the button went down. Always true.
    bool Drift(int32_t x, int32_t y);
    // 0x6832df (ret 8): the camera moves to the object, or else to the place, under the mouse. Always true.
    bool CentreOn(int32_t x, int32_t y);

    // 0x684020 (the cursor's __thiscall, ret 0x10): draws the image on the cursor, turned by the angle.
    static void DrawTurned(cTSCursorDynamicW32 *cursor, const uint8_t *image, int32_t width, int32_t height, float angle);

    cTSCursorDynamicW32 *mCursor;                         // +0x2c (uncounted: the cursor manager holds it)
    cRZAutoRefCount<cIGZScriptableControlSet> mStartMark; // +0x30
    uint8_t mArrow[kArrowSide * kArrowSide];              // +0x34: how bright each pixel of it is
};
static_assert(offsetof(cTSUserToolCameraRightClick, mCursor) == 0x2c, "mCursor offset");
static_assert(offsetof(cTSUserToolCameraRightClick, mStartMark) == 0x30, "mStartMark offset");
static_assert(offsetof(cTSUserToolCameraRightClick, mArrow) == 0x34, "mArrow offset");
static_assert(sizeof(cTSUserToolCameraRightClick) == 0x434, "cTSUserToolCameraRightClick size");

// cTSUserToolCameraMiddleClick (vtable 0xde88f4, 38 slots; 0x40 bytes). With the button held the camera turns with the
// mouse. The mouse itself is hidden and put back where it was after each move; a picture stands there.
class cTSUserToolCameraMiddleClick : public cTSUserToolCameraBase {
public:
    static constexpr uint32_t kClassId = 0x4bb0ef8e;
    static constexpr uint32_t kVTable = 0xde88f4;

    cTSUserToolCameraMiddleClick();                    // 0x682dd3
    ~cTSUserToolCameraMiddleClick() noexcept override; // 0x682e8c (deleting 0x682f74)

    static cIGZUnknown *__cdecl Create(); // 0x683657: the COM director's factory: new, uncounted

    bool Shutdown() override;                 // 5: 0x68459f
    bool SetActive(uint32_t active) override; // 7: 0x6830a7
    uint32_t OnMouseEvent(uint32_t flags, uint32_t eventType, const int32_t *pos,
                          uint32_t modifiers) override; // 8: 0x683a0e
    uint32_t UnidentifiedSlot15() override;             // 15: 0x6836c4: the class id

    void EndRotation();                // 0x6831aa
    void ShowIcon(const int32_t *pos); // 0x684397 (ret 4)
    void RemoveIcon();                 // 0x6836e2

    int32_t mLastX;                       // +0x2c: what a move is measured from
    int32_t mLastY;                       // +0x30
    bool mIgnoreMove;                     // +0x34: the next move is only the mouse being put back
    cRZAutoRefCount<cIGZWinBitmap> mIcon; // +0x38
    int32_t mHideCount;                   // +0x3c: how often the mouse was hidden
};
static_assert(offsetof(cTSUserToolCameraMiddleClick, mLastX) == 0x2c, "mLastX offset");
static_assert(offsetof(cTSUserToolCameraMiddleClick, mIgnoreMove) == 0x34, "mIgnoreMove offset");
static_assert(offsetof(cTSUserToolCameraMiddleClick, mIcon) == 0x38, "mIcon offset");
static_assert(offsetof(cTSUserToolCameraMiddleClick, mHideCount) == 0x3c, "mHideCount offset");
static_assert(sizeof(cTSUserToolCameraMiddleClick) == 0x40, "cTSUserToolCameraMiddleClick size");

// cTSUserToolCameraHandDrag (vtable 0xde8990, 38 slots; 0x30 bytes). While it is active, the ground follows the mouse.
class cTSUserToolCameraHandDrag : public cTSUserToolCameraBase {
public:
    static constexpr uint32_t kClassId = 0x69518882;
    static constexpr uint32_t kVTable = 0xde8990;

    cTSUserToolCameraHandDrag() = default;
    ~cTSUserToolCameraHandDrag() noexcept override = default; // folded into the base's (deleting 0x682f55)

    static cIGZUnknown *__cdecl Create(); // 0x683616: the COM director's factory: new, uncounted

    bool SetActive(uint32_t active) override; // 7: 0x682fb5
    uint32_t OnMouseEvent(uint32_t flags, uint32_t eventType, const int32_t *pos,
                          uint32_t modifiers) override; // 8: 0x6838db
    uint32_t UnidentifiedSlot15() override;             // 15: 0x6836be: the class id

    bool mFirstEvent; // +0x2c: the next event is where the drag starts (set by SetActive, not by the constructor)
};
static_assert(offsetof(cTSUserToolCameraHandDrag, mFirstEvent) == 0x2c, "mFirstEvent offset");
static_assert(sizeof(cTSUserToolCameraHandDrag) == 0x30, "cTSUserToolCameraHandDrag size");
