#pragma once
#include <cstddef>
#include <cstdint>
#include <list>

#include "game/vtable.h"
#include "ui/cIGZLegacyImage.h"
#include "ui/cIGZWinFolders.h"
#include "gz/cGZWin.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/cRZString.h"
#include "ui/cGZWinFolderRow.h"

class cIGZFont;

// cGZWinFolders: a multi-row folder-tab bar window that arranges tab entries across child cGZWinFolderRow windows
// (RVAs 1.18.0.187). Created by cGZWinFolders::Create (0x92f640, COM class 0x078e8055).
//
// Faces (RTTI order): cIGZWinFolders at +0 (vtable 0xe59ed0, 21 slots), cGZWin at +4 (vtable 0xe59f28, 173 slots).
// Size 0x128 (the deleting destructor frees 0x128 bytes).
class cGZWinFolders : public cIGZWinFolders, public cGZWin {
public:
    static constexpr uint32_t kFaceVTable = 0xe59ed0; // cIGZWinFolders face at +0
    static constexpr uint32_t kVTable = 0xe59f28;     // cGZWin face at +4
    static constexpr uint32_t kSize = 0x128;
    static constexpr uint32_t kClassId = cIGZWinFolders::kClassID;

    static constexpr uint32_t kDefaultFontId = cGZWinFolderRow::kDefaultFontId;
    static constexpr uint32_t kDefaultTabImageId = cGZWinFolderRow::kDefaultTabImageId;
    static constexpr uint32_t kNotifyTabChanged = 0xe87111be;

    struct FolderEntry {
        cRZString mText;     // +0x00 (0x20 bytes)
        cGZRect mTabRect{};  // +0x20 (0x10 bytes; used by cGZWinFolderRow)
        int32_t mData = 0;   // +0x30 (4 bytes)
    };

    static const void *OwnFaceVTable();
    static const void *OwnVTable();

    static cIGZWinFolders *__cdecl Create(); // 0x92f640: COM class 0x078e8055 factory

    cGZWinFolders();                    // 0x96b4e7
    ~cGZWinFolders() noexcept override; // 0x96b5ca (deleting: face +4 slot 170, 0x96b62d)
    cGZWinFolders(const cGZWinFolders &) = delete;
    cGZWinFolders &operator=(const cGZWinFolders &) = delete;

    // cIGZUnknown, shared by both faces (the compiler emits the +4 adjustor thunks).
    bool QueryInterface(uint32_t riid, void **ppv) override; // 0, 0x96c02d (thunk 0x96c04f)
    uint32_t AddRef() override { return cGZWin::AddRef(); }  // 1 (folded 0x15e520; thunks 0x5cbe80/0x5cbe88)
    uint32_t Release() override { return cGZWin::Release(); } // 2 (0x932619; thunks 0x5cce00/0x5cce08)

    // cIGZWinFolders (face at +0).
    void *GetWindow() override { return static_cast<cGZWin *>(this); }                  // 3 (folded 0x1c04e0)
    bool AddElement(const cIGZString *text, int32_t data) override;                     // 4, 0x96b677
    bool InsertElement(uint32_t index, const cIGZString *text, int32_t data) override;  // 5, 0x96b6c8
    bool SelectByData(int32_t data) override;                                           // 6, 0x96c627
    bool SelectByText(const cIGZString *text) override;                                 // 7, 0x96c5b9
    bool RemoveElements(int32_t startIndex, uint32_t count) override;                   // 8, 0x96b8e3
    void ClearElements() override;                                                      // 9, 0x96b8cc
    bool GetSelectedText(cIGZString *text) override;                                    // 10, 0x96be60
    bool GetSelectedData(int32_t *data) override;                                       // 11, 0x96be42
    void SetFontObject(cIGZFont *font) override;                                        // 12, 0x96c45d
    bool GetFont(uint32_t *font) override;                                              // 13, 0x96be29
    bool SetFont(uint32_t font) override;                                               // 14, 0x96c48a
    void SetImage(cIGZLegacyImage *image) override;                                     // 15, 0x96c544
    cIGZLegacyImage *GetImage() override { return mImage; }                             // 16 (folded 0x2112e7)
    bool RebuildRows() override;                                                        // 17, 0x96c057
    void GetElementCount(uint32_t *count) override;                                     // 18, 0x96bd8c
    bool GetElementWithData(int32_t index, cIGZString *text, int32_t *data) override;   // 19, 0x96bddd
    bool GetElement(int32_t index, cIGZString *text) override;                          // 20, 0x96bd9b

    // cGZWin overrides (face at +4).
    bool Activate() override;                                           // 4, 0x96bf5b
    bool Teardown() override;                                           // 5, 0x96c6bd
    bool Draw() override;                                               // 101, 0x96bd26
    bool OnMouseDown(int32_t x, int32_t y, uint32_t keys) override;     // 155, 0x96bbbe

    // Fields past cIGZWinFolders (+0) and cGZWin (+4..+0xfb).
    std::list<FolderEntry> mEntries;         // +0xfc tab entries (text + user data)
    std::list<cIGZWinFolderRow *> mRows;     // +0x104 child tab rows (front = active/bottom row)
    uint32_t mFontId;                        // +0x10c font resource ID (0 = default kDefaultFontId)
    cRZAutoRefCount<cIGZFont> mFont;         // +0x110 counted font instance
    cIGZLegacyImage *mImage;                 // +0x114 counted tab image
    uint32_t mTabImageHalfWidth;             // +0x118 image->GetWidth() >> 1
    int32_t mTabImageHeight;                 // +0x11c image->GetHeight()
    bool mDirty;                             // +0x120 true when rows need rebuilding
    uint32_t mRowCount;                      // +0x124 cached row count maintained alongside mRows.size() (matches original layout)
};

extern "C" const OwnedVTable ts2_cGZWinFolders_face_vftable;
extern "C" const OwnedVTable ts2_cGZWinFolders_vftable;
inline const void *cGZWinFolders::OwnFaceVTable() { return &ts2_cGZWinFolders_face_vftable; }
inline const void *cGZWinFolders::OwnVTable() { return &ts2_cGZWinFolders_vftable; }

static_assert(sizeof(cGZWinFolders::FolderEntry) == 0x34, "cGZWinFolders::FolderEntry size");
static_assert(sizeof(cGZWinFolders) == 0x128, "cGZWinFolders size");
static_assert(offsetof(cGZWinFolders, mEntries) == 0xfc, "cGZWinFolders::mEntries");
static_assert(offsetof(cGZWinFolders, mRows) == 0x104, "cGZWinFolders::mRows");
static_assert(offsetof(cGZWinFolders, mFontId) == 0x10c, "cGZWinFolders::mFontId");
static_assert(offsetof(cGZWinFolders, mFont) == 0x110, "cGZWinFolders::mFont");
static_assert(offsetof(cGZWinFolders, mImage) == 0x114, "cGZWinFolders::mImage");
static_assert(offsetof(cGZWinFolders, mTabImageHalfWidth) == 0x118, "cGZWinFolders::mTabImageHalfWidth");
static_assert(offsetof(cGZWinFolders, mTabImageHeight) == 0x11c, "cGZWinFolders::mTabImageHeight");
static_assert(offsetof(cGZWinFolders, mDirty) == 0x120, "cGZWinFolders::mDirty");
static_assert(offsetof(cGZWinFolders, mRowCount) == 0x124, "cGZWinFolders::mRowCount");
