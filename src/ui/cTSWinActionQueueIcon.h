#pragma once
#include "game/owned.h"
#include "gz/cGZTimerService.h"
#include "gz/cGZWin.h"
#include "gz/cIGZBuffer.h"
#include "gz/cRZAutoRefCount.h"
#include "sg/cTSCameraSmoothValue.h"
#include "simantics/cTSInteraction.h"
#include "ui/cIGZWinBitmap.h"
#include "ui/cITSWinActionQueueIcon.h"

#include <cstddef>
#include <cstdint>

class cIGZScriptableControlSet;
class cITSObjectSelector;
class cITSPerson;

TS2_OWNED_STATIC(uint32_t, 10de53c); // ui_queue_delete

// cTSWinActionQueueIcon (0x184 bytes; RVAs 1.18.0.187): one icon of the live mode's action queue: the picture of the
// object an interaction is with, in one of two frames, marked when the interaction is the current one, cancelled or under
// the mouse. A click cancels the interaction. The queue (cTSUIActionQueue, 0x6c8a1e) makes them; there is no COM class.
//   +0x00 cGZWin (the game's vtable 0xdff1ac, 173 slots)
//   +0xf8 cITSWinActionQueueIcon (0xdff464, 13 slots)
//
// A real class. Its constructor is hooked, so nothing reaches the game's own tables.
class cTSWinActionQueueIcon : public cGZWin, public cITSWinActionQueueIcon {
public:
    static constexpr uint32_t kSize = 0x184;
    static constexpr uint32_t kFaceOffset = 0xf8;
    static constexpr uint32_t kOriginalVTable = 0xdff1ac;
    static constexpr uint32_t kOriginalIconVTable = 0xdff464;

    static constexpr uint32_t kScript = 0x609a1c0;

    // The windows of the icon's script: the two frames and the properties, then what is in a frame.
    enum Control : uint32_t {
        kQueueFrame = 0x100,
        kSubQueueFrame = 0x200,
        kProperties = 0x300,

        kPlainBorder = 1,
        kLinkedBorder = 2,
        kPicture = 3, // the picture it comes with has the icon's shape
        kCancelledMark = 4,
        kCurrentMark = 5,
        kHoverMark = 6,
        kPrebuiltBackground = 7, // behind the pictures that are not drawn for the icon
    };

    static const void *OwnVTable();
    static const void *OwnIconVTable();

    cTSWinActionQueueIcon();                    // 0x7ad3c6
    ~cTSWinActionQueueIcon() noexcept override; // 0x7ad5a4 (deleting: slot 170, 0x7ad6f5)

    // cIGZUnknown (both faces)
    bool QueryInterface(uint32_t riid, void **ppv) override; // slot 0, 0x7addbb
    uint32_t AddRef() override { return cGZWin::AddRef(); }
    uint32_t Release() override { return cGZWin::Release(); }

    // cGZWin
    bool Activate() override;                                         // slot 4, 0x7ad8bc
    bool Teardown() override;                                         // slot 5, 0x7ae5a3
    bool OnMouseDown(int32_t x, int32_t y, uint32_t keys) override;   // slot 155, 0x7ad7a9
    bool OnMouseDownR(int32_t x, int32_t y, uint32_t keys) override;  // slot 156, the same
    bool OnMouseEnter(uint32_t keys) override;                        // slot 162, 0x7ad7b3
    bool OnMouseExit(uint32_t keys) override;                         // slot 163, 0x7ad7bf
    bool OnTick(uint32_t time) override;                              // slot 164, 0x7ad7cb

    // cITSWinActionQueueIcon
    cIGZWin *AsIGZWin() override { return static_cast<cGZWin *>(this); } // slot 3, folded 0x5b8509
    bool Init() override;                                                // slot 4, 0x7ad9e3
    bool Show() override;                                                // slot 5, 0x7ae50c
    bool Remove() override;                                              // slot 6, 0x7ad88b
    bool SetInteraction(cITSInteraction *interaction) override;          // slot 7, 0x7ae28e
    void SlideTo(int32_t x, int32_t y) override;                         // slot 8, 0x7adc9d
    bool ShowsInteraction(cITSInteraction *interaction) override;        // slot 9, 0x7adc5a
    bool IsSubQueued() override;                                         // slot 10, 0x7adc87
    int32_t GetSubQueueGap() override { return mSubQueueGap; }           // slot 11, folded 0x24a310
    void SetLinked(bool linked) override;                                // slot 12, 0x7ae492

private:
    cITSPerson *Actor() const; // whose interaction it is; null when it is gone

