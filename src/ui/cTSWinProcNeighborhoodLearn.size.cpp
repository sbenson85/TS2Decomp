// cTSWinProcNeighborhoodLearn (src/ui/cTSWinProcNeighborhoodLearn.h). Built /O1 as the game's.
#include "ui/cTSWinProcNeighborhoodLearn.h"

#include "gz/cIGZWinBtn.h"
#include "ifaces/cIGZWin.h"
#include "ifaces/cIGZWinMgr.h"
#include "rz/MiscHelpersA.h"
#include "ui/cIGZLegacyImage.h"
#include "ui/cIGZWinBitmap.h"
#include "ui/cIGZWinTextEdit.h"
#include "ui/cTSUIServiceManager.h"
#include "ui/cTSWinListBox.h"

#pragma comment(linker, "/alternatename:_ts2_cTSWinProcNeighborhoodLearn_vftable=??_7cTSWinProcNeighborhoodLearn@@6BcRZWinProc4@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcNeighborhoodLearn_face_vftable=??_7cTSWinProcNeighborhoodLearn@@6BcITSWinProcNeighborhoodLearn@@@")
#pragma comment(linker, "/alternatename:_cTSWinProcNeighborhoodLearn_Constructor=??0cTSWinProcNeighborhoodLearn@@QAE@XZ")

using namespace nhood_preview;
using Window = ifaces::cIGZWin;

namespace {

constexpr uint32_t kFirstGroup = 1; // of cITSTutorialEpisodeInfo::GetEpisodeGroup
constexpr uint32_t kSecondGroup = 2;
constexpr uint32_t kRowKey = 1; // every row's
constexpr int32_t kNoRow = -1;

} // namespace

cTSWinProcNeighborhoodLearn::cTSWinProcNeighborhoodLearn() {}

cTSWinProcNeighborhoodLearn::~cTSWinProcNeighborhoodLearn() noexcept {}

bool cTSWinProcNeighborhoodLearn::QueryInterface(uint32_t riid, void **ppv)
{
    if (ppv == nullptr) return false;
    if (riid == kIID) {
        *ppv = static_cast<cITSWinProcNeighborhoodLearn *>(this);
        AddRef();
        return true;
    }
    return cRZWinProc4::QueryInterface(riid, ppv);
}

// ---- Messages -------------------------------------------------------------------------------------------------------

bool cTSWinProcNeighborhoodLearn::DoWinProcMessage(Window *window, WindowMessage *message)
{
    if (message->id != WindowMessage::kKeyChar) return cRZWinProc4::DoWinProcMessage(window, message);
    if (message->param1 == kKeyEscape) {
        ServiceCallWithHeld(window, kCancelled);
    } else if (message->param1 == kKeyEnter) {
        if (mFirstList->GetFirstSelectedRow() != kNoRow || mSecondList->GetFirstSelectedRow() != kNoRow) {
            WindowMessage play = ButtonClick(kPlayButton);
            return OnButtonClick(window, &play);
        }
    }
    return true;
}

bool cTSWinProcNeighborhoodLearn::OnGenMessage5(Window *window, WindowMessage *)
{
    mWindow = window;
    if (!mWindow) return false;
    mWindow->GetChildInterfaceRecursive(kPlayButton, cIGZWinBtn::kIID, mPlayButton.AsPPVoid());
    mWindow->GetChildInterfaceRecursive(kDescription, cIGZWinTextEdit::kIID, mDescription.AsPPVoid());
    mWindow->GetChildInterfaceRecursive(kPicture, cIGZWinBitmap::kIID, mPicture.AsPPVoid());
    if (!mProperties.LoadFromChild(As<::cIGZWin>(mWindow.Get()), kPropertiesWindow)) return true;
    LoadListStyle(mProperties, mListParts, mListStyle);
    if (SetUpListBox(kFirstList, cITSWinListBox::kIid, mFirstList.AsPPVoid())) AddListColumns(mFirstList.Get());
    if (SetUpListBox(kSecondList, cITSWinListBox::kIid, mSecondList.AsPPVoid())) AddListColumns(mSecondList.Get());
    const UIServicesRef services;
    if (services) {
        mEpisodes = As<cITSTutorialEpisodes>(services->GetService10());
        mEpisodes->Load();
    }
    return true;
}

bool cTSWinProcNeighborhoodLearn::SetUpListBox(uint32_t id, uint32_t iid, void **out)
{
    return nhood_preview::SetUpListBox(mWindow.Get(), id, mListParts, mListStyle, iid, out);
}

bool cTSWinProcNeighborhoodLearn::OnGenMessage6(Window *window, WindowMessage *message)
{
    mWindow = nullptr;
    mPlayButton = nullptr;
    mFirstList = nullptr;
    mSecondList = nullptr;
    mListParts.Clear();
    mEpisodes = nullptr;
    mDescription = nullptr;
    mPicture = nullptr;
    mSelected = nullptr;
    mFirstEpisodes.clear();
    mSecondEpisodes.clear();
    return cRZWinProc4::OnGenMessage6(window, message);
}

