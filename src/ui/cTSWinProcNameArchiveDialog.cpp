// cTSWinProcNameArchiveDialog (src/ui/cTSWinProcNameArchiveDialog.h).
#include "ui/cTSWinProcNameArchiveDialog.h"

#include "gz/cGZWin.h" // SetChildFlagNotify
#include "gz/cIGZString.h"
#include "ifaces/cIGZWin.h"

#pragma comment(linker, "/alternatename:_ts2_cTSWinProcNameArchiveDialog_vftable=??_7cTSWinProcNameArchiveDialog@@6B@")

extern "C" const OwnedVTable ts2_cTSWinProcNameArchiveDialog_vftable;

const void *cTSWinProcNameArchiveDialog::OwnVTable() { return &ts2_cTSWinProcNameArchiveDialog_vftable; }

namespace {

bool CopyText(cIGZWinTextEdit *edit, cIGZString *out)
{
    if (!edit) return false;
    out->FromChar(edit->GetInitialValue());
    return true;
}

} // namespace

cTSWinProcNameArchiveDialog::cTSWinProcNameArchiveDialog(bool loadWindow)
{
    if (loadWindow) LoadWindow();
}

cTSWinProcNameArchiveDialog::~cTSWinProcNameArchiveDialog() noexcept {}

bool cTSWinProcNameArchiveDialog::OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message)
{
    if (!cTSWinProcBaseUIDialog::OnGenMessage5(window, message)) return false;
    auto *const own = static_cast<ifaces::cIGZWin *>(mWindow.mObject);
    own->GetChildInterfaceRecursive(kFirstNameEdit, cIGZWinTextEdit::kIID, mFirstNameEdit.AsPPVoid());
    own->GetChildInterfaceRecursive(kSecondNameEdit, cIGZWinTextEdit::kIID, mSecondNameEdit.AsPPVoid());
    own->GetChildInterfaceRecursive(kDescriptionEdit, cIGZWinTextEdit::kIID, mDescriptionEdit.AsPPVoid());
    return true;
}

bool cTSWinProcNameArchiveDialog::OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message)
{
    mFirstNameEdit.Assign(nullptr);
    mSecondNameEdit.Assign(nullptr);
    mDescriptionEdit.Assign(nullptr);
    return cTSWinProcBaseUIDialog::OnGenMessage6(window, message);
}

// The game asks a function that always agrees (0x144910) whether what was typed will do first.
bool cTSWinProcNameArchiveDialog::OnCommandA() { return cTSWinProcBaseUIDialog::OnCommandA(); }

void cTSWinProcNameArchiveDialog::FillDialog()
{
    ShowControl(kFirstCaption, mKind == kBreed);
    ShowControl(kFirstNameEdit, mKind == kBreed);
    ShowControl(kSecondCaption, mKind == kUpload);
    ShowControl(kSecondNameEdit, mKind == kUpload);
}

bool cTSWinProcNameArchiveDialog::Run()
{
    constexpr uint32_t kCenter = 0x100;
    return RunModal(kCenter) != 0;
}

void cTSWinProcNameArchiveDialog::SetKind(Kind kind, bool clearTexts)
{
    mKind = kind;
    if (clearTexts) ShowPrompts();
    FillDialog();
}

bool cTSWinProcNameArchiveDialog::GetName(cIGZString *out)
{
    return CopyText(mKind == kBreed ? mFirstNameEdit.Get() : mSecondNameEdit.Get(), out);
}

bool cTSWinProcNameArchiveDialog::GetDescription(cIGZString *out) { return CopyText(mDescriptionEdit.Get(), out); }

void cTSWinProcNameArchiveDialog::ShowPrompts()
{
    if (mDescriptionEdit) mDescriptionEdit->ShowPrompt();
    if (mFirstNameEdit) mFirstNameEdit->ShowPrompt();
    if (mSecondNameEdit) mSecondNameEdit->ShowPrompt();
}

void cTSWinProcNameArchiveDialog::ShowControl(uint32_t id, bool shown)
{
    if (mWindow.mObject) SetChildFlagNotify(static_cast<ifaces::cIGZWin *>(mWindow.mObject), id, shown, 0);
}
