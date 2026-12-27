#pragma once
#include "app/ReportText.h" // cRZDate, cRZTime
#include "game/owned.h"
#include "rz/cRZString.h"
#include "ui/cTSAlbumLoader.h" // cIAlbumEntry

#include <cstddef>
#include <cstdint>

namespace nTSUI {

// One picture of a storytelling album and the text the player gave it (0xfc bytes, game vtable 0xde110c, 20 slots). RVAs are
// 1.18.0.187; the getters and AddRef are bodies the game folded with other classes'.
class cAlbumEntry : public cIAlbumEntry {
public:
    static constexpr uint32_t kSize = 0xfc;
    static constexpr uint32_t kOriginalVTable = 0xde110c;
    static const void *OwnVTable();

    cAlbumEntry();          // 0x6087f1: made now, today
    virtual ~cAlbumEntry(); // 0x608bb5 (slot 19, the deleting destructor 0x608e2b)
    static cIGZUnknown *__cdecl Create(); // 0x60a5ed: the COM director's factory: new, uncounted
    cAlbumEntry(const cAlbumEntry &) = delete;
    cAlbumEntry &operator=(const cAlbumEntry &) = delete;

    bool QueryInterface(uint32_t riid, void **out) override; // slot 0, 0x60b18c
    uint32_t AddRef() override;                              // slot 1 (folded 0x148fb0)
    uint32_t Release() override;                             // slot 2 (folded 0x44cc60): the last one deletes

    void SetTitle(const char *title) override { mTitle.mString = title; }                          // 0x60cc4d
    cIGZString *GetTitle() override { return &mTitle; }
    void SetFamilyName(const char *name) override { mFamilyName.mString = name; }                  // 0x60cbbe
    cIGZString *GetFamilyName() override { return &mFamilyName; }
    void SetTime(const uint32_t *seconds) override { mTime.seconds = *seconds; }                   // 0x60cc33
    const uint32_t *GetTime() override { return &mTime.seconds; }
    void SetDate(const appbase::cRZDate *date) override { mDate = *date; }                         // 0x60cba6
    const appbase::cRZDate *GetDate() override { return &mDate; }
    void SetThumbnailFilename(const char *name) override { mThumbnailFilename.mString = name; }    // 0x60cc28
    cIGZString *GetThumbnailFilename() override { return &mThumbnailFilename; }
    void SetSnapshot(const char *name) override { mSnapshot.mString = name; }                      // 0x60cbee
    cIGZString *GetSnapshot() override { return &mSnapshot; }
    void SetText(const char *text) override { mText.mString = text; }                              // 0x60cc05
    cIGZString *GetText() override { return &mText; }
    void SetTextResourceId(uint32_t id) override { mTextResourceId = id; }                         // 0x60cc10
    uint32_t GetTextResourceId() override { return mTextResourceId; }

    uint32_t mRefCount = 0;       // +0x04
    cRZString mTitle;             // +0x08
    // +0x28, +0x68 and +0x6c are unused: 0x6087f1 makes and 0x608bb5 frees the strings, and none of the other eleven
    // functions of the class touches them.
    cRZString mUnidentified28;    // +0x28
    cRZString mFamilyName;        // +0x48
    uint32_t mUnidentified68 = 0; // +0x68, which 0x6087f1 leaves as it was
    cRZString mUnidentified6c;    // +0x6c
    appbase::cRZTime mTime;       // +0x8c
    appbase::cRZDate mDate;       // +0x90
    cRZString mThumbnailFilename; // +0x98
    cRZString mSnapshot;          // +0xb8: its file name
    cRZString mText;              // +0xd8
    uint32_t mTextResourceId = 0; // +0xf8
};

static_assert(sizeof(cAlbumEntry) == cAlbumEntry::kSize, "size");
static_assert(offsetof(cAlbumEntry, mFamilyName) == 0x48, "layout");
static_assert(offsetof(cAlbumEntry, mTime) == 0x8c, "layout");
static_assert(offsetof(cAlbumEntry, mDate) == 0x90, "layout");
static_assert(offsetof(cAlbumEntry, mThumbnailFilename) == 0x98, "layout");
static_assert(offsetof(cAlbumEntry, mText) == 0xd8, "layout");
static_assert(offsetof(cAlbumEntry, mTextResourceId) == 0xf8, "layout");

} // namespace nTSUI

extern "C" const uint8_t nTSUI_cAlbumEntry_Constructor; // 0x6087f1
extern "C" const uint8_t nTSUI_cAlbumEntry_Destructor;  // 0x608bb5
extern "C" const OwnedVTable ts2_nTSUI_cAlbumEntry_vftable;
inline const void *nTSUI::cAlbumEntry::OwnVTable() { return &ts2_nTSUI_cAlbumEntry_vftable; }

// The game's RVAs (src/hook/tables/cTSWinProcDeferredWidgets.cpp).
struct cAlbumEntryAdapters {
    using Self = nTSUI::cAlbumEntry;
    static bool __fastcall QueryInterface(Self *self, void *, uint32_t riid, void **out);
    static Self *__fastcall DeletingDestructor(Self *self, void *, uint32_t flags);
    static void __fastcall SetTitle(Self *self, void *, const char *title);
    static void __fastcall SetFamilyName(Self *self, void *, const char *name);
    static void __fastcall SetTime(Self *self, void *, const uint32_t *seconds);
    static void __fastcall SetDate(Self *self, void *, const appbase::cRZDate *date);
    static void __fastcall SetThumbnailFilename(Self *self, void *, const char *name);
    static void __fastcall SetSnapshot(Self *self, void *, const char *name);
    static void __fastcall SetText(Self *self, void *, const char *text);
    static void __fastcall SetTextResourceId(Self *self, void *, uint32_t id);
};
