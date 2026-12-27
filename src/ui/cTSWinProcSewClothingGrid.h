#pragma once
#include "game/owned.h"
#include "ui/ClothingDialogShared.h"
#include "ui/cTSWinProcSewClothingThumbnail.h"
#include "ui/cTSWinProcGrid.h"

#include <cstddef>
#include <cstdint>
#include <map>
#include <set>

// cITSWinProcSewClothingGrid (iid 0x6ccee4e5, 19 slots): the clothes a grid shows and which of them are selected.
class cITSWinProcSewClothingGrid : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0x6ccee4e5;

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
    virtual void SetOwner(cITSWinProcSewClothingDialog *owner) = 0; // slot 15
    virtual void Refresh() = 0;                                       // slot 16: the clothes to show chosen again
    virtual void LayoutCells() = 0;                                   // slot 17: cTSWinProcGrid::UpdateLayout
    virtual cIGZWinProc *GetWinProc() = 0;                            // slot 18
};

// cTSWinProcSewClothingGrid (0x19c bytes; RVAs 1.18.0.187): the clothes that can be sewn, one of which is selected.
// The shop's cTSWinProcClothingGrid for the sewing dialog.
//   +0x000 cTSWinProcGrid (game vtables 0xdf24e4, 47 slots; +0x08 0xdf25a4; +0x0c 0xdf25b8)
//   +0x160 cITSWinProcSewClothingGrid (game vtable 0xdf25cc, 19 slots)
//
// A real class. The constructor, the destructor, the deleting destructor, QueryInterface, OnGenMessage5, OnCommand,
// PopulateCell and CreateCell are hooked to ours; every other body is folded with other grids' and is ours in our tables
// only.
class cTSWinProcSewClothingGrid : public cTSWinProcGrid, public cITSWinProcSewClothingGrid {
public:
    static constexpr uint32_t kSize = 0x19c;
    static constexpr uint32_t kOriginalVTable = 0xdf24e4;
    static constexpr uint32_t kOriginalGridVTable = 0xdf25a4;
    static constexpr uint32_t kOriginalMsgTargetVTable = 0xdf25b8;
    static constexpr uint32_t kOriginalFaceVTable = 0xdf25cc;

    // The grid's layout flags the clothing grids go without.
    static constexpr uint32_t kFlagsOff =
        kFlagAllowHorizontalResizing | kFlagAllowVerticalResizing | kFlagResizeThumbArea;
    static constexpr uint32_t kThumbArea = 0x1006;

    static const void *OwnVTable();
    static const void *OwnGridVTable();
    static const void *OwnMsgTargetVTable();
    static const void *OwnFaceVTable();

    cTSWinProcSewClothingGrid();                    // 0x70fb5a
    ~cTSWinProcSewClothingGrid() noexcept override; // 0x70fd50 (deleting destructor 0x70fe40)

    cTSWinProcSewClothingGrid(const cTSWinProcSewClothingGrid &) = delete;
    cTSWinProcSewClothingGrid &operator=(const cTSWinProcSewClothingGrid &) = delete;

    // cIGZUnknown (all faces)
    bool QueryInterface(uint32_t riid, void **ppv) override; // slot 0, 0x710b89
    uint32_t AddRef() override { return cTSWinProcGrid::AddRef(); }
    uint32_t Release() override { return cTSWinProcGrid::Release(); }

    // cTSWinProcGrid
    bool OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 6, 0x7122c3
    bool OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 7 (folded 0x6d3913)
    bool OnCommand(ifaces::cIGZWin *window, WindowMessage *message) override;     // slot 13, 0x712451
    uint32_t GetItemCount() override { return static_cast<uint32_t>(mShown.size()); } // slot 25 (folded 0x6d0a3e)
    bool PopulateCell(GridCell *cell, uint32_t index) override;                   // slot 27, 0x711631
    bool CreateCell(ifaces::cIGZWin *window, GridCell *cell) override;            // slot 28, 0x71056e
    virtual bool IsWorn(const Key *key); // slot 46 (folded 0x6d0a9f): in the try-on outfit, for the grid's part

    // cITSWinProcSewClothingGrid (+0x160): all folded
    void GetKeys(KeyVector *out, uint32_t parts, uint32_t ages, uint32_t genders) override; // 0x6d08cc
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
    void SetOwner(cITSWinProcSewClothingDialog *owner) override { mOwner = owner; }
    void Refresh() override; // 0x6d1154
    void LayoutCells() override { UpdateLayout(); }
    cIGZWinProc *GetWinProc() override { return static_cast<cRZWinProc4 *>(this); }

