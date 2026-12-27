#pragma once
#include "game/owned.h"
#include "gz/cGZPersistResourceManager.h" // cGZPersistResourceKey
#include "gz/cRZAutoRefCount.h"
#include "rz/cRZWinProc4.h"
#include "ui/cTSWinProcBaseObjectDialog.h"

#include <cstddef>
#include <cstdint>
#include <set>

class cIGZWinBitmap;
class cIGZWinBtn;
namespace ifaces {
class cIGZWin;
}
namespace nTSCASCore {
class cITSSimOutfitData;
}

namespace jewelry {

// The jewelry shop's dialog to its grids and their thumbnails (cITSWinProcJewelryPurchaseDialog, iid 0x72f101eb,
// 13 slots).
class cITSJewelryBuyer : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0x72f101eb;
    using BinSet = std::set<uint32_t>;

    virtual nTSCASCore::cITSSimOutfitData *GetOutfit() = 0; // slot 3
    virtual uint32_t GetGoodsKind() = 0;                    // slot 4
    virtual int32_t GetUnitPrice() = 0;                     // slot 5
    virtual bool IsInCart(const cGZPersistResourceKey *key) = 0; // slot 6
    virtual bool IsOwned(const cGZPersistResourceKey *key) = 0;  // slot 7
    virtual void OnSelectionChanged() = 0;                       // slot 8
    virtual cITSObjectDialog *AsObjectDialog() = 0;              // slot 9
    virtual uint32_t GetAgeCode() = 0;                           // slot 10
    virtual uint32_t GetGenderCode() = 0;                        // slot 11
    virtual BinSet GetBins() = 0;                                // slot 12
};

} // namespace jewelry

// cITSWinProcJewelryThumbnail (iid 0xd317905f, 13 slots): one piece of jewelry in a grid.
class cITSWinProcJewelryThumbnail : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0xd317905f;

    virtual void SetKey(const cGZPersistResourceKey *key) = 0;                  // slot 3
    virtual const cGZPersistResourceKey *GetKey() = 0;                          // slot 4
    virtual void SetIndex(uint32_t index) = 0;                                  // slot 5: in the grid's jewelry
    virtual uint32_t GetIndex() = 0;                                            // slot 6
    virtual void SetSelected(bool selected) = 0;                                // slot 7
    virtual bool IsSelected() = 0;                                              // slot 8
    virtual void SetEnabled(bool enabled) = 0;                                  // slot 9
    virtual void Refresh() = 0;                                                 // slot 10
    virtual ifaces::cIGZWin *GetWindow() = 0;                                   // slot 11
    virtual void SetOwner(jewelry::cITSJewelryBuyer *owner) = 0;                 // slot 12
};

// cTSWinProcJewelryThumbnail (0x30 bytes; RVAs 1.18.0.187): the window procedure of a thumbnail of a mesh overlay: its
// picture, its button, its price and whether it is in the cart or already owned. The jewelry twin of
// cTSWinProcClothingThumbnail.
//   +0x00 cRZWinProc4 (game vtable 0xdf1780, 25 slots)
//   +0x08 cITSWinProcJewelryThumbnail (game vtable 0xdf17e8, 13 slots)
//
// A real class. The constructor, the destructor, the deleting destructor, QueryInterface and Refresh are hooked to ours;
// every other body is folded with other thumbnails' and is ours in our tables only.
class cTSWinProcJewelryThumbnail : public cRZWinProc4, public cITSWinProcJewelryThumbnail {
public:
    static constexpr uint32_t kSize = 0x30;
    static constexpr uint32_t kOriginalVTable = 0xdf1780;
    static constexpr uint32_t kOriginalFaceVTable = 0xdf17e8;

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

    cTSWinProcJewelryThumbnail();                    // 0x7011c6
    ~cTSWinProcJewelryThumbnail() noexcept override; // 0x7013b2 (deleting destructor 0x70146d)

    cTSWinProcJewelryThumbnail(const cTSWinProcJewelryThumbnail &) = delete;
    cTSWinProcJewelryThumbnail &operator=(const cTSWinProcJewelryThumbnail &) = delete;

