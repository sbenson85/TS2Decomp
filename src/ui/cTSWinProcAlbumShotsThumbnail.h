#pragma once
#include "game/owned.h"
#include "gz/cIGZBuffer.h"
#include "gz/cIGZUnknown.h"
#include "gz/cIGZWinBtn.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/cRZString.h"
#include "rz/cRZWinProc4.h"
#include "ui/cIGZWinBitmap.h"
#include "ui/cTSAlbumLoader.h" // cIAlbumEntry

#include <cstddef>
#include <cstdint>

namespace ifaces {
class cIGZWin;
}

// cITSWinProcAlbumShotsThumbnail (iid 0x2debcbac, 12 slots): face at +8 of cTSWinProcAlbumShotsThumbnail
// (game vtable 0xdf8cac).
class cITSWinProcAlbumShotsThumbnail : public cIGZUnknown {
public:
    static constexpr uint32_t kIID = 0x2debcbac;

    virtual void Hide() = 0;                          // slot 3 (folded 0x761dd3)
    virtual void Show() = 0;                          // slot 4 (folded 0x76264c)
    virtual void SetSelected(bool selected) = 0;      // slot 5, 0x7624f4
    virtual ifaces::cIGZWin *GetWindow() = 0;         // slot 6 (folded 0x147a30)
    virtual void SetShotIndex(uint32_t index) = 0;    // slot 7 (folded 0x1e4d40)
    virtual uint32_t GetShotIndex() = 0;              // slot 8 (folded 0x145520)
    virtual void SetAlbumIndex(uint32_t index) = 0;   // slot 9 (folded 0x3a6450)
    virtual uint32_t GetAlbumIndex() = 0;             // slot 10 (folded 0x169f60)
    virtual void SetAlbumEntry(nTSUI::cIAlbumEntry *entry) = 0; // slot 11, 0x7624d9: null hides the thumbnail
};

// cTSWinProcAlbumShotsThumbnail (0x5c bytes; RVAs 1.18.0.187): thumbnail tile in cTSWinProcAlbumShotsBin.
//   +0x00 cRZWinProc4 (game vtable 0xdf8c44, 25 slots)
//   +0x08 cITSWinProcAlbumShotsThumbnail (game vtable 0xdf8cac, 12 slots)
//
// Standalone shape: constructor, destructor, and own slot bodies are hooked to ours. cTSWinProcAlbumShotsBin::CreateCell
// (0x761bfd) makes the thumbnails. Folded face bodies (0x761dd3, 0x76264c,
// 0x147a30, 0x1e4d40, 0x145520, 0x3a6450, 0x169f60) are overridden directly without hooking.
class cTSWinProcAlbumShotsThumbnail : public cRZWinProc4, public cITSWinProcAlbumShotsThumbnail {
public:
    static constexpr uint32_t kSize = 0x5c;
    static constexpr uint32_t kOriginalVTable = 0xdf8c44;
    static constexpr uint32_t kOriginalFaceVTable = 0xdf8cac;

    static constexpr uint32_t kCommandButtonClick = 0x287259f6;
    static constexpr uint32_t kCommandThumbSelected = 0x2debcbac;
    static constexpr uint32_t kSelectButtonFontId = 0xa85f1a83;

    static constexpr uint32_t kControlThumbImage = 1;
    static constexpr uint32_t kControlTropicalBadge = 2;
    static constexpr uint32_t kControlMountainBadge = 3;
    static constexpr uint32_t kControlFarEastBadge = 4;
    static constexpr uint32_t kControlSelectButton = 0x4c916d2b;
    static constexpr uint32_t kControlMask = 0x2c8006cc;

    static const void *OwnVTable();
    static const void *OwnFaceVTable();

    cTSWinProcAlbumShotsThumbnail();                    // 0x761a01
    ~cTSWinProcAlbumShotsThumbnail() noexcept override; // 0x761ae5 (deleting dtor 0x761bde)

    cTSWinProcAlbumShotsThumbnail(const cTSWinProcAlbumShotsThumbnail &) = delete;
    cTSWinProcAlbumShotsThumbnail &operator=(const cTSWinProcAlbumShotsThumbnail &) = delete;

    // cIGZUnknown (both faces; compiler emits +8 adjustor thunks)
    bool QueryInterface(uint32_t riid, void **ppv) override; // slot 0, 0x76201e (+8 thunk 0x762049)
    uint32_t AddRef() override { return cRZWinProc4::AddRef(); }
    uint32_t Release() override { return cRZWinProc4::Release(); }

    // cRZWinProc4 overrides
    bool OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 6, 0x76278a
    bool OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 7, 0x762b7d
    bool OnCommand(ifaces::cIGZWin *window, WindowMessage *message) override;     // slot 13, 0x762aee
    bool OnButtonClick(ifaces::cIGZWin *window, WindowMessage *message);          // 0x76292f: tells the bin it was picked

    // cITSWinProcAlbumShotsThumbnail overrides (face +8)
    void Hide() override;                                // slot 3 (folded 0x761dd3)
    void Show() override;                                // slot 4 (folded 0x76264c)
    void SetSelected(bool selected) override;            // slot 5, 0x7624f4
    ifaces::cIGZWin *GetWindow() override { return mWindow.Get(); } // slot 6 (folded 0x147a30)
    void SetShotIndex(uint32_t index) override { mShotIndex = index; }   // slot 7 (folded 0x1e4d40)
    uint32_t GetShotIndex() override { return mShotIndex; }              // slot 8 (folded 0x145520)
    void SetAlbumIndex(uint32_t index) override { mAlbumIndex = index; } // slot 9 (folded 0x3a6450)
    uint32_t GetAlbumIndex() override { return mAlbumIndex; }            // slot 10 (folded 0x169f60)
    void SetAlbumEntry(nTSUI::cIAlbumEntry *entry) override; // slot 11, 0x7624d9

