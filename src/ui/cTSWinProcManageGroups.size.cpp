// cTSWinProcManageGroups (src/ui/cTSWinProcManageGroups.h). Built /O1 as the game's.
#include "ui/cTSWinProcManageGroups.h"

#include "gz/GZCOM.h"
#include "gz/PadSlots.h"
#include "gz/cIGZBuffer.h"
#include "gz/cIGZWin.h"
#include "gz/cIGZWinBtn.h"
#include "gz/cIGZWinText.h"
#include "ifaces/GscObjectDefTable.h"
#include "ifaces/GscObjectTable.h"
#include "ifaces/cIGZWin.h"
#include "ifaces/cIGZWinMgr.h"
#include "ifaces/cITSFamily.h"
#include "ifaces/cITSFamilyManager.h"
#include "ifaces/cITSNeighbor.h"
#include "ifaces/cITSNeighborManager.h"
#include "ifaces/cTSBehavior.h"
#include "ifaces/cTSTreeStackElem.h"
#include "rz/MiscHelpersA.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters.h"
#include "rz/StaticGetters2.h"
#include "rz/cRZUnknownList.h"
#include "ts/DataTableValue.h"
#include "ts/cITSDataTables.h"
#include "ts/cITSGlobals.h"
#include "ts/cTSInventory.h"
#include "ts/cTSLotInfo.h"
#include "ts/cTSNeighbor.h"
#include "ts/cTSNeighborhood.h"
#include "ts/cTSObject.h"
#include "ts/cTSObjectFileRef.h"
#include "ts/cTSObjectSelector.h"
#include "ts/cTSPerson.h"
#include "ui/UINameText.h"
#include "ui/VacationDialogParts.h"
#include "ui/cGZWinMsgBox.h"
#include "ui/cIGZLegacyImage.h"
#include "ui/cTSMainToolbar.h"
#include "ui/cTSUIWinListBox.h"
#include "ui/cTSWinListBox.h"

#include <algorithm>
#include <new>

#pragma comment(linker, "/alternatename:_ts2_cTSWinProcManageGroups_vftable=??_7cTSWinProcManageGroups@@6BcRZWinProc4@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcManageGroups_face_vftable=??_7cTSWinProcManageGroups@@6BcITSWinProcManageGroups@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcManageGroups_object_vftable=??_7cTSWinProcManageGroups@@6BcITSObjectDialog@@@")
#pragma comment(linker, "/alternatename:_cTSWinProcManageGroups_Constructor=??0cTSWinProcManageGroups@@QAE@XZ")
#pragma comment(linker, "/alternatename:_cTSWinProcManageGroups_Destructor=??1cTSWinProcManageGroups@@UAE@XZ")

using Window = ifaces::cIGZWin;
using vacation_ui::TableText;

namespace {

constexpr uint32_t kKeyEnter = 0x0d;
constexpr uint32_t kKeyEscape = 0x1b;
constexpr uint32_t kWinFlagEnabled = 2;
constexpr uint32_t kWinFlagCenter = 0x2000;
constexpr uint32_t kIconColumnWidth = 15;

// The dialog's texts in the game's string tables; most are formats for the names.
constexpr uint32_t kTextGroup = 0x7f96c284;
constexpr uint16_t kTextTable = 0xd5;
enum TextEntry : uint16_t {
    kTextGroupsOf = 1,
    kTextNeighborsOf = 2,
    kTextTitleGroup = 4,
    kTextTitleCaller = 9,
    kTextNewGroup = 12,
    kTextLeaveGroup = 14,
    kTextLeaveLastGroup = 15, // no other playable Sim is in it, so it goes too
    kTextDeleteGroup = 16,
    kTextNameTaken = 17,
};

constexpr uint32_t kMessageYesNo = 3; // cITSMainToolbar::ShowDialog

constexpr uint16_t kDialogTextTable = 0x12d; // the dialog primitive's private strings
constexpr uint32_t kArgumentMaxMembers = 5;  // of the tree that opens the dialog

constexpr uint32_t kDataUnlisted = 0x44; // person data: the Sim cannot be listed while bit 0 is set
constexpr int32_t kDataFamily = 0x3d;
constexpr uint16_t kLastPlayableFamily = 0x7cff; // the families of the game's own characters follow

// The caller's perk that lists every neighbour and not only the Sims they know.
constexpr int32_t kPerkTable = 1;
constexpr char kPerkKnowsAllNumbers[] = "Head For Numbers";

constexpr uint16_t kTokenPurged = 4;       // cITSInventory::PurgeMarkedTokens takes these away
constexpr int32_t kPlayersLanguage = -1;   // cITSStringSet
constexpr int16_t kStringIndexEnd = 10000; // of the neighbourhood's string table

// The parameters of the dialog primitive (SimAntics opcode 0x24), as far as Bind reads them.
struct DialogParameters {
    static constexpr uint8_t kTextFromObjectFile = 0x01;
    static constexpr uint8_t kTextFromGlobals = 0x40;

    uint8_t mNotRead0[7];
    uint8_t mCapacityText; // +0x07
    uint8_t mNotRead8[4];
    uint8_t mFlags;        // +0x0c
};

// One Sim another knows, as the UI bridge lists them; only the slots asked here have names.
class cIKnownSimIdentity : public padslots::PadAfter<cIGZUnknown, 2> {
public:
    virtual uint32_t GetPersonDataId() = 0; // slot 5
};
class cIKnownSim : public padslots::PadAfter<cIKnownSimIdentity, 19> {
public:
    static constexpr uint32_t kIid = 0x37f2931f;
    // cITSUIBridgeRelationshipInfo's IsGhost and IsUnknown: such a Sim is left out by LoadNeighbors (0x6e7414).
    virtual bool IsGhost() = 0;            // slot 25
    virtual bool IsUnknown() = 0;          // slot 26
};

// The UI bridge (cITSGlobals slot 15), for the one slot asked here.
class cIKnownSimSource : public padslots::PadAfter<cIGZUnknown, 9> {
public:
    virtual void ListKnownSims(cITSPerson *person, cIGZUnknownList *out) = 0; // slot 12: a cIKnownSim for each
};

cITSNeighborhood *Neighborhood() { return TSGlobals()->GetNeighborhood(); }

cITSInventory *GroupInventory() { return static_cast<cITSInventory *>(Neighborhood()->GetStateHelperOrDelegated()); }

cITSMainToolbar *MainToolbar() { return static_cast<cITSMainToolbar *>(GetCachedSingletonB()); }

uint32_t ShowMessage(cITSMainToolbar *toolbar, const cRZString &text, uint32_t buttons)
{
    const cRZString noTitle;
    return toolbar->ShowDialog(&text, &noTitle, buttons, 0, nullptr);
}

void SetButtonOff(cIGZWinBtn *button)
{
    if (button != nullptr) button->SetOnState(0);
}

void SetButtonEnabled(cIGZWinBtn *button, bool enabled)
{
    if (button != nullptr) button->GetWindow()->SetFlag(kWinFlagEnabled, enabled);
}

int32_t RowCount(cITSWinListBox *list) { return list != nullptr ? static_cast<int32_t>(list->GetRowCount()) : 0; }

int32_t SelectedRow(cITSWinListBox *list) { return list != nullptr ? list->GetFirstSelectedRow() : -1; }

void SelectRow(cITSWinListBox *list, int32_t row) { list->SelectRow(row, true, true, false); }

// The first row of the first of the two lists that has one.
void SelectFirstRow(cITSWinListBox *list, cITSWinListBox *otherwise)
{
    if (RowCount(list) != 0) {
        SelectRow(list, 0);
    } else if (RowCount(otherwise) != 0) {
        SelectRow(otherwise, 0);
    }
}

// After a row of `list` went to the other list: the row now in its place, the last one, or the other list's first.
void SelectNextRow(cITSWinListBox *list, int32_t row, cITSWinListBox *other)
{
    if (list == nullptr) return;
    const int32_t next = std::min(RowCount(list) - 1, row);
    if (next >= 0) {
        SelectRow(list, next);
    } else if (other != nullptr) {
        SelectRow(other, 0);
    }
}

// The key of a list's selected row; false when none is selected.
bool GetSelectedKey(cITSWinListBox *list, uint32_t *key)
{
    const int32_t row = SelectedRow(list);
    if (row == -1) return false;
    list->GetRowKey(static_cast<uint32_t>(row), key);
    return true;
}

ifaces::cITSFamily *FindFamilyOf(uint32_t personDataId, ifaces::cITSFamilyManager *families,
                                 const cTSWinProcManageGroups::FamilyIds &familyIds)
{
    for (const int16_t id : familyIds) {
        ifaces::cITSFamily *const family = families->GetFamily(static_cast<uint32_t>(id));
        if (family != nullptr && family->HasMemberId(personDataId)) return family;
    }
    return nullptr;
}

} // namespace

