#pragma once
#include "game/owned.h"
#include "gz/cIGZUnknown.h"
#include "gz/cIGZWinBtn.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/cRZWinProc4.h"
#include "ui/cIGZWinBitmap.h"
#include "ui/cIGZWinTextEdit.h"
#include "ui/cTSAlbumLoader.h" // cIAlbumEntry

#include <cstddef>
#include <cstdint>

namespace ifaces {
class cIGZWin;
}

// cITSWinProcAlbumBlogBinThumbnail (iid 0xedee471b, 12 slots): face at +8 of cTSWinProcAlbumBlogBinThumbnail
// (game vtable 0xdf92e8).
class cITSWinProcAlbumBlogBinThumbnail : public cIGZUnknown {
public:
    static constexpr uint32_t kIID = 0xedee471b;

    virtual void Hide() = 0;                          // slot 3 (folded 0x761dd3)
    virtual void Show() = 0;                          // slot 4 (folded 0x76264c)
    virtual void SetSelected(bool selected) = 0;      // slot 5, 0x7657c5
    virtual ifaces::cIGZWin *GetWindow() = 0;         // slot 6 (folded 0x147a30)
    virtual void SetAlbumIndex(uint32_t index) = 0;   // slot 7 (folded 0x149c60)
    virtual uint32_t GetAlbumIndex() = 0;             // slot 8 (folded 0x145770)
    virtual void SetSlotId(uint32_t slotId) = 0;      // slot 9 (folded 0x14a260)
    virtual uint32_t GetSlotId() = 0;                 // slot 10 (folded 0x46390)
    virtual void SetAlbumEntry(nTSUI::cIAlbumEntry *entry) = 0; // slot 11, 0x7657aa: null hides the thumbnail
};

// cTSWinProcAlbumBlogBinThumbnail (0x30 bytes; RVAs 1.18.0.187): thumbnail tile in cTSWinProcAlbumBlogBin.
//   +0x00 cRZWinProc4 (game vtable 0xdf9280, 25 slots)
//   +0x08 cITSWinProcAlbumBlogBinThumbnail (game vtable 0xdf92e8, 12 slots)
//
// Standalone shape: constructor, destructor, and own slot bodies are hooked to ours. cTSWinProcAlbumBlogBin::CreateCell
// (0x764e8c) makes the thumbnails. Folded face bodies (0x761dd3, 0x76264c,
// 0x147a30, 0x149c60, 0x145770, 0x14a260, 0x46390) are overridden directly without hooking.
class cTSWinProcAlbumBlogBinThumbnail : public cRZWinProc4, public cITSWinProcAlbumBlogBinThumbnail {
public:
    static constexpr uint32_t kSize = 0x30;
    static constexpr uint32_t kOriginalVTable = 0xdf9280;
    static constexpr uint32_t kOriginalFaceVTable = 0xdf92e8;

    static constexpr uint32_t kCommandButtonClick = 0x287259f6;
    static constexpr uint32_t kCommandThumbSelected = 0xedee4721;
    static constexpr uint32_t kMsgEditSubmit = 0x9b1552d8;
    static constexpr uint32_t kMsgEditFocusLost = 0x9b1552d9;
    static constexpr uint32_t kMsgEditFocusGain = 0x9b1552da;

    static constexpr uint32_t kControlThumbImage = 0x2dee4991;
    static constexpr uint32_t kControlCaptionEdit = 0x4dee49be;
    static constexpr uint32_t kControlSelectButton = 0x4dee49b3;
    static constexpr uint32_t kControlHighlightImage = 0x0dee5360;

    static const void *OwnVTable();
    static const void *OwnFaceVTable();

    cTSWinProcAlbumBlogBinThumbnail();                    // 0x764ced
    ~cTSWinProcAlbumBlogBinThumbnail() noexcept override; // 0x764da9 (deleting dtor 0x764e6d)

    cTSWinProcAlbumBlogBinThumbnail(const cTSWinProcAlbumBlogBinThumbnail &) = delete;
    cTSWinProcAlbumBlogBinThumbnail &operator=(const cTSWinProcAlbumBlogBinThumbnail &) = delete;

    // cIGZUnknown (both faces; compiler emits +8 adjustor thunks)
    bool QueryInterface(uint32_t riid, void **ppv) override; // slot 0, 0x76545a (+8 thunk 0x765485)
    uint32_t AddRef() override { return cRZWinProc4::AddRef(); }
    uint32_t Release() override { return cRZWinProc4::Release(); }

