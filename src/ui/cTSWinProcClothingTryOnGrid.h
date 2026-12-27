#pragma once
#include "game/owned.h"
#include "ui/ClothingDialogShared.h"
#include "ui/cTSWinProcClothingTryOnThumbnail.h"
#include "ui/cTSWinProcGrid.h"

#include <cstddef>
#include <cstdint>
#include <map>
#include <set>

// cITSWinProcClothingTryOnGrid (iid 0x8cec3395, 19 slots): the clothes a grid shows and which of them are selected.
class cITSWinProcClothingTryOnGrid : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0x8cec3395;

    using Key = clothing::Key;
    using KeyVector = clothing::KeyVector;

    // slot 3: the grid's clothes for one of `parts`, `ages` and `genders`, in place of what was in `out`.
    virtual void GetKeys(KeyVector *out, uint32_t parts, uint32_t ages, uint32_t genders) = 0;
    virtual void AddKey(const Key *key) = 0;                          // slot 4: once
    virtual void RemoveKey(const Key *key) = 0;                       // slot 5
    virtual void GetSelected(KeyVector *out) = 0;                     // slot 6: added to `out`
    virtual void SelectKeys(const KeyVector *keys) = 0;               // slot 7: as well as those that are
    virtual void SetPart(uint32_t part) = 0;                          // slot 8
    virtual void SetThumbnailScript(uint32_t script) = 0;             // slot 9
    virtual void SetLayout(uint32_t rows, uint32_t columns) = 0;      // slot 10
    virtual void SetAllowDeselect(bool allow) = 0;                    // slot 11
    virtual void SetShowAll(bool showAll) = 0;                        // slot 12
    virtual void SetMultiSelect(bool multiSelect) = 0;                // slot 13
    virtual void SetSelectWorn(bool selectWorn) = 0;                  // slot 14
    virtual void SetOwner(cITSWinProcClothingTryOnDialog *owner) = 0; // slot 15
    virtual void Refresh() = 0;                                       // slot 16: the clothes to show chosen again
    virtual void LayoutCells() = 0;                                   // slot 17: cTSWinProcGrid::UpdateLayout
    virtual cIGZWinProc *GetWinProc() = 0;                            // slot 18
};

// cTSWinProcClothingTryOnGrid (0x19c bytes; RVAs 1.18.0.187): the clothes that can be tried on, one of which is
// selected. cTSWinProcSewClothingGrid for the try-on dialog.
//   +0x000 cTSWinProcGrid (game vtables 0xdedc04, 47 slots; +0x08 0xdedcc4; +0x0c 0xdedcd8)
//   +0x160 cITSWinProcClothingTryOnGrid (game vtable 0xdedcec, 19 slots)
//
// Standalone shape: every instance comes from cTSWinProcClothingTryOnDialog.
class cTSWinProcClothingTryOnGrid : public cTSWinProcGrid, public cITSWinProcClothingTryOnGrid {
public:
    static constexpr uint32_t kSize = 0x19c;
    static constexpr uint32_t kOriginalVTable = 0xdedc04;
    static constexpr uint32_t kOriginalGridVTable = 0xdedcc4;
    static constexpr uint32_t kOriginalMsgTargetVTable = 0xdedcd8;
    static constexpr uint32_t kOriginalFaceVTable = 0xdedcec;

    // The grid's layout flags the clothing grids go without.
    static constexpr uint32_t kFlagsOff =
        kFlagAllowHorizontalResizing | kFlagAllowVerticalResizing | kFlagResizeThumbArea;
    static constexpr uint32_t kThumbArea = 0x1006;

    static const void *OwnVTable();
    static const void *OwnGridVTable();
    static const void *OwnMsgTargetVTable();
    static const void *OwnFaceVTable();

    cTSWinProcClothingTryOnGrid();                    // 0x6d3b41
    ~cTSWinProcClothingTryOnGrid() noexcept override; // 0x6d3cf9 (deleting destructor 0x6d3de6)

    cTSWinProcClothingTryOnGrid(const cTSWinProcClothingTryOnGrid &) = delete;
    cTSWinProcClothingTryOnGrid &operator=(const cTSWinProcClothingTryOnGrid &) = delete;

    // cIGZUnknown (all faces)
    bool QueryInterface(uint32_t riid, void **ppv) override; // slot 0, 0x6d42cc
    uint32_t AddRef() override { return cTSWinProcGrid::AddRef(); }
    uint32_t Release() override { return cTSWinProcGrid::Release(); }

    // cTSWinProcGrid
    bool OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 6 (folded 0x6d2e7a)
    bool OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 7 (folded 0x6d3913)
    bool OnCommand(ifaces::cIGZWin *window, WindowMessage *message) override;     // slot 13, 0x6d5952
    uint32_t GetItemCount() override { return static_cast<uint32_t>(mShown.size()); } // slot 25 (folded 0x6d0a3e)
    bool PopulateCell(GridCell *cell, uint32_t index) override;                   // slot 27, 0x6d5109
    bool CreateCell(ifaces::cIGZWin *window, GridCell *cell) override;            // slot 28, 0x6d3e3b
    virtual bool IsWorn(const Key *key); // slot 46 (folded 0x6d0a9f): in the try-on outfit, for the grid's part

