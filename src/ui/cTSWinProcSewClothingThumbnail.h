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

// The sewing dialog to its grid and the grid's thumbnails (cITSWinProcSewClothingDialog, iid 0xf3ea4f51, 9 slots).
class cITSWinProcSewClothingDialog : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0xf3ea4f51;

    virtual nTSCASCore::cITSSimOutfitData *GetOutfit() = 0;          // slot 3: what the sim tries on
    virtual uint32_t GetCategory() = 0;                              // slot 4: one outfit category bit
    virtual int32_t GetPrice() = 0;                                  // slot 5: of one piece of clothing
    virtual bool IsOwned(const cGZPersistResourceKey *key) = 0;      // slot 6: by the sim's family
    virtual void SelectionChanged(bool forgetOtherParts) = 0;        // slot 7: the grid's selected thumbnails
    virtual cITSObjectDialog *AsObjectDialog() = 0;                  // slot 8
};

// cITSWinProcSewClothingThumbnail (iid 0x6ccdffb6, 13 slots): one piece of clothing to sew.
class cITSWinProcSewClothingThumbnail : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0x6ccdffb6;

    virtual void SetKey(const cGZPersistResourceKey *key) = 0;                  // slot 3
    virtual const cGZPersistResourceKey *GetKey() = 0;                          // slot 4
    virtual void SetIndex(uint32_t index) = 0;                                  // slot 5: in the grid's clothes
    virtual uint32_t GetIndex() = 0;                                            // slot 6
    virtual void SetSelected(bool selected) = 0;                                // slot 7
    virtual bool IsSelected() = 0;                                              // slot 8
    virtual void SetEnabled(bool enabled) = 0;                                  // slot 9
    virtual void Refresh() = 0;                                                 // slot 10
    virtual ifaces::cIGZWin *GetWindow() = 0;                                   // slot 11
    virtual void SetOwner(cITSWinProcSewClothingDialog *owner) = 0;        // slot 12
};

// cTSWinProcSewClothingThumbnail (0x30 bytes; RVAs 1.18.0.187): the window procedure of a thumbnail of a skin: its picture,
// its button, its price and whether the sim's family has it already. The shop's cTSWinProcClothingThumbnail without the
// shopping cart.
//   +0x00 cRZWinProc4 (game vtable 0xdf2444, 25 slots)
//   +0x08 cITSWinProcSewClothingThumbnail (game vtable 0xdf24ac, 13 slots)
//
// A real class. The constructor, the destructor, the deleting destructor, QueryInterface and Refresh are hooked to ours;
// every other body is folded with other thumbnails' and is ours in our tables only.
class cTSWinProcSewClothingThumbnail : public cRZWinProc4, public cITSWinProcSewClothingThumbnail {
public:
    static constexpr uint32_t kSize = 0x30;
    static constexpr uint32_t kOriginalVTable = 0xdf2444;
    static constexpr uint32_t kOriginalFaceVTable = 0xdf24ac;

    static constexpr uint32_t kCommandButtonClick = 0x287259f6;
    // The command a thumbnail sends its window's parent when its button is pressed: param2 its index, param3 1 for on.
    static constexpr uint32_t kCommandThumbnailClick = 0x6ccdffca;

    // The windows of a thumbnail's script.
    static constexpr uint32_t kFrameWindow = 1; // its image has the shape of the picture
    static constexpr uint32_t kButtonWindow = 5;
    static constexpr uint32_t kPictureWindow = 6;
    static constexpr uint32_t kOwnedWindow = 8;
    static constexpr uint32_t kCustomContentWindow = 0x100;
    static constexpr uint32_t kProductBadgeWindow = 0x102;

    static const void *OwnVTable();
    static const void *OwnFaceVTable();

    cTSWinProcSewClothingThumbnail();                    // 0x70fc23
    ~cTSWinProcSewClothingThumbnail() noexcept override; // 0x70fda7 (deleting destructor 0x70fe62)