// ---- Construction ---------------------------------------------------------------------------------------------------

cTSWinProcManageGroups::cTSWinProcManageGroups() {}

cTSWinProcManageGroups::~cTSWinProcManageGroups() noexcept {}

cITSWinProcManageGroups *__cdecl cTSWinProcManageGroups::Create() { return new (std::nothrow) cTSWinProcManageGroups; }

bool cTSWinProcManageGroups::QueryInterface(uint32_t riid, void **ppv)
{
    if (ppv == nullptr) return false;
    if (riid == cITSObjectDialog::kIID) {
        *ppv = static_cast<cITSObjectDialog *>(this);
    } else if (riid == cITSWinProcManageGroups::kIID) {
        *ppv = static_cast<cITSWinProcManageGroups *>(this);
    } else {
        return cRZWinProc4::QueryInterface(riid, ppv);
    }
    AddRef();
    return true;
}

// ---- The window's messages ------------------------------------------------------------------------------------------

bool cTSWinProcManageGroups::DoWinProcMessage(Window *window, WindowMessage *message)
{
    if (message->id == WindowMessage::kKeyDown) {
        if (message->param1 == kKeyEscape) return CancelGroups();
        // ORIGINAL-BUG: Enter is looked for in the modifiers, not in the key, so it does not accept. (0x6e7976)
        if (message->param2 == kKeyEnter) return AcceptGroups();
    }
    return cRZWinProc4::DoWinProcMessage(window, message);
}

bool cTSWinProcManageGroups::OnGenMessage5(Window *window, WindowMessage *)
{
    mWindow = window;
    mCaller = 0;
    mSelectedIsCandidate = false;
    if (!mWindow) return false;
    mWindow->SetFlag(kWinFlagCenter, 1);

    cRZString callerName;
    ReadCaller(&callerName);
    SetHeading(kNeighborsHeading, kTextNeighborsOf, callerName);
    SetHeading(kGroupsHeading, kTextGroupsOf, callerName);
    mWindow->GetChildInterface(kAddButton, cIGZWinBtn::kIID, mAddButton.AsPPVoid());
    mWindow->GetChildInterface(kRemoveButton, cIGZWinBtn::kIID, mRemoveButton.AsPPVoid());
    mWindow->GetChildInterface(kNewGroupButton, cIGZWinBtn::kIID, mNewGroupButton.AsPPVoid());
    mWindow->GetChildInterface(kDeleteGroupButton, cIGZWinBtn::kIID, mDeleteGroupButton.AsPPVoid());
    mWindow->GetChildInterface(kCapacityText, cIGZWinText::kIID, mCapacityText.AsPPVoid());
    if (mProperties.LoadFromChild(As<::cIGZWin>(mWindow.Get()), kProperties)) {
        LoadStyle();
        SetUpLists();
    }
    mStrings = static_cast<cITSStringSet *>(Neighborhood()->GetStringTable());
    UpdateTitle();
    SelectFirstMember();
    return true;
}

// The name and the person data id of the Sim the dialog is for; false, with both as they were, when it is no Sim.
bool cTSWinProcManageGroups::ReadCaller(cRZString *name)
{
    cRZAutoRefCount<cITSPerson> person;
    if (mTarget == nullptr || !mTarget->QueryInterface(cITSPerson::kIid, person.AsPPVoid())) return false;
    cITSObjectSelector *const sim = person->GetSimObject()->GetObjectInfo();
    if (name != nullptr) sim->CopyCatalogName(name);
    mCaller = static_cast<uint32_t>(sim->GetGUID());
    return true;
}

void cTSWinProcManageGroups::SetHeading(uint32_t id, uint16_t format, const cRZString &name)
{
    cRZAutoRefCount<cIGZWinText> heading;
    if (!mWindow->GetChildInterface(id, cIGZWinText::kIID, heading.AsPPVoid())) return;
    cRZString text;
    text.Sprintf(TableText(kTextTable, format, kTextGroup).ToChar(), name.ToChar());
    heading->SetCaption(&text);
}

void cTSWinProcManageGroups::LoadStyle()
{
    using cTSUIWinListBoxAdapters::ParseColorProperty;
    using vacation_ui::LoadPropertyImage;
    LoadPropertyImage(mProperties, "kListBoxScrollbarThumb", mScrollbarThumb);
    LoadPropertyImage(mProperties, "kListBoxScrollbarArrows", mScrollbarArrows);
    LoadPropertyImage(mProperties, "kListBoxScrollbarContainer", mScrollbarContainer);
    LoadPropertyImage(mProperties, "kListBoxIconPlumbob", mPlayableIcon);
    ParseColorProperty(&mProperties, nullptr, "kListBoxTextColorNormal", &mTextColors[0]);
    ParseColorProperty(&mProperties, nullptr, "kListBoxTextColorSelected", &mTextColors[1]);
    ParseColorProperty(&mProperties, nullptr, "kListBoxTextColorHighlited", &mTextColors[2]);
    ParseColorProperty(&mProperties, nullptr, "kListBoxTextColorDisabled", &mTextColors[3]);
    ParseColorProperty(&mProperties, nullptr, "kListBoxSelectedRowColor", &mSelectedRowColor);
    vacation_ui::LoadListFont(mProperties, mFont);
    mRowHeight = mProperties.GetNumber("kListBoxRowHeight", false);
}

