#pragma once
#include "cas/cTSMeshOverlayEntry.h"
#include "game/owned.h"
#include "rz/ServiceGetters.h" // GZServiceString
#include "ui/ClothingDialogShared.h"
#include "ui/cTSWinProcGrid.h"
#include "ui/cTSWinProcJewelryThumbnail.h"

#include <cstddef>
#include <cstdint>
#include <map>
#include <set>

namespace jewelry {

// cITSWinProcJewelryGrid (iid 0x32f0fea5, 19 slots): the jewelry a grid shows and which of it is selected.
class cITSWinProcJewelryGrid : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0x32f0fea5;
    static constexpr uint32_t kAny = 0xffffffff;

    using Key = clothing::Key;
    using Keys = clothing::KeyVector;

    virtual void GetItems(Keys *out, uint32_t ages, uint32_t genders) = 0; // slot 3: replaces what `out` holds
    virtual void AddItem(const Key *key) = 0;                              // slot 4: once
    virtual void RemoveItem(const Key *key) = 0;                           // slot 5
    virtual void GetSelected(Keys *out) = 0;                               // slot 6: appended to `out`
    virtual void Select(const Keys *keys) = 0;                             // slot 7: as well as those that are
    virtual void SetThumbnailScript(uint32_t script) = 0;                  // slot 8
    virtual void SetPageSize(uint32_t rows, uint32_t columns) = 0;         // slot 9
    virtual void SetAllowDeselect(bool allow) = 0;                         // slot 10
    virtual void SetShowAll(bool showAll) = 0;                             // slot 11
    virtual void SetMultiSelect(bool multiSelect) = 0;                     // slot 12
    virtual void SetSelectWorn(bool selectWorn) = 0;                       // slot 13
    virtual void SetDialog(cITSJewelryBuyer *dialog) = 0;                  // slot 14
    virtual void Refill(bool allBins) = 0;                                 // slot 15: or only the dialog's GetBins
    virtual void LayoutCells() = 0;                                        // slot 16: cTSWinProcGrid::UpdateLayout
    virtual cIGZWinProc *AsWinProc() = 0;                                  // slot 17
    // Slot 18: the family of the piece selected last, as the body part system wants it.
    virtual GZServiceString GetSelectedNames() = 0;
};

} // namespace jewelry

// cTSWinProcJewelryGrid (0x1b0 bytes; RVAs 1.18.0.187): a grid of jewelry in the shop: what is for sale, or the shopping
// cart's. The jewelry twin of cTSWinProcClothingGrid.
//   +0x000 cTSWinProcGrid (game vtables 0xdf1820, 47 slots; +0x08 0xdf18e0; +0x0c 0xdf18f4)
//   +0x160 cITSWinProcJewelryGrid (game vtable 0xdf1908, 19 slots)
//
// A real class. Its own bodies are hooked to ours; OnGenMessage5, SetPageSize, LayoutCells, AsWinProc and the plain
// setters of slots 8, 10, 11, 13 and 14 are folded with other classes' and are ours in our tables only.
class cTSWinProcJewelryGrid : public cTSWinProcGrid, public jewelry::cITSWinProcJewelryGrid {
public:
    static constexpr uint32_t kSize = 0x1b0;
    static constexpr uint32_t kOriginalVTable = 0xdf1820;
    static constexpr uint32_t kOriginalGridVTable = 0xdf18e0;
    static constexpr uint32_t kOriginalMsgTargetVTable = 0xdf18f4;
    static constexpr uint32_t kOriginalFaceVTable = 0xdf1908;

    // The grid's layout flags the jewelry grids go without.
    static constexpr uint32_t kFlagsOff =
        kFlagAllowHorizontalResizing | kFlagAllowVerticalResizing | kFlagResizeThumbArea;
    static constexpr uint32_t kThumbArea = 0x1006;

    static const void *OwnVTable();
    static const void *OwnGridVTable();
    static const void *OwnMsgTargetVTable();
    static const void *OwnFaceVTable();