    cTSWinProcSewClothingThumbnail(const cTSWinProcSewClothingThumbnail &) = delete;
    cTSWinProcSewClothingThumbnail &operator=(const cTSWinProcSewClothingThumbnail &) = delete;

    // cIGZUnknown (both faces)
    bool QueryInterface(uint32_t riid, void **ppv) override; // slot 0, 0x710be4
    uint32_t AddRef() override { return cRZWinProc4::AddRef(); }
    uint32_t Release() override { return cRZWinProc4::Release(); }

    // cRZWinProc4
    bool OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 6 (folded 0x6d3488)
    bool OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 7 (folded 0x6d39c8)
    bool OnCommand(ifaces::cIGZWin *window, WindowMessage *message) override;     // slot 13 (folded 0x6d38c0)

    // cITSWinProcSewClothingThumbnail (+8)
    void SetKey(const cGZPersistResourceKey *key) override;                       // slot 3 (folded 0x6d1cda)
    const cGZPersistResourceKey *GetKey() override { return &mKey; }              // slot 4 (folded)
    void SetIndex(uint32_t index) override { mIndex = index; }                    // slot 5 (folded)
    uint32_t GetIndex() override { return mIndex; }                               // slot 6 (folded)
    void SetSelected(bool selected) override;                                     // slot 7 (folded 0x6d234a)
    bool IsSelected() override;                                                   // slot 8 (folded 0x6d0bc9)
    void SetEnabled(bool enabled) override;                                       // slot 9 (folded 0x6d1d0a)
    void Refresh() override;                                                      // slot 10, 0x710d26
    ifaces::cIGZWin *GetWindow() override { return mWindow.Get(); }               // slot 11 (folded)
    void SetOwner(cITSWinProcSewClothingDialog *owner) override { mOwner = owner; } // slot 12 (folded)

    cITSWinProcSewClothingDialog *mOwner = nullptr; // +0x0c: the sewing dialog, not counted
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

static_assert(sizeof(cTSWinProcSewClothingThumbnail) == cTSWinProcSewClothingThumbnail::kSize, "size");
static_assert(offsetof(cTSWinProcSewClothingThumbnail, mOwner) == 0x0c, "layout");
static_assert(offsetof(cTSWinProcSewClothingThumbnail, mWindow) == 0x10, "layout");
static_assert(offsetof(cTSWinProcSewClothingThumbnail, mPicture) == 0x14, "layout");
static_assert(offsetof(cTSWinProcSewClothingThumbnail, mButton) == 0x18, "layout");
static_assert(offsetof(cTSWinProcSewClothingThumbnail, mKey) == 0x1c, "layout");
static_assert(offsetof(cTSWinProcSewClothingThumbnail, mIndex) == 0x2c, "layout");

extern "C" const uint8_t cTSWinProcSewClothingThumbnail_Constructor; // 0x70fc23
extern "C" const uint8_t cTSWinProcSewClothingThumbnail_Destructor;  // 0x70fda7

extern "C" const OwnedVTable ts2_cTSWinProcSewClothingThumbnail_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcSewClothingThumbnail_face_vftable;
inline const void *cTSWinProcSewClothingThumbnail::OwnVTable() { return &ts2_cTSWinProcSewClothingThumbnail_vftable; }
inline const void *cTSWinProcSewClothingThumbnail::OwnFaceVTable()
{
    return &ts2_cTSWinProcSewClothingThumbnail_face_vftable;
}

// The game's RVAs (src/hook/tables/cTSWinProcSewingDialogs.cpp): each runs the member qualified.
struct cTSWinProcSewClothingThumbnailAdapters {
    using Self = cTSWinProcSewClothingThumbnail;
    using Face = cITSWinProcSewClothingThumbnail;
    static bool __fastcall QueryInterface(Self *self, void *, uint32_t riid, void **ppv);
    static Self *__fastcall DeletingDestructor(Self *self, void *, uint32_t flags);
    static void __fastcall Refresh(Face *face);
};
