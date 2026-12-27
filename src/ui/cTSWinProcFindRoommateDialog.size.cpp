// cTSWinProcFindRoommateDialog (src/ui/cTSWinProcFindRoommateDialog.h). Built /O1 as the game's.
#include "ui/cTSWinProcFindRoommateDialog.h"

#include "gz/GZCOM.h"
#include "gz/cIGZWin.h"
#include "ifaces/GscObjectTable.h"
#include "ifaces/cIGZWin.h"
#include "ifaces/cIGZWinMgr.h"
#include "rz/MiscHelpersA.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters.h"
#include "rz/TopCallersA.h"
#include "ts/cITSGlobals.h"
#include "ts/cTSNeighbor.h"
#include "ts/cTSObject.h"
#include "ui/BusinessUIHelpers.h"
#include "ui/NeighborLookup.h"
#include "ui/NeighborhoodPreviewParts.h"
#include "ui/ScriptDialogParts.h"
#include "ui/VacationDialogParts.h"
#include "ui/cIGZLegacyImage.h"
#include "ui/cIGZWinGen.h"
#include "ui/cTSUIPropertyTable.h"
#include "ui/cTSUIWinListBox.h"
#include "ui/cTSWinProcTutorialProgressDialog.h" // SetChildCaption
#include "ui/cTSWinSceneGraph.h"

#pragma comment(linker, "/alternatename:_ts2_cTSWinProcFindRoommateDialog_vftable=??_7cTSWinProcFindRoommateDialog@@6BcRZWinProc4@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcFindRoommateDialog_object_vftable=??_7cTSWinProcFindRoommateDialog@@6BcITSObjectDialog@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcFindRoommateDialog_face_vftable=??_7cTSWinProcFindRoommateDialog@@6BcITSWinProcFindRoommateDialog@@@")
#pragma comment(linker, "/alternatename:_cTSWinProcFindRoommateDialog_Constructor=??0cTSWinProcFindRoommateDialog@@QAE@XZ")
#pragma comment(linker, "/alternatename:_cTSWinProcFindRoommateDialog_Destructor=??1cTSWinProcFindRoommateDialog@@UAE@XZ")

namespace {

using cTSUIWinListBoxAdapters::ParseColorProperty;

constexpr int32_t kNoRow = -1;

constexpr uint32_t kDefaultBackground = 0xff6da5b6;
constexpr uint32_t kDefaultRowHeight = 20;
constexpr uint32_t kScrollbarWhenNeeded = 3;
constexpr uint32_t kNameColumn = 1;

constexpr uint32_t kTextGroup = 0x7f96c284;
constexpr uint16_t kJobTextTable = 0x88;
constexpr uint16_t kNoJob = 8;

constexpr uint32_t kAnswerArgument = 0; // of the target: the chosen Sim's id

constexpr int32_t kMaxTrait = 1000;
constexpr int32_t kTraitLevels = 10;

// The neighbour's attributes that the meters show.
enum Trait : uint32_t { kNiceTrait = 2, kActiveTrait = 3, kPlayfulTrait = 5, kOutgoingTrait = 6, kNeatTrait = 7 };

uint32_t BackgroundColor(cTSUIPropertyTable &properties, const char *key)
{
    uint32_t color = kDefaultBackground;
    ParseColorProperty(&properties, nullptr, key, &color);
    return color;
}

} // namespace

cITSWinProcFindRoommateDialog *__cdecl cTSWinProcFindRoommateDialog::Create() { return new cTSWinProcFindRoommateDialog; }

cTSWinProcFindRoommateDialog::cTSWinProcFindRoommateDialog() {}

cTSWinProcFindRoommateDialog::~cTSWinProcFindRoommateDialog() noexcept {}

bool cTSWinProcFindRoommateDialog::QueryInterface(uint32_t riid, void **ppv)
{
    if (!ppv) return false;
    if (riid == cITSObjectDialog::kIID) {
        *ppv = static_cast<cITSObjectDialog *>(this);
    } else if (riid == cITSWinProcFindRoommateDialog::kIid) {
        *ppv = static_cast<cITSWinProcFindRoommateDialog *>(this);
    } else {
        return cRZWinProc4::QueryInterface(riid, ppv);
    }
    AddRef();
    return true;
}