void cTSWinProcManageGroups::SetUpLists()
{
    if (SetUpListBox(kNeighborList, cITSWinListBox::kIid, mNeighborList.AsPPVoid())) {
        mNeighborList->AddColumn(kIconColumnWidth);
        mNeighborList->AddColumn(mNeighborList->AsIGZWin()->GetWidth() - kIconColumnWidth);
        mNeighborList->AddSortCriterion(1, true, CompareNeighbors);
    }
    if (SetUpListBox(kMemberList, cITSWinListBox::kIid, mMemberList.AsPPVoid())) SetUpMemberList();
    if (SetUpListBox(kGroupList, cITSWinListBox::kIid, mGroupList.AsPPVoid())) {
        mGroupList->AddColumn(mGroupList->AsIGZWin()->GetWidth());
        mGroupList->AddSortCriterion(0, true, CompareGroups);
    }
}

void cTSWinProcManageGroups::SetUpMemberList()
{
    if (!mMemberList) return;
    mMemberList->AddColumn(kIconColumnWidth);
    mMemberList->AddColumn(mMemberList->AsIGZWin()->GetWidth() - kIconColumnWidth);
    mMemberList->AddSortCriterion(1, true, CompareNeighbors);
}

bool cTSWinProcManageGroups::SetUpListBox(uint32_t id, uint32_t iid, void **out)
{
    const vacation_ui::ListStyle style{mFont.Get(),
                                       mRowHeight,
                                       mScrollbarArrows.Get(),
                                       mScrollbarContainer.Get(),
                                       mScrollbarThumb.Get(),
                                       mSelectedRowColor};
    return vacation_ui::SetUpListBox(mWindow.Get(), id, style, iid, out);
}

bool cTSWinProcManageGroups::OnGenMessage6(Window *, WindowMessage *)
{
    mWindow = nullptr;
    mNeighborList = nullptr;
    mMemberList = nullptr;
    mGroupList = nullptr;
    mAddButton = nullptr;
    mRemoveButton = nullptr;
    mFont = nullptr;
    mScrollbarContainer = nullptr;
    mScrollbarArrows = nullptr;
    mScrollbarThumb = nullptr;
    mNewGroupButton = nullptr;
    mDeleteGroupButton = nullptr;
    mCapacityText = nullptr;
    mStrings = nullptr;
    if (mNameDialog) mNameDialog->Detach();
    mNameDialog = nullptr;
    mNeighbors.clear();
    mCandidates.clear();
    mGroups.clear();
    return true;
}

bool cTSWinProcManageGroups::OnCommand(Window *window, WindowMessage *message)
{
    if (message->param1 == kCommandButtonClick) return OnButtonClick(window, message);
    if (message->param1 != kCommandRowSelected) return false;

    uint32_t key = 0;
    if (mNeighborList && message->param2 == kNeighborList) {
        if (GetSelectedKey(mNeighborList.Get(), &key)) {
            SelectNeighbor(key, true);
            UpdateButtons();
            if (mMemberList) mMemberList->ClearSelection();
        }
    } else if (mMemberList && message->param2 == kMemberList) {
        if (GetSelectedKey(mMemberList.Get(), &key)) {
            SelectNeighbor(key, false);
            UpdateButtons();
            if (mNeighborList) mNeighborList->ClearSelection();
        }
    } else if (mGroupList && message->param2 == kGroupList) {
        if (GetSelectedKey(mGroupList.Get(), &key)) {
            cTSUIGroupInfo *const group = FindGroupById(static_cast<int32_t>(key));
            if (group != nullptr && group != mGroup.Get()) {
                mGroup = group;
                UpdateTitle();
                UpdateLists(false);
                SelectFirstMember();
            }
        }
    }
    return false;
}

bool cTSWinProcManageGroups::OnButtonClick(Window *window, WindowMessage *message)
{
    if (window == nullptr) return false;
    switch (message->param2) {
    case kRemoveButton: return RemoveMember();
    case kAddButton: return AddMember();
    case kAcceptButton: return AcceptGroups();
    case kCancelButton: return CancelGroups();
    case kNewGroupButton: return AskGroupName();
    case kDeleteGroupButton: return AskDeleteGroup();
    default: return false;
    }
}

bool cTSWinProcManageGroups::OnTick(Window *)
{
    if (mWindow && mAskForName) {
        mAskForName = false;
        AskGroupName();
    }
    return true;
}

// ---- Opening and closing --------------------------------------------------------------------------------------------

bool cTSWinProcManageGroups::Show()
{
    mAskForName = false;
    ServiceQueryHolder winMgrHolder{};
    if (LoadWindow() && !mShowing) winMgrHolder.QueryWithIdsA();
    auto *const winMgr = static_cast<ifaces::cIGZWinMgr *>(winMgrHolder.mObject);
    if (winMgr == nullptr) {
        mShowing = false;
        return false;
    }
    mShowing = true;
    mState = kOpen;
    vacation_ui::CenterInMainWindow(winMgr, mWindow.Get());
    cITSMainToolbar *const toolbar = MainToolbar();
    if (toolbar != nullptr) toolbar->PushPause();
    Refill();
    winMgr->DoModal(mWindow.Get());
    CloseWindow();
    if (toolbar != nullptr) toolbar->PopPause();
    mShowing = false;
    winMgrHolder.ReleaseObject();
    return true;
}

bool cTSWinProcManageGroups::LoadWindow()
{
    if (!mWindow) vacation_ui::LoadScriptWindow(mScriptInstance, this); // the window comes back through OnGenMessage5
    return static_cast<bool>(mWindow);
}

bool cTSWinProcManageGroups::CloseWindow()
{
    if (mWindow) mWindow->Teardown();
    return true;
}

bool cTSWinProcManageGroups::AcceptGroups()
{
    if (!mWindow) return false;
    ServiceCallWithHeld(mWindow.Get(), 1);
    mState = kCommandA;
    SaveGroups();
    ClearGroups();
    return true;
}

bool cTSWinProcManageGroups::CancelGroups()
{
    if (!mWindow) return false;
    ServiceCallWithHeld(mWindow.Get(), 0);
    ClearGroups();
    mState = kCommandB;
    return true;
}

void cTSWinProcManageGroups::Accept()
{
    CancelGroups();
    mState = kClosed;
}

void cTSWinProcManageGroups::SetTarget(cTSObject *target)
{
    mState = kIdle;
    mTarget = target;
    if (!ReadCaller(nullptr)) mCaller = 0;
}