    // cITSWinProcClothingTryOnGrid (+0x160): folded but for GetKeys and Refresh
    void GetKeys(KeyVector *out, uint32_t parts, uint32_t ages, uint32_t genders) override; // 0x6d3fee
    void AddKey(const Key *key) override;                                                   // 0x6d0020
    void RemoveKey(const Key *key) override;                                                // 0x6d186f
    void GetSelected(KeyVector *out) override;                                              // 0x6d0a59
    void SelectKeys(const KeyVector *keys) override;                                        // 0x6d22b5
    void SetPart(uint32_t part) override { mPart = part; }
    void SetThumbnailScript(uint32_t script) override { mThumbnailScript = script; }
    void SetLayout(uint32_t rows, uint32_t columns) override; // 0x6d1d29
    void SetAllowDeselect(bool allow) override { mAllowDeselect = allow; }
    void SetShowAll(bool showAll) override { mShowAll = showAll; }
    void SetMultiSelect(bool multiSelect) override { mMultiSelect = multiSelect; }
    void SetSelectWorn(bool selectWorn) override { mSelectWorn = selectWorn; }
    void SetOwner(cITSWinProcClothingTryOnDialog *owner) override { mOwner = owner; }
    void Refresh() override; // 0x6d436c
    void LayoutCells() override { UpdateLayout(); }
    cIGZWinProc *GetWinProc() override { return static_cast<cRZWinProc4 *>(this); }

    uint32_t mPart = nTSCASCore::kPartTop;               // +0x164: one of nTSCASCore's kPart*
    uint32_t mThumbnailScript = 0;                       // +0x168
    bool mAllowDeselect = false;                         // +0x16c: a click on a selected thumbnail lets go of it
    bool mShowAll = false;                               // +0x16d: whatever the part, age and gender
    bool mMultiSelect = false;                           // +0x16e
    bool mSelectWorn = false;                            // +0x16f: what the sim tries on is selected
    cITSWinProcClothingTryOnDialog *mOwner = nullptr; // +0x170: not counted
    std::map<Key, cITSWinProcClothingTryOnThumbnail *, clothing::KeyLess> mThumbnails; // +0x174: the cells hold them
    std::set<Key, clothing::KeyLess> mSelected;                                   // +0x17c
    KeyVector mKeys;                                                              // +0x184
    KeyVector mShown;                                                             // +0x190: those the filter left

private:
    void DeselectOthersOfPart(const Key &selected);
    void SyncThumbnails();
    bool IsForOutfit(clothing::Outfit *outfit, const Key &key);
    void MeasureCell();
};

static_assert(sizeof(cTSWinProcClothingTryOnGrid) == cTSWinProcClothingTryOnGrid::kSize, "size");
static_assert(offsetof(cTSWinProcClothingTryOnGrid, mPart) == 0x164, "layout");
static_assert(offsetof(cTSWinProcClothingTryOnGrid, mThumbnailScript) == 0x168, "layout");
static_assert(offsetof(cTSWinProcClothingTryOnGrid, mAllowDeselect) == 0x16c, "layout");
static_assert(offsetof(cTSWinProcClothingTryOnGrid, mShowAll) == 0x16d, "layout");
static_assert(offsetof(cTSWinProcClothingTryOnGrid, mMultiSelect) == 0x16e, "layout");
static_assert(offsetof(cTSWinProcClothingTryOnGrid, mSelectWorn) == 0x16f, "layout");
static_assert(offsetof(cTSWinProcClothingTryOnGrid, mOwner) == 0x170, "layout");
static_assert(offsetof(cTSWinProcClothingTryOnGrid, mThumbnails) == 0x174, "layout");
static_assert(offsetof(cTSWinProcClothingTryOnGrid, mSelected) == 0x17c, "layout");
static_assert(offsetof(cTSWinProcClothingTryOnGrid, mKeys) == 0x184, "layout");
static_assert(offsetof(cTSWinProcClothingTryOnGrid, mShown) == 0x190, "layout");

extern "C" const uint8_t cTSWinProcClothingTryOnGrid_Constructor; // 0x6d3b41
extern "C" const uint8_t cTSWinProcClothingTryOnGrid_Destructor;  // 0x6d3cf9

extern "C" const OwnedVTable ts2_cTSWinProcClothingTryOnGrid_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcClothingTryOnGrid_grid_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcClothingTryOnGrid_msgtarget_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcClothingTryOnGrid_face_vftable;
inline const void *cTSWinProcClothingTryOnGrid::OwnVTable() { return &ts2_cTSWinProcClothingTryOnGrid_vftable; }
inline const void *cTSWinProcClothingTryOnGrid::OwnGridVTable() { return &ts2_cTSWinProcClothingTryOnGrid_grid_vftable; }
inline const void *cTSWinProcClothingTryOnGrid::OwnMsgTargetVTable()
{
    return &ts2_cTSWinProcClothingTryOnGrid_msgtarget_vftable;
}
inline const void *cTSWinProcClothingTryOnGrid::OwnFaceVTable() { return &ts2_cTSWinProcClothingTryOnGrid_face_vftable; }
