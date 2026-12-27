#pragma once
#include "cas/cTSBinCatalog.h" // BinList
#include "cas/cTSBinInfo.h"
#include "game/owned.h"
#include "gz/cIGZMessageTarget2.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/MessageIdSet.h"
#include "ui/cITSWinProcCollectionsCatalog.h"
#include "ui/cTSUICollectionsSupport.h" // CollectionItemId
#include "ui/cTSWinProcGrid2.h"

#include <cstddef>
#include <cstdint>

// cTSWinProcCollectionsCatalog (0x1a4 bytes; RVAs 1.18.0.187): the grid of the player's collections, with the buttons that
// make, change, order and delete them. It lists the collections again when the collections support says that one was made or
// deleted, while it can be seen.
//   +0x000 cTSWinProcGrid2 (the game's vtable 0xdfbe8c, 47 slots; +0x08 0xdfbf4c, +0x0c 0xdfbf60)
//   +0x160 cITSWinProcCollectionsCatalog (0xdfbf74, 19 slots)
//   +0x164 cIGZMessageTarget2 (0xdfbfc4)
//
// A real class. Its constructor is hooked for the build and buy panels, the spell book and the dialog that picks a
// collection, which are still the game's, so nothing reaches the game's own tables.
class cTSWinProcCollectionsCatalog : public cTSWinProcGrid2,
                                     public cITSWinProcCollectionsCatalog,
                                     public cIGZMessageTarget2 {
public:
    static constexpr uint32_t kSize = 0x1a4;
    static constexpr uint32_t kOriginalVTable = 0xdfbe8c;
    static constexpr uint32_t kOriginalGridVTable = 0xdfbf4c;
    static constexpr uint32_t kOriginalMsgTargetVTable = 0xdfbf60;
    static constexpr uint32_t kOriginalCatalogVTable = 0xdfbf74;
    static constexpr uint32_t kOriginalMsgTarget2VTable = 0xdfbfc4;

    // The buttons of the grid's script.
    enum Button : uint32_t {
        kNewButton = 0xf001,
        kDeleteButton = 0xf002,
        kSortButton = 0xf003,
        kEditButton = 0xf004,
    };
    static constexpr uint32_t kThumbnailScript = 0x8cabeaee;
    static constexpr uint32_t kSelectionChanged = 0x2cb0dc32; // a command to the grid's parent
    static constexpr uint32_t kMsgEditCollection = 0x9162ed11;

    static const void *OwnVTable();
    static const void *OwnGridVTable();
    static const void *OwnMsgTargetVTable();
    static const void *OwnCatalogVTable();
    static const void *OwnMsgTarget2VTable();

    cTSWinProcCollectionsCatalog();                    // 0x776d7e
    ~cTSWinProcCollectionsCatalog() noexcept override; // 0x776eb0 (deleting: 0x776f4b)

    // cIGZUnknown (all five faces)
    bool QueryInterface(uint32_t riid, void **ppv) override; // slot 0, 0x77783b
    uint32_t AddRef() override { return cRZWinProc4::AddRef(); }
    uint32_t Release() override { return cRZWinProc4::Release(); }

    // cTSWinProcGrid2
    bool OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message) override;              // slot 6, 0x777ca1: attached
    bool OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message) override;              // slot 7, 0x777db7: detached
    uint32_t GetItemCount() override { return static_cast<uint32_t>(mCollections.size()); }    // slot 25, folded 0x6fea16
    bool PopulateCell(GridCell *cell, uint32_t index) override;                                // slot 27, 0x777b32
    void HideCell(GridCell *cell) override;                                                    // slot 35, 0x777601
    bool OnGridCommand(ifaces::cIGZWin *window, const WindowMessage *message) override;        // slot 39, 0x777d2e
    bool OnItemSelected(ifaces::cIGZWin *window, const WindowMessage *message) override;       // slot 40, 0x777e03
    cTSWinProcGridThumbnail *CreateThumbnail() override;                                       // slot 46, 0x777121

    // cITSWinProcCollectionsCatalog
    ifaces::cIGZWin *GetWindow() override { return mWindow.Get(); }                            // slot 3, folded 0x5da154
    void Refresh() override;                                                                   // slot 4, 0x7776ce
    void SetGridSize(uint32_t rows, uint32_t columns) override;                                // slot 5, 0x777aec
    void SetTypeMask(uint32_t types) override { mTypeMask = types; }                           // slot 6, folded 0x458280
    void SetItem(const CollectionItemId *item) override { mItem = *item; }                     // slot 7, 0x777b20
    void SetShowsHidden(bool shows) override { mShowsHidden = shows; }                         // slot 8, folded 0x2281f0
    void SelectFirstWithoutItem(bool notify) override;                                         // slot 9, 0x777a3e
    void Deselect(bool notify) override { Select(kNone, notify); }                             // slot 10, 0x776f6d
    void SetResizable(bool resizable) override;                                                // slot 11, 0x777ad8
    void SetThumbnailMargins(int32_t x, int32_t y) override;                                   // slot 12, 0x777afd
    void SetThumbnailScript(uint32_t script) override { mThumbnailScriptId = script; }         // slot 13, 0x777c53
    uint32_t GetSelectedTypeMask() override;                                                   // slot 14, 0x777554
    uint32_t GetTypeMask() override { return mTypeMask; }                                      // slot 15, folded 0x15e550
    nTSCASCore::cITSBinInfo *GetSelectedBin() override { return SelectedCollection(); }        // slot 16, 0x777567
    nTSCASCore::cITSBinInfo *GetSelectedCollection() override { return SelectedCollection(); } // slot 17, 0x777567
    uint32_t GetCollectionCount() override { return GetItemCount(); }                          // slot 18, folded 0x153ad0

    // cIGZMessageTarget2
    using cTSWinProcGrid2::DoMessage;
    bool DoMessage(void *message) override; // slot 3, 0x7772c6

    nTSCASCore::BinList mCollections;               // +0x168: those listed
    cRZAutoRefCount<ifaces::cIGZWin> mDeleteButton; // +0x174
    cRZAutoRefCount<ifaces::cIGZWin> mEditButton;   // +0x178
    bool mShowsHidden = false;                      // +0x17c
    uint32_t mTypeMask = nTSCASCore::kBinCollection; // +0x180
    uint32_t mGridRows = 2;                         // +0x184
    uint32_t mGridColumns = 3;                      // +0x188
    CollectionItemId mItem;                         // +0x18c: all 0 for none
    MessageIdSet mMessageIds;                       // +0x19c