    // cIGZUnknown (both faces)
    bool QueryInterface(uint32_t riid, void **ppv) override; // slot 0, 0x702bab
    uint32_t AddRef() override { return cRZWinProc4::AddRef(); }
    uint32_t Release() override { return cRZWinProc4::Release(); }

    // cRZWinProc4
    bool OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 6 (folded 0x6d3488)
    bool OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 7 (folded 0x6d39c8)
    bool OnCommand(ifaces::cIGZWin *window, WindowMessage *message) override;     // slot 13 (folded 0x6d38c0)

    // cITSWinProcJewelryThumbnail (+8)
    void SetKey(const cGZPersistResourceKey *key) override;                       // slot 3 (folded 0x6d1cda)
    const cGZPersistResourceKey *GetKey() override { return &mKey; }              // slot 4 (folded)
    void SetIndex(uint32_t index) override { mIndex = index; }                    // slot 5 (folded)
    uint32_t GetIndex() override { return mIndex; }                               // slot 6 (folded)
    void SetSelected(bool selected) override;                                     // slot 7 (folded 0x6d234a)
    bool IsSelected() override;                                                   // slot 8 (folded 0x6d0bc9)
    void SetEnabled(bool enabled) override;                                       // slot 9 (folded 0x6d1d0a)
    void Refresh() override;                                                      // slot 10, 0x702f92
    ifaces::cIGZWin *GetWindow() override { return mWindow.Get(); }               // slot 11 (folded)
    void SetOwner(jewelry::cITSJewelryBuyer *owner) override { mOwner = owner; } // slot 12 (folded)

    jewelry::cITSJewelryBuyer *mOwner = nullptr; // +0x0c: the shop's dialog, not counted
    cRZAutoRefCount<ifaces::cIGZWin> mWindow;            // +0x10
    cRZAutoRefCount<cIGZWinBitmap> mPicture;             // +0x14
    cRZAutoRefCount<cIGZWinBtn> mButton;                 // +0x18
    cGZPersistResourceKey mKey{};                        // +0x1c
    uint32_t mIndex = 0;                                 // +0x2c

private:
    void ShowPurchaseState();
    void ShowProduct(uint16_t product);
    void ShowPicture(uint32_t age, uint32_t gender);
};

static_assert(sizeof(cTSWinProcJewelryThumbnail) == cTSWinProcJewelryThumbnail::kSize, "size");
static_assert(offsetof(cTSWinProcJewelryThumbnail, mOwner) == 0x0c, "layout");
static_assert(offsetof(cTSWinProcJewelryThumbnail, mWindow) == 0x10, "layout");
static_assert(offsetof(cTSWinProcJewelryThumbnail, mPicture) == 0x14, "layout");
static_assert(offsetof(cTSWinProcJewelryThumbnail, mButton) == 0x18, "layout");
static_assert(offsetof(cTSWinProcJewelryThumbnail, mKey) == 0x1c, "layout");
static_assert(offsetof(cTSWinProcJewelryThumbnail, mIndex) == 0x2c, "layout");

extern "C" const uint8_t cTSWinProcJewelryThumbnail_Constructor; // 0x7011c6
extern "C" const uint8_t cTSWinProcJewelryThumbnail_Destructor;  // 0x7013b2

extern "C" const OwnedVTable ts2_cTSWinProcJewelryThumbnail_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcJewelryThumbnail_face_vftable;
inline const void *cTSWinProcJewelryThumbnail::OwnVTable() { return &ts2_cTSWinProcJewelryThumbnail_vftable; }
inline const void *cTSWinProcJewelryThumbnail::OwnFaceVTable()
{
    return &ts2_cTSWinProcJewelryThumbnail_face_vftable;
}

// The game's RVAs (src/hook/tables/cTSWinProcDeferredWidgets.cpp): each runs the member qualified.
struct cTSWinProcJewelryThumbnailAdapters {
    using Self = cTSWinProcJewelryThumbnail;
    using Face = cITSWinProcJewelryThumbnail;
    static bool __fastcall QueryInterface(Self *self, void *, uint32_t riid, void **ppv);
    static Self *__fastcall DeletingDestructor(Self *self, void *, uint32_t flags);
    static void __fastcall Refresh(Face *face);
};