    // 0x762051: the entry's picture, the badge of where it was taken, and its text as the button's tooltip; hides the
    // thumbnail without an entry or a picture's name.
    void ShowEntry();

    cRZAutoRefCount<ifaces::cIGZWin> mWindow;  // +0x0c
    // DEVIATION(init): 0x761a01 leaves mSlotId (+0x10) uninitialized.
    uint32_t mSlotId = 0;                      // +0x10
    cRZAutoRefCount<cIGZWinBitmap> mThumbImage; // +0x14 (child 1)
    cRZAutoRefCount<cIGZWinBtn> mSelectButton; // +0x18 (0x4c916d2b, iid 0x8810)
    cRZAutoRefCount<cIGZBuffer> mMask;         // +0x1c (the image of child 0x2c8006cc, whose alpha the picture gets)
    cRZAutoRefCount<cIGZWinBitmap> mTropicalBadge; // +0x20 (child 2)
    cRZAutoRefCount<cIGZWinBitmap> mMountainBadge; // +0x24 (child 3)
    cRZAutoRefCount<cIGZWinBitmap> mFarEastBadge;  // +0x28 (child 4)
    cRZString mCaption;                        // +0x2c (0x20 B)
    bool mSelected = false;                    // +0x4c
    uint32_t mShotIndex = 0;                   // +0x50
    // DEVIATION(init): 0x761a01 leaves mAlbumIndex (+0x54) uninitialized.
    uint32_t mAlbumIndex = 0;                  // +0x54
    cRZAutoRefCount<nTSUI::cIAlbumEntry> mAlbumEntry; // +0x58
};

static_assert(sizeof(cTSWinProcAlbumShotsThumbnail) == cTSWinProcAlbumShotsThumbnail::kSize,
              "cTSWinProcAlbumShotsThumbnail size");
static_assert(offsetof(cTSWinProcAlbumShotsThumbnail, mWindow) == 0x0c, "layout");
static_assert(offsetof(cTSWinProcAlbumShotsThumbnail, mSlotId) == 0x10, "layout");
static_assert(offsetof(cTSWinProcAlbumShotsThumbnail, mThumbImage) == 0x14, "layout");
static_assert(offsetof(cTSWinProcAlbumShotsThumbnail, mSelectButton) == 0x18, "layout");
static_assert(offsetof(cTSWinProcAlbumShotsThumbnail, mMask) == 0x1c, "layout");
static_assert(offsetof(cTSWinProcAlbumShotsThumbnail, mTropicalBadge) == 0x20, "layout");
static_assert(offsetof(cTSWinProcAlbumShotsThumbnail, mMountainBadge) == 0x24, "layout");
static_assert(offsetof(cTSWinProcAlbumShotsThumbnail, mFarEastBadge) == 0x28, "layout");
static_assert(offsetof(cTSWinProcAlbumShotsThumbnail, mCaption) == 0x2c, "layout");
static_assert(offsetof(cTSWinProcAlbumShotsThumbnail, mSelected) == 0x4c, "layout");
static_assert(offsetof(cTSWinProcAlbumShotsThumbnail, mShotIndex) == 0x50, "layout");
static_assert(offsetof(cTSWinProcAlbumShotsThumbnail, mAlbumIndex) == 0x54, "layout");
static_assert(offsetof(cTSWinProcAlbumShotsThumbnail, mAlbumEntry) == 0x58, "layout");

extern "C" const uint8_t cTSWinProcAlbumShotsThumbnail_Constructor; // 0x761a01
extern "C" const uint8_t cTSWinProcAlbumShotsThumbnail_Destructor;  // 0x761ae5

extern "C" const OwnedVTable ts2_cTSWinProcAlbumShotsThumbnail_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcAlbumShotsThumbnail_face_vftable;
inline const void *cTSWinProcAlbumShotsThumbnail::OwnVTable()
{
    return &ts2_cTSWinProcAlbumShotsThumbnail_vftable;
}
inline const void *cTSWinProcAlbumShotsThumbnail::OwnFaceVTable()
{
    return &ts2_cTSWinProcAlbumShotsThumbnail_face_vftable;
}

struct cTSWinProcAlbumShotsThumbnailAdapters {
    using Self = cTSWinProcAlbumShotsThumbnail;
    using Face = cITSWinProcAlbumShotsThumbnail;
    static bool __fastcall QueryInterface(Self *self, void *, uint32_t riid, void **ppv);                  // 0x76201e
    static Self *__fastcall DeletingDestructor(Self *self, void *, uint32_t flags);                        // 0x761bde
    static bool __fastcall OnGenMessage5(Self *self, void *, ifaces::cIGZWin *window,
                                         WindowMessage *message);                                          // 0x76278a
    static bool __fastcall OnGenMessage6(Self *self, void *, ifaces::cIGZWin *window,
                                         WindowMessage *message);                                          // 0x762b7d
    static bool __fastcall OnCommand(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message); // 0x762aee
    static void __fastcall SetSelected(Face *face, void *, bool selected);                                 // 0x7624f4
    static void __fastcall SetAlbumEntry(Face *face, void *, nTSUI::cIAlbumEntry *entry);                  // 0x7624d9
    static void __fastcall ShowEntry(Self *self, void *);                                                  // 0x762051
    static bool __fastcall OnButtonClick(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message); // 0x76292f
};
