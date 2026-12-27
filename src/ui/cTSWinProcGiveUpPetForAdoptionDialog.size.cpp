// The dialog that gives pets up for adoption (src/ui/cTSWinProcGiveUpPetForAdoptionDialog.h). Built /O1 as the game's.
#include "ui/cTSWinProcGiveUpPetForAdoptionDialog.h"

#pragma comment(linker, "/alternatename:_cTSWinProcGiveUpPetForAdoptionDialog_Constructor=??0cTSWinProcGiveUpPetForAdoptionDialog@@QAE@XZ")
#pragma comment(linker, "/alternatename:_cTSWinProcGiveUpPetForAdoptionDialog_Destructor=??1cTSWinProcGiveUpPetForAdoptionDialog@@UAE@XZ")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcGiveUpPetForAdoptionDialog_vftable=??_7cTSWinProcGiveUpPetForAdoptionDialog@@6BcTSWinProcBaseDialog@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcGiveUpPetForAdoptionDialog_objectdialog_vftable=??_7cTSWinProcGiveUpPetForAdoptionDialog@@6BcITSObjectDialog@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcGiveUpPetForAdoptionDialog_face_vftable=??_7cTSWinProcGiveUpPetForAdoptionDialog@@6B@")

cITSWinProcGiveUpPetForAdoptionDialog *__cdecl cTSWinProcGiveUpPetForAdoptionDialog::Create()
{
    return new cTSWinProcGiveUpPetForAdoptionDialog;
}

cTSWinProcGiveUpPetForAdoptionDialog::cTSWinProcGiveUpPetForAdoptionDialog() = default;
cTSWinProcGiveUpPetForAdoptionDialog::~cTSWinProcGiveUpPetForAdoptionDialog() noexcept = default;

bool cTSWinProcGiveUpPetForAdoptionDialog::QueryInterface(uint32_t riid, void **ppv)
{
    if (ppv == nullptr) return false;
    if (riid != cITSWinProcGiveUpPetForAdoptionDialog::kIid)
        return cTSWinProcTwoListsBaseDialog::QueryInterface(riid, ppv);
    *ppv = static_cast<cITSWinProcGiveUpPetForAdoptionDialog *>(this);
    AddRef();
    return true;
}

// ---- the game's addresses (src/hook/tables/cTSWinProcPetDialogs.cpp) -------------------------------------------------

using Adapters = cTSWinProcGiveUpPetForAdoptionDialogAdapters;

bool __fastcall Adapters::QueryInterface(Self *self, void *, uint32_t riid, void **ppv)
{
    return self->Self::QueryInterface(riid, ppv);
}
Adapters::Self *__fastcall Adapters::DeletingDestructor(Self *self, void *, uint32_t flags)
{
    self->Self::~Self();
    if ((flags & 1) != 0) operator delete(self, sizeof(Self));
    return self;
}
uint32_t __fastcall Adapters::GetScriptInstance(Self *self) { return self->Self::GetScriptInstance(); }
