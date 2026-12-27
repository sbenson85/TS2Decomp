#pragma once
#include "game/owned.h"
#include "gz/cGZPersistResourceManager.h" // cGZPersistResourceKey
#include "gz/cRZAutoRefCount.h"
#include "rz/cRZWinProc4.h"
#include "ui/cTSWinProcBaseObjectDialog.h"

#include <cstddef>
#include <cstdint>

class cIGZWinBitmap;
class cIGZWinBtn;
namespace ifaces {
class cIGZWin;
}
namespace nTSCASCore {
class cITSSimOutfitData;
}

// The clothing shop's dialog to its grids and their thumbnails (cITSWinProcClothingPurchaseDialog, iid 0x8ccde0f9,
// 10 slots).
class cITSWinProcClothingPurchaseDialog : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0x8ccde0f9;

    virtual nTSCASCore::cITSSimOutfitData *GetOutfit() = 0;          // slot 3: what the sim tries on
    virtual uint32_t GetCategory() = 0;                              // slot 4: one outfit category bit
    virtual int32_t GetPrice() = 0;                                  // slot 5: of one piece of clothing
    virtual bool IsInCart(const cGZPersistResourceKey *key) = 0;     // slot 6
    virtual bool IsOwned(const cGZPersistResourceKey *key) = 0;      // slot 7: by the shopper's family
    virtual void SelectionChanged(bool forgetOtherParts) = 0;        // slot 8: a grid's selected thumbnails
    virtual cITSObjectDialog *AsObjectDialog() = 0;                  // slot 9
};

// cITSWinProcClothingThumbnail (iid 0x6ccdffb5, 13 slots): one piece of clothing in a grid.
class cITSWinProcClothingThumbnail : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0x6ccdffb5;

    virtual void SetKey(const cGZPersistResourceKey *key) = 0;                  // slot 3
    virtual const cGZPersistResourceKey *GetKey() = 0;                          // slot 4
    virtual void SetIndex(uint32_t index) = 0;                                  // slot 5: in the grid's clothes
    virtual uint32_t GetIndex() = 0;                                            // slot 6
    virtual void SetSelected(bool selected) = 0;                                // slot 7
    virtual bool IsSelected() = 0;                                              // slot 8
    virtual void SetEnabled(bool enabled) = 0;                                  // slot 9
    virtual void Refresh() = 0;                                                 // slot 10
    virtual ifaces::cIGZWin *GetWindow() = 0;                                   // slot 11
    virtual void SetOwner(cITSWinProcClothingPurchaseDialog *owner) = 0;        // slot 12
};

// cTSWinProcClothingThumbnail (0x30 bytes; RVAs 1.18.0.187): the window procedure of a thumbnail of a skin: its picture,
// its button and, in the shop, its price and whether it is in the cart or already owned.
//   +0x00 cRZWinProc4 (game vtable 0xded70c, 25 slots)
//   +0x08 cITSWinProcClothingThumbnail (game vtable 0xded774, 13 slots)
//
// A real class. The constructor, the destructor, the deleting destructor, QueryInterface and Refresh are hooked to ours;
// every other body is folded with other thumbnails' and is ours in our tables only.
class cTSWinProcClothingThumbnail : public cRZWinProc4, public cITSWinProcClothingThumbnail {
public:
    static constexpr uint32_t kSize = 0x30;
    static constexpr uint32_t kOriginalVTable = 0xded70c;
    static constexpr uint32_t kOriginalFaceVTable = 0xded774;

    static constexpr uint32_t kCommandButtonClick = 0x287259f6;
    // The command a thumbnail sends its window's parent when its button is pressed: param2 its index, param3 1 for on.
    static constexpr uint32_t kCommandThumbnailClick = 0x6ccdffca;

    // The windows of a thumbnail's script.
    static constexpr uint32_t kFrameWindow = 1; // its image has the shape of the picture
    static constexpr uint32_t kButtonWindow = 5;
    static constexpr uint32_t kPictureWindow = 6;
    static constexpr uint32_t kInCartWindow = 7;
    static constexpr uint32_t kOwnedWindow = 8;
    static constexpr uint32_t kCustomContentWindow = 0x100;
    static constexpr uint32_t kProductBadgeWindow = 0x102;

    static const void *OwnVTable();
    static const void *OwnFaceVTable();

    cTSWinProcClothingThumbnail();                    // 0x6cfd5e
    ~cTSWinProcClothingThumbnail() noexcept override; // 0x6cff2f (deleting destructor 0x6cffea)

