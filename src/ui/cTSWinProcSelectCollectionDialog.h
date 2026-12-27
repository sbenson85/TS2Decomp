#pragma once
#include "game/owned.h"
#include "gz/cRZAutoRefCount.h"
#include "ifaces/cIGZWin.h"
#include "rz/cRZWinProc4.h"
#include "ui/cITSWinProcCollectionsCatalog.h"
#include "ui/cITSWinProcSelectCollectionDialog.h"

#include <cstddef>
#include <cstdint>

// cTSWinProcSelectCollectionDialog (0x1c bytes; RVAs 1.18.0.187): the dialog that asks for one of the player's
// collections, in the same grid that the build and buy panels have.
//   +0x00 cRZWinProc4 (the game's vtable 0xe002f0, 26 slots)
//   +0x08 cITSWinProcSelectCollectionDialog (0xe0035c, 8 slots)
//
// A real class. Its constructor is hooked for cTSUIDialogManager, still the game's, so nothing reaches the game's own
// tables.
class cTSWinProcSelectCollectionDialog : public cRZWinProc4, public cITSWinProcSelectCollectionDialog {
public:
    static constexpr uint32_t kSize = 0x1c;
    static constexpr uint32_t kOriginalVTable = 0xe002f0;
    static constexpr uint32_t kOriginalFaceVTable = 0xe0035c;

    static constexpr uint32_t kScript = 0x8cabeaec;
    static constexpr uint32_t kCatalogWindow = 0xa3;

    static const void *OwnVTable();
    static const void *OwnFaceVTable();

    cTSWinProcSelectCollectionDialog();                    // 0x7bb687
    ~cTSWinProcSelectCollectionDialog() noexcept override; // 0x7bb6d3 (deleting: 0x7bb729)
    cTSWinProcSelectCollectionDialog(const cTSWinProcSelectCollectionDialog &) = delete;
    cTSWinProcSelectCollectionDialog &operator=(const cTSWinProcSelectCollectionDialog &) = delete;

    bool QueryInterface(uint32_t riid, void **ppv) override; // slot 0, 0x7bb819
    uint32_t AddRef() override { return cRZWinProc4::AddRef(); }
    uint32_t Release() override { return cRZWinProc4::Release(); }

    // cRZWinProc4
    bool OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 6, 0x7bb9f5: attached
    bool OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 7, folded 0x6eef25: detached
    bool OnCommand(ifaces::cIGZWin *window, WindowMessage *message) override;     // slot 13, 0x7bbac3
    virtual bool OnButton(ifaces::cIGZWin *window, WindowMessage *message);       // slot 25, 0x7bba91

    // cITSWinProcSelectCollectionDialog
    bool LoadWindow(cIGZScriptableControlSet **controls) override; // slot 3, 0x7bb757
    bool Run(CollectionItemId *item) override;                     // slot 4, 0x7bb88c
    void SetTypeMask(uint32_t types) override;                     // slot 5, 0x7bb85e
    void SetShowsHidden(bool shows) override;                      // slot 6, 0x7bb875
    cIGZUnknown *GetSelectedCollection() override;                 // slot 7, 0x7bb748: null with none selected

    cRZAutoRefCount<cITSWinProcCollectionsCatalog> mCatalog; // +0x0c: made with the window, kept when it goes
    cRZAutoRefCount<ifaces::cIGZWin> mWindow;                // +0x10
    bool mIsRunning = false;                                 // +0x14
    bool mShowsHidden = false;                               // +0x15
    uint32_t mTypeMask = kAllTypes;                          // +0x18

private:
    void CenterOn(ifaces::cIGZWin *other);
    void UpdateAcceptButton();
};
static_assert(sizeof(cTSWinProcSelectCollectionDialog) == cTSWinProcSelectCollectionDialog::kSize, "size");
static_assert(offsetof(cTSWinProcSelectCollectionDialog, mCatalog) == 0x0c, "layout");
static_assert(offsetof(cTSWinProcSelectCollectionDialog, mWindow) == 0x10, "layout");
static_assert(offsetof(cTSWinProcSelectCollectionDialog, mShowsHidden) == 0x15, "layout");
static_assert(offsetof(cTSWinProcSelectCollectionDialog, mTypeMask) == 0x18, "layout");

extern "C" const uint8_t cTSWinProcSelectCollectionDialog_Constructor; // 0x7bb687
extern "C" const OwnedVTable ts2_cTSWinProcSelectCollectionDialog_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcSelectCollectionDialog_face_vftable;
inline const void *cTSWinProcSelectCollectionDialog::OwnVTable() { return &ts2_cTSWinProcSelectCollectionDialog_vftable; }
inline const void *cTSWinProcSelectCollectionDialog::OwnFaceVTable()
{
    return &ts2_cTSWinProcSelectCollectionDialog_face_vftable;
}