bool cTSWinProcNeighborhoodLearn::OnCommand(Window *window, WindowMessage *message)
{
    if (message->param1 == kCommandButtonClick) return OnButtonClick(window, message);
    if (message->param1 != kCommandRowSelected || !mFirstList || !mSecondList) return false;

    // A row of one list was selected: none of the other is any more.
    const bool first = static_cast<uint32_t>(message->param2) == As<Window>(mFirstList->AsIGZWin())->GetID();
    cITSWinListBox *const list = first ? mFirstList.Get() : mSecondList.Get();
    cITSWinListBox *const other = first ? mSecondList.Get() : mFirstList.Get();
    other->SelectRow(kNoRow, true, false, false);

    const int32_t row = list->GetFirstSelectedRow();
    ClearDetails();
    if (row == kNoRow) {
        if (mPlayButton) As<Window>(mPlayButton->GetWindow())->SetFlag(kFlagEnabled, 0);
        mSelected = nullptr;
        return true;
    }
    As<Window>(mPlayButton->GetWindow())->SetFlag(kFlagEnabled, 1);
    mSelected = (first ? mFirstEpisodes : mSecondEpisodes)[static_cast<size_t>(row)];
    if (mSelected) ShowSelected();
    static_cast<ifaces::cIGZWinMgr *>(GetCachedServiceObjectD())->SetFocus(mWindow.Get());
    return true;
}

void cTSWinProcNeighborhoodLearn::ClearDetails()
{
    if (mDescription) {
        cRZString text;
        mDescription->GetText(text);
        mDescription->DeleteRange(0, text.Strlen(), nullptr);
    }
    if (mPicture) static_cast<Window *>(mPicture->GetWindow())->Hide();
}

void cTSWinProcNeighborhoodLearn::ShowSelected()
{
    if (mDescription) mDescription->SetText(mSelected->GetDescription(), false);
    if (mPicture) {
        mPicture->SetImage(As<cIGZLegacyImage>(mSelected->GetThumbnail()));
        static_cast<Window *>(mPicture->GetWindow())->SetVisible(1);
    }
}

bool cTSWinProcNeighborhoodLearn::OnButtonClick(Window *window, WindowMessage *message)
{
    if (window == nullptr) return false;
    if (message->param2 != kPlayButton && message->param2 != kCancelButton) return false;
    ServiceCallWithHeld(window, message->param2 == kPlayButton ? kPlay : kCancelled);
    return true;
}

// ---- cITSWinProcNeighborhoodLearn -----------------------------------------------------------------------------------

bool cTSWinProcNeighborhoodLearn::Init(cIGZScriptableControlSet **controls)
{
    return controls != nullptr && LoadDialogWindow(kScript, this, controls);
}

uint32_t cTSWinProcNeighborhoodLearn::Run()
{
    uint32_t choice = kCancelled;
    if (mWindow && !mRunning) {
        const WindowManagerRef winMgr;
        if (winMgr) {
            mRunning = true;
            FillLists();
            vacation_ui::CenterInMainWindow(winMgr.Get(), mWindow.Get());
            choice = winMgr->DoModal(mWindow.Get());
        }
    }
    mRunning = false; // even for a second call while the dialog is up
    return choice;
}

void cTSWinProcNeighborhoodLearn::Center()
{
    if (!mRunning) return;
    const WindowManagerRef winMgr;
    if (winMgr) vacation_ui::CenterInMainWindow(winMgr.Get(), mWindow.Get());
}

void cTSWinProcNeighborhoodLearn::FillLists()
{
    mFirstEpisodes.clear();
    mSecondEpisodes.clear();
    if (!mFirstList || !mSecondList) return;
    mFirstList->ClearRows(false);
    mSecondList->ClearRows(false);
    if (!mEpisodes) return;
    const uint32_t count = mEpisodes->GetCount();
    for (uint32_t i = 0; i < count; ++i) {
        cITSTutorialEpisodeInfo *const episode = mEpisodes->GetEpisode(i);
        if (episode == nullptr) continue;
        if (episode->GetEpisodeGroup() == kFirstGroup) {
            AddEpisode(mFirstList.Get(), mFirstEpisodes, episode);
        } else if (episode->GetEpisodeGroup() == kSecondGroup) {
            AddEpisode(mSecondList.Get(), mSecondEpisodes, episode);
        }
    }
    mFirstList->SelectRow(0, true, true, false);
}

void cTSWinProcNeighborhoodLearn::AddEpisode(cITSWinListBox *list, EpisodeList &rows, cITSTutorialEpisodeInfo *episode)
{
    AddTextRow(list, episode->GetTitle(), mListStyle, kRowKey);
    rows.emplace_back(episode);
}