void cTSWinProcManageGroups::Bind(cITSObjectHandle *object, const void *parameters)
{
    mState = kIdle;
    cITSGlobals *const globals = TSGlobals();
    if (mTarget == nullptr || object == nullptr || globals == nullptr) return;
    mCapacityFormat.mString.clear();

    ifaces::GscObjectDefTable *const definitions = globals->GetObjectDefTable();
    if (definitions == nullptr) return;
    auto *const frame = As<ifaces::cTSTreeStackElem>(object);
    const uint32_t ownerId = As<ifaces::cTSBehavior>(frame->GetOwner())->GetOwner();
    auto *const record = As<cITSObjectSelector>(definitions->FindRecord(ownerId));
    if (record == nullptr) return;
    const auto &dialog = *static_cast<const DialogParameters *>(parameters);
    cITSObjectFileRef *source = record->GetSourceFileRef();
    if (dialog.mFlags & DialogParameters::kTextFromObjectFile) {
        source = record->GetFileRef();
    } else if (dialog.mFlags & DialogParameters::kTextFromGlobals) {
        source = As<cITSObjectFileRef>(definitions->GetConstantsSegment());
    }
    if (source == nullptr) return;
    mCapacityFormat.Copy(TableText(kDialogTextTable, dialog.mCapacityText, source->GetGroup()).mString);
    mTarget->ExpandStringTokens(&mCapacityFormat, object->GetObjectId(), frame, nullptr, nullptr);
}

cRZString &cTSWinProcManageGroups::GetName()
{
    static cRZString sName;
    return sName;
}

// ---- What the window shows ------------------------------------------------------------------------------------------

bool cTSWinProcManageGroups::Refill()
{
    if (mTarget != nullptr) mMaxMembers = mTarget->GetArgument(kArgumentMaxMembers);
    ReserveIds();
    LoadGroups();
    LoadNeighbors();
    ShowGroups();
    mAskForName = GetGroupRowCount() == 0;
    return true;
}

void cTSWinProcManageGroups::ShowGroups()
{
    UpdateTitle();
    UpdateLists(true);
    SelectFirstMember();
}

bool cTSWinProcManageGroups::UpdateTitle()
{
    cRZAutoRefCount<cIGZWinText> title;
    if (!mWindow || !mWindow->GetChildInterface(kTitle, cIGZWinText::kIID, title.AsPPVoid())) return true;
    cRZString text;
    if (mGroup) {
        text.Sprintf(TableText(kTextTable, kTextTitleGroup, kTextGroup).ToChar(), mGroup->GetName()->ToChar());
    } else {
        cRZString callerName;
        ReadCaller(&callerName);
        text.Sprintf(TableText(kTextTable, kTextTitleCaller, kTextGroup).ToChar(), callerName.ToChar());
    }
    title->SetCaption(&text);
    return true;
}

void cTSWinProcManageGroups::UpdateCapacityText()
{
    if (!mCapacityText) return;
    if (mCapacityFormat.IsEmpty()) {
        mCapacityText->GetWindow()->Hide();
        return;
    }
    cRZString text;
    text.Sprintf(mCapacityFormat.ToChar(), mMaxMembers);
    mCapacityText->SetCaption(&text);
    mCapacityText->GetWindow()->SetVisible(1);
}

void cTSWinProcManageGroups::UpdateLists(bool groupsToo)
{
    if (groupsToo) FillGroupList();
    FillNeighborList();
    FillMemberList();
    UpdateButtons();
    UpdateCapacityText();
}

void cTSWinProcManageGroups::UpdateButtons()
{
    const bool anySelected = GetGroupRowCount() != 0 && mSelected != 0;
    const bool hasRoom =
        mGroup && mGroup->GetMembers().size() < static_cast<uint32_t>(static_cast<int32_t>(mMaxMembers));
    SetButtonEnabled(mAddButton.Get(), anySelected && mSelectedIsCandidate && hasRoom);
    SetButtonEnabled(mRemoveButton.Get(), anySelected && !mSelectedIsCandidate);
}

void cTSWinProcManageGroups::FillNeighborList()
{
    if (!mNeighborList) return;
    mNeighborList->ClearRows(true);
    for (const uint32_t personDataId : mCandidates) {
        if (!mGroup || !mGroup->HasMember(static_cast<int32_t>(personDataId))) AddNeighborRow(personDataId);
    }
    mNeighborList->Sort();
}

void cTSWinProcManageGroups::FillMemberList()
{
    if (!mMemberList) return;
    mMemberList->ClearRows(true);
    if (mGroup) {
        for (const int32_t personDataId : mGroup->GetMembers()) AddMemberRow(static_cast<uint32_t>(personDataId));
    }
    mMemberList->Sort();
}

void cTSWinProcManageGroups::FillGroupList()
{
    if (!mGroupList) return;
    mGroupList->ClearRows(true);
    for (const GroupRef &group : mGroups) {
        if (!IsCallersGroup(group.Get())) continue;
        mGroupList->AddTextRowWithColors(group->GetName(), mTextColors, nullptr, CellData(),
                                         static_cast<uint32_t>(group->GetId()));
    }
    mGroupList->Sort();
    if (mGroup) {
        uint32_t row = 0;
        mGroupList->FindRowByKey(static_cast<uint32_t>(mGroup->GetId()), &row);
        SelectRow(mGroupList.Get(), static_cast<int32_t>(row));
    }
    SetButtonEnabled(mDeleteGroupButton.Get(), mGroupList->GetRowCount() != 0);
    SetButtonOff(mNewGroupButton.Get());
    SetButtonOff(mDeleteGroupButton.Get());
    UpdateButtons();
}

bool cTSWinProcManageGroups::AddNeighborRow(uint32_t personDataId) { return AddRow(mNeighborList.Get(), personDataId); }

bool cTSWinProcManageGroups::AddMemberRow(uint32_t personDataId) { return AddRow(mMemberList.Get(), personDataId); }

// The full name, after the plumb bob of a Sim the player can play.
bool cTSWinProcManageGroups::AddRow(cITSWinListBox *list, uint32_t personDataId)
{
    if (list == nullptr) return false;
    cTSUIGroupNeighborInfo *const neighbor = FindNeighbor(personDataId);
    if (neighbor == nullptr) return false;
    if (mPlayableIcon && !neighbor->IsUnplayable()) {
        list->AddImageRow(mPlayableIcon.Get(), CellData(), neighbor->GetPersonDataId(), true);
    } else {
        const cRZString empty;
        list->AddTextRow(&empty, nullptr, CellData(), neighbor->GetPersonDataId());
    }
    list->AddTextCellWithColors(list->GetRowCount() - 1, neighbor->GetFullName(), mTextColors, nullptr, CellData());
    return true;
}

void cTSWinProcManageGroups::SelectNeighbor(uint32_t personDataId, bool candidate)
{
    if (mCanSelect) {
        mSelectedIsCandidate = candidate;
        mSelected = personDataId;
    } else {
        mSelected = 0;
    }
    cRZAutoRefCount<Window> frame;
    if (!mWindow->GetChildInterface(kPortraitFrame, ::cIGZWin::kIid, frame.AsPPVoid())) return;
    frame->Hide();
    if (mSelected != 0) vacation_ui::ShowPortrait(mWindow.Get(), mSelected);
}

void cTSWinProcManageGroups::SelectFirstMember()
{
    if (mCanSelect) SelectFirstRow(mGroup ? mMemberList.Get() : nullptr, mNeighborList.Get());
}

void cTSWinProcManageGroups::SelectFirstNeighbor()
{
    if (mCanSelect) SelectFirstRow(mNeighborList.Get(), mMemberList.Get());
}

int32_t cTSWinProcManageGroups::GetGroupRowCount() { return RowCount(mGroupList.Get()); }

