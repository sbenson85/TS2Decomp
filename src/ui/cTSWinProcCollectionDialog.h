#pragma once
#include "game/owned.h"
#include "gz/cGZPersistResourceManager.h" // cGZPersistResourceKey
#include "gz/cIGZWinBtn.h"
#include "gz/cRZAutoRefCount.h"
#include "ui/cITSWinProcRequiredText.h"
#include "ui/cITSWinProcSelectCollectionDialog.h"
#include "ui/cTSWinProcGrid.h"

#include <cstddef>
#include <cstdint>

// cTSWinProcCollectionDialog (0x190 bytes; RVAs 1.18.0.187): the dialog that makes a collection or changes one: a field
// for its name, a grid of the pictures it can have and, in the dialog for lots, a button for each kind of lot.
//   +0x000 cTSWinProcGrid (the game's vtable 0xdffea0, 46 slots; +0x08 0xdfff5c, +0x0c 0xdfff70): the pictures
//   +0x160 cITSWinProcCollectionDialog (0xdfff84, 10 slots)
//
// A real class. Its constructor is hooked for cTSUIDialogManager (0x6c9aad), still the game's, so nothing reaches the
// game's own tables.
class cTSWinProcCollectionDialog : public cTSWinProcGrid, public cITSWinProcCollectionDialog {
public:
    static constexpr uint32_t kSize = 0x190;
    static constexpr uint32_t kOriginalVTable = 0xdffea0;
    static constexpr uint32_t kOriginalGridVTable = 0xdfff5c;
    static constexpr uint32_t kOriginalMsgTargetVTable = 0xdfff70;
    static constexpr uint32_t kOriginalFaceVTable = 0xdfff84;

    static constexpr uint32_t kLotsScript = 0xfeed3000;
    static constexpr uint32_t kObjectsScript = 0x8cabeaef;
    static constexpr uint32_t kThumbnailScript = 0x8cabeaee;
    static constexpr uint32_t kNoIcon = UINT32_MAX;

    enum Control : uint32_t { kNameField = 0xa3, kResidentialButton = 0xb1, kCommunityButton = 0xb2 };

    static const void *OwnVTable();
    static const void *OwnGridVTable();
    static const void *OwnMsgTargetVTable();
    static const void *OwnFaceVTable();

    cTSWinProcCollectionDialog();                    // 0x7b9b20
    ~cTSWinProcCollectionDialog() noexcept override; // 0x7b9bf3 (deleting: 0x7b9d13)

    // cIGZUnknown (all four faces)
    bool QueryInterface(uint32_t riid, void **ppv) override; // slot 0, 0x7ba11e
    uint32_t AddRef() override { return cRZWinProc4::AddRef(); }
    uint32_t Release() override { return cRZWinProc4::Release(); }

    // cTSWinProcGrid
    bool OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message) override;       // slot 6, 0x7ba4d8: attached
    bool OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message) override;       // slot 7, 0x7ba9aa: detached
    bool OnCommand(ifaces::cIGZWin *window, WindowMessage *message) override;           // slot 13, 0x7ba88f
    uint32_t GetItemCount() override { return mIconCount; }                             // slot 25, folded 0x7b9fad
    bool PopulateCell(GridCell *cell, uint32_t index) override;                         // slot 27, 0x7ba34d
    bool CreateCell(ifaces::cIGZWin *parent, GridCell *cell) override;                  // slot 28, 0x7b9d54
    bool OnGridCommand(ifaces::cIGZWin *window, const WindowMessage *message) override; // slot 39, 0x7ba77b

    // cITSWinProcCollectionDialog
    bool LoadWindow(cIGZScriptableControlSet **controls, bool forLots) override; // slot 3, 0x7ba048
    void SetCollection(nTSCASCore::cITSBinInfo *collection) override;            // slot 4, 0x7b9fb4
    void SetTypeMask(uint32_t types) override;                                   // slot 5, 0x7ba301
    bool Run() override;                                                         // slot 6, 0x7ba3e3
    bool GetName(cIGZString *name) override;                                     // slot 7, 0x7b9f5d
    bool GetIconKey(cGZPersistResourceKey *key) override;                        // slot 8, 0x7b9ef7
    uint32_t GetTypeMask() override { return mTypeMask; }                        // slot 9, 0x7b9f86

    bool mIsRunning = false;                 // +0x164
    bool mChangesCollection = false;         // +0x165: one that has a picture already
    cGZPersistResourceKey mCollectionIcon{}; // +0x168: that picture; only written
    // DEVIATION(init): 0x7b9b20 leaves these two unset; Run writes them.
    uint32_t mIconCount = 0;                            // +0x178
    uint32_t mSelectedIcon = kNoIcon;                   // +0x17c
    cRZAutoRefCount<cITSWinProcRequiredText> mNameText; // +0x180
    cRZAutoRefCount<cIGZWinBtn> mResidentialType;       // +0x184: these two only in the dialog for lots
    cRZAutoRefCount<cIGZWinBtn> mCommunityType;         // +0x188
    uint32_t mTypeMask = 0;                             // +0x18c: nTSCASCore's bin types

private:
    bool UpdateAcceptButton(); // 0x7b9e62: whether the dialog can be accepted
    void ListIcons();          // 0x7ba256: none selected, and the keyboard to an empty name
    void SelectIcon(uint32_t index);
    void OnTypeButton(cIGZWinBtn *clicked, cIGZWinBtn *other, uint32_t type);
};
static_assert(sizeof(cTSWinProcCollectionDialog) == cTSWinProcCollectionDialog::kSize, "size");
static_assert(offsetof(cTSWinProcCollectionDialog, mIsRunning) == 0x164, "layout");
static_assert(offsetof(cTSWinProcCollectionDialog, mCollectionIcon) == 0x168, "layout");
static_assert(offsetof(cTSWinProcCollectionDialog, mSelectedIcon) == 0x17c, "layout");
static_assert(offsetof(cTSWinProcCollectionDialog, mNameText) == 0x180, "layout");
static_assert(offsetof(cTSWinProcCollectionDialog, mTypeMask) == 0x18c, "layout");

extern "C" const uint8_t cTSWinProcCollectionDialog_Constructor; // 0x7b9b20
extern "C" const OwnedVTable ts2_cTSWinProcCollectionDialog_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcCollectionDialog_grid_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcCollectionDialog_msgtarget_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcCollectionDialog_face_vftable;
inline const void *cTSWinProcCollectionDialog::OwnVTable() { return &ts2_cTSWinProcCollectionDialog_vftable; }
inline const void *cTSWinProcCollectionDialog::OwnGridVTable() { return &ts2_cTSWinProcCollectionDialog_grid_vftable; }
inline const void *cTSWinProcCollectionDialog::OwnMsgTargetVTable()
{
    return &ts2_cTSWinProcCollectionDialog_msgtarget_vftable;
}
inline const void *cTSWinProcCollectionDialog::OwnFaceVTable() { return &ts2_cTSWinProcCollectionDialog_face_vftable; }