// ---- the script's side -----------------------------------------------------------------------------------------------

void cTSWinProcFindRoommateDialog::SetTarget(cTSObject *target)
{
    mState = kIdle;
    mTarget = target;
}

void cTSWinProcFindRoommateDialog::Bind(cITSObjectHandle *object, const void *)
{
    if (!mTarget) return;
    mState = kIdle;
    cITSGlobals *const globals = TSGlobals();
    ifaces::GscObjectTable *const objects = globals ? globals->GetObjectTable() : nullptr;
    if (!object || !objects) return;
    mStackObject = As<cTSObject>(objects->FindObject(object->GetObjectId()));
    mUnidentifiedCount = mTarget->GetArgument(0);
}

cRZString &cTSWinProcFindRoommateDialog::GetName()
{
    static cRZString name;
    return name;
}

bool cTSWinProcFindRoommateDialog::Show()
{
    LoadWindow();
    if (mWindow && !mShowing) {
        if (const nhood_preview::WindowManagerRef manager; manager) {
            mShowing = true;
            mState = kOpen;
            script_dialog::RunModally(manager.Get(), mWindow.Get());
            mShowing = false;
            return true;
        }
    }
    mShowing = false;
    return false;
}

void cTSWinProcFindRoommateDialog::Accept()
{
    Cancel();
    mState = kClosed;
}

// ---- the window ------------------------------------------------------------------------------------------------------

bool cTSWinProcFindRoommateDialog::LoadWindow() { return !mWindow && script_dialog::LoadWindow(kScriptId, this); }

bool cTSWinProcFindRoommateDialog::OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message)
{
    mWindow = window;
    if (!mWindow || !cRZWinProc4::OnGenMessage5(window, message)) return false;
    MakeMeter(mWindow.Get(), kPlayfulMeter, kPlayful);
    MakeMeter(mWindow.Get(), kNiceMeter, kNice);
    MakeMeter(mWindow.Get(), kActiveMeter, kActive);
    MakeMeter(mWindow.Get(), kOutgoingMeter, kOutgoing);
    MakeMeter(mWindow.Get(), kNeatMeter, kNeat);
    nhood_preview::GetChildCaption(mWindow.Get(), kJobText, &mJobFormat);
    if (!AttachSkillBars() || !SetUpList()) return false;
    ListCandidates();
    UpdateButtons();
    return true;
}

bool cTSWinProcFindRoommateDialog::OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message)
{
    mWindow = nullptr;
    mStackObject = nullptr;
    mList = nullptr;
    mSkills.Detach();
    mSelected = nullptr;
    mCandidateIds.clear();
    return cRZWinProc4::OnGenMessage6(window, message);
}

bool cTSWinProcFindRoommateDialog::AttachSkillBars()
{
    if (!mWindow) return false;
    mSkills.Attach(mWindow.Get(), kSkillBars, cTSUISkillsCtrl::kHorizontal);
    return true;
}

bool cTSWinProcFindRoommateDialog::MakeMeter(ifaces::cIGZWin *window, uint32_t hostId, uint32_t meter)
{
    if (!window) return false;
    cRZAutoRefCount<cIGZWinGen> host;
    if (!window->GetChildInterfaceRecursive(hostId, cIGZWinGen::kIID, host.AsPPVoid())) return false;
    using Bar = cITSWinProcStepFillBar;
    cRZAutoRefCount<Bar> bar;
    if (!static_cast<uint8_t>(GZCOM()->GetClassObject(Bar::kClassId, Bar::kIid, bar.AsPPVoid()))) return false;
    bar->SetOrientation(Bar::kHorizontal);
    bar->SetMin(0);
    bar->SetMax(kMaxTrait);
    bar->SetStep(kTraitLevels);
    bar->SetStyle(Bar::kFromLeft);
    bar->SetHostWindow(window);
    if (!host->SetWinProc(bar->AsWinProc())) return false;
    bar->SetValue(0, false, false);
    bar->SetChanged(false);
    mMeters[meter] = bar;
    return true;
}