int8_t __cdecl cTSWinProcManageGroups::CompareGroups(uint32_t cellDataA, uint32_t cellDataB, uint32_t idA, uint32_t idB,
                                                     bool)
{
    auto *const self = reinterpret_cast<cTSWinProcManageGroups *>(cellDataA);
    if (self == nullptr || cellDataB == 0) return 0;
    cTSUIGroupInfo *const a = self->FindGroupById(static_cast<int32_t>(idA));
    cTSUIGroupInfo *const b = self->FindGroupById(static_cast<int32_t>(idB));
    return a != nullptr && b != nullptr ? a->Compare(b) : 0;
}

int8_t __cdecl cTSWinProcManageGroups::CompareNeighbors(uint32_t cellDataA, uint32_t cellDataB, uint32_t idA,
                                                        uint32_t idB, bool)
{
    auto *const self = reinterpret_cast<cTSWinProcManageGroups *>(cellDataA);
    if (self == nullptr || cellDataB == 0) return 0;
    cTSUIGroupNeighborInfo *const a = self->FindNeighbor(idA);
    cTSUIGroupNeighborInfo *const b = self->FindNeighbor(idB);
    if (a == nullptr || b == nullptr) return 0;
    const uint32_t caller = self->GetCaller();
    if (a->GetPersonDataId() == caller) return -1;
    if (b->GetPersonDataId() == caller) return 1;
    return a->Compare(b);
}

// ---- The groups -----------------------------------------------------------------------------------------------------

bool cTSWinProcManageGroups::AddMember()
{
    if (!mGroup || mSelected == 0 || mGroup->HasMember(static_cast<int32_t>(mSelected))) return false;
    mSelectedIsCandidate = false;
    const int32_t row = SelectedRow(mNeighborList.Get());
    mGroup->AddMember(static_cast<int32_t>(mSelected));
    MarkChanged(*mGroup->GetName());
    UpdateLists(false);
    SelectNextRow(mNeighborList.Get(), row, mMemberList.Get());
    return true;
}

bool cTSWinProcManageGroups::RemoveMember()
{
    if (!mGroup || !mGroup->HasMember(static_cast<int32_t>(mSelected))) return false;
    mSelectedIsCandidate = true;
    const int32_t row = SelectedRow(mMemberList.Get());
    if (mCaller == 0 || mSelected != mCaller) {
        RemoveFromGroup(mSelected);
        UpdateLists(false);
    } else {
        // The caller leaves, so the dialog no longer shows the group. One that only they could call is deleted.
        const bool othersStay = CountPlayable(mGroup.Get()) > 1;
        if (ConfirmLeaving(othersStay)) {
            if (othersStay) {
                RemoveFromGroup(mSelected);
                PickCallersGroup();
                ShowGroups();
            } else if (DeleteGroup()) {
                ShowGroups();
            }
        }
    }
    SelectNextRow(mMemberList.Get(), row, mNeighborList.Get());
    return true;
}

void cTSWinProcManageGroups::RemoveFromGroup(uint32_t personDataId)
{
    mGroup->RemoveMember(static_cast<int32_t>(personDataId));
    MarkChanged(*mGroup->GetName());
}

bool cTSWinProcManageGroups::ConfirmLeaving(bool othersStay)
{
    cITSMainToolbar *const toolbar = MainToolbar();
    if (toolbar == nullptr) return true;
    const cRZString group(*mGroup->GetName());
    cRZString caller;
    if (cTSUIGroupNeighborInfo *const neighbor = FindNeighbor(mCaller)) caller.Copy(*neighbor->GetFirstName());
    cRZString text;
    if (othersStay) {
        text.Sprintf(TableText(kTextTable, kTextLeaveGroup, kTextGroup).ToChar(), caller.ToChar(), group.ToChar(),
                     group.ToChar());
    } else {
        text.Sprintf(TableText(kTextTable, kTextLeaveLastGroup, kTextGroup).ToChar(), caller.ToChar(), group.ToChar(),
                     group.ToChar(), caller.ToChar(), group.ToChar());
    }
    return ShowMessage(toolbar, text, kMessageYesNo) == cGZWinMsgBox::kButtonYes;
}

// Has SaveGroups look at the group of this name.
void cTSWinProcManageGroups::MarkChanged(const cIGZString &name)
{
    const cRZString key(name);
    if (mChanged.find(key) != mChanged.end()) return;
    const auto saved = mSaved.find(key);
    mChanged[key] = saved != mSaved.end() ? saved->second : TokenRef();
}

bool cTSWinProcManageGroups::AskGroupName()
{
    SetButtonOff(mNewGroupButton.Get());
    mNaming = 1;
    if (!mNameDialog) {
        mNameDialog = new cTSWinProcGroupNameDialog;
        mNameDialog->Attach(this);
    }
    const TableText suggestion(kTextTable, kTextNewGroup, kTextGroup);
    return mNameDialog->Show(&suggestion.mString);
}

void cTSWinProcManageGroups::OnNamingCancelled()
{
    mNaming = 0;
    SetButtonOff(mNewGroupButton.Get());
}

void cTSWinProcManageGroups::OnGroupNamed(const cIGZString *name)
{
    if (mCaller != 0 && name->Strlen() != 0) {
        if (HasSavedGroup(*name)) {
            if (cITSMainToolbar *const toolbar = MainToolbar())
                ShowMessage(toolbar, TableText(kTextTable, kTextNameTaken, kTextGroup).mString, 0);
        } else {
            mGroup = new cTSUIGroupInfo;
            mGroup->SetName(*name);
            mGroup->SetId(mNextId++);
            mGroup->AddMember(static_cast<int32_t>(mCaller));
            mGroups.push_back(mGroup);
            // A deleted group of this name left its token in mChanged; the new group takes it over.
            const cRZString key(*name);
            mSaved[key] = mChanged[key];
            UpdateTitle();
            UpdateLists(true);
            SelectFirstNeighbor();
        }
    }
    SetButtonOff(mNewGroupButton.Get());
}

bool cTSWinProcManageGroups::AskDeleteGroup()
{
    SetButtonOff(mDeleteGroupButton.Get());
    if (mGroup && ConfirmDeleting() && DeleteGroup()) {
        ShowGroups();
        return true;
    }
    SetButtonOff(mDeleteGroupButton.Get());
    return false;
}

// Asks only when another playable Sim could call the group.
bool cTSWinProcManageGroups::ConfirmDeleting()
{
    if (CountPlayable(mGroup.Get()) <= 1) return true;
    cITSMainToolbar *const toolbar = MainToolbar();
    if (toolbar == nullptr) return true;
    const cRZString name(*mGroup->GetName());
    cRZString text;
    text.Sprintf(TableText(kTextTable, kTextDeleteGroup, kTextGroup).ToChar(), name.ToChar(), name.ToChar());
    return ShowMessage(toolbar, text, kMessageYesNo) == cGZWinMsgBox::kButtonYes;
}