private:
    static constexpr uint32_t kNone = UINT32_MAX;

    nTSCASCore::cITSBinInfo *CollectionAt(uint32_t index) const;
    nTSCASCore::cITSBinInfo *SelectedCollection() const;
    uint32_t FindCollection(const cGZPersistResourceKey &key) const; // 0x777501: kNone when it isn't listed
    void Select(uint32_t index, bool notify);                        // 0x7779c6
    void SelectCollection(const cGZPersistResourceKey &key);         // 0x7779a3
    void UpdateButtons();                                            // 0x777c5e
    void NotifyParent();

    void CreateCollection(); // 0x776f81
    void DeleteSelected();   // 0x777153
    void EditSelected();     // 0x777385
    void SortLotCollections(); // 0x7778a1
};
static_assert(sizeof(cTSWinProcCollectionsCatalog) == cTSWinProcCollectionsCatalog::kSize, "size");
static_assert(offsetof(cTSWinProcCollectionsCatalog, mCollections) == 0x168, "layout");
static_assert(offsetof(cTSWinProcCollectionsCatalog, mTypeMask) == 0x180, "layout");
static_assert(offsetof(cTSWinProcCollectionsCatalog, mItem) == 0x18c, "layout");
static_assert(offsetof(cTSWinProcCollectionsCatalog, mMessageIds) == 0x19c, "layout");

extern "C" const uint8_t cTSWinProcCollectionsCatalog_Constructor; // 0x776d7e
extern "C" const uint8_t cTSWinProcCollectionsCatalog_Destructor;  // 0x776eb0

extern "C" const OwnedVTable ts2_cTSWinProcCollectionsCatalog_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcCollectionsCatalog_grid_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcCollectionsCatalog_msgtarget_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcCollectionsCatalog_catalog_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcCollectionsCatalog_msgtarget2_vftable;
inline const void *cTSWinProcCollectionsCatalog::OwnVTable() { return &ts2_cTSWinProcCollectionsCatalog_vftable; }
inline const void *cTSWinProcCollectionsCatalog::OwnGridVTable() { return &ts2_cTSWinProcCollectionsCatalog_grid_vftable; }
inline const void *cTSWinProcCollectionsCatalog::OwnMsgTargetVTable()
{
    return &ts2_cTSWinProcCollectionsCatalog_msgtarget_vftable;
}
inline const void *cTSWinProcCollectionsCatalog::OwnCatalogVTable()
{
    return &ts2_cTSWinProcCollectionsCatalog_catalog_vftable;
}
inline const void *cTSWinProcCollectionsCatalog::OwnMsgTarget2VTable()
{
    return &ts2_cTSWinProcCollectionsCatalog_msgtarget2_vftable;
}
