#pragma once
#include "cas/CASFragmentFilters.h" // cITSBinFilter
#include "cas/cTSBinCatalog.h"      // BinList
#include "cas/cTSBinInfo.h"
#include "ui/cITSWinProcSelectCollectionDialog.h"
#include "ui/cTSUICollectionsSupport.h"
#include "ui/cTSWinProcSortDialog.h"

#include <cstddef>
#include <cstdint>

// cTSWinProcCollectionsSortDialog (0x78 bytes; RVAs 1.18.0.187): the dialog in which the player orders the collections
// that a filter accepts.
//   +0x00 cTSWinProcSortDialog (the game's vtable 0xe001f8, 39 slots)
//   +0x50 cITSWinProcCollectionsSortDialog (0xe00298, 8 slots)
//
// A real class. Its constructor is hooked for cTSUIDialogManager (0x6c9b45), still the game's, so nothing reaches the
// game's own tables.
class cTSWinProcCollectionsSortDialog : public cTSWinProcSortDialog, public cITSWinProcCollectionsSortDialog {
public:
    static constexpr uint32_t kSize = 0x78;
    static constexpr uint32_t kOriginalVTable = 0xe001f8;
    static constexpr uint32_t kOriginalFaceVTable = 0xe00298;

    static constexpr uint32_t kScriptInstance = 0xfeed3001;
    static constexpr uint32_t kThumbnailScript = 0x8cabeaee;

    static const void *OwnVTable();
    static const void *OwnFaceVTable();

    cTSWinProcCollectionsSortDialog();                    // 0x7bb274
    ~cTSWinProcCollectionsSortDialog() noexcept override; // 0x7bb2ca (deleting: 0x7bb336)

    bool QueryInterface(uint32_t riid, void **ppv) override; // slot 0, 0x7bb45a
    uint32_t AddRef() override { return cRZWinProc4::AddRef(); }
    uint32_t Release() override { return cRZWinProc4::Release(); }

    // cTSWinProcSortDialog
    bool OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 6, 0x7bb587: attached
    bool OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 7, 0x7bb655: detached
    uint32_t GetScriptInstance() override { return kScriptInstance; }             // slot 25, folded 0x7baf2a
    bool LoadWindows() override;                                                  // slot 29, 0x7bb4d4: fills the grid
    bool GetSelectedName(cIGZString *name) override;                              // slot 31, 0x7bb438
    uint32_t MoveItem(uint32_t index, uint32_t direction) override;               // slot 32, 0x7bb355

    // cITSWinProcCollectionsSortDialog
    void Reset() override { mListed.clear(); }                        // slot 3, 0x7bb49f
    void SetFilter(nTSCASCore::cITSBinFilter *filter) override;       // slot 4, 0x7bb4b9
    void SelectCollection(const cGZPersistResourceKey *key) override; // slot 5, 0x7bb4a7: when it is shown next
    bool Run() override;                                              // slot 6, folded 0x7baf7d
    bool GetSelectedKey(cGZPersistResourceKey *key) override;         // slot 7, 0x7bb404

    cRZAutoRefCount<cITSUICollectionsSupport> mCollections; // +0x54
    cRZAutoRefCount<nTSCASCore::cITSBinFilter> mFilter;     // +0x58
    nTSCASCore::BinList mListed;                            // +0x5c: the collections shown
    cGZPersistResourceKey mFirstSelection{};                // +0x68: all 0 for none

private:
    nTSCASCore::cITSBinInfo *SelectedCollection() const; // 0x7bb370: null with none selected; not counted
};
static_assert(sizeof(cTSWinProcCollectionsSortDialog) == cTSWinProcCollectionsSortDialog::kSize, "size");
static_assert(offsetof(cTSWinProcCollectionsSortDialog, mCollections) == 0x54, "layout");
static_assert(offsetof(cTSWinProcCollectionsSortDialog, mListed) == 0x5c, "layout");
static_assert(offsetof(cTSWinProcCollectionsSortDialog, mFirstSelection) == 0x68, "layout");

extern "C" const uint8_t cTSWinProcCollectionsSortDialog_Constructor; // 0x7bb274
extern "C" const OwnedVTable ts2_cTSWinProcCollectionsSortDialog_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcCollectionsSortDialog_face_vftable;
inline const void *cTSWinProcCollectionsSortDialog::OwnVTable() { return &ts2_cTSWinProcCollectionsSortDialog_vftable; }
inline const void *cTSWinProcCollectionsSortDialog::OwnFaceVTable()
{
    return &ts2_cTSWinProcCollectionsSortDialog_face_vftable;
}