    // cRZWinProc4 overrides
    bool DoWinProcMessage(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 3, 0x764fc5
    bool OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message) override;    // slot 6, 0x765a4a
    bool OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message) override;    // slot 7, 0x765d0b
    bool OnCommand(ifaces::cIGZWin *window, WindowMessage *message) override;        // slot 13, 0x765c8b
    bool OnButtonClick(ifaces::cIGZWin *window, WindowMessage *message);             // 0x765b4c: tells the bin it was picked

    // cITSWinProcAlbumBlogBinThumbnail overrides (face +8)
    void Hide() override;                                // slot 3 (folded 0x761dd3)
    void Show() override;                                // slot 4 (folded 0x76264c)
    void SetSelected(bool selected) override;            // slot 5, 0x7657c5
    ifaces::cIGZWin *GetWindow() override { return mWindow.Get(); } // slot 6 (folded 0x147a30)
    void SetAlbumIndex(uint32_t index) override { mAlbumIndex = index; } // slot 7 (folded 0x149c60)
    uint32_t GetAlbumIndex() override { return mAlbumIndex; }            // slot 8 (folded 0x145770)
    void SetSlotId(uint32_t slotId) override { mSlotId = slotId; }       // slot 9 (folded 0x14a260)
    uint32_t GetSlotId() override { return mSlotId; }                    // slot 10 (folded 0x46390)
    void SetAlbumEntry(nTSUI::cIAlbumEntry *entry) override; // slot 11, 0x7657aa

    // 0x76548d: the entry's picture and its text (unless the player is typing in it); hides the thumbnail without an entry
    // or a picture's name.
    void ShowEntry();

    cRZAutoRefCount<ifaces::cIGZWin> mWindow;        // +0x0c
    // DEVIATION(init): 0x764ced leaves mSlotId (+0x10) and mAlbumIndex (+0x14) uninitialized.
    uint32_t mSlotId = 0;                            // +0x10
    uint32_t mAlbumIndex = 0;                        // +0x14
    cRZAutoRefCount<cIGZWinBitmap> mThumbImage;      // +0x18 (0x2dee4991, iid 0xc12cea13)
    cRZAutoRefCount<cIGZWinBtn> mSelectButton;       // +0x1c (0x4dee49b3, iid 0x8810)
    cRZAutoRefCount<cIGZWinTextEdit> mCaptionEdit;   // +0x20 (0x4dee49be, iid 0x231a1c57)
    cRZAutoRefCount<cIGZWinBitmap> mHighlightImage;  // +0x24 (0x0dee5360, iid 0xc12cea13)
    bool mSelected = false;                          // +0x28
    cRZAutoRefCount<nTSUI::cIAlbumEntry> mAlbumEntry; // +0x2c
};

static_assert(sizeof(cTSWinProcAlbumBlogBinThumbnail) == cTSWinProcAlbumBlogBinThumbnail::kSize,
              "cTSWinProcAlbumBlogBinThumbnail size");
static_assert(offsetof(cTSWinProcAlbumBlogBinThumbnail, mWindow) == 0x0c, "layout");
static_assert(offsetof(cTSWinProcAlbumBlogBinThumbnail, mSlotId) == 0x10, "layout");
static_assert(offsetof(cTSWinProcAlbumBlogBinThumbnail, mAlbumIndex) == 0x14, "layout");
static_assert(offsetof(cTSWinProcAlbumBlogBinThumbnail, mThumbImage) == 0x18, "layout");
static_assert(offsetof(cTSWinProcAlbumBlogBinThumbnail, mSelectButton) == 0x1c, "layout");
static_assert(offsetof(cTSWinProcAlbumBlogBinThumbnail, mCaptionEdit) == 0x20, "layout");
static_assert(offsetof(cTSWinProcAlbumBlogBinThumbnail, mHighlightImage) == 0x24, "layout");
static_assert(offsetof(cTSWinProcAlbumBlogBinThumbnail, mSelected) == 0x28, "layout");
static_assert(offsetof(cTSWinProcAlbumBlogBinThumbnail, mAlbumEntry) == 0x2c, "layout");

extern "C" const uint8_t cTSWinProcAlbumBlogBinThumbnail_Constructor; // 0x764ced
extern "C" const uint8_t cTSWinProcAlbumBlogBinThumbnail_Destructor;  // 0x764da9

extern "C" const OwnedVTable ts2_cTSWinProcAlbumBlogBinThumbnail_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcAlbumBlogBinThumbnail_face_vftable;
inline const void *cTSWinProcAlbumBlogBinThumbnail::OwnVTable()
{
    return &ts2_cTSWinProcAlbumBlogBinThumbnail_vftable;
}
inline const void *cTSWinProcAlbumBlogBinThumbnail::OwnFaceVTable()
{
    return &ts2_cTSWinProcAlbumBlogBinThumbnail_face_vftable;
}

struct cTSWinProcAlbumBlogBinThumbnailAdapters {
    using Self = cTSWinProcAlbumBlogBinThumbnail;
    using Face = cITSWinProcAlbumBlogBinThumbnail;
    static bool __fastcall QueryInterface(Self *self, void *, uint32_t riid, void **ppv);                  // 0x76545a
    static bool __fastcall DoWinProcMessage(Self *self, void *, ifaces::cIGZWin *window,
                                            WindowMessage *message);                                       // 0x764fc5
    static Self *__fastcall DeletingDestructor(Self *self, void *, uint32_t flags);                        // 0x764e6d
    static bool __fastcall OnGenMessage5(Self *self, void *, ifaces::cIGZWin *window,
                                         WindowMessage *message);                                          // 0x765a4a
    static bool __fastcall OnGenMessage6(Self *self, void *, ifaces::cIGZWin *window,
                                         WindowMessage *message);                                          // 0x765d0b
    static bool __fastcall OnCommand(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message); // 0x765c8b
    static void __fastcall SetSelected(Face *face, void *, bool selected);                                 // 0x7657c5
    static void __fastcall SetAlbumEntry(Face *face, void *, nTSUI::cIAlbumEntry *entry);                  // 0x7657aa
    static void __fastcall ShowEntry(Self *self, void *);                                                  // 0x76548d
    static bool __fastcall OnButtonClick(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message); // 0x765b4c
};
