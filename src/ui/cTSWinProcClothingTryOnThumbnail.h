#pragma once
#include "game/owned.h"
#include "gz/cGZPersistResourceManager.h" // cGZPersistResourceKey
#include "gz/cRZAutoRefCount.h"
#include "rz/cRZWinProc4.h"
#include "ui/cTSWinProcBaseObjectDialog.h"

#include <cstddef>
#include <cstdint>
#include <optional>

class cIGZBuffer;
class cIGZWinBitmap;
class cIGZWinBtn;
namespace ifaces {
class cIGZWin;
}
namespace nTSCASCore {
class cITSSimOutfitData;
}

// The try-on dialog to its grid and the grid's thumbnails (cITSWinProcClothingTryOnDialog, iid 0xcec2513, 8 slots).
class cITSWinProcClothingTryOnDialog : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0xcec2513;

    virtual nTSCASCore::cITSSimOutfitData *GetOutfit() = 0;          // slot 3: what the sim tries on
    virtual uint32_t GetCategory() = 0;                              // slot 4: one outfit category bit
    virtual bool IsOwned(const cGZPersistResourceKey *key) = 0;      // slot 5: by the sim's family
    virtual void SelectionChanged(bool forgetOtherParts) = 0;        // slot 6: the grid's selected thumbnails
    virtual cITSObjectDialog *AsObjectDialog() = 0;                  // slot 7
};

// cITSWinProcClothingTryOnThumbnail (iid 0x8cec3390, 13 slots): one piece of clothing to try on.
class cITSWinProcClothingTryOnThumbnail : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0x8cec3390;

    virtual void SetKey(const cGZPersistResourceKey *key) = 0;                  // slot 3
    virtual const cGZPersistResourceKey *GetKey() = 0;                          // slot 4
    virtual void SetIndex(uint32_t index) = 0;                                  // slot 5: in the grid's clothes
    virtual uint32_t GetIndex() = 0;                                            // slot 6
    virtual void SetSelected(bool selected) = 0;                                // slot 7
    virtual bool IsSelected() = 0;                                              // slot 8
    virtual void SetEnabled(bool enabled) = 0;                                  // slot 9
    virtual void Refresh() = 0;                                                 // slot 10
    virtual ifaces::cIGZWin *GetWindow() = 0;                                   // slot 11
    virtual void SetOwner(cITSWinProcClothingTryOnDialog *owner) = 0;        // slot 12
};

// cTSWinProcClothingTryOnThumbnail (0x30 bytes; RVAs 1.18.0.187): the window procedure of a thumbnail of a skin: its picture,
// its button and whether the sim's family has it already. cTSWinProcSewClothingThumbnail without the price.
//   +0x00 cRZWinProc4 (game vtable 0xdedb64, 25 slots)
//   +0x08 cITSWinProcClothingTryOnThumbnail (game vtable 0xdedbcc, 13 slots)
//
// Standalone shape: every instance comes from cTSWinProcClothingTryOnGrid.
class cTSWinProcClothingTryOnThumbnail : public cRZWinProc4, public cITSWinProcClothingTryOnThumbnail {
public:
    static constexpr uint32_t kSize = 0x30;
    static constexpr uint32_t kOriginalVTable = 0xdedb64;
    static constexpr uint32_t kOriginalFaceVTable = 0xdedbcc;

    static constexpr uint32_t kCommandButtonClick = 0x287259f7;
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

    cTSWinProcClothingTryOnThumbnail();                    // 0x6d3c0a
    ~cTSWinProcClothingTryOnThumbnail() noexcept override; // 0x6d3d50 (deleting destructor 0x6d3e08)

    cTSWinProcClothingTryOnThumbnail(const cTSWinProcClothingTryOnThumbnail &) = delete;
    cTSWinProcClothingTryOnThumbnail &operator=(const cTSWinProcClothingTryOnThumbnail &) = delete;