    cTSWinProcJewelryGrid();                    // 0x700fc1
    ~cTSWinProcJewelryGrid() noexcept override; // 0x70121c (deleting destructor 0x701429)

    cTSWinProcJewelryGrid(const cTSWinProcJewelryGrid &) = delete;
    cTSWinProcJewelryGrid &operator=(const cTSWinProcJewelryGrid &) = delete;

    // cIGZUnknown (all faces)
    bool QueryInterface(uint32_t riid, void **ppv) override; // slot 0, 0x702af4
    uint32_t AddRef() override { return cTSWinProcGrid::AddRef(); }
    uint32_t Release() override { return cTSWinProcGrid::Release(); }

    // cTSWinProcGrid
    bool OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 6 (folded 0x704a40)
    bool OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 7, 0x70559f
    bool OnCommand(ifaces::cIGZWin *window, WindowMessage *message) override;     // slot 13, 0x705350
    uint32_t GetItemCount() override { return static_cast<uint32_t>(mShown.size()); } // slot 25, 0x701f5a
    bool PopulateCell(GridCell *cell, uint32_t index) override;                   // slot 27, 0x703cde
    bool CreateCell(ifaces::cIGZWin *window, GridCell *cell) override;            // slot 28, 0x701be9
    virtual bool IsWorn(const Key *key); // slot 46, 0x70249c: among the accessories of the dialog's outfit

    // jewelry::cITSWinProcJewelryGrid (+0x160)
    void GetItems(Keys *out, uint32_t ages, uint32_t genders) override; // 0x701f6a
    void AddItem(const Key *key) override;                              // 0x7014a3
    void RemoveItem(const Key *key) override;                           // 0x703320
    void GetSelected(Keys *out) override;                               // 0x7020b5
    void Select(const Keys *keys) override;                             // 0x703c49
    void SetThumbnailScript(uint32_t script) override { mThumbnailScript = script; }
    void SetPageSize(uint32_t rows, uint32_t columns) override; // folded 0x6d1d29
    void SetAllowDeselect(bool allow) override { mAllowDeselect = allow; }
    void SetShowAll(bool showAll) override { mShowAll = showAll; }
    void SetMultiSelect(bool multiSelect) override { mMultiSelect = multiSelect; } // 0x4dfa80
    void SetSelectWorn(bool selectWorn) override { mSelectWorn = selectWorn; }
    void SetDialog(jewelry::cITSJewelryBuyer *dialog) override { mDialog = dialog; }
    void Refill(bool allBins) override; // 0x702bf0
    void LayoutCells() override { UpdateLayout(); }
    cIGZWinProc *AsWinProc() override { return static_cast<cRZWinProc4 *>(this); }
    GZServiceString GetSelectedNames() override { return mSelectedNames; } // 0x702040

    uint32_t mThumbnailScript = 0;                // +0x164
    bool mAllowDeselect = false;                  // +0x168: a click on a selected thumbnail lets go of it
    bool mShowAll = false;                        // +0x169: whatever the age, gender and part
    bool mMultiSelect = false;                    // +0x16a
    bool mSelectWorn = false;                     // +0x16b: what the outfit has is selected
    jewelry::cITSJewelryBuyer *mDialog = nullptr; // +0x16c: not counted
    std::map<Key, cITSWinProcJewelryThumbnail *, clothing::KeyLess> mThumbnails; // +0x170: the cells hold them
    std::set<Key, clothing::KeyLess> mSelected;                                  // +0x178
    Keys mKeys;                                                                  // +0x180
    Keys mShown;                                                                 // +0x18c: those the filter left
    GZServiceString mSelectedNames;                                              // +0x198

private:
    void RememberFamily(const Key &key);
    void DeselectOtherAccessories(const Key &selected);
    void SyncThumbnails();
    void ChooseShown(clothing::Outfit *outfit, bool allBins);
    bool IsForOutfit(clothing::Outfit *outfit, nTSCASCore::cITSMeshOverlayEntry *overlay);
    void MeasureCell();
};

