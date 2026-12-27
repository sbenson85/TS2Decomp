#pragma once
#include <cstddef>
#include <cstdint>
#include <list>

#include "game/vtable.h"
#include "gz/cIGZBuffer.h" // cGZRect
#include "ui/cIGZLegacyImage.h"
#include "gz/cGZWin.h"
#include "rz/cRZString.h"

class cIGZFont;

// Face of a single tab row inside cGZWinFolders (cGZWinFolderRow, +0 vtable 0xe59be0, 13 slots; cGZWin face at +4,
// vtable 0xe59c18, total size 0x120).
class cIGZWinFolderRow : public cIGZUnknown {
public:
    static constexpr uint32_t kIID = 0xa13351a3;

    virtual bool CanFitElement(const cIGZString *text) = 0;            // 3 (0x96b82b)
    virtual bool AddElement(const cIGZString *text, int32_t data) = 0; // 4 (0x96b732)
    virtual bool ExpandTabsToWidth() = 0;                              // 5 (0x96c6eb)
    virtual void SetFont(cIGZFont *font) = 0;                          // 6 (0x96c448)
    virtual void ClearSelection() = 0;                                 // 7 (0x96b8a5)
    virtual int32_t GetSelectedIndex() = 0;                            // 8 (folded 0x2309ea)
    virtual bool GetSelectedText(cIGZString *text) = 0;                // 9 (0x96beab)
    virtual bool GetSelectedData(int32_t *data) = 0;                   // 10 (0x96be7e)
    virtual bool SelectByData(int32_t data) = 0;                       // 11 (0x96c417)
    virtual bool SelectByText(const cIGZString *text) = 0;             // 12 (0x96c3d5)
};

// cGZWinFolderRow: a single horizontal row of folder tabs owned by cGZWinFolders (RVAs 1.18.0.187).
// Constructed directly by cGZWinFolders::RebuildRows (0x96c057); no COM factory.
//
// Faces (RTTI order): cIGZWinFolderRow at +0 (vtable 0xe59be0, 13 slots), cGZWin at +4 (vtable 0xe59c18, 173 slots).
// Size 0x120 (the deleting destructor frees 0x120 bytes).
class cGZWinFolderRow : public cIGZWinFolderRow, public cGZWin {
public:
    static constexpr uint32_t kFaceVTable = 0xe59be0; // cIGZWinFolderRow face at +0
    static constexpr uint32_t kVTable = 0xe59c18;     // cGZWin face at +4
    static constexpr uint32_t kSize = 0x120;

    static constexpr uint32_t kDefaultFontId = 0x68963c4c;
    static constexpr uint32_t kDefaultTabImageId = 0xe8963edf;
    static constexpr uint32_t kTextColorDefault = 0x8000000u;
    static constexpr uint32_t kAlignCenter = 1u;
    static constexpr uint32_t kTabTextPadding = 10u;

    static constexpr uint32_t TabEdgePad(uint32_t halfWidth)
    {
        return (halfWidth >> 3) > 4u ? (halfWidth >> 3) : 4u;
    }

    struct TabEntry {
        cRZString mText;    // +0x00 (0x20 bytes)
        cGZRect mTabRect{}; // +0x20 (0x10 bytes: left, top, right, bottom)
        int32_t mData = 0;  // +0x30 (4 bytes)
    };

    static const void *OwnFaceVTable();
    static const void *OwnVTable();

    cGZWinFolderRow();                    // 0x96b487
    ~cGZWinFolderRow() noexcept override; // 0x96b5b3 (deleting: face +4 slot 170, 0x96b60b, thunk 0x96b5fb)
    cGZWinFolderRow(const cGZWinFolderRow &) = delete;
    cGZWinFolderRow &operator=(const cGZWinFolderRow &) = delete;

    // cIGZUnknown, shared by both faces (the compiler emits the +4 adjustor thunks).
    bool QueryInterface(uint32_t riid, void **ppv) override; // 0, 0x96c003 (thunk 0x96c025)
    uint32_t AddRef() override { return cGZWin::AddRef(); }  // 1 (folded 0x15e520; thunks 0x5cbe80/0x5cbe88)
    uint32_t Release() override { return cGZWin::Release(); } // 2 (0x932619; thunks 0x5cce00/0x5cce08)