bool cTSWinProcManageGroups::DeleteGroup()
{
    if (!mGroup) return false;
    const auto group = std::find_if(mGroups.begin(), mGroups.end(),
                                    [this](const GroupRef &other) { return other.Get() == mGroup.Get(); });
    if (group == mGroups.end()) return false;
    const auto saved = mSaved.find(cRZString(*mGroup->GetName()));
    if (saved != mSaved.end()) {
        mChanged[saved->first] = saved->second;
        mSaved.erase(saved);
    }
    mGroup = nullptr;
    mGroups.erase(group);
    PickCallersGroup();
    return true;
}

bool cTSWinProcManageGroups::IsCallersGroup(cTSUIGroupInfo *group)
{
    return group != nullptr && mCaller != 0 && group->HasMember(static_cast<int32_t>(mCaller));
}

void cTSWinProcManageGroups::PickCallersGroup()
{
    mGroup = nullptr;
    for (const GroupRef &group : mGroups) {
        if (!IsCallersGroup(group.Get())) continue;
        mGroup = group;
        return;
    }
}

cTSUIGroupInfo *cTSWinProcManageGroups::FindGroupById(int32_t id)
{
    for (const GroupRef &group : mGroups) {
        if (group->GetId() == id) return group.Get();
    }
    return nullptr;
}

cTSUIGroupInfo *cTSWinProcManageGroups::FindGroupByName(const cIGZString &name)
{
    for (const GroupRef &group : mGroups) {
        if (group->GetName()->IsEqual(name, true)) return group.Get();
    }
    return nullptr;
}

cTSUIGroupNeighborInfo *cTSWinProcManageGroups::FindNeighbor(uint32_t personDataId)
{
    const auto found = mNeighbors.find(personDataId);
    return found != mNeighbors.end() ? found->second.Get() : nullptr;
}

uint32_t cTSWinProcManageGroups::CountPlayable(cTSUIGroupInfo *group)
{
    if (group == nullptr) return 0;
    uint32_t count = 0;
    for (const int32_t personDataId : group->GetMembers()) {
        cTSUIGroupNeighborInfo *const member = FindNeighbor(static_cast<uint32_t>(personDataId));
        if (member != nullptr && !member->IsUnplayable()) ++count;
    }
    return count;
}

bool cTSWinProcManageGroups::HasSavedGroup(const cIGZString &name)
{
    return mSaved.find(cRZString(name)) != mSaved.end();
}

void cTSWinProcManageGroups::ClearGroups()
{
    mSaved.clear();
    mChanged.clear();
    mGroups.clear();
}

// ---- Loading and saving the groups ----------------------------------------------------------------------------------

void cTSWinProcManageGroups::ReserveIds()
{
    mFirstNewId = Neighborhood()->AdjustCounter(0);
    mNextId = mFirstNewId;
}

void cTSWinProcManageGroups::CommitIds() { Neighborhood()->AdjustCounter(mNextId - mFirstNewId); }

bool cTSWinProcManageGroups::CanWriteStrings() { return mStrings && mStrings->IsWritable(); }

int16_t cTSWinProcManageGroups::FindFreeString(int16_t from, int16_t end)
{
    if (!CanWriteStrings()) return 0;
    for (int16_t index = from; index < end; ++index) {
        cRZString text;
        if (!mStrings->GetStringInto(&text, static_cast<uint32_t>(index), kPlayersLanguage) || text.IsEmpty())
            return index;
    }
    return 0;
}

void cTSWinProcManageGroups::LoadGroups()
{
    ClearGroups();
    if (cITSInventory *const inventory = GroupInventory()) {
        const auto end = inventory->TokensEnd();
        for (auto token = inventory->TokensBegin(); token != end; ++token) {
            if (*token && (*token)->GetGuid() == kGroupToken) LoadGroup(token->Get());
        }
    }
    PickCallersGroup();
}

void cTSWinProcManageGroups::LoadGroup(cITSInventoryToken *token)
{
    auto id = static_cast<int16_t>(token->GetProperty(kGroupId));
    const auto nameIndex = static_cast<int16_t>(token->GetProperty(kNameIndex));
    const auto count = static_cast<int16_t>(token->GetProperty(kMemberCount));
    const bool hadNoId = id == 0;
    if (hadNoId) id = static_cast<int16_t>(mNextId++);
    cRZString name;
    if (!mStrings || !mStrings->GetStringInto(&name, static_cast<uint32_t>(nameIndex), kPlayersLanguage)) return;

    const TokenRef saved(token);
    mSaved[name] = saved;
    const GroupRef group(new cTSUIGroupInfo);
    group->SetName(name);
    group->SetId(id);
    group->SetStringIndex(nameIndex);
    ifaces::cITSNeighborManager *const neighbors = TSGlobals()->GetNeighborManager();
    int16_t property = kFirstMember;
    for (int16_t i = 0; i < count; ++i) {
        const uint32_t low = token->GetProperty(property++);
        const uint32_t high = token->GetProperty(property++);
        const uint32_t personDataId = high << 16 | low;
        if (CanBeListed(As<cITSNeighbor>(neighbors->FindNeighborByKey(personDataId)), nullptr))
            group->AddMember(static_cast<int32_t>(personDataId));
    }
    if (group->GetMembers().empty()) {
        // Nobody is left: SaveGroups takes the token away.
        mChanged[name] = saved;
        mSaved.erase(name);
        return;
    }
    mGroups.push_back(group);
    if (hadNoId) mChanged[name] = saved;
}

void cTSWinProcManageGroups::SaveGroups()
{
    if (cITSInventory *const inventory = GroupInventory(); inventory != nullptr && !mChanged.empty()) {
        int16_t nameIndex = 1; // the last one used, where the search for a free one goes on
        bool tokensPurged = false;
        bool stringsChanged = false;
        for (const auto &[name, savedToken] : mChanged) {
            TokenRef token(savedToken);
            const GroupRef group(FindGroupByName(name));
            if (group) {
                if (token) {
                    nameIndex = static_cast<int16_t>(group->GetStringIndex());
                } else if (CanWriteStrings()) {
                    nameIndex = FindFreeString(nameIndex, kStringIndexEnd);
                    if (nameIndex > 0) {
                        token = AddToken(inventory, group.Get(), nameIndex);
                        mStrings->SetString(&name, static_cast<uint32_t>(nameIndex), kPlayersLanguage);
                        group->SetStringIndex(nameIndex);
                        stringsChanged = true;
                    }
                }
                if (token) SaveMembers(token.Get(), group->GetMembers());
            } else if (token) {
                nameIndex = static_cast<int16_t>(token->GetProperty(kNameIndex));
                token->AddFlags(kTokenPurged);
                tokensPurged = true;
                if (CanWriteStrings()) {
                    const cRZString empty;
                    mStrings->SetString(&empty, static_cast<uint32_t>(nameIndex), kPlayersLanguage);
                    stringsChanged = true;
                }
            }
        }
        if (tokensPurged) inventory->PurgeMarkedTokens();
        if (stringsChanged && CanWriteStrings()) mStrings->Commit();
    }
    if (mFirstNewId < mNextId) CommitIds();
}