    uint32_t mPart = nTSCASCore::kPartTop;               // +0x164: one of nTSCASCore's kPart*
    uint32_t mThumbnailScript = 0;                       // +0x168
    bool mAllowDeselect = false;                         // +0x16c: a click on a selected thumbnail lets go of it
    bool mShowAll = false;                               // +0x16d: whatever the part, age and gender
    bool mMultiSelect = false;                           // +0x16e
    bool mSelectWorn = false;                            // +0x16f: what the sim tries on is selected
    cITSWinProcSewClothingDialog *mOwner = nullptr; // +0x170: not counted
    std::map<Key, cITSWinProcSewClothingThumbnail *, clothing::KeyLess> mThumbnails; // +0x174: the cells hold them
    std::set<Key, clothing::KeyLess> mSelected;                                   // +0x17c
    KeyVector mKeys;                                                              // +0x184
    KeyVector mShown;                                                             // +0x190: those the filter left

private:
    void DeselectOthersOfPart(const Key &selected);
    void SyncThumbnails();
    bool IsForOutfit(clothing::Outfit *outfit, const Key &key);
    void MeasureCell();
};

static_assert(sizeof(cTSWinProcSewClothingGrid) == cTSWinProcSewClothingGrid::kSize, "size");
static_assert(offsetof(cTSWinProcSewClothingGrid, mPart) == 0x164, "layout");
static_assert(offsetof(cTSWinProcSewClothingGrid, mThumbnailScript) == 0x168, "layout");
static_assert(offsetof(cTSWinProcSewClothingGrid, mAllowDeselect) == 0x16c, "layout");
static_assert(offsetof(cTSWinProcSewClothingGrid, mShowAll) == 0x16d, "layout");
static_assert(offsetof(cTSWinProcSewClothingGrid, mMultiSelect) == 0x16e, "layout");
static_assert(offsetof(cTSWinProcSewClothingGrid, mSelectWorn) == 0x16f, "layout");
static_assert(offsetof(cTSWinProcSewClothingGrid, mOwner) == 0x170, "layout");
static_assert(offsetof(cTSWinProcSewClothingGrid, mThumbnails) == 0x174, "layout");
static_assert(offsetof(cTSWinProcSewClothingGrid, mSelected) == 0x17c, "layout");
static_assert(offsetof(cTSWinProcSewClothingGrid, mKeys) == 0x184, "layout");
static_assert(offsetof(cTSWinProcSewClothingGrid, mShown) == 0x190, "layout");

extern "C" const uint8_t cTSWinProcSewClothingGrid_Constructor; // 0x70fb5a
extern "C" const uint8_t cTSWinProcSewClothingGrid_Destructor;  // 0x70fd50

extern "C" const OwnedVTable ts2_cTSWinProcSewClothingGrid_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcSewClothingGrid_grid_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcSewClothingGrid_msgtarget_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcSewClothingGrid_face_vftable;
inline const void *cTSWinProcSewClothingGrid::OwnVTable() { return &ts2_cTSWinProcSewClothingGrid_vftable; }
inline const void *cTSWinProcSewClothingGrid::OwnGridVTable() { return &ts2_cTSWinProcSewClothingGrid_grid_vftable; }
inline const void *cTSWinProcSewClothingGrid::OwnMsgTargetVTable()
{
    return &ts2_cTSWinProcSewClothingGrid_msgtarget_vftable;
}
inline const void *cTSWinProcSewClothingGrid::OwnFaceVTable() { return &ts2_cTSWinProcSewClothingGrid_face_vftable; }

// The game's RVAs (src/hook/tables/cTSWinProcSewingDialogs.cpp): each runs the member qualified; the calls inside stay
// virtual, as the original's.
struct cTSWinProcSewClothingGridAdapters {
    using Self = cTSWinProcSewClothingGrid;
    using GridCell = cTSWinProcGrid::GridCell;
    static bool __fastcall QueryInterface(Self *self, void *, uint32_t riid, void **ppv);
    static Self *__fastcall DeletingDestructor(Self *self, void *, uint32_t flags);
    static bool __fastcall OnGenMessage5(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static bool __fastcall OnCommand(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static bool __fastcall PopulateCell(Self *self, void *, GridCell *cell, uint32_t index);
    static bool __fastcall CreateCell(Self *self, void *, ifaces::cIGZWin *window, GridCell *cell);
};