    void Cancel();                 // 0x7ad717
    void SetHovered(bool hovered); // 0x7ae4df
    void Update(bool refresh);     // 0x7ade06: from the interaction; `refresh`: the caption and the picture in any case
    void UpdatePicture(bool refresh);
    // The object's picture into `image` when it is another than last time or `refresh`; whether it was asked for.
    bool LoadPicture(bool refresh, cIGZBuffer *shape, cRZAutoRefCount<cIGZBuffer> &image, bool &isPrebuilt);

    cRZAutoRefCount<cITSInteraction> mInteraction;      // +0xfc
    cRZAutoRefCount<cIGZScriptableControlSet> mScript;  // +0x100
    cRZAutoRefCount<cIGZTimerService> mTimer;           // +0x104
    cRZAutoRefCount<cIGZBuffer> mQueueShape;            // +0x108: its alpha is the picture's
    cRZAutoRefCount<cIGZBuffer> mSubQueueShape;         // +0x10c
    cRZAutoRefCount<cIGZWin> mFrame;                    // +0x110: the one in use; what follows is in it
    cRZAutoRefCount<cIGZWinBitmap> mPicture;            // +0x114
    cRZAutoRefCount<cIGZWin> mPrebuiltBackground;       // +0x118
    cRZAutoRefCount<cIGZWin> mCancelledMark;            // +0x11c
    cRZAutoRefCount<cIGZWin> mCurrentMark;              // +0x120
    cRZAutoRefCount<cIGZWin> mHoverMark;                // +0x124
    cRZAutoRefCount<cIGZWin> mPlainBorder;              // +0x128
    cRZAutoRefCount<cIGZWin> mLinkedBorder;             // +0x12c
    bool mInitialized = false;                          // +0x130
    bool mPlaced = false;                               // +0x131: since it got its interaction
    bool mSliding = false;                              // +0x132
    bool mCancelled;                                    // +0x133: this and the two below are set with the interaction
    bool mCurrent;                                      // +0x134: the person is at it (the sub queue: the selected one)
    bool mHovered;                                      // +0x135
    bool mCancellable = true;                           // +0x136: gray otherwise
    cTSCameraSmoothFloat mLeft;                         // +0x138
    cTSCameraSmoothFloat mTop;                          // +0x154
    uint32_t mSlideTime;                                // +0x170: of the last step
    int32_t mSubQueueGap;                               // +0x174: set by Init
    // What the picture shows, set with the interaction: an object by its id or a kind of object, and its state.
    int16_t mPictureObject;                             // +0x178
    uint32_t mPictureGuid;                              // +0x17c
    uint32_t mPictureState;                             // +0x180

    friend struct cTSWinActionQueueIconLayout;
    friend struct cTSWinActionQueueIconTestAccess; // the differential tests read and set the members
};
static_assert(sizeof(cTSWinActionQueueIcon) == cTSWinActionQueueIcon::kSize, "size");
struct cTSWinActionQueueIconLayout {
    static_assert(offsetof(cTSWinActionQueueIcon, mInteraction) == 0xfc, "layout");
    static_assert(offsetof(cTSWinActionQueueIcon, mPicture) == 0x114, "layout");
    static_assert(offsetof(cTSWinActionQueueIcon, mInitialized) == 0x130, "layout");
    static_assert(offsetof(cTSWinActionQueueIcon, mLeft) == 0x138, "layout");
    static_assert(offsetof(cTSWinActionQueueIcon, mSlideTime) == 0x170, "layout");
    static_assert(offsetof(cTSWinActionQueueIcon, mPictureState) == 0x180, "layout");
};

extern "C" const uint8_t cTSWinActionQueueIcon_Constructor; // 0x7ad3c6
extern "C" const uint8_t cTSWinActionQueueIcon_Destructor;  // 0x7ad5a4

extern "C" const OwnedVTable ts2_cTSWinActionQueueIcon_vftable;
extern "C" const OwnedVTable ts2_cTSWinActionQueueIcon_icon_vftable;
inline const void *cTSWinActionQueueIcon::OwnVTable() { return &ts2_cTSWinActionQueueIcon_vftable; }
inline const void *cTSWinActionQueueIcon::OwnIconVTable() { return &ts2_cTSWinActionQueueIcon_icon_vftable; }