cTSWinProcManageGroups::TokenRef cTSWinProcManageGroups::AddToken(cITSInventory *inventory, cTSUIGroupInfo *group,
                                                                 int16_t nameIndex)
{
    TokenRef token;
    GZCOM()->GetClassObject(cTSInventoryToken::kClassId, cITSInventoryToken::kInterfaceId, token.AsPPVoid());
    token->SetGuid(kGroupToken);
    token->SetFlags(0);
    inventory->AddToken(token.Get());
    token->SetProperty(kVersion, kTokenVersion);
    token->SetProperty(kGroupId, static_cast<int16_t>(group->GetId()));
    token->SetProperty(kNameIndex, nameIndex);
    return token;
}

void cTSWinProcManageGroups::SaveMembers(cITSInventoryToken *token, const cTSUIGroupInfo::Members &members)
{
    token->SetProperty(kMemberCount, static_cast<int16_t>(members.size()));
    int16_t property = kFirstMember;
    for (const int32_t personDataId : members) {
        token->SetProperty(property++, static_cast<int16_t>(personDataId));
        token->SetProperty(property++, static_cast<int16_t>(personDataId >> 16));
    }
    auto count = static_cast<int16_t>(token->GetPropertyCount());
    while (property < count) token->RemoveProperty(--count);
}

// ---- The neighbours -------------------------------------------------------------------------------------------------

void cTSWinProcManageGroups::LoadNeighbors()
{
    cITSGlobals *const globals = TSGlobals();
    ifaces::cITSNeighborManager *const neighbors = globals->GetNeighborManager();
    ifaces::GscObjectTable *const objects = globals->GetObjectTable();
    cITSNeighborhood *const neighborhood = globals->GetNeighborhood();
    auto *const bridge = As<cIKnownSimSource>(globals->GetUIBridge());
    mNeighbors.clear();
    mCandidates.clear();

    // Whom the caller can reach: everyone, with the perk for it, or the Sims they know.
    std::vector<uint32_t, GZServiceAllocator<uint32_t>> neighborIds;
    const cRZAutoRefCount<cIGZUnknownList> knownSims(new cRZUnknownList);
    cITSDataTables *const tables = As<cITSNeighbor>(neighbors->FindNeighborByKey(mCaller))->GetRecord(1);
    if (tables->HasEntry(kPerkTable, DataTableValue(kPerkKnowsAllNumbers)) &&
        tables->GetFlagValue(kPerkTable, kPerkKnowsAllNumbers)) {
        neighbors->GetNeighborIds(&neighborIds, 0, 0);
    } else if (bridge != nullptr && mTarget != nullptr) {
        cRZAutoRefCount<cITSPerson> person;
        if (mTarget->QueryInterface(cITSPerson::kIid, person.AsPPVoid()))
            bridge->ListKnownSims(person.Get(), knownSims.Get());
    }

    FamilyIds familyIds;
    ifaces::cITSFamilyManager *const families = globals->GetFamilyManager();
    if (families != nullptr) families->GetFamilyIds(&familyIds);
    const auto addNew = [&](uint32_t personDataId, bool candidate) {
        return mNeighbors.find(personDataId) == mNeighbors.end() &&
               AddNeighbor(personDataId, neighbors, objects, neighborhood, families, &familyIds, candidate);
    };
    const auto addCandidate = [&](uint32_t personDataId) {
        if (addNew(personDataId, true)) mCandidates.push_back(personDataId);
    };

    if (mCaller != 0) addCandidate(mCaller);
    for (const uint32_t id : neighborIds)
        addCandidate(neighbors->GetNeighbor(static_cast<int32_t>(id), 1)->GetPersonDataId());
    if (neighborIds.empty()) {
        for (uint32_t i = 0; i < knownSims->Size(); ++i) {
            cRZAutoRefCount<cIKnownSim> known;
            if (!knownSims->GetItem(i, cIKnownSim::kIid, known.AsPPVoid())) continue;
            if (!known->IsGhost() && !known->IsUnknown()) addCandidate(known->GetPersonDataId());
        }
    }
    // The members of the caller's groups are shown whether the caller can reach them or not.
    for (const GroupRef &group : mGroups) {
        if (!IsCallersGroup(group.Get())) continue;
        for (const int32_t personDataId : group->GetMembers()) addNew(static_cast<uint32_t>(personDataId), false);
    }
}

bool cTSWinProcManageGroups::AddNeighbor(uint32_t personDataId, ifaces::cITSNeighborManager *neighbors,
                                         ifaces::GscObjectTable *objects, cITSNeighborhood *neighborhood,
                                         ifaces::cITSFamilyManager *families, const FamilyIds *familyIds, bool candidate)
{
    auto *const neighbor = As<cITSNeighbor>(neighbors->FindNeighborByKey(personDataId));
    if (neighbor == nullptr) return false;
    auto *const person = static_cast<cITSPerson *>(objects->FindObjectByHandle(neighbor->GetPersonDataId()));
    if (!CanBeListed(neighbor, person)) return false;

    const NeighborRef info(new cTSUIGroupNeighborInfo);
    info->SetPersonDataId(neighbor->GetPersonDataId());
    info->SetNeighborId(static_cast<int16_t>(neighbor->GetId()));
    info->SetCandidate(candidate);
    auto *const names = As<cITSObjectSelector>(neighbor->GetPersonData());
    cRZString first;
    cRZString last;
    names->CopyCatalogName(&first);
    names->CopyCatalogDescription(&last); // a Sim's catalog description is the last name
    info->SetFirstName(first);
    info->SetLastName(last);
    info->SetFullName(*ui_text::JoinFullName(&first, &last));

    ifaces::cITSFamily *const family = FindFamilyOf(neighbor->GetPersonDataId(), families, *familyIds);
    if (family != nullptr && family->GetHomeLot() != 0 && neighborhood != nullptr) {
        auto *const lot = As<cITSLotInfo>(neighborhood->GetLot(static_cast<int32_t>(family->GetHomeLot())));
        if (lot != nullptr) info->SetLotName(*static_cast<const cIGZString *>(lot->GetEffectiveBaseName()));
    }
    const uint16_t familyId = neighbor->GetAttribute(kDataFamily);
    info->SetUnplayable(familyId == 0 || familyId > kLastPlayableFamily);
    mNeighbors[info->GetPersonDataId()] = info;
    return true;
}

bool __stdcall cTSWinProcManageGroups::CanBeListed(cITSNeighbor *neighbor, cITSPerson *person)
{
    if (neighbor == nullptr || neighbor->HasKindInfo11()) return false;
    if (person != nullptr) {
        return (person->GetPersonData(kDataUnlisted, 1) & 1) == 0 &&
               (person->IsChild() || person->IsTeen() || person->IsYoungAdult() || person->IsAdult() ||
                person->IsElder());
    }
    return (neighbor->GetAttribute(kDataUnlisted) & 1) == 0 &&
           (neighbor->IsChild() || neighbor->IsTeen() || neighbor->IsAdultWithFlag() || neighbor->IsAdult() ||
            neighbor->IsElder());
}

// ---- Hook adapters --------------------------------------------------------------------------------------------------

using Adapters = cTSWinProcManageGroupsAdapters;

