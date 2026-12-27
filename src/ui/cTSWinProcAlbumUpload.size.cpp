// nTSUI::cTSWinProcAlbumUpload (src/ui/cTSWinProcAlbumUpload.h). Built /O1 as the game's.
#include "ui/cTSWinProcAlbumUpload.h"

#include "gz/LoadUIScript.h"
#include "gz/cGZScriptableControlSet.h"
#include "gz/cGZWin.h"
#include "gz/cIGZWinBtn.h"
#include "gz/cIGZWinText.h"
#include "ifaces/cIGZWin.h"
#include "ifaces/cIGZWinMgr.h"
#include "misc/UtilitiesC.h"
#include "rz/MiscHelpersA.h"
#include "ui/cIGZWinGen.h"
#include "ui/cIGZWinTextEdit.h"

#include <iterator>

#pragma comment(linker, "/alternatename:_ts2_nTSUI_cTSWinProcAlbumUpload_vftable=??_7cTSWinProcAlbumUpload@nTSUI@@6BcRZWinProc4@@@")
#pragma comment(linker, "/alternatename:_ts2_nTSUI_cTSWinProcAlbumUpload_face_vftable=??_7cTSWinProcAlbumUpload@nTSUI@@6BcITSWinProcAlbumUpload@1@@")
#pragma comment(linker, "/alternatename:_nTSUI_cTSWinProcAlbumUpload_Constructor=??0cTSWinProcAlbumUpload@nTSUI@@QAE@XZ")
#pragma comment(linker, "/alternatename:_nTSUI_cTSWinProcAlbumUpload_Destructor=??1cTSWinProcAlbumUpload@nTSUI@@UAE@XZ")

using Window = ifaces::cIGZWin;

