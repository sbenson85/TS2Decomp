#pragma once
#include "cas/cTSBinCatalog.h" // BinList
#include "cas/cTSBinInfo.h"
#include "ui/cITSWinProcSelectCollectionDialog.h"
#include "ui/cTSUICollectionsSupport.h"
#include "ui/cTSWinProcProductGrid.h"
#include "ui/cTSWinProcSortDialog.h"

#include <cstddef>
#include <cstdint>
#include <vector>

// cTSWinProcProductSortDialog (0x78 bytes; RVAs 1.18.0.187): the dialog in which the player orders the products of a
// collection. An item of the collection whose product is not in the catalogue is not shown, so the grid's index of a
// product and the collection's index of its item can differ.
//   +0x00 cTSWinProcSortDialog (the game's vtable 0xe0010c, 39 slots)
//   +0x50 cITSWinProcProductSortDialog (0xe001ac, 5 slots)
//
// A real class. Its constructor is hooked for cTSUIDialogManager (0x6ca20b), still the game's, so nothing reaches the
// game's own tables.
class cTSWinProcProductSortDialog : public cTSWinProcSortDialog, public cITSWinProcProductSortDialog {
public:
    static constexpr uint32_t kSize = 0x78;
    static constexpr uint32_t kOriginalVTable = 0xe0010c;
    static constexpr uint32_t kOriginalFaceVTable = 0xe001ac;

    static constexpr uint32_t kScriptInstance = 0xfeed3001;
    static constexpr uint32_t kThumbnailScript = 0x49063002;

    static const void *OwnVTable();
    static const void *OwnFaceVTable();

    cTSWinProcProductSortDialog();                    // 0x7bac31
    ~cTSWinProcProductSortDialog() noexcept override; // 0x7bac87 (deleting: 0x7bacfb)

    bool QueryInterface(uint32_t riid, void **ppv) override; // slot 0, 0x7baf30
    uint32_t AddRef() override { return cRZWinProc4::AddRef(); }
    uint32_t Release() override { return cRZWinProc4::Release(); }

    // cTSWinProcSortDialog
    bool OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 6, 0x7bb13f: attached
    bool OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 7, 0x7bb1e7: detached
    uint32_t GetScriptInstance() override { return kScriptInstance; }             // slot 25, folded 0x7baf2a
    bool LoadWindows() override;                                                  // slot 29, 0x7baf90: fills the grid
    bool GetSelectedName(cIGZString *name) override;                              // slot 31, 0x7baeca
    uint32_t MoveItem(uint32_t index, uint32_t direction) override;               // slot 32, 0x7bad22
    bool GetTitle(cIGZString *title) override;                                    // slot 33, 0x7baea9

    // cITSWinProcProductSortDialog
    void SetCollection(cIGZUnknown *collection) override; // slot 3, 0x662308
    bool Run() override;                                  // slot 4, folded 0x7baf7d

    cRZAutoRefCount<cITSUICollectionsSupport> mCollections; // +0x54
    cRZAutoRefCount<nTSCASCore::cITSBinInfo> mCollection;   // +0x58: whose products they are
    cTSWinProcProductGrid::Products mProducts;              // +0x5c: those shown
    nTSCASCore::BinList *mItems = nullptr;                  // +0x68: the collection's; mCollections keeps it
    std::vector<uint32_t> mItemIndices;                     // +0x6c: of each shown product's item in mItems

private:
    uint32_t ItemCount() const { return mItems ? static_cast<uint32_t>(mItems->size()) : 0; }
    uint32_t ItemIndexOf(uint32_t productIndex) const; // 0x7bad72: -1 past the end
    uint32_t ProductIndexOf(uint32_t itemIndex) const; // 0x7bad90: -1 past the end
    cITSProduct *ProductOf(cIGZUnknown *item) const;   // null when the catalogue doesn't have it
    cITSProduct *SelectedProduct() const;              // 0x7bae0a: null with none selected; not counted
    void ListProducts();                               // 0x7bb054
};
static_assert(sizeof(cTSWinProcProductSortDialog) == cTSWinProcProductSortDialog::kSize, "size");
static_assert(offsetof(cTSWinProcProductSortDialog, mCollections) == 0x54, "layout");
static_assert(offsetof(cTSWinProcProductSortDialog, mProducts) == 0x5c, "layout");
static_assert(offsetof(cTSWinProcProductSortDialog, mItems) == 0x68, "layout");
static_assert(offsetof(cTSWinProcProductSortDialog, mItemIndices) == 0x6c, "layout");

extern "C" const uint8_t cTSWinProcProductSortDialog_Constructor; // 0x7bac31
extern "C" const OwnedVTable ts2_cTSWinProcProductSortDialog_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcProductSortDialog_face_vftable;
inline const void *cTSWinProcProductSortDialog::OwnVTable() { return &ts2_cTSWinProcProductSortDialog_vftable; }
inline const void *cTSWinProcProductSortDialog::OwnFaceVTable() { return &ts2_cTSWinProcProductSortDialog_face_vftable; }
