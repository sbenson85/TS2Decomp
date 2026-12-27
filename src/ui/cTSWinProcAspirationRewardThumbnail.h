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

class cITSProduct;

// cITSWinProcAspirationRewardThumbnail (iid 0xed98f1e5, 9 slots): the +8 face, through which the aspiration rewards
// catalog fills its cells.
class cITSWinProcAspirationRewardThumbnail : public cIGZUnknown {
public:
    static constexpr uint32_t kIID = 0xed98f1e5;

    virtual void SetProduct(cITSProduct *product, bool available) = 0; // slot 3
    virtual void SetSelected(bool selected) = 0;                       // slot 4
    virtual void SetProductIndex(uint32_t index) = 0;                  // slot 5: of the catalog's products
    virtual void SetCellIndex(uint32_t index) = 0;                     // slot 6
    virtual uint32_t GetProductIndex() = 0;                            // slot 7
    virtual cIGZWin *GetWindow() = 0;                                  // slot 8
};

// cTSWinProcAspirationRewardThumbnail (0x28 bytes; RVAs 1.18.0.187): one aspiration reward in the rewards panel's
// grid: its picture, and what it costs as the tooltip.
//   +0x00 cRZWinProc4 (the game's vtable 0xde6d98, 25 slots)
//   +0x08 cITSWinProcAspirationRewardThumbnail (0xde6e00, 9 slots)
class cTSWinProcAspirationRewardThumbnail : public cRZWinProc4, public cITSWinProcAspirationRewardThumbnail {
public:
    static constexpr uint32_t kSize = 0x28;
    static constexpr uint32_t kOriginalVTable = 0xde6d98;
    static constexpr uint32_t kOriginalFaceVTable = 0xde6e00;

    // Posted to the grid with a click: the product's index, the cell's index.
    static constexpr uint32_t kCommandRewardClicked = 0xed98f1f7;

    static const void *OwnVTable();
    static const void *OwnFaceVTable();

    cTSWinProcAspirationRewardThumbnail();                    // 0x66772b
    ~cTSWinProcAspirationRewardThumbnail() noexcept override; // 0x667d9c (deleting: 0x6682cc)
    cTSWinProcAspirationRewardThumbnail(const cTSWinProcAspirationRewardThumbnail &) = delete;
    cTSWinProcAspirationRewardThumbnail &operator=(const cTSWinProcAspirationRewardThumbnail &) = delete;

    bool QueryInterface(uint32_t riid, void **ppv) override; // 0x66b558
    uint32_t AddRef() override { return cRZWinProc4::AddRef(); }
    uint32_t Release() override { return cRZWinProc4::Release(); }

    // cRZWinProc4
    bool OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 6, 0x66ed3e: attached
    bool OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 7, 0x66fcdc: detached
    bool OnCommand(ifaces::cIGZWin *window, WindowMessage *message) override;     // slot 13, 0x66f99a

    // cITSWinProcAspirationRewardThumbnail
    void SetProduct(cITSProduct *product, bool available) override;            // slot 3, 0x66d7ad
    void SetSelected(bool selected) override;                                  // slot 4, 0x66dc9d
    void SetProductIndex(uint32_t index) override { mProductIndex = index; }   // slot 5 (folded)
    void SetCellIndex(uint32_t index) override { mCellIndex = index; }         // slot 6 (folded)
    uint32_t GetProductIndex() override { return mProductIndex; }              // slot 7 (folded)
    cIGZWin *GetWindow() override { return mWindow.Get(); }                    // slot 8 (folded)

    cRZAutoRefCount<cIGZWin> mWindow;            // +0x0c
    cRZAutoRefCount<cIGZWinBtn> mButton;         // +0x10
    cRZAutoRefCount<cIGZWinBitmap> mPicture;     // +0x14
    cRZAutoRefCount<cIGZBuffer> mAvailableMask;  // +0x18
    cRZAutoRefCount<cIGZBuffer> mUnavailableMask; // +0x1c
    // DEVIATION(init): 0x66772b leaves both unset; the catalog sets them before the cell is shown.
    uint32_t mProductIndex = 0; // +0x20
    uint32_t mCellIndex = 0;    // +0x24
};
static_assert(sizeof(cTSWinProcAspirationRewardThumbnail) == cTSWinProcAspirationRewardThumbnail::kSize, "size");
static_assert(offsetof(cTSWinProcAspirationRewardThumbnail, mWindow) == 0x0c, "layout");
static_assert(offsetof(cTSWinProcAspirationRewardThumbnail, mPicture) == 0x14, "layout");
static_assert(offsetof(cTSWinProcAspirationRewardThumbnail, mProductIndex) == 0x20, "layout");
static_assert(offsetof(cTSWinProcAspirationRewardThumbnail, mCellIndex) == 0x24, "layout");

extern "C" const uint8_t cTSWinProcAspirationRewardThumbnail_Constructor; // 0x66772b
extern "C" const uint8_t cTSWinProcAspirationRewardThumbnail_Destructor;  // 0x667d9c

extern "C" const OwnedVTable ts2_cTSWinProcAspirationRewardThumbnail_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcAspirationRewardThumbnail_face_vftable;
inline const void *cTSWinProcAspirationRewardThumbnail::OwnVTable() { return &ts2_cTSWinProcAspirationRewardThumbnail_vftable; }
inline const void *cTSWinProcAspirationRewardThumbnail::OwnFaceVTable()
{
    return &ts2_cTSWinProcAspirationRewardThumbnail_face_vftable;
}
