#include "ui/cTSWinObjectDialogWrapper.h"

#include "ui/cTSWinProcBaseObjectDialog.h"

#include <new>

#pragma comment(linker, "/alternatename:_ts2_cTSWinObjectDialogWrapper_vftable=??_7cTSWinObjectDialogWrapper@@6BcGZWin@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinObjectDialogWrapper_dialog_vftable=??_7cTSWinObjectDialogWrapper@@6BcITSWinPictureDialog@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinObjectDialogWrapper_msgbox_vftable=??_7cTSWinObjectDialogWrapper@@6BcIGZWinMsgBox@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinObjectDialogWrapper_wrapper_vftable=??_7cTSWinObjectDialogWrapper@@6B@")

// 0x5c627b
cITSWinObjectDialogWrapper *__cdecl cTSWinObjectDialogWrapper::Create()
{
    return new cTSWinObjectDialogWrapper;
}

// 0x5c453c
// DEVIATION(init): 0x5c453c leaves mObjectDialog as the memory was, though OnCommand calls it when it is not null.
cTSWinObjectDialogWrapper::cTSWinObjectDialogWrapper() : mObjectDialog(nullptr) {}

// 0x5c4a27 (deleting: 0x5c4bd4)
cTSWinObjectDialogWrapper::~cTSWinObjectDialogWrapper() noexcept
{
    cTSWinPictureDialog::Teardown();
    mObjectDialog = nullptr;
}

// 0x5c69c8
bool cTSWinObjectDialogWrapper::QueryInterface(uint32_t riid, void **ppv)
{
    if (riid != cITSWinObjectDialogWrapper::kIID) return cTSWinPictureDialog::QueryInterface(riid, ppv);
    if (!ppv) return false;
    *ppv = static_cast<cITSWinObjectDialogWrapper *>(this);
    AddRef();
    return true;
}

// 0x5c6318
bool cTSWinObjectDialogWrapper::OnCommand(uint32_t commandId, uint32_t buttonId)
{
    // Slot 3 is the button press (cTSObjectDialog, 0x6152f0); the other object dialogs ignore it.
    if (commandId == cGZWinMsgBox::kCommandButtonClick && mObjectDialog)
        mObjectDialog->UnidentifiedObjectDialog3(buttonId);
    return cTSWinPictureDialog::OnCommand(commandId, buttonId);
}

cTSWinObjectDialogWrapper *__fastcall cTSWinObjectDialogWrapperAdapters::Construct(void *memory, void *)
{
    return ::new (memory) cTSWinObjectDialogWrapper;
}