    cTSWinProcClothingThumbnail(const cTSWinProcClothingThumbnail &) = delete;
    cTSWinProcClothingThumbnail &operator=(const cTSWinProcClothingThumbnail &) = delete;

    // cIGZUnknown (both faces)
    bool QueryInterface(uint32_t riid, void **ppv) override; // slot 0, 0x6d110f
    uint32_t AddRef() override { return cRZWinProc4::AddRef(); }
    uint32_t Release() override { return cRZWinProc4::Release(); }

    // cRZWinProc4
    bool OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 6 (folded 0x6d3488)
    bool OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 7 (folded 0x6d39c8)
    bool OnCommand(ifaces::cIGZWin *window, WindowMessage *message) override;     // slot 13 (folded 0x6d38c0)

    // cITSWinProcClothingThumbnail (+8)
    void SetKey(const cGZPersistResourceKey *key) override;                       // slot 3 (folded 0x6d1cda)
    const cGZPersistResourceKey *GetKey() override { return &mKey; }              // slot 4 (folded)
    void SetIndex(uint32_t index) override { mIndex = index; }                    // slot 5 (folded)
    uint32_t GetIndex() override { return mIndex; }                               // slot 6 (folded)
    void SetSelected(bool selected) override;                                     // slot 7 (folded 0x6d234a)
    bool IsSelected() override;                                                   // slot 8 (folded 0x6d0bc9)
    void SetEnabled(bool enabled) override;                                       // slot 9 (folded 0x6d1d0a)
    void Refresh() override;                                                      // slot 10, 0x6d151f
    ifaces::cIGZWin *GetWindow() override { return mWindow.Get(); }               // slot 11 (folded)
    void SetOwner(cITSWinProcClothingPurchaseDialog *owner) override { mOwner = owner; } // slot 12 (folded)

    cITSWinProcClothingPurchaseDialog *mOwner = nullptr; // +0x0c: the shop's dialog, not counted; null in the closet
    cRZAutoRefCount<ifaces::cIGZWin> mWindow;            // +0x10
    cRZAutoRefCount<cIGZWinBitmap> mPicture;             // +0x14
    cRZAutoRefCount<cIGZWinBtn> mButton;                 // +0x18
    cGZPersistResourceKey mKey{};                        // +0x1c
    uint32_t mIndex = 0;                                 // +0x2c

private:
    void ShowPurchaseState();
    void ShowProduct(uint16_t product);
    void ShowPicture();
};

static_assert(sizeof(cTSWinProcClothingThumbnail) == cTSWinProcClothingThumbnail::kSize, "size");
static_assert(offsetof(cTSWinProcClothingThumbnail, mOwner) == 0x0c, "layout");
static_assert(offsetof(cTSWinProcClothingThumbnail, mWindow) == 0x10, "layout");
static_assert(offsetof(cTSWinProcClothingThumbnail, mPicture) == 0x14, "layout");
static_assert(offsetof(cTSWinProcClothingThumbnail, mButton) == 0x18, "layout");
static_assert(offsetof(cTSWinProcClothingThumbnail, mKey) == 0x1c, "layout");
static_assert(offsetof(cTSWinProcClothingThumbnail, mIndex) == 0x2c, "layout");

extern "C" const uint8_t cTSWinProcClothingThumbnail_Constructor; // 0x6cfd5e
extern "C" const uint8_t cTSWinProcClothingThumbnail_Destructor;  // 0x6cff2f

extern "C" const OwnedVTable ts2_cTSWinProcClothingThumbnail_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcClothingThumbnail_face_vftable;
inline const void *cTSWinProcClothingThumbnail::OwnVTable() { return &ts2_cTSWinProcClothingThumbnail_vftable; }
inline const void *cTSWinProcClothingThumbnail::OwnFaceVTable()
{
    return &ts2_cTSWinProcClothingThumbnail_face_vftable;
}

// The game's RVAs (src/hook/tables/cTSWinProcClothingDialogs.cpp): each runs the member qualified.
struct cTSWinProcClothingThumbnailAdapters {
    using Self = cTSWinProcClothingThumbnail;
    using Face = cITSWinProcClothingThumbnail;
    static bool __fastcall QueryInterface(Self *self, void *, uint32_t riid, void **ppv);
    static Self *__fastcall DeletingDestructor(Self *self, void *, uint32_t flags);
    static void __fastcall Refresh(Face *face);
};