    // cIGZUnknown (both faces)
    bool QueryInterface(uint32_t riid, void **ppv) override; // slot 0, 0x6d4327
    uint32_t AddRef() override { return cRZWinProc4::AddRef(); }
    uint32_t Release() override { return cRZWinProc4::Release(); }

    // cRZWinProc4
    bool OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 6 (folded 0x6d3488)
    bool OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 7 (folded 0x6d39c8)
    bool OnCommand(ifaces::cIGZWin *window, WindowMessage *message) override;     // slot 13, 0x6d5b5b

    // cITSWinProcClothingTryOnThumbnail (+8)
    void SetKey(const cGZPersistResourceKey *key) override;                       // slot 3 (folded 0x6d1cda)
    const cGZPersistResourceKey *GetKey() override { return &mKey; }              // slot 4 (folded)
    void SetIndex(uint32_t index) override { mIndex = index; }                    // slot 5 (folded)
    uint32_t GetIndex() override { return mIndex; }                               // slot 6 (folded)
    void SetSelected(bool selected) override;                                     // slot 7 (folded 0x6d234a)
    bool IsSelected() override;                                                   // slot 8 (folded 0x6d0bc9)
    void SetEnabled(bool enabled) override;                                       // slot 9 (folded 0x6d1d0a)
    void Refresh() override;                                                      // slot 10, 0x6d4a30
    ifaces::cIGZWin *GetWindow() override { return mWindow.Get(); }               // slot 11 (folded)
    void SetOwner(cITSWinProcClothingTryOnDialog *owner) override { mOwner = owner; } // slot 12 (folded)

    cITSWinProcClothingTryOnDialog *mOwner = nullptr; // +0x0c: not counted
    cRZAutoRefCount<ifaces::cIGZWin> mWindow;            // +0x10
    cRZAutoRefCount<cIGZWinBitmap> mPicture;             // +0x14
    cRZAutoRefCount<cIGZWinBtn> mButton;                 // +0x18
    cGZPersistResourceKey mKey{};                        // +0x1c
    uint32_t mIndex = 0;                                 // +0x2c

private:
    void ShowProduct(uint16_t product);
    void ShowPicture(cIGZBuffer *picture);
};

static_assert(sizeof(cTSWinProcClothingTryOnThumbnail) == cTSWinProcClothingTryOnThumbnail::kSize, "size");
static_assert(offsetof(cTSWinProcClothingTryOnThumbnail, mOwner) == 0x0c, "layout");
static_assert(offsetof(cTSWinProcClothingTryOnThumbnail, mWindow) == 0x10, "layout");
static_assert(offsetof(cTSWinProcClothingTryOnThumbnail, mPicture) == 0x14, "layout");
static_assert(offsetof(cTSWinProcClothingTryOnThumbnail, mButton) == 0x18, "layout");
static_assert(offsetof(cTSWinProcClothingTryOnThumbnail, mKey) == 0x1c, "layout");
static_assert(offsetof(cTSWinProcClothingTryOnThumbnail, mIndex) == 0x2c, "layout");

extern "C" const uint8_t cTSWinProcClothingTryOnThumbnail_Constructor; // 0x6d3c0a
extern "C" const uint8_t cTSWinProcClothingTryOnThumbnail_Destructor;  // 0x6d3d50

extern "C" const OwnedVTable ts2_cTSWinProcClothingTryOnThumbnail_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcClothingTryOnThumbnail_face_vftable;
inline const void *cTSWinProcClothingTryOnThumbnail::OwnVTable() { return &ts2_cTSWinProcClothingTryOnThumbnail_vftable; }
inline const void *cTSWinProcClothingTryOnThumbnail::OwnFaceVTable()
{
    return &ts2_cTSWinProcClothingTryOnThumbnail_face_vftable;
}

// What the testing option "debugTryOnClothing" says; nothing without the testing cheats or the option. With it the dialog
// offers every skin there is and each thumbnail's tooltip is its skin's name.
std::optional<bool> DebugTryOnClothing();
