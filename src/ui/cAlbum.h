#pragma once
#include "game/owned.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/cRZString.h"
#include "ui/cTSAlbumLoader.h" // cIAlbum, cIAlbumEntry

#include <cstddef>
#include <cstdint>
#include <vector>

namespace nTSUI {

// A storytelling album: its pictures in order (cIAlbumEntry), whose album it is and how it is shown (0x114 bytes, game vtable
// 0xde1160, 37 slots). cTSAlbumLoader fills one from its file and cAlbumManager writes it back. RVAs are 1.18.0.187; the
// getters without one, AddRef, SetId, SetLotId and SetFamilyId are bodies the game folded with other classes'.
class cAlbum : public cIAlbum {
public:
    static constexpr uint32_t kSize = 0x114;
    static constexpr uint32_t kOriginalVTable = 0xde1160;
    static constexpr uint32_t kNoId = 0x66666666; // until SetId
    static const void *OwnVTable();

    // 0x60a5b8: a new one, not counted; the COM object's factory for kClassId.
    static cAlbum *__cdecl Create();

    cAlbum();          // 0x608752
    virtual ~cAlbum(); // 0x608b2f (slot 36, the deleting destructor 0x608e09)
    cAlbum(const cAlbum &) = delete;
    cAlbum &operator=(const cAlbum &) = delete;

    bool QueryInterface(uint32_t riid, void **out) override; // slot 0, 0x60b168
    uint32_t AddRef() override;                              // slot 1 (folded 0x148fb0)
    uint32_t Release() override;                             // slot 2, 0x60bad8: the last one deletes

    void SetId(uint32_t id) override { mId = id; }
    uint32_t GetId() override { return mId; }

    // The entries. An index past the last one is only valid for GetEntry.
    uint32_t GetEntryCount() override { return mEntryCount; }
    cIAlbumEntry *GetEntry(uint32_t index) override;            // 0x60a599: not counted; null past the last one
    bool AddEntry(cIAlbumEntry *entry, int32_t index) override; // 0x608f2e
    bool CreateEntry(int32_t index) override;                   // 0x608e8b: an empty one from the COM object
    bool RemoveEntry(int32_t index) override;                   // 0x60c35b
    bool ClearEntries() override;                               // 0x60c348
    bool UnidentifiedSlot11(uint32_t, uint32_t) override { return false; }
    bool CollectPictureNames(PictureNames *names) override; // 0x609778: each entry's snapshot, then its thumbnail

    void SetLinkName(const char *name) override { mLinkName.mString = name; } // 0x60cbd3
    cIGZString *GetLinkName() override { return &mLinkName; }                 // 0x60aaa5
    KeywordList *GetKeywords() override { return &mKeywords; }
    void SetUploadDescription(const char *description) override { mUploadDescription.mString = description; } // 0x60cc55
    cIGZString *GetUploadDescription() override { return &mUploadDescription; }
    void SetNeighborhoodName(const char *name) override { mNeighborhoodName.mString = name; } // 0x60cbe6
    cIGZString *GetNeighborhoodName() override { return &mNeighborhoodName; }
    void SetLotId(uint32_t id) override { mLotId = id; }
    uint32_t GetLotId() override { return mLotId; }
    void SetLotName(const char *name) override { mLotName.mString = name; } // 0x60cbde
    cIGZString *GetLotName() override { return &mLotName; }
    void SetFamilyName(const char *name) override { mFamilyName.mString = name; } // 0x60cbb6
    cIGZString *GetFamilyName() override { return &mFamilyName; }
    void SetFamilyId(uint32_t id) override { mFamilyId = id; }
    uint32_t GetFamilyId() override { return mFamilyId; }
    void SetTitle(const char *title) override { mTitle.mString = title; } // 0x60cc42
    cIGZString *GetTitle() override { return &mTitle; }
    bool SetStyle(uint32_t style) override; // 0x60cbf9
    uint32_t GetStyle() override { return mStyle; }
    void SetThumbnailFilename(const char *name) override { mThumbnailFilename.mString = name; } // 0x60cc1d
    cIGZString *GetThumbnailFilename() override { return &mThumbnailFilename; }
    void SetDirty(bool dirty) override { mDirty = dirty; } // 0x60cbc6
    bool IsDirty() override { return mDirty; }             // 0x60aa82

    uint32_t mRefCount = 0;                              // +0x04
    std::vector<cRZAutoRefCount<cIAlbumEntry>> mEntries; // +0x08
    uint32_t mEntryCount = 0;                            // +0x14: mEntries' size, kept beside it
    KeywordList mKeywords;                               // +0x18
    uint32_t mId = kNoId;                                // +0x20
    // DEVIATION(init): 0x608752 leaves the style unset. The loader sets it from the file; an album made for the first time
    // had whatever the memory held.
    uint32_t mStyle = 0;                                 // +0x24
    uint32_t mFamilyId = 0;                              // +0x28
    cRZString mNeighborhoodName;                         // +0x2c
    uint32_t mLotId = 0;                                 // +0x4c
    cRZString mLotName;                                  // +0x50
    cRZString mFamilyName;                               // +0x70
    cRZString mTitle;                                    // +0x90
    cRZString mThumbnailFilename;                        // +0xb0
    cRZString mLinkName;                                 // +0xd0
    cRZString mUploadDescription;                        // +0xf0
    bool mDirty = false;                                 // +0x110
};

static_assert(sizeof(cAlbum) == cAlbum::kSize, "size");
static_assert(offsetof(cAlbum, mEntries) == 0x08, "layout");
static_assert(offsetof(cAlbum, mEntryCount) == 0x14, "layout");
static_assert(offsetof(cAlbum, mKeywords) == 0x18, "layout");
static_assert(offsetof(cAlbum, mId) == 0x20, "layout");
static_assert(offsetof(cAlbum, mNeighborhoodName) == 0x2c, "layout");
static_assert(offsetof(cAlbum, mLotId) == 0x4c, "layout");
static_assert(offsetof(cAlbum, mLotName) == 0x50, "layout");
static_assert(offsetof(cAlbum, mUploadDescription) == 0xf0, "layout");
static_assert(offsetof(cAlbum, mDirty) == 0x110, "layout");

} // namespace nTSUI

extern "C" const uint8_t nTSUI_cAlbum_Constructor; // 0x608752
extern "C" const uint8_t nTSUI_cAlbum_Destructor;  // 0x608b2f
extern "C" const OwnedVTable ts2_nTSUI_cAlbum_vftable;
inline const void *nTSUI::cAlbum::OwnVTable() { return &ts2_nTSUI_cAlbum_vftable; }