bool __fastcall Adapters::QueryInterface(Self *self, void *, uint32_t riid, void **ppv)
{
    return self->Self::QueryInterface(riid, ppv);
}
bool __fastcall Adapters::DoWinProcMessage(Self *self, void *, Window *window, WindowMessage *message)
{
    return self->Self::DoWinProcMessage(window, message);
}
Adapters::Self *__fastcall Adapters::DeletingDestructor(Self *self, void *, uint32_t flags)
{
    self->Self::~Self();
    if ((flags & 1) != 0) operator delete(self, sizeof(Self));
    return self;
}
bool __fastcall Adapters::OnGenMessage5(Self *self, void *, Window *window, WindowMessage *message)
{
    return self->Self::OnGenMessage5(window, message);
}
bool __fastcall Adapters::OnGenMessage6(Self *self, void *, Window *window, WindowMessage *message)
{
    return self->Self::OnGenMessage6(window, message);
}
bool __fastcall Adapters::OnCommand(Self *self, void *, Window *window, WindowMessage *message)
{
    return self->Self::OnCommand(window, message);
}
bool __fastcall Adapters::OnTick(Self *self, void *, Window *window) { return self->Self::OnTick(window); }
bool __fastcall Adapters::OnButtonClick(Self *self, void *, Window *window, WindowMessage *message)
{
    return self->Self::OnButtonClick(window, message);
}
bool __fastcall Adapters::AcceptGroups(Self *self) { return self->Self::AcceptGroups(); }
bool __fastcall Adapters::CancelGroups(Self *self) { return self->Self::CancelGroups(); }
void __fastcall Adapters::SaveGroups(Self *self) { self->Self::SaveGroups(); }
void __fastcall Adapters::SetUpMemberList(Self *self) { self->Self::SetUpMemberList(); }
bool __fastcall Adapters::AddMemberRow(Self *self, void *, uint32_t personDataId)
{
    return self->Self::AddMemberRow(personDataId);
}
void __fastcall Adapters::UpdateCapacityText(Self *self) { self->Self::UpdateCapacityText(); }
bool __fastcall Adapters::Show(cITSWinProcManageGroups *face) { return static_cast<Self *>(face)->Self::Show(); }
void __fastcall Adapters::SetTarget(Face *face, void *, cTSObject *target)
{
    static_cast<Self *>(face)->Self::SetTarget(target);
}
void __fastcall Adapters::Bind(Face *face, void *, cITSObjectHandle *object, const void *parameters)
{
    static_cast<Self *>(face)->Self::Bind(object, parameters);
}
void __fastcall Adapters::Accept(Face *face) { static_cast<Self *>(face)->Self::Accept(); }
cRZString *__fastcall Adapters::GetName(Face *face) { return &static_cast<Self *>(face)->Self::GetName(); }
void __fastcall Adapters::OnGroupNamed(Self *self, void *, const cIGZString *name) { self->Self::OnGroupNamed(name); }
void __fastcall Adapters::OnNamingCancelled(Self *self) { self->Self::OnNamingCancelled(); }
bool __fastcall Adapters::LoadWindow(Self *self) { return self->Self::LoadWindow(); }
bool __fastcall Adapters::CloseWindow(Self *self) { return self->Self::CloseWindow(); }
bool __fastcall Adapters::SetUpListBox(Self *self, void *, uint32_t id, uint32_t iid, void **out)
{
    return self->Self::SetUpListBox(id, iid, out);
}
bool __fastcall Adapters::Refill(Self *self) { return self->Self::Refill(); }
bool __fastcall Adapters::UpdateTitle(Self *self) { return self->Self::UpdateTitle(); }
void __fastcall Adapters::UpdateLists(Self *self, void *, bool groupsToo) { self->Self::UpdateLists(groupsToo); }
void __fastcall Adapters::UpdateButtons(Self *self) { self->Self::UpdateButtons(); }
void __fastcall Adapters::FillNeighborList(Self *self) { self->Self::FillNeighborList(); }
void __fastcall Adapters::FillMemberList(Self *self) { self->Self::FillMemberList(); }
void __fastcall Adapters::FillGroupList(Self *self) { self->Self::FillGroupList(); }
bool __fastcall Adapters::AddNeighborRow(Self *self, void *, uint32_t personDataId)
{
    return self->Self::AddNeighborRow(personDataId);
}
void __fastcall Adapters::SelectNeighbor(Self *self, void *, uint32_t personDataId, bool candidate)
{
    self->Self::SelectNeighbor(personDataId, candidate);
}
void __fastcall Adapters::SelectFirstMember(Self *self) { self->Self::SelectFirstMember(); }
void __fastcall Adapters::SelectFirstNeighbor(Self *self) { self->Self::SelectFirstNeighbor(); }
int32_t __fastcall Adapters::GetGroupRowCount(Self *self) { return self->Self::GetGroupRowCount(); }
bool __fastcall Adapters::AddMember(Self *self) { return self->Self::AddMember(); }
bool __fastcall Adapters::RemoveMember(Self *self) { return self->Self::RemoveMember(); }
bool __fastcall Adapters::AskGroupName(Self *self) { return self->Self::AskGroupName(); }
bool __fastcall Adapters::AskDeleteGroup(Self *self) { return self->Self::AskDeleteGroup(); }
bool __fastcall Adapters::DeleteGroup(Self *self) { return self->Self::DeleteGroup(); }
void __fastcall Adapters::PickCallersGroup(Self *self) { self->Self::PickCallersGroup(); }
cTSUIGroupInfo *__fastcall Adapters::FindGroupById(Self *self, void *, int32_t id)
{
    return self->Self::FindGroupById(id);
}
cTSUIGroupInfo *__fastcall Adapters::FindGroupByName(Self *self, void *, const cIGZString &name)
{
    return self->Self::FindGroupByName(name);
}
uint32_t __fastcall Adapters::CountPlayable(Self *self, void *, cTSUIGroupInfo *group)
{
    return self->Self::CountPlayable(group);
}
bool __fastcall Adapters::HasSavedGroup(Self *self, void *, const cIGZString &name)
{
    return self->Self::HasSavedGroup(name);
}
void __fastcall Adapters::ClearGroups(Self *self) { self->Self::ClearGroups(); }
void __fastcall Adapters::ReserveIds(Self *self) { self->Self::ReserveIds(); }
void __fastcall Adapters::CommitIds(Self *self) { self->Self::CommitIds(); }
int16_t __fastcall Adapters::FindFreeString(Self *self, void *, int16_t from, int16_t end)
{
    return self->Self::FindFreeString(from, end);
}
void __fastcall Adapters::LoadGroups(Self *self) { self->Self::LoadGroups(); }
void __fastcall Adapters::LoadNeighbors(Self *self) { self->Self::LoadNeighbors(); }
bool __fastcall Adapters::AddNeighbor(Self *self, void *, uint32_t personDataId, ifaces::cITSNeighborManager *neighbors,
                                      ifaces::GscObjectTable *objects, cITSNeighborhood *neighborhood,
                                      ifaces::cITSFamilyManager *families, const Self::FamilyIds *familyIds,
                                      bool candidate)
{
    return self->Self::AddNeighbor(personDataId, neighbors, objects, neighborhood, families, familyIds, candidate);
}
