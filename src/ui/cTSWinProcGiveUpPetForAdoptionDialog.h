#pragma once
#include "ui/cTSWinProcTwoListsBaseDialog.h"

// cITSWinProcGiveUpPetForAdoptionDialog (iid 0xf16ee43f): nothing beyond cIGZUnknown.
class cITSWinProcGiveUpPetForAdoptionDialog : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0xf16ee43f;
};

// cTSWinProcGiveUpPetForAdoptionDialog (0xbc bytes; RVAs 1.18.0.187): which of the family's pets the shelter takes.
//   +0x00 cTSWinProcTwoListsBaseDialog (vtable 0xdf03a0, 31 slots; +0x0c cITSObjectDialog 0xdf0420, 13 slots)
//   +0xb8 cITSWinProcGiveUpPetForAdoptionDialog (vtable 0xdf0458, 3 slots)
class cTSWinProcGiveUpPetForAdoptionDialog : public cTSWinProcTwoListsBaseDialog,
                                             public cITSWinProcGiveUpPetForAdoptionDialog {
public:
    static constexpr uint32_t kSize = 0xbc;
    static constexpr uint32_t kOriginalVTable = 0xdf03a0;
    static constexpr uint32_t kOriginalObjectDialogVTable = 0xdf0420;
    static constexpr uint32_t kOriginalFaceVTable = 0xdf0458;

    static constexpr uint32_t kScriptInstance = 0xfeed8000;

    static const void *OwnVTable();
    static const void *OwnObjectDialogVTable();
    static const void *OwnFaceVTable();
    // 0x6fafc3: a new dialog's +0xb8 face, not counted
    static cITSWinProcGiveUpPetForAdoptionDialog *__cdecl Create();

    cTSWinProcGiveUpPetForAdoptionDialog();                    // 0x6faf47
    ~cTSWinProcGiveUpPetForAdoptionDialog() noexcept override; // 0x6faf7a (deleting: 0x6faf96)

    // cIGZUnknown (all three faces)
    bool QueryInterface(uint32_t riid, void **ppv) override; // 0x6fb012
    uint32_t AddRef() override { return cRZWinProc4::AddRef(); }
    uint32_t Release() override { return cRZWinProc4::Release(); }

    uint32_t GetScriptInstance() override { return kScriptInstance; } // slot 25, 0x6fb00c
};
static_assert(sizeof(cTSWinProcGiveUpPetForAdoptionDialog) == cTSWinProcGiveUpPetForAdoptionDialog::kSize, "size");

extern "C" const uint8_t cTSWinProcGiveUpPetForAdoptionDialog_Constructor; // 0x6faf47
extern "C" const uint8_t cTSWinProcGiveUpPetForAdoptionDialog_Destructor;  // 0x6faf7a
extern "C" const OwnedVTable ts2_cTSWinProcGiveUpPetForAdoptionDialog_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcGiveUpPetForAdoptionDialog_objectdialog_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcGiveUpPetForAdoptionDialog_face_vftable;
inline const void *cTSWinProcGiveUpPetForAdoptionDialog::OwnVTable()
{
    return &ts2_cTSWinProcGiveUpPetForAdoptionDialog_vftable;
}
inline const void *cTSWinProcGiveUpPetForAdoptionDialog::OwnObjectDialogVTable()
{
    return &ts2_cTSWinProcGiveUpPetForAdoptionDialog_objectdialog_vftable;
}
inline const void *cTSWinProcGiveUpPetForAdoptionDialog::OwnFaceVTable()
{
    return &ts2_cTSWinProcGiveUpPetForAdoptionDialog_face_vftable;
}

struct cTSWinProcGiveUpPetForAdoptionDialogAdapters {
    using Self = cTSWinProcGiveUpPetForAdoptionDialog;
    static bool __fastcall QueryInterface(Self *self, void *, uint32_t riid, void **ppv);
    static Self *__fastcall DeletingDestructor(Self *self, void *, uint32_t flags);
    static uint32_t __fastcall GetScriptInstance(Self *self);
};