static_assert(sizeof(cTSWinProcJewelryGrid) == cTSWinProcJewelryGrid::kSize, "size");
static_assert(offsetof(cTSWinProcJewelryGrid, mThumbnailScript) == 0x164, "layout");
static_assert(offsetof(cTSWinProcJewelryGrid, mAllowDeselect) == 0x168, "layout");
static_assert(offsetof(cTSWinProcJewelryGrid, mShowAll) == 0x169, "layout");
static_assert(offsetof(cTSWinProcJewelryGrid, mMultiSelect) == 0x16a, "layout");
static_assert(offsetof(cTSWinProcJewelryGrid, mSelectWorn) == 0x16b, "layout");
static_assert(offsetof(cTSWinProcJewelryGrid, mDialog) == 0x16c, "layout");
static_assert(offsetof(cTSWinProcJewelryGrid, mThumbnails) == 0x170, "layout");
static_assert(offsetof(cTSWinProcJewelryGrid, mSelected) == 0x178, "layout");
static_assert(offsetof(cTSWinProcJewelryGrid, mKeys) == 0x180, "layout");
static_assert(offsetof(cTSWinProcJewelryGrid, mShown) == 0x18c, "layout");
static_assert(offsetof(cTSWinProcJewelryGrid, mSelectedNames) == 0x198, "layout");

extern "C" const uint8_t cTSWinProcJewelryGrid_Constructor; // 0x700fc1
extern "C" const uint8_t cTSWinProcJewelryGrid_Destructor;  // 0x70121c

extern "C" const OwnedVTable ts2_cTSWinProcJewelryGrid_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcJewelryGrid_grid_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcJewelryGrid_msgtarget_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcJewelryGrid_face_vftable;
inline const void *cTSWinProcJewelryGrid::OwnVTable() { return &ts2_cTSWinProcJewelryGrid_vftable; }
inline const void *cTSWinProcJewelryGrid::OwnGridVTable() { return &ts2_cTSWinProcJewelryGrid_grid_vftable; }
inline const void *cTSWinProcJewelryGrid::OwnMsgTargetVTable() { return &ts2_cTSWinProcJewelryGrid_msgtarget_vftable; }
inline const void *cTSWinProcJewelryGrid::OwnFaceVTable() { return &ts2_cTSWinProcJewelryGrid_face_vftable; }

// The game's RVAs (src/hook/tables/cTSWinProcDeferredWidgets.cpp): each runs the member qualified; the calls inside stay
// virtual, as the original's.
struct cTSWinProcJewelryGridAdapters {
    using Self = cTSWinProcJewelryGrid;
    using Face = jewelry::cITSWinProcJewelryGrid;
    using Key = clothing::Key;
    using Keys = clothing::KeyVector;
    using GridCell = cTSWinProcGrid::GridCell;
    static bool __fastcall QueryInterface(Self *self, void *, uint32_t riid, void **ppv);
    static Self *__fastcall DeletingDestructor(Self *self, void *, uint32_t flags);
    static bool __fastcall OnGenMessage6(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static bool __fastcall OnCommand(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static uint32_t __fastcall GetItemCount(Self *self);
    static bool __fastcall PopulateCell(Self *self, void *, GridCell *cell, uint32_t index);
    static bool __fastcall CreateCell(Self *self, void *, ifaces::cIGZWin *window, GridCell *cell);
    static bool __fastcall IsWorn(Self *self, void *, const Key *key);
    static void __fastcall GetItems(Face *face, void *, Keys *out, uint32_t ages, uint32_t genders);
    static void __fastcall AddItem(Face *face, void *, const Key *key);
    static void __fastcall RemoveItem(Face *face, void *, const Key *key);
    static void __fastcall GetSelected(Face *face, void *, Keys *out);
    static void __fastcall Select(Face *face, void *, const Keys *keys);
    static void __fastcall SetMultiSelect(Face *face, void *, bool multiSelect);
    static void __fastcall Refill(Face *face, void *, bool allBins);
    static GZServiceString *__fastcall GetSelectedNames(Face *face, void *, GZServiceString *out);
};