void cTSWinProcFindRoommateDialog::LoadTextColors(cTSUIPropertyTable &properties)
{
    ParseColorProperty(&properties, nullptr, "kListBoxTextColorNormal", &mTextColors[0]);
    ParseColorProperty(&properties, nullptr, "kListBoxTextColorSelected", &mTextColors[1]);
    ParseColorProperty(&properties, nullptr, "kListBoxTextColorHighlited", &mTextColors[2]);
    ParseColorProperty(&properties, nullptr, "kListBoxTextColorDisabled", &mTextColors[3]);
    ParseColorProperty(&properties, nullptr, "kListBoxTextColorMarked", &mMarkedTextColor);
}

bool cTSWinProcFindRoommateDialog::SetUpList()
{
    if (!mWindow) return false;
    if (!mWindow->GetChildInterfaceRecursive(kSimList, cITSWinListBox::kIid, mList.AsPPVoid())) return false;
    cTSUIPropertyTable properties;
    if (!properties.LoadFromChild(As<cIGZWin>(mWindow.Get()), kPropertyHost)) return false;

    vacation_ui::LoadPropertyImage(properties, "kListBoxIconHired", mMarkedIcon);
    cRZAutoRefCount<cIGZUnknown> font;
    vacation_ui::LoadListFont(properties, font);
    mList->SetFont(As<cIGZFont>(font.Get()));
    cIGZWin *const window = mList->AsIGZWin();
    const uint32_t rowHeight = properties.GetNumber("kListBoxRowHeight", false);
    mList->SetRowHeight(rowHeight != 0 ? rowHeight : kDefaultRowHeight);
    mList->SetVisibleRowCount(static_cast<uint32_t>(window->GetHeight()) / mList->GetRowHeight());
    mList->SetTransparentBackground(true);
    cRZAutoRefCount<cIGZLegacyImage> container;
    vacation_ui::LoadPropertyImage(properties, "kListBoxScrollbarContainer", container);
    cRZAutoRefCount<cIGZLegacyImage> thumb;
    vacation_ui::LoadPropertyImage(properties, "kListBoxScrollbarThumb", thumb);
    mList->SetScrollbar(true, false, nullptr, container.Get(), thumb.Get(), kScrollbarWhenNeeded);
    mList->SetSelectedBgColor(BackgroundColor(properties, "kListBoxSelectedRowColor"), true);
    mList->SetNormalBgColor(BackgroundColor(properties, "kListBoxBgColorNormal"), true);
    mList->SetHoverBgColor(BackgroundColor(properties, "kListBoxBgColorHighlited"), true);
    mList->SetDisabledBgColor(BackgroundColor(properties, "kListBoxBgColorDisabled"), true);
    LoadTextColors(properties);

    // The first column, for the icon, stays empty.
    uint32_t iconWidth = 1;
    if (mMarkedIcon) iconWidth = properties.GetNumber("kListBoxIconGutter", false) + mMarkedIcon->GetWidth();
    mList->AddColumn(iconWidth);
    mList->AddColumn(static_cast<uint32_t>(window->GetWidth()) - iconWidth);
    mList->AddSortCriterion(kNameColumn, true, cTSWinSimListBox::CompareNeighborsByName);
    return true;
}

void cTSWinProcFindRoommateDialog::LoadCandidates()
{
    mCandidateIds.clear();
    if (!mStackObject) return;
    if (const TSObjectWordArray *const offered = mStackObject->GetCinematicTarget(0))
        mCandidateIds.assign(offered->begin(), offered->end());
}

void cTSWinProcFindRoommateDialog::ListCandidates()
{
    if (!mList) return;
    LoadCandidates();
    mList->ClearRows(true);
    for (const int32_t id : mCandidateIds) {
        cITSNeighbor *const neighbor = NeighborById(id);
        if (!neighbor) continue;
        mList->AddImageRow(nullptr, 0, static_cast<uint32_t>(id), false);
        cRZString name;
        neighbor->BuildDisplayName(&name);
        mList->AddTextCellWithColors(mList->GetRowCount() - 1, &name, mTextColors, nullptr, 0);
    }
    if (mList->GetRowCount() == 0) return;
    mList->Sort();
    mList->SelectRow(static_cast<int32_t>(mList->GetTopRow()), true, true, false);
}

// ---- the player's side -----------------------------------------------------------------------------------------------

