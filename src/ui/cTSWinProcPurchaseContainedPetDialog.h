#pragma once
#include "game/owned.h"
#include "gz/cRZAutoRefCount.h"
#include "ui/cIGZWinTextEdit.h"
#include "ui/cTSWinProcBaseObjectDialog.h"
#include "ui/cTSWinProcPurchaseContainedPetGrid.h"

#include <cstddef>
#include <cstdint>

// cITSWinProcPurchaseContainedPetDialog (iid 0x31c88c00): nothing beyond cIGZUnknown.
class cITSWinProcPurchaseContainedPetDialog : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0x31c88c00;
};

// cTSWinProcPurchaseContainedPetDialog (0x2c bytes; RVAs 1.18.0.187): buys a pet that lives in a cage or a tank: its look
// and its name.
//   +0x00 cTSWinProcBaseObjectDialog (vtable 0xdf0e34, 31 slots; +0x0c cITSObjectDialog 0xdf0eb4, 13 slots)
//   +0x20 cITSWinProcPurchaseContainedPetDialog (vtable 0xdf0eec, 3 slots)
class cTSWinProcPurchaseContainedPetDialog : public cTSWinProcBaseObjectDialog,
                                             public cITSWinProcPurchaseContainedPetDialog {
public:
    static constexpr uint32_t kSize = 0x2c;
    static constexpr uint32_t kOriginalVTable = 0xdf0e34;
    static constexpr uint32_t kOriginalObjectDialogVTable = 0xdf0eb4;
    static constexpr uint32_t kOriginalFaceVTable = 0xdf0eec;

    static constexpr uint32_t kScriptInstance = 0xfeedbaaf;

    enum Control : uint32_t { kGridWindow = 0x1001, kNameEdit = 0x2002 };

    static const void *OwnVTable();
    static const void *OwnObjectDialogVTable();
    static const void *OwnFaceVTable();
    // 0x6fd23a: a new dialog's +0x20 face, not counted
    static cITSWinProcPurchaseContainedPetDialog *__cdecl Create();

    cTSWinProcPurchaseContainedPetDialog();                    // 0x6fd122
    ~cTSWinProcPurchaseContainedPetDialog() noexcept override; // 0x6fd16a (deleting: 0x6fd1d5)

    // cIGZUnknown (all three faces)
    bool QueryInterface(uint32_t riid, void **ppv) override; // 0x6fd413
    uint32_t AddRef() override { return cRZWinProc4::AddRef(); }
    uint32_t Release() override { return cRZWinProc4::Release(); }

    // cRZWinProc4
    // slot 3, 0x6fd1f4: accepting needs a name.
    bool DoWinProcMessage(ifaces::cIGZWin *window, WindowMessage *message) override;
    bool OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 6, 0x6fd460: attached

    // cTSWinProcBaseDialog
    uint32_t GetScriptInstance() override { return kScriptInstance; } // slot 25, 0x6fd27d
    // slot 27, 0x6fd283: gives the pet the look and the name; false, and the dialog stays, without one of them.
    bool OnCommandA() override;

    cRZAutoRefCount<cTSWinProcPurchaseContainedPetGrid> mGrid; // +0x24
    cRZAutoRefCount<cIGZWinTextEdit> mNameEdit;                // +0x28

private:
    void SellAs(cITSObject *pet, cITSModelMaterialEntry *look, const cRZString &name);
};
static_assert(sizeof(cTSWinProcPurchaseContainedPetDialog) == cTSWinProcPurchaseContainedPetDialog::kSize, "size");
static_assert(offsetof(cTSWinProcPurchaseContainedPetDialog, mGrid) == 0x24, "layout");
static_assert(offsetof(cTSWinProcPurchaseContainedPetDialog, mNameEdit) == 0x28, "layout");

extern "C" const uint8_t cTSWinProcPurchaseContainedPetDialog_Constructor; // 0x6fd122
extern "C" const uint8_t cTSWinProcPurchaseContainedPetDialog_Destructor;  // 0x6fd16a
extern "C" const OwnedVTable ts2_cTSWinProcPurchaseContainedPetDialog_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcPurchaseContainedPetDialog_objectdialog_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcPurchaseContainedPetDialog_face_vftable;
inline const void *cTSWinProcPurchaseContainedPetDialog::OwnVTable()
{
    return &ts2_cTSWinProcPurchaseContainedPetDialog_vftable;
}
inline const void *cTSWinProcPurchaseContainedPetDialog::OwnObjectDialogVTable()
{
    return &ts2_cTSWinProcPurchaseContainedPetDialog_objectdialog_vftable;
}
inline const void *cTSWinProcPurchaseContainedPetDialog::OwnFaceVTable()
{
    return &ts2_cTSWinProcPurchaseContainedPetDialog_face_vftable;
}

struct cTSWinProcPurchaseContainedPetDialogAdapters {
    using Self = cTSWinProcPurchaseContainedPetDialog;
    static bool __fastcall QueryInterface(Self *self, void *, uint32_t riid, void **ppv);
    static Self *__fastcall DeletingDestructor(Self *self, void *, uint32_t flags);
    static bool __fastcall DoWinProcMessage(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static bool __fastcall OnGenMessage5(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static uint32_t __fastcall GetScriptInstance(Self *self);
    static bool __fastcall OnCommandA(Self *self);
};
