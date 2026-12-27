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

// cITSWinProcCareerRewardThumbnail (iid 0x2d9b72d2, 9 slots): the +8 face, through which the career rewards catalog
// fills its cells.
class cITSWinProcCareerRewardThumbnail : public cIGZUnknown {
public:
    static constexpr uint32_t kIID = 0x2d9b72d2;

    virtual void SetProduct(cITSProduct *product, bool available) = 0; // slot 3
    virtual void SetSelected(bool selected) = 0;                       // slot 4
    virtual void SetProductIndex(uint32_t index) = 0;                  // slot 5: of the catalog's products
    virtual void SetCellIndex(uint32_t index) = 0;                     // slot 6
    virtual uint32_t GetProductIndex() = 0;                            // slot 7
    virtual cIGZWin *GetWindow() = 0;                                  // slot 8
};

// cTSWinProcCareerRewardThumbnail (0x2c bytes; RVAs 1.18.0.187): one career reward in the rewards panel's grid: its
// picture, the icon of its career, and its name as the tooltip.
//   +0x00 cRZWinProc4 (the game's vtable 0xde6f5c, 25 slots)
//   +0x08 cITSWinProcCareerRewardThumbnail (0xde6fc4, 9 slots)
class cTSWinProcCareerRewardThumbnail : public cRZWinProc4, public cITSWinProcCareerRewardThumbnail {
public:
    static constexpr uint32_t kSize = 0x2c;
    static constexpr uint32_t kOriginalVTable = 0xde6f5c;
    static constexpr uint32_t kOriginalFaceVTable = 0xde6fc4;

    // Posted to the grid with a click: the product's index, the cell's index.
    static constexpr uint32_t kCommandRewardClicked = 0x2d9b72d8;

    static const void *OwnVTable();
    static const void *OwnFaceVTable();

    cTSWinProcCareerRewardThumbnail();                    // 0x667815
    ~cTSWinProcCareerRewardThumbnail() noexcept override; // 0x667eb5 (deleting: 0x66830d)
    cTSWinProcCareerRewardThumbnail(const cTSWinProcCareerRewardThumbnail &) = delete;
    cTSWinProcCareerRewardThumbnail &operator=(const cTSWinProcCareerRewardThumbnail &) = delete;

    bool QueryInterface(uint32_t riid, void **ppv) override; // 0x66b5f8
    uint32_t AddRef() override { return cRZWinProc4::AddRef(); }
    uint32_t Release() override { return cRZWinProc4::Release(); }

    // cRZWinProc4
    bool OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 6, 0x66eeb9: attached
    bool OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 7, 0x66fd6b: detached
    bool OnCommand(ifaces::cIGZWin *window, WindowMessage *message) override;     // slot 13, 0x66fb36

    // cITSWinProcCareerRewardThumbnail
    void SetProduct(cITSProduct *product, bool available) override;            // slot 3, 0x66d944
    void SetSelected(bool selected) override;                                  // slot 4, folded 0x66dcac
    void SetProductIndex(uint32_t index) override { mProductIndex = index; }   // slot 5 (folded)
    void SetCellIndex(uint32_t index) override { mCellIndex = index; }         // slot 6 (folded)
    uint32_t GetProductIndex() override { return mProductIndex; }              // slot 7 (folded)
    cIGZWin *GetWindow() override { return mWindow.Get(); }                    // slot 8 (folded)

    cRZAutoRefCount<cIGZWin> mWindow;            // +0x0c
    cRZAutoRefCount<cIGZWinBtn> mButton;         // +0x10
    cRZAutoRefCount<cIGZWinBitmap> mPicture;     // +0x14
    cRZAutoRefCount<cIGZBuffer> mAvailableMask;  // +0x18
    cRZAutoRefCount<cIGZBuffer> mUnavailableMask; // +0x1c
    cRZAutoRefCount<cIGZWinBitmap> mCareerIcon;  // +0x20
    // DEVIATION(init): 0x667815 leaves both unset; the catalog sets them before the cell is shown.
    uint32_t mProductIndex = 0; // +0x24
    uint32_t mCellIndex = 0;    // +0x28

private:
    void ShowCareerIcon(cITSProduct *product);
};
static_assert(sizeof(cTSWinProcCareerRewardThumbnail) == cTSWinProcCareerRewardThumbnail::kSize, "size");
static_assert(offsetof(cTSWinProcCareerRewardThumbnail, mWindow) == 0x0c, "layout");
static_assert(offsetof(cTSWinProcCareerRewardThumbnail, mPicture) == 0x14, "layout");
static_assert(offsetof(cTSWinProcCareerRewardThumbnail, mCareerIcon) == 0x20, "layout");
static_assert(offsetof(cTSWinProcCareerRewardThumbnail, mProductIndex) == 0x24, "layout");
static_assert(offsetof(cTSWinProcCareerRewardThumbnail, mCellIndex) == 0x28, "layout");

extern "C" const uint8_t cTSWinProcCareerRewardThumbnail_Constructor; // 0x667815
extern "C" const uint8_t cTSWinProcCareerRewardThumbnail_Destructor;  // 0x667eb5

extern "C" const OwnedVTable ts2_cTSWinProcCareerRewardThumbnail_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcCareerRewardThumbnail_face_vftable;
inline const void *cTSWinProcCareerRewardThumbnail::OwnVTable() { return &ts2_cTSWinProcCareerRewardThumbnail_vftable; }
inline const void *cTSWinProcCareerRewardThumbnail::OwnFaceVTable()
{
    return &ts2_cTSWinProcCareerRewardThumbnail_face_vftable;
}
