#pragma once
#include "ui/cTSWinProcObjectThumbnail2.h"

class cIGZBuffer;

// cTSWinProcInventoryThumbnailNew (iid 0x124df774, 0x28 bytes, vtable 0xde74fc, 30 slots; RVAs 1.18.0.187): one stack of
// cTSWinProcInventoryNew: the picture of its topmost object, gray when it can't be used. The cell's script is that of
// cTSWinProcInventoryThumbnail, with the masks that cut the picture into shape, and a text for the number of items.
//
// A real class. Only cTSWinProcInventoryNew::CreateThumbnail makes one, so nothing of the game's own table is reached.
class cTSWinProcInventoryThumbnailNew : public cTSWinProcObjectThumbnail2 {
public:
    static constexpr uint32_t kIID = 0x124df774;
    static constexpr uint32_t kSize = 0x28;
    static constexpr uint32_t kOriginalVTable = 0xde74fc;

    enum Control : uint32_t {
        kCountText = 0x2000,
        kFrame = 0xa001, // disabled with the item
        kPicture = 0xa002,
        kButton = 0xa003,
        kEnabledMask = 0xa004,
        kDisabledMask = 0xa005,
    };

    static const void *OwnVTable();

    cTSWinProcInventoryThumbnailNew();                    // 0x667b1b
    ~cTSWinProcInventoryThumbnailNew() noexcept override; // 0x668166 (deleting: 0x6683d3)

    bool QueryInterface(uint32_t riid, void **ppv) override;                      // slot 0, 0x66b762
    bool OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 6, 0x66f19f: attached
    bool OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 7, 0x66fe8d: detached
    uint32_t GetPictureId() override { return kPicture; }                         // slot 28, folded 0x669e4e
    uint32_t GetButtonId() override { return kButton; }                           // slot 29, folded 0x669d99

    // 0x66d649: shows the object, or leaves the cell as it is for null.
    void SetItem(cITSObject *object, uint32_t index, const cIGZString *tooltip, bool enabled);

    cRZAutoRefCount<cIGZBuffer> mEnabledMask;  // +0x20
    cRZAutoRefCount<cIGZBuffer> mDisabledMask; // +0x24
};

static_assert(sizeof(cTSWinProcInventoryThumbnailNew) == cTSWinProcInventoryThumbnailNew::kSize, "size");
static_assert(offsetof(cTSWinProcInventoryThumbnailNew, mEnabledMask) == 0x20, "layout");
static_assert(offsetof(cTSWinProcInventoryThumbnailNew, mDisabledMask) == 0x24, "layout");

extern "C" const OwnedVTable ts2_cTSWinProcInventoryThumbnailNew_vftable;
inline const void *cTSWinProcInventoryThumbnailNew::OwnVTable()
{
    return &ts2_cTSWinProcInventoryThumbnailNew_vftable;
}