bool cTSWinProcFindRoommateDialog::OnCommand(ifaces::cIGZWin *window, WindowMessage *message)
{
    if (message->param1 == nhood_preview::kCommandRowSelected) {
        uint32_t neighborId = 0;
        if (static_cast<uint32_t>(message->param2) == kSimList) {
            const int32_t row = mList->GetFirstSelectedRow();
            if (row != kNoRow) mList->GetRowKey(static_cast<uint32_t>(row), &neighborId);
        }
        Select(static_cast<int32_t>(neighborId));
        return true;
    }
    if (message->param1 == nhood_preview::kCommandButtonClick) return OnButtonClick(window, message);
    return cRZWinProc4::OnCommand(window, message);
}

bool cTSWinProcFindRoommateDialog::OnButtonClick(ifaces::cIGZWin *window, WindowMessage *message)
{
    if (!window) return false;
    switch (static_cast<uint32_t>(message->param2)) {
    case kRefreshButton: return Refresh();
    case kAcceptButton: return AcceptRoommate();
    case kCancelButton: return Cancel();
    default: return false;
    }
}

bool cTSWinProcFindRoommateDialog::Refresh()
{
    UpdateJob();
    UpdateButtons();
    return true;
}

bool cTSWinProcFindRoommateDialog::AcceptRoommate()
{
    if (mSelected) mTarget->SetArgument(kAnswerArgument, static_cast<uint16_t>(mSelected->GetId2()));
    ServiceCallWithHeld(mWindow.Get(), 1);
    mState = kCommandA;
    return true;
}

bool cTSWinProcFindRoommateDialog::Cancel()
{
    if (!mWindow) return false;
    ServiceCallWithHeld(mWindow.Get(), 0);
    mState = kCommandB;
    return true;
}

// ---- the selected Sim ------------------------------------------------------------------------------------------------

void cTSWinProcFindRoommateDialog::Select(int32_t neighborId)
{
    if (mSelected && static_cast<int16_t>(mSelected->GetId()) == neighborId) return;
    mSelected = NeighborById(neighborId);
    if (!mWindow) return;
    UpdateName();
    UpdateJob();
    UpdatePortrait();
    UpdatePersonality();
    UpdateSkills();
    UpdateButtons();
}

bool cTSWinProcFindRoommateDialog::GetSelectedName(cIGZString *name) const
{
    return mSelected && mSelected->BuildDisplayName(name);
}

void cTSWinProcFindRoommateDialog::UpdateName()
{
    cRZString name;
    GetSelectedName(&name);
    ui_text::SetChildCaption(mWindow.Get(), kNameText, &name);
}

void cTSWinProcFindRoommateDialog::UpdateJob()
{
    cRZString title;
    if (mSelected && !business_ui::GetJobTitle(mSelected.Get(), &title))
        title = *vacation_ui::TableText(kJobTextTable, kNoJob, kTextGroup).AsInterface();
    cRZString text;
    if (!title.IsEmpty()) text.Sprintf(mJobFormat.ToChar(), title.ToChar());
    ui_text::SetChildCaption(mWindow.Get(), kJobText, &text);
}

void cTSWinProcFindRoommateDialog::UpdatePortrait()
{
    if (!mSelected) return;
    cRZAutoRefCount<ifaces::cIGZWin> frame;
    if (mWindow->GetChildInterface(kPortraitFrame, cIGZWin::kIid, frame.AsPPVoid())) frame->Hide();
    vacation_ui::ShowPortrait(mWindow.Get(), mSelected->GetPersonDataId());
}

void cTSWinProcFindRoommateDialog::UpdatePersonality()
{
    if (!mSelected) return;
    const auto show = [this](Meter meter, Trait trait) {
        mMeters[meter]->SetValue(static_cast<int16_t>(mSelected->GetAttribute(trait)), true, false);
    };
    show(kPlayful, kPlayfulTrait);
    show(kActive, kActiveTrait);
    show(kOutgoing, kOutgoingTrait);
    show(kNice, kNiceTrait);
    show(kNeat, kNeatTrait);
}

void cTSWinProcFindRoommateDialog::UpdateSkills()
{
    if (mSelected) {
        mSkills.ShowNeighbor(mSelected.Get());
    } else {
        mSkills.Clear();
    }
}

void cTSWinProcFindRoommateDialog::UpdateButtons()
{
    SetWindowEnabled(mWindow.Get(), kAcceptButton, true);
}
