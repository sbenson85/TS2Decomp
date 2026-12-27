#pragma once
#include "game/owned.h"
#include "gz/cIGZBuffer.h"
#include "gz/cIGZUnknown.h"
#include "gz/cIGZWin.h"
#include "gz/cIGZWinBtn.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/cRZWinProc4.h"
#include "ui/cIGZWinBitmap.h"

#include <cstddef>
#include <cstdint>

class cITSInventoryToken;
class cITSObject;

// cITSWinProcGiveGiftThumbnail (iid 0x32264781, 11 slots): the +8 face, through which the gift catalog fills its cells.
class cITSWinProcGiveGiftThumbnail : public cIGZUnknown {
public:
    static constexpr uint32_t kIID = 0x32264781;

    virtual bool IsSelected() = 0; // slot 3
    // Slot 4: `refresh` draws an object that the cell already shows once more.
    virtual void SetItem(cITSObject *object, cITSInventoryToken *token, bool refresh, const cIGZString *tooltip) = 0;
    virtual void SetSelected(bool selected) = 0;   // slot 5
    virtual void SetItemIndex(uint32_t index) = 0; // slot 6: of the catalog's items
    virtual void SetCellIndex(uint32_t index) = 0; // slot 7
    virtual uint32_t GetItemIndex() = 0;           // slot 8
    virtual cIGZWin *GetWindow() = 0;              // slot 9
    virtual void ForgetObject() = 0;               // slot 10: the next SetItem draws whatever it gets
};

// cTSWinProcGiveGiftThumbnail (0x30 bytes; RVAs 1.18.0.187): one item in the gift dialog's grids: the picture of its
// object, and its name as the tooltip.
//   +0x00 cRZWinProc4 (the game's vtable 0xdf12c0, 25 slots)
//   +0x08 cITSWinProcGiveGiftThumbnail (0xdf1328, 11 slots)
class cTSWinProcGiveGiftThumbnail : public cRZWinProc4, public cITSWinProcGiveGiftThumbnail {
public:
    static constexpr uint32_t kSize = 0x30;
    static constexpr uint32_t kOriginalVTable = 0xdf12c0;
    static constexpr uint32_t kOriginalFaceVTable = 0xdf1328;

    // Posted to the grid with a click: the item's index, the cell's index.
    static constexpr uint32_t kCommandItemClicked = 0x12264e5f;

    static const void *OwnVTable();
    static const void *OwnFaceVTable();

    cTSWinProcGiveGiftThumbnail();                    // 0x6fde80
    ~cTSWinProcGiveGiftThumbnail() noexcept override; // 0x6fdfce (deleting: 0x6fe0ac)
    cTSWinProcGiveGiftThumbnail(const cTSWinProcGiveGiftThumbnail &) = delete;
    cTSWinProcGiveGiftThumbnail &operator=(const cTSWinProcGiveGiftThumbnail &) = delete;

    bool QueryInterface(uint32_t riid, void **ppv) override; // 0x6ff4cd
    uint32_t AddRef() override { return cRZWinProc4::AddRef(); }
    uint32_t Release() override { return cRZWinProc4::Release(); }

    // cRZWinProc4
    bool OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 6, 0x700139: attached
    bool OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 7, 0x7005a2: detached
    bool OnCommand(ifaces::cIGZWin *window, WindowMessage *message) override;     // slot 13, 0x7004ed

    // cITSWinProcGiveGiftThumbnail
    bool IsSelected() override; // slot 3, 0x6fef0e
    void SetItem(cITSObject *object, cITSInventoryToken *token, bool refresh, const cIGZString *tooltip) override; // slot 4, 0x6ff59f
    void SetSelected(bool selected) override;                         // slot 5
    void SetItemIndex(uint32_t index) override { mItemIndex = index; } // slot 6
    void SetCellIndex(uint32_t index) override { mCellIndex = index; } // slot 7
    uint32_t GetItemIndex() override { return mItemIndex; }           // slot 8
    cIGZWin *GetWindow() override { return mWindow.Get(); }           // slot 9
    void ForgetObject() override;                                     // slot 10

    cRZAutoRefCount<cIGZWin> mWindow;           // +0x0c
    cRZAutoRefCount<cIGZWinBtn> mButton;        // +0x10
    cRZAutoRefCount<cIGZWinBitmap> mPicture;    // +0x14
    cRZAutoRefCount<cIGZBuffer> mEnabledMask;   // +0x18
    cRZAutoRefCount<cIGZBuffer> mDisabledMask;  // +0x1c: not used, as every item can be given
    // DEVIATION(init): 0x6fde80 leaves both unset; the catalog sets them before the cell is shown.
    uint32_t mItemIndex = 0;                    // +0x20
    uint32_t mCellIndex = 0;                    // +0x24
    uint16_t mShownObjectId = 0;                // +0x28
    int32_t mShownGuid = 0;                     // +0x2c

private:
    cRZAutoRefCount<cIGZBuffer> MakePicture(cITSObject *object);
    bool IsShown(cITSObject *object) const;
};
static_assert(sizeof(cTSWinProcGiveGiftThumbnail) == cTSWinProcGiveGiftThumbnail::kSize, "size");
static_assert(offsetof(cTSWinProcGiveGiftThumbnail, mWindow) == 0x0c, "layout");
static_assert(offsetof(cTSWinProcGiveGiftThumbnail, mEnabledMask) == 0x18, "layout");
static_assert(offsetof(cTSWinProcGiveGiftThumbnail, mItemIndex) == 0x20, "layout");
static_assert(offsetof(cTSWinProcGiveGiftThumbnail, mShownGuid) == 0x2c, "layout");

extern "C" const uint8_t cTSWinProcGiveGiftThumbnail_Constructor; // 0x6fde80
extern "C" const uint8_t cTSWinProcGiveGiftThumbnail_Destructor;  // 0x6fdfce

extern "C" const OwnedVTable ts2_cTSWinProcGiveGiftThumbnail_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcGiveGiftThumbnail_face_vftable;
inline const void *cTSWinProcGiveGiftThumbnail::OwnVTable() { return &ts2_cTSWinProcGiveGiftThumbnail_vftable; }
inline const void *cTSWinProcGiveGiftThumbnail::OwnFaceVTable() { return &ts2_cTSWinProcGiveGiftThumbnail_face_vftable; }