    // cIGZWinFolderRow (face at +0).
    bool CanFitElement(const cIGZString *text) override;            // 3, 0x96b82b
    bool AddElement(const cIGZString *text, int32_t data) override; // 4, 0x96b732
    bool ExpandTabsToWidth() override;                              // 5, 0x96c6eb
    void SetFont(cIGZFont *font) override;                          // 6, 0x96c448
    void ClearSelection() override;                                 // 7, 0x96b8a5
    int32_t GetSelectedIndex() override { return mSelectedIndex; }  // 8 (folded 0x2309ea)
    bool GetSelectedText(cIGZString *text) override;                // 9, 0x96beab
    bool GetSelectedData(int32_t *data) override;                   // 10, 0x96be7e
    bool SelectByData(int32_t data) override;                       // 11, 0x96c417
    bool SelectByText(const cIGZString *text) override;             // 12, 0x96c3d5

    // Non-virtual helpers.
    void SetImage(cIGZLegacyImage *image);                                       // 0x96c4db
    int32_t CalcUsedWidth() const;                                               // 0x96b8ad
    void DrawTab(const TabEntry *tab, bool selected, bool isFirst, bool isLast); // 0x96b945

    // cGZWin overrides (face at +4).
    bool Activate() override;                                       // 4, 0x96bedc
    bool Teardown() override;                                       // 5, 0x96c695
    bool Draw() override;                                           // 101, 0x96bc8c
    bool OnMouseDown(int32_t x, int32_t y, uint32_t keys) override; // 155, 0x96bb5a

    // Fields past cIGZWinFolderRow (+0) and cGZWin (+4..+0xfb).
    cIGZLegacyImage *mImage;        // +0xfc counted tab image
    uint32_t mTabImageHalfWidth;    // +0x100 image->GetWidth() >> 1
    int32_t mTabImageHeight;        // +0x104 image->GetHeight()
    std::list<TabEntry> mTabs;      // +0x108 tabs in left-to-right order
    // Unused: the ctor (0x96b487) sets it to 5, and none of the class's 22 functions reads it.
    uint32_t mUnidentified110;      // +0x110
    cIGZFont *mFont;                // +0x114 uncounted font pointer
    int32_t mSelectedIndex;         // +0x118 selected tab index (-1 = none)
    uint32_t mTabCount;             // +0x11c cached tab count maintained alongside mTabs.size()
};

extern "C" const OwnedVTable ts2_cGZWinFolderRow_face_vftable;
extern "C" const OwnedVTable ts2_cGZWinFolderRow_vftable;
extern "C" const uint8_t ts2_cGZWinFolderRow_Constructor;
inline const void *cGZWinFolderRow::OwnFaceVTable() { return &ts2_cGZWinFolderRow_face_vftable; }
inline const void *cGZWinFolderRow::OwnVTable() { return &ts2_cGZWinFolderRow_vftable; }

static_assert(sizeof(cGZWinFolderRow::TabEntry) == 0x34, "cGZWinFolderRow::TabEntry size");
static_assert(sizeof(cGZWinFolderRow) == 0x120, "cGZWinFolderRow size");
static_assert(offsetof(cGZWinFolderRow, mImage) == 0xfc, "cGZWinFolderRow::mImage");
static_assert(offsetof(cGZWinFolderRow, mTabImageHalfWidth) == 0x100, "cGZWinFolderRow::mTabImageHalfWidth");
static_assert(offsetof(cGZWinFolderRow, mTabImageHeight) == 0x104, "cGZWinFolderRow::mTabImageHeight");
static_assert(offsetof(cGZWinFolderRow, mTabs) == 0x108, "cGZWinFolderRow::mTabs");
static_assert(offsetof(cGZWinFolderRow, mUnidentified110) == 0x110, "cGZWinFolderRow::mUnidentified110");
static_assert(offsetof(cGZWinFolderRow, mFont) == 0x114, "cGZWinFolderRow::mFont");
static_assert(offsetof(cGZWinFolderRow, mSelectedIndex) == 0x118, "cGZWinFolderRow::mSelectedIndex");
static_assert(offsetof(cGZWinFolderRow, mTabCount) == 0x11c, "cGZWinFolderRow::mTabCount");