namespace nTSUI {

namespace {

constexpr uint32_t kDialogScript = 0x6ca51461;

// Windows of the dialog.
constexpr uint32_t kCancelButton = 0x1001;
constexpr uint32_t kAcceptButton = 0x1002;
constexpr uint32_t kPage3 = 0x2000;
constexpr uint32_t kPage2 = 0x3000;
constexpr uint32_t kTextField = 0x3001;
constexpr uint32_t kPage1 = 0x4000;
constexpr uint32_t kPage4 = 0x5000;

constexpr uint32_t kCommandButtonClick = 0x287259f6;

cRZAutoRefCount<Window> ChildWindow(Window *parent, uint32_t id)
{
    cRZAutoRefCount<Window> child;
    parent->GetChildInterfaceRecursive(id, cIGZWin::kIid, child.AsPPVoid());
    return child;
}

cRZAutoRefCount<cIGZWinTextEdit> TextField(Window *dialog)
{
    cRZAutoRefCount<cIGZWinTextEdit> field;
    dialog->GetChildInterfaceRecursive(kTextField, cIGZWinTextEdit::kIID, field.AsPPVoid());
    return field;
}

void MoveToMiddleOf(Window *outer, Window *window)
{
    window->MoveTo((outer->GetWidth() - window->GetWidth()) / 2, (outer->GetHeight() - window->GetHeight()) / 2);
}

} // namespace

cTSWinProcAlbumUpload::cTSWinProcAlbumUpload() {}

cTSWinProcAlbumUpload::~cTSWinProcAlbumUpload() noexcept {}

cITSWinProcAlbumUpload *__cdecl cTSWinProcAlbumUpload::Create() { return new cTSWinProcAlbumUpload; }

bool cTSWinProcAlbumUpload::QueryInterface(uint32_t riid, void **ppv)
{
    if (!ppv) return false;
    if (riid != cITSWinProcAlbumUpload::kIid) return cRZWinProc4::QueryInterface(riid, ppv);
    *ppv = static_cast<cITSWinProcAlbumUpload *>(this);
    AddRef();
    return true;
}

bool cTSWinProcAlbumUpload::OnGenMessage5(Window *window, WindowMessage *)
{
    mWindow = window;
    return true;
}

bool cTSWinProcAlbumUpload::OnGenMessage6(Window *, WindowMessage *)
{
    mWindow = nullptr;
    mDialog = nullptr;
    mControls = nullptr;
    return true;
}

bool cTSWinProcAlbumUpload::OnCommand(Window *window, WindowMessage *message)
{
    return message->param1 == kCommandButtonClick && OnButtonClick(window, message);
}

bool cTSWinProcAlbumUpload::OnButtonClick(Window *, WindowMessage *message)
{
    switch (message->param2) {
    case kCancelButton: ServiceCallWithHeld(mDialog, 0); break;
    case kAcceptButton: ServiceCallWithHeld(mDialog, 1); break;
    }
    return false;
}

bool cTSWinProcAlbumUpload::LoadDialog(cIGZUnknown *scriptArg)
{
    if (mControls) return true;
    LoadUIScript(kDialogScript, scriptArg, this, mControls.AsOut(), true);
    // DEVIATION(ub-fix): 0x613342 reads the script's windows without looking whether it loaded.
    if (!mControls) return false;
    mDialog = static_cast<Window *>(static_cast<void *>(mControls->GetWindowAt(0)));

    cRZAutoRefCount<cIGZWinGen> host;
    mDialog->QueryInterface(cIGZWinGen::kIID, host.AsPPVoid());
    if (host) host->SetWinProc(this); // OnGenMessage5 sets mWindow

    ServiceQueryHolder holder;
    holder.QueryWithIdsA();
    if (auto *const manager = static_cast<ifaces::cIGZWinMgr *>(holder.mObject)) {
        if (auto *const mainWindow = static_cast<Window *>(manager->GetMainWindow())) MoveToMiddleOf(mainWindow, mWindow);
    }
    holder.ReleaseObject();
    return true;
}

void cTSWinProcAlbumUpload::SetPage(uint32_t page)
{
    if (page == mPage) return;
    mPage = page;
    SetChildFlagNotify(mDialog, kPage1, mPage == 1, 0);
    SetChildFlagNotify(mDialog, kPage2, mPage == 2, 0);
    SetChildFlagNotify(mDialog, kPage3, mPage == 3, 0);
    SetChildFlagNotify(mDialog, kPage4, mPage == 4, 0);
}

void cTSWinProcAlbumUpload::SetChecked(const char *name, bool checked) { mChecks[cRZString(name)] = checked; }

bool cTSWinProcAlbumUpload::IsChecked(const char *name)
{
    const auto found = mChecks.find(cRZString(name));
    return found != mChecks.end() && found->second;
}

void cTSWinProcAlbumUpload::ShowChecks()
{
    for (uint32_t i = 0; i < kRowCount; ++i) {
        // DEVIATION(ub-fix): 0x613660 and 0x6136eb take the row after the last name for a name (`<=`) and read the map's end.
        const uint32_t row = mFirstRow + i;
        const auto check = row < mChecks.size() ? std::next(mChecks.begin(), row) : mChecks.end();
        const bool used = check != mChecks.end();

        if (const auto caption = ChildWindow(mDialog, mCaptionIds[i])) {
            if (used) {
                cRZAutoRefCount<cIGZWinText> text;
                if (caption->QueryInterface(cIGZWinText::kIID, text.AsPPVoid())) text->SetCaption(&check->first);
                caption->SetVisible(1);
            } else {
                caption->Hide();
            }
        }
        if (const auto box = ChildWindow(mDialog, mCheckIds[i])) {
            if (used) {
                cRZAutoRefCount<cIGZWinBtn> button;
                if (box->QueryInterface(cIGZWinBtn::kIID, button.AsPPVoid())) {
                    if (check->second) {
                        button->SetOn();
                    } else {
                        button->SetOff();
                    }
                }
                box->SetVisible(1);
            } else {
                box->Hide();
            }
        }
    }
}

void cTSWinProcAlbumUpload::SetText(const cIGZString *text)
{
    if (const auto field = TextField(mDialog)) field->SetText(text, false);
}

void cTSWinProcAlbumUpload::GetText(cIGZString *text)
{
    if (const auto field = TextField(mDialog)) field->GetText(*text);
}

} // namespace nTSUI
