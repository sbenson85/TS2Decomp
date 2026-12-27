#pragma once
#include "ui/cTSWinProcGridThumbnail.h"

class cIGZBuffer;
class cIGZString;
class cITSObject;

// cTSWinProcInventoryThumbnail (iid 0x0f5d0a35, 0x28 bytes, vtable 0xde7150, 30 slots; RVAs 1.18.0.187): one item of an
// inventory panel: the picture of its object, gray when the item can't be used, with the object's name as the tooltip.
// The cell's script carries two pictures more that are not shown but cut the item's picture into shape.
//
// A real class. Only cTSWinProcInventory::CreateThumbnail makes one, so nothing of the game's own table is reached.
class cTSWinProcInventoryThumbnail : public cTSWinProcGridThumbnail {
public:
    static constexpr uint32_t kIID = 0x0f5d0a35;
    static constexpr uint32_t kSize = 0x28;
    static constexpr uint32_t kOriginalVTable = 0xde7150;

    enum Control : uint32_t {
        kFrame = 0xa001, // disabled with the item
        kPicture = 0xa002,
        kButton = 0xa003,
        kEnabledMask = 0xa004,
        kDisabledMask = 0xa005,
    };

    static const void *OwnVTable();

    cTSWinProcInventoryThumbnail();                    // 0x667adf
    ~cTSWinProcInventoryThumbnail() noexcept override; // 0x668109 (deleting: 0x6683b4)

    bool QueryInterface(uint32_t riid, void **ppv) override;                      // slot 0, 0x66b734
    bool OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 6, 0x66f0b8: attached
    bool OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 7, 0x66fe5b: detached
    uint32_t GetItemId() override { return mItemIndex; }                          // slot 25, folded
    uint32_t GetPictureId() override { return kPicture; }                         // slot 28, folded 0x669e4e
    uint32_t GetButtonId() override { return kButton; }                           // slot 29, folded 0x669d99

    void SetItemIndex(uint32_t index) { mItemIndex = index; } // folded 0x229f50

    // 0x66d299: shows the object, or nothing for null. The picture is made anew only when the object is another one than
    // the one shown, or with `refresh`.
    void SetObject(cITSObject *object, bool enabled, bool refresh, const cIGZString *tooltip);

    // Folded 0x66aeb8: the next SetObject makes its picture whatever the object.
    void ForgetObject()
    {
        mShownGuid = 0;
        mShownObjectId = 0;
    }

    cRZAutoRefCount<cIGZBuffer> mEnabledMask;  // +0x14
    cRZAutoRefCount<cIGZBuffer> mDisabledMask; // +0x18
    // DEVIATION(init): 0x667adf leaves mItemIndex unset; no item, so that a cell never filled isn't taken for a selected one.
    uint32_t mItemIndex = 0xffffffff; // +0x1c: in the panel's items
    uint16_t mShownObjectId = 0;      // +0x20
    int32_t mShownGuid = 0;           // +0x24: of the shown object's definition

private:
    bool IsShown(cITSObject *object) const;
    // The object's picture in the size of the window, null when there is none.
    cRZAutoRefCount<cIGZBuffer> MakePicture(cITSObject *object, bool enabled);
};

static_assert(sizeof(cTSWinProcInventoryThumbnail) == cTSWinProcInventoryThumbnail::kSize, "size");
static_assert(offsetof(cTSWinProcInventoryThumbnail, mEnabledMask) == 0x14, "layout");
static_assert(offsetof(cTSWinProcInventoryThumbnail, mItemIndex) == 0x1c, "layout");
static_assert(offsetof(cTSWinProcInventoryThumbnail, mShownObjectId) == 0x20, "layout");
static_assert(offsetof(cTSWinProcInventoryThumbnail, mShownGuid) == 0x24, "layout");

extern "C" const OwnedVTable ts2_cTSWinProcInventoryThumbnail_vftable;
inline const void *cTSWinProcInventoryThumbnail::OwnVTable() { return &ts2_cTSWinProcInventoryThumbnail_vftable; }
