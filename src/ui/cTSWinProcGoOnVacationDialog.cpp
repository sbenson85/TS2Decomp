// cTSWinProcGoOnVacationDialog (src/ui/cTSWinProcGoOnVacationDialog.h).
#include "ui/cTSWinProcGoOnVacationDialog.h"

#include "app/AppInit.h"
#include "game/vtable.h"
#include "gz/PadSlots.h"
#include "gz/cIGZBuffer.h"
#include "gz/cIGZWin.h"
#include "ifaces/GscObjectDefTable.h"
#include "ifaces/GscObjectTable.h"
#include "ifaces/cIGZWin.h"
#include "ifaces/cIGZWinMgr.h"
#include "ifaces/cITSFamily.h"
#include "ifaces/cITSFamilyManager.h"
#include "ifaces/cITSNeighbor.h"
#include "ifaces/cITSNeighborManager.h"
#include "ifaces/cITSNeighborhood.h"
#include "ifaces/cTSBehavior.h"
#include "ifaces/cTSObject.h"
#include "ifaces/cTSSimulator.h"
#include "ifaces/cTSTreeStackElem.h"
#include "misc/UtilitiesC.h"
#include "misc/UtilitiesD.h"
#include "rz/GameAllocator.h"
#include "rz/MiscHelpersA.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters2.h"
#include "rz/TopCallersA.h"
#include "rz/cRZCmdLine.h"
#include "rz/cRZLanguageManager.h"
#include "rz/cRZLanguageUtility.h"
#include "rz/cRZUnknownList.h"
#include "ts/cITSGlobals.h"
#include "ts/cTSLotInfo.h"
#include "ts/cTSObjectFileRef.h"
#include "ts/cTSObjectSelector.h"
#include "ts/cTSPerson.h"
#include "ui/UINameText.h"
#include "ui/cIGZLegacyImage.h"
#include "ui/cTSMainToolbar.h"
#include "ui/cTSUIPaintingService.h"
#include "ui/cTSUIWinListBox.h"
#include "ui/cTSWinProcSimlessLotValueUI.h"
#include "ui/cTSWinProcVacationCollection.h"

#include <algorithm>
#include <cstdlib>
#include <iterator>
#include <new>

#pragma comment(linker, "/alternatename:_cTSWinProcGoOnVacationDialog_Constructor=??0cTSWinProcGoOnVacationDialog@@QAE@XZ")
#pragma comment(linker, "/alternatename:_cTSWinProcGoOnVacationDialog_Destructor=??1cTSWinProcGoOnVacationDialog@@UAE@XZ")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcGoOnVacationDialog_vftable=??_7cTSWinProcGoOnVacationDialog@@6BcRZWinProc4@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcGoOnVacationDialog_face_vftable=??_7cTSWinProcGoOnVacationDialog@@6BcITSWinProcGoOnVacationDialog@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcGoOnVacationDialog_object_dialog_vftable=??_7cTSWinProcGoOnVacationDialog@@6BcITSObjectDialog@@@")

namespace {

using vacation_ui::TableText;

// The dialog's texts in the game's string tables.
constexpr uint32_t kVacationTextGroup = 0x7fa7dc7c;
constexpr uint16_t kVacationTextTable = 0x258;
constexpr uint16_t kTodayText = 8;
constexpr uint16_t kDurationFormatText = 10; // the days and the nights
constexpr uint16_t kDurationCountsText = 11; // the durations on offer
constexpr uint16_t kHighestPriceText = 12;
constexpr uint16_t kCostFormatText = 13;
constexpr uint16_t kLowestPriceText = 14;
constexpr char kCountDelimiter[] = ",";

constexpr uint16_t kDialogTextTable = 0x12d; // the dialog primitive's private strings
constexpr int32_t kDayOfWeekGlobal = 0x22;
constexpr int32_t kDaysInWeek = 7;
constexpr uint32_t kCostPart = 10000; // the price goes out in two script words, below and above this

constexpr uint32_t kMarginColumnWidth = 3;
constexpr uint32_t kNameColumnMargin = 0x21; // the width of a list the name column leaves for the others
constexpr uint32_t kIconColumnWidth = 15;

using ObjectIds = std::vector<int16_t, GZServiceAllocator<int16_t>>;

// The parameters of the dialog primitive (SimAntics opcode 0x24), as far as Bind reads them: the entries of the four
// texts and where they come from.
#pragma pack(push, 1)
struct DialogParameters {
    static constexpr uint8_t kTextsFromObjectFile = 0x01;
    static constexpr uint8_t kTextsFromGlobals = 0x40;

    uint8_t mNotRead0[7];
    uint8_t mThirdText;   // +0x07
    uint8_t mFourthText;  // +0x08
    uint8_t mNotRead9;
    uint8_t mFirstText;   // +0x0a
    uint8_t mNotReadB;
    uint8_t mFlags;       // +0x0c
    uint8_t mNotReadD[4];
    uint16_t mSecondText; // +0x11
};
#pragma pack(pop)
static_assert(sizeof(DialogParameters) == 0x13);

// One Sim another knows, as the UI bridge lists them (iid 0x37f2931f). Only the slots the dialog asks have names, in one
// layer for each run of them. The names of the flags come from the icons the dialog shows for them.
class cIKnownSimIdentity : public padslots::PadAfter<cIGZUnknown, 2> {
public:
    virtual uint32_t GetPersonDataId() = 0; // slot 5
};
class cIKnownSimScore : public padslots::PadAfter<cIKnownSimIdentity, 3> {
public:
    virtual int32_t GetScoreA() = 0; // slot 9: the two halves of the score the lists sort by
    virtual int32_t GetScoreB() = 0; // slot 10
    virtual bool IsFriend() = 0;     // slot 11
};
class cIKnownSimStanding : public padslots::PadAfter<cIKnownSimScore, 1> {
public:
    virtual bool IsEnemy() = 0;       // slot 13
    virtual bool IsOtherFriend() = 0; // slot 14: another kind of friend (same icon)
};
class cIKnownSimLove : public padslots::PadAfter<cIKnownSimStanding, 1> {
public:
    virtual bool IsLove() = 0; // slot 16
};
class cIKnownSimCrush : public padslots::PadAfter<cIKnownSimLove, 4> {
public:
    virtual bool IsCrush() = 0; // slot 21
};
class cIKnownSim : public padslots::PadAfter<cIKnownSimCrush, 9> {
public:
    static constexpr uint32_t kIid = 0x37f2931f;
    virtual int32_t GetSortValue() = 0; // slot 31
};

// The UI bridge (cITSGlobals slot 15), for the one slot asked here.
class cIKnownSimSource : public padslots::PadAfter<cIGZUnknown, 9> {
public:
    virtual void ListKnownSims(cITSPerson *person, cIGZUnknownList *out) = 0; // slot 12: a cIKnownSim for each
};

// A neighbour's person data, for its two names.
class cIPersonFirstName : public padslots::PadAfter<cIGZUnknown, 46> {
public:
    virtual bool GetFirstName(cIGZString *out) = 0; // slot 49
};
class cIPersonNames : public padslots::PadAfter<cIPersonFirstName, 1> {
public:
    virtual bool GetLastName(cIGZString *out) = 0; // slot 51
};

// The object's first id list; null when it has none.
ObjectIds *FirstIdList(ifaces::cTSObject &object) { return static_cast<ObjectIds *>(object.GetCinematicTarget(0)); }

// The family that has the Sim as a member, or null.
ifaces::cITSFamily *FindFamilyOf(uint32_t personDataId, ifaces::cITSFamilyManager *families, const ObjectIds &familyIds)
{
    for (const int16_t id : familyIds) {
        ifaces::cITSFamily *const family = families->GetFamily(static_cast<uint32_t>(id));
        if (family && family->HasMemberId(personDataId)) return family;
    }
    return nullptr;
}

// Gives the entry what the Sim is to the one who books, from the list of those the latter knows.
void SetRelationship(cITSUIPhoneBookEntryNeighbor &entry, uint32_t personDataId, cIGZUnknownList &knownSims)
{
    for (uint32_t i = 0; i < knownSims.Size(); ++i) {
        cRZAutoRefCount<cIKnownSim> known;
        if (!knownSims.GetItem(i, cIKnownSim::kIid, known.AsPPVoid())) continue;
        if (known->GetPersonDataId() != personDataId) continue;
        entry.SetUnidentified8C(known->IsFriend() || known->IsOtherFriend());
        entry.SetUnidentified8D(known->IsEnemy());
        entry.SetUnidentified8E(known->IsLove());
        entry.SetUnidentified8F(known->IsCrush());
        entry.SetRelationshipScore(known->GetScoreA() + known->GetScoreB());
        entry.SetSortValue(known->GetSortValue());
        return;
    }
}

int32_t ParseNumber(const char *text) { return static_cast<int32_t>(std::strtol(text, nullptr, 0)); }

float LoadPrice(uint16_t entry)
{
    return static_cast<float>(ParseNumber(TableText(kVacationTextTable, entry, kVacationTextGroup).ToChar()));
}

// A new last row with an empty first cell.
void AddRow(cITSWinListBox *list, uint32_t rowKey)
{
    const cRZString empty;
    list->AddTextRow(&empty, nullptr, 0, rowKey);
}

void AddTextToLastRow(cITSWinListBox *list, const cIGZString *text, const vacation_ui::ListColors &colors)
{
    list->AddTextCellWithColors(list->GetRowCount() - 1, text, colors.mText, nullptr, 0);
}

// The next cell of the last row: the icon, or an empty text without one.
void AddIconToLastRow(cITSWinListBox *list, cIGZBuffer *icon)
{
    if (icon) {
        list->AddImageCell(list->GetRowCount() - 1, icon, 0, true);
    } else {
        const cRZString empty;
        list->AddTextCell(list->GetRowCount() - 1, &empty, nullptr, 0);
    }
}

} // namespace

// ---- construction ----------------------------------------------------------------------------------------------------

cTSWinProcGoOnVacationDialog::cTSWinProcGoOnVacationDialog() {}

cTSWinProcGoOnVacationDialog::~cTSWinProcGoOnVacationDialog() noexcept {}

cITSWinProcGoOnVacationDialog *__cdecl cTSWinProcGoOnVacationDialog::Create()
{
    return new cTSWinProcGoOnVacationDialog;
}

bool cTSWinProcGoOnVacationDialog::QueryInterface(uint32_t riid, void **ppv)
{
    if (!ppv) return false;
    if (riid == cITSObjectDialog::kIID) {
        *ppv = static_cast<cITSObjectDialog *>(this);
    } else if (riid == cITSWinProcGoOnVacationDialog::kIID) {
        *ppv = static_cast<cITSWinProcGoOnVacationDialog *>(this);
    } else {
        return cRZWinProc4::QueryInterface(riid, ppv);
    }
    AddRef();
    return true;
}

// ---- the window's messages -------------------------------------------------------------------------------------------

bool cTSWinProcGoOnVacationDialog::DoWinProcMessage(ifaces::cIGZWin *window, WindowMessage *message)
{
    if (message->id == WindowMessage::kKeyDown && message->param1 == kKeyEscape) return CancelTrip();
    if (message->id == WindowMessage::kFocusGained) return true;
    return cRZWinProc4::DoWinProcMessage(window, message);
}

bool cTSWinProcGoOnVacationDialog::OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *)
{
    mWindow = window;
    if (!mWindow) return false;
    mWindow->GetChildInterfaceRecursive(kAcceptButton, cIGZWinBtn::kIID, mAcceptBtn.AsPPVoid());
    mWindow->GetChildInterfaceRecursive(kCancelButton, cIGZWinBtn::kIID, mCancelBtn.AsPPVoid());
    mWindow->GetChildInterfaceRecursive(kCostText, cIGZWinText::kIID, mCostText.AsPPVoid());
    if (!mProperties.LoadFromChild(As<cIGZWin>(mWindow.Get()), kPropertyHost)) return true;

    using vacation_ui::LoadPropertyImage;
    LoadPropertyImage(mProperties, "kListBoxScrollbarThumb", mScrollbarThumb);
    LoadPropertyImage(mProperties, "kListBoxScrollbarArrows", mScrollbarArrows);
    LoadPropertyImage(mProperties, "kListBoxScrollbarContainer", mScrollbarContainer);
    LoadPropertyImage(mProperties, "kListBoxIconEnemy", mEnemyIcon);
    LoadPropertyImage(mProperties, "kListBoxIconFriend", mFriendIcon);
    LoadPropertyImage(mProperties, "kListBoxIconLove", mLoveIcon);
    LoadPropertyImage(mProperties, "kListBoxIconCrush", mCrushIcon);
    uint32_t petFriendImage = 0;
    if (cTSUIWinListBoxAdapters::GetNumericProperty(&mProperties, nullptr, "kListBoxIconPetFriend", &petFriendImage)) {
        ui_image::LoadUIImageResource(petFriendImage, cIGZBuffer::kIid, mPetFriendIcon.AsPPVoid(),
                                      cTSUIWinListBox::kImageGroupId);
    }
    mColors.Load(mProperties);
    vacation_ui::LoadListFont(mProperties, mFont);
    mRowHeight = mProperties.GetNumber("kListBoxRowHeight", false);

    InitLists();
    GatherCandidates();
    UpdateLists(kByName, kByName, false);
    SetWindowEnabled(mWindow.Get(), kAddButton, 0);
    mAvailableList->SelectRow(-1, true, true, false);
    if (!mAvailable.empty()) {
        SetWindowEnabled(mWindow.Get(), kAddButton, 1);
        mAvailableList->SelectRow(0, true, true, false);
    }
    SetWindowEnabled(mWindow.Get(), kRemoveButton, 0);
    mChosenList->SelectRow(-1, true, true, false);
    FillDayList();
    FillDurationList();
    return true;
}

bool cTSWinProcGoOnVacationDialog::OnGenMessage6(ifaces::cIGZWin *, WindowMessage *)
{
    mWindow = nullptr;
    mAcceptBtn = nullptr;
    mCancelBtn = nullptr;
    mFont = nullptr;
    mScrollbarContainer = nullptr;
    mScrollbarArrows = nullptr;
    mScrollbarThumb = nullptr;
    mEnemyIcon = nullptr;
    mFriendIcon = nullptr;
    mLoveIcon = nullptr;
    mCrushIcon = nullptr;
    mPetFriendIcon = nullptr;
    mEntries.clear();
    mAvailable.clear();
    return true;
}

bool cTSWinProcGoOnVacationDialog::OnCommand(ifaces::cIGZWin *window, WindowMessage *message)
{
    if (message->param1 == static_cast<int32_t>(kCommandButtonClick)) return OnButtonClick(window, message);
    if (message->param1 != static_cast<int32_t>(kCommandListSelection)) return false;

    // A row of one of the lists was selected. The two lists of Sims have one selection between them.
    if (message->param2 == kDayList) UpdateCost();
    if (mAvailableList && message->param2 == kAvailableList && mAvailableList->GetFirstSelectedRow() != -1) {
        SetWindowEnabled(mWindow.Get(), kAddButton, mChosen.size() < kMaxCompanions);
        SetWindowEnabled(mWindow.Get(), kRemoveButton, 0);
        mChosenList->SelectRow(-1, true, true, false);
        UpdatePortrait();
        return true;
    }
    if (mChosenList && message->param2 == kChosenList && mChosenList->GetFirstSelectedRow() != -1) {
        SetWindowEnabled(mWindow.Get(), kAddButton, 0);
        SetWindowEnabled(mWindow.Get(), kRemoveButton, 1);
        mAvailableList->SelectRow(-1, true, true, false);
        UpdatePortrait();
        return true;
    }
    return false;
}

bool cTSWinProcGoOnVacationDialog::OnButtonClick(ifaces::cIGZWin *window, WindowMessage *message)
{
    if (!window) return false;
    switch (message->param2) {
    case kAcceptButton: return AcceptTrip();
    case kCancelButton: return CancelTrip();
    case kAddButton: return MoveEntry(mAvailable, mChosen, mAvailableList->GetFirstSelectedRow());
    case kRemoveButton: return MoveEntry(mChosen, mAvailable, mChosenList->GetFirstSelectedRow());
    case kAvailableByName: UpdateLists(kByName, kKeepSort, false); return true;
    case kAvailableByRelationship: UpdateLists(kByRelationship, kKeepSort, false); return true;
    case kAvailableBySortValue: UpdateLists(kBySortValue, kKeepSort, false); return true;
    case kChosenByName: UpdateLists(kKeepSort, kByName, false); return true;
    case kChosenByRelationship: UpdateLists(kKeepSort, kByRelationship, false); return true;
    case kChosenBySortValue: UpdateLists(kKeepSort, kBySortValue, false); return true;
    default: return false;
    }
}

// ---- the dialog ------------------------------------------------------------------------------------------------------

bool cTSWinProcGoOnVacationDialog::AcceptTrip()
{
    if (!mWindow) return false;
    ObjectIds *const travelers = FirstIdList(*mStackObject);
    if (!travelers) return false;
    travelers->clear();
    for (const EntryRef &entry : mChosen) {
        if (entry) travelers->push_back(static_cast<int16_t>(entry->GetFamilyId()));
    }
    mTarget->SetArgument(0, mDayList->GetFirstSelectedRowKey());
    mTarget->SetArgument(1, mDurationList->GetFirstSelectedRowKey());
    mTarget->SetArgument(2, mTotalCost % kCostPart);
    mTarget->SetArgument(3, mTotalCost / kCostPart);
    ServiceCallWithHeld(mWindow.Get(), 1);
    mState = kCommandA;
    return true;
}

bool cTSWinProcGoOnVacationDialog::CancelTrip()
{
    if (!mWindow) return false;
    ServiceCallWithHeld(mWindow.Get(), 0);
    mState = kCommandB;
    return true;
}

bool cTSWinProcGoOnVacationDialog::OnAfterModal()
{
    if (mWindow) mWindow->Teardown();
    return true;
}

bool cTSWinProcGoOnVacationDialog::LoadDialog()
{
    if (!mWindow) vacation_ui::LoadScriptWindow(mScriptInstance, this);
    return static_cast<bool>(mWindow);
}

void cTSWinProcGoOnVacationDialog::SetAcceptEnabled(uint32_t enabled)
{
    if (mAcceptBtn) mAcceptBtn->GetWindow()->SetFlag(2, enabled);
}

// ---- the Sims to choose from -----------------------------------------------------------------------------------------

void cTSWinProcGoOnVacationDialog::GatherCandidates()
{
    mEntries.clear();
    mAvailable.clear();
    mChosen.clear();
    if (!mStackObject) return;
    cITSGlobals *const globals = TSGlobals();
    if (!globals) return;
    ifaces::cITSNeighborManager *const neighbors = globals->GetNeighborManager();
    if (!neighbors) return;
    ifaces::cITSFamilyManager *const families = globals->GetFamilyManager();
    auto *const neighborhood = As<ifaces::cITSNeighborhood>(globals->GetNeighborhood());

    const cRZAutoRefCount<cIGZUnknownList> knownSims(new cRZUnknownList);
    auto *const bridge = As<cIKnownSimSource>(globals->GetUIBridge());
    if (bridge && mTarget) {
        cRZAutoRefCount<cITSPerson> visitor;
        if (mTarget->QueryInterface(cITSPerson::kIid, visitor.AsPPVoid()))
            bridge->ListKnownSims(visitor.Get(), knownSims.Get());
    }
    ObjectIds familyIds;
    if (families) families->GetFamilyIds(&familyIds);

    const ObjectIds *const candidates = FirstIdList(*mStackObject);
    if (!candidates) return;
    for (const int16_t id : *candidates) {
        ifaces::cITSNeighbor *const neighbor = neighbors->GetNeighbor(id, 1);
        if (!neighbor) continue;
        const uint32_t personDataId = neighbor->GetPersonDataId();
        const EntryRef entry(new cTSUIPhoneBookEntryNeighbor);
        entry->SetNeighborId(personDataId);
        entry->SetFamilyId(static_cast<uint32_t>(static_cast<int16_t>(neighbor->GetId())));

        auto *const names = As<cIPersonNames>(neighbor->GetPersonData());
        cRZString first;
        cRZString last;
        names->GetFirstName(&first);
        names->GetLastName(&last);
        entry->SetFirstName(first);
        entry->SetLastName(last);
        entry->SetHouseholdName(*ui_text::JoinFullName(&first, &last));

        ifaces::cITSFamily *const family = FindFamilyOf(personDataId, families, familyIds);
        if (family && family->GetHomeLot() != 0 && neighborhood) {
            auto *const lot = As<cITSLotInfo>(neighborhood->GetLot(static_cast<int32_t>(family->GetHomeLot())));
            if (lot) entry->SetExtraText(*static_cast<const cIGZString *>(lot->GetEffectiveBaseName()));
        }
        SetRelationship(*entry.Get(), personDataId, *knownSims.Get());

        if (mEntries.emplace(personDataId, entry).second) mAvailable.push_back(entry);
    }
}

cITSUIPhoneBookEntryNeighbor *cTSWinProcGoOnVacationDialog::FindEntry(uint32_t personDataId)
{
    const auto found = mEntries.find(personDataId);
    return found != mEntries.end() ? found->second.Get() : nullptr;
}

void cTSWinProcGoOnVacationDialog::SortByName(EntryList &entries)
{
    std::sort(entries.begin(), entries.end(), [](const EntryRef &a, const EntryRef &b) {
        return a && b &&
               appinit::LanguageManager()->GetLanguageUtility(0)->Compare(a->GetHouseholdName(), b->GetHouseholdName(),
                                                                          false) < 0;
    });
}

void cTSWinProcGoOnVacationDialog::SortByRelationship(EntryList &entries)
{
    std::sort(entries.begin(), entries.end(),
              [](const EntryRef &a, const EntryRef &b) { return a && b && a->CompareByRelationship(b.Get()) < 0; });
}

void cTSWinProcGoOnVacationDialog::SortBySortValue(EntryList &entries)
{
    std::sort(entries.begin(), entries.end(),
              [](const EntryRef &a, const EntryRef &b) { return a && b && a->CompareBySortValue(b.Get()) < 0; });
}

bool cTSWinProcGoOnVacationDialog::MoveEntry(EntryList &from, EntryList &to, int32_t index)
{
    if (!mWindow || index < 0 || static_cast<uint32_t>(index) >= from.size()) return false;
    if (from[index]) {
        to.push_back(from[index]);
        from.erase(from.begin() + index);
    }
    UpdateLists(kKeepSort, kKeepSort, true);
    return true;
}

// ---- the lists -------------------------------------------------------------------------------------------------------

vacation_ui::ListStyle cTSWinProcGoOnVacationDialog::GetListStyle() const
{
    return {mFont.Get(),
            mRowHeight,
            mScrollbarArrows.Get(),
            mScrollbarContainer.Get(),
            mScrollbarThumb.Get(),
            mColors.mSelectedRow};
}

bool cTSWinProcGoOnVacationDialog::InitListBox(uint32_t id, uint32_t iid, void **out)
{
    return vacation_ui::SetUpListBox(mWindow.Get(), id, GetListStyle(), iid, out);
}

void cTSWinProcGoOnVacationDialog::InitLists()
{
    if (!mWindow) return;
    const auto initList = [this](uint32_t id, cRZAutoRefCount<cITSWinListBox> &list) {
        if (!InitListBox(id, cITSWinListBox::kIid, list.AsPPVoid())) return;
        list->AddColumn(kMarginColumnWidth);
        list->AddColumn(static_cast<uint32_t>(list->AsIGZWin()->GetWidth()) - kNameColumnMargin);
        list->AddColumn(kIconColumnWidth);
        list->AddColumn(kIconColumnWidth);
    };
    initList(kAvailableList, mAvailableList);
    initList(kChosenList, mChosenList);
    initList(kDurationList, mDurationList);
    initList(kDayList, mDayList);
}

void cTSWinProcGoOnVacationDialog::UpdateLists(int32_t availableSort, int32_t chosenSort, bool keepSelection)
{
    if (availableSort != kKeepSort) mAvailableSort = availableSort;
    if (chosenSort != kKeepSort) mChosenSort = chosenSort;
    FindChildAndSetEnabled(mWindow.Get(), kAvailableByName, mAvailableSort == kByName);
    FindChildAndSetEnabled(mWindow.Get(), kAvailableByRelationship, mAvailableSort == kByRelationship);
    FindChildAndSetEnabled(mWindow.Get(), kAvailableBySortValue, mAvailableSort == kBySortValue);
    FindChildAndSetEnabled(mWindow.Get(), kChosenByName, mChosenSort == kByName);
    FindChildAndSetEnabled(mWindow.Get(), kChosenByRelationship, mChosenSort == kByRelationship);
    FindChildAndSetEnabled(mWindow.Get(), kChosenBySortValue, mChosenSort == kBySortValue);

    const auto sort = [this](EntryList &entries, int32_t mode) {
        switch (mode) {
        case kByRelationship: SortByRelationship(entries); break;
        case kBySortValue: SortBySortValue(entries); break;
        default: SortByName(entries); break;
        }
    };
    sort(mAvailable, mAvailableSort);
    sort(mChosen, mChosenSort);
    FillList(mAvailable, mAvailableList.Get(), keepSelection);
    FillList(mChosen, mChosenList.Get(), keepSelection);
    UpdateCost();
}

void cTSWinProcGoOnVacationDialog::FillList(EntryList &entries, cITSWinListBox *list, bool keepSelection)
{
    if (!list) return;
    const uint32_t topRow = list->GetTopRow();
    const int32_t selected = list->GetFirstSelectedRow();
    list->ClearRows(true);
    for (const EntryRef &entry : entries) {
        if (!entry) continue;
        AddRow(list, entry->GetNeighborId());
        AddTextToLastRow(list, entry->GetHouseholdName(), mColors);

        cIGZBuffer *romance = nullptr;
        if (entry->GetUnidentified8E() && mLoveIcon) {
            romance = mLoveIcon.Get();
        } else if (entry->GetUnidentified8F() && mCrushIcon) {
            romance = mCrushIcon.Get();
        }
        AddIconToLastRow(list, romance);

        cIGZBuffer *standing = nullptr;
        if (entry->GetUnidentified8C() && mFriendIcon) {
            standing = mFriendIcon.Get();
        } else if (entry->GetUnidentified8D() && mEnemyIcon) {
            standing = mEnemyIcon.Get();
        }
        AddIconToLastRow(list, standing);
    }
    list->ScrollToRow(topRow);
    if (keepSelection && selected != -1) {
        const uint32_t rows = list->GetRowCount();
        const uint32_t row = static_cast<uint32_t>(selected) < rows ? static_cast<uint32_t>(selected) : rows - 1;
        list->SelectRow(static_cast<int32_t>(row), true, true, false);
    }
    UpdatePortrait();
}

void cTSWinProcGoOnVacationDialog::UpdatePortrait()
{
    if (!mWindow) return;
    const int32_t available = mAvailableList ? mAvailableList->GetFirstSelectedRow() : -1;
    const int32_t chosen = mChosenList ? mChosenList->GetFirstSelectedRow() : -1;
    cITSUIPhoneBookEntryNeighbor *entry = nullptr;
    if (available != -1) {
        entry = mAvailable[available].Get();
    } else if (chosen != -1) {
        entry = mChosen[chosen].Get();
    }
    if (entry) vacation_ui::ShowPortrait(mWindow.Get(), entry->GetNeighborId());
}

// ORIGINAL-BUG: 0x70824d goes round the week until it is back at today, so without a simulator (today is then -1) or for
// a day past 6 it never stops. Here the list ends after the seventh day.
void cTSWinProcGoOnVacationDialog::FillDayList()
{
    const TableText todayText(kVacationTextTable, kTodayText, kVacationTextGroup);
    auto *const simulator = As<ifaces::cTSSimulator>(GetCachedSimulator());
    int32_t day = simulator ? simulator->GetGlobal(kDayOfWeekGlobal) : -1;
    AddRow(mDayList.Get(), static_cast<uint32_t>(day));
    AddTextToLastRow(mDayList.Get(), todayText.AsInterface(), mColors);

    cRZString name;
    for (int32_t i = 1; i < kDaysInWeek; ++i) {
        day = (day + 1) % kDaysInWeek;
        ui_text::GetWeekdayName(static_cast<uint8_t>(day + 1), &name);
        AddRow(mDayList.Get(), static_cast<uint32_t>(day));
        AddTextToLastRow(mDayList.Get(), &name, mColors);
    }
    mDayList->SelectRow(0, true, true, false);
}

void cTSWinProcGoOnVacationDialog::FillDurationList()
{
    const TableText format(kVacationTextTable, kDurationFormatText, kVacationTextGroup);
    const TableText counts(kVacationTextTable, kDurationCountsText, kVacationTextGroup);
    cRZStringVector tokens{nullptr, nullptr, nullptr};
    TokenizeRZString(counts.AsInterface(), nullptr, kCountDelimiter, &tokens);
    for (int32_t i = 0; i < tokens.Count(); ++i) {
        const int32_t days = ParseNumber(tokens.mFirst[i].ToChar());
        cRZString text;
        text.Sprintf(format.ToChar(), days, days - 1);
        AddRow(mDurationList.Get(), static_cast<uint32_t>(days));
        AddTextToLastRow(mDurationList.Get(), &text, mColors);
    }
    tokens.Tidy();
    mDurationList->SelectRow(0, true, true, false);
}

// The price for each traveler falls evenly from the highest, for leaving today, to the lowest, for the last day of the
// list. The Sim who books travels as well.
void cTSWinProcGoOnVacationDialog::UpdateCost()
{
    const float highest = LoadPrice(kHighestPriceText);
    const float lowest = LoadPrice(kLowestPriceText);
    const float dailyDrop = (highest - lowest) / static_cast<float>(mDayList->GetRowCount() - 1);
    const float price = highest - static_cast<float>(mDayList->GetFirstSelectedRow()) * dailyDrop;
    mTotalCost = static_cast<uint32_t>(static_cast<float>(static_cast<uint32_t>(mChosen.size() + 1)) * price);

    const TableText format(kVacationTextTable, kCostFormatText, kVacationTextGroup);
    cRZString text;
    text.Sprintf(format.ToChar(), FormatIntegerLocalized(static_cast<int32_t>(mTotalCost))->ToChar());
    mCostText->SetCaption(&text);
}

// ---- cITSObjectDialog ------------------------------------------------------------------------------------------------

void cTSWinProcGoOnVacationDialog::SetTarget(cTSObject *target)
{
    mState = kIdle;
    mTarget = As<ifaces::cTSObject>(target);
}

cTSObject *cTSWinProcGoOnVacationDialog::GetTarget() { return As<cTSObject>(mTarget); }

void cTSWinProcGoOnVacationDialog::Bind(cITSObjectHandle *object, const void *parameters)
{
    mState = kIdle;
    if (!mTarget || !object) return;
    cITSGlobals *const globals = TSGlobals();
    if (!globals) return;
    if (ifaces::GscObjectTable *const objects = globals->GetObjectTable())
        mStackObject = As<ifaces::cTSObject>(objects->FindObject(object->GetObjectId()));
    for (cRZString &text : mTexts) text.mString.clear();

    ifaces::GscObjectDefTable *const definitions = globals->GetObjectDefTable();
    if (!definitions) return;
    auto *const frame = As<ifaces::cTSTreeStackElem>(object);
    const uint32_t ownerId = As<ifaces::cTSBehavior>(frame->GetOwner())->GetOwner();
    auto *const record = As<cITSObjectSelector>(definitions->FindRecord(ownerId));
    if (!record) return;
    const auto &dialog = *static_cast<const DialogParameters *>(parameters);
    cITSObjectFileRef *source = record->GetSourceFileRef();
    if (dialog.mFlags & DialogParameters::kTextsFromObjectFile) {
        source = record->GetFileRef();
    } else if (dialog.mFlags & DialogParameters::kTextsFromGlobals) {
        source = As<cITSObjectFileRef>(definitions->GetConstantsSegment());
    }
    if (!source) return;

    const uint32_t group = source->GetGroup();
    const uint16_t entries[] = {dialog.mFirstText, dialog.mSecondText, dialog.mThirdText, dialog.mFourthText};
    for (size_t i = 0; i < std::size(entries); ++i)
        mTexts[i].Copy(TableText(kDialogTextTable, entries[i], group).mString);
    for (cRZString &text : mTexts)
        mTarget->ExpandStringTokens(&text, frame->GetStackObjectId(), object, nullptr, nullptr);
}

bool cTSWinProcGoOnVacationDialog::Show()
{
    if (!LoadDialog() || !mWindow || mShowing) {
        mShowing = false;
        return false;
    }
    ServiceQueryHolder windows{};
    windows.QueryWithIdsA();
    auto *const manager = static_cast<ifaces::cIGZWinMgr *>(windows.mObject);
    if (!manager) {
        mShowing = false;
        return false;
    }
    mShowing = true;
    mState = kOpen;
    vacation_ui::CenterInMainWindow(manager, mWindow.Get());
    auto *const toolbar = static_cast<cITSMainToolbar *>(GetCachedSingletonB());
    if (toolbar) toolbar->PushPause();
    OnBeforeModal();
    manager->DoModal(mWindow.Get());
    OnAfterModal();
    if (toolbar) toolbar->PopPause();
    mShowing = false;
    windows.ReleaseObject();
    return true;
}

void cTSWinProcGoOnVacationDialog::Accept()
{
    CancelTrip();
    mState = kClosed;
}

void cTSWinProcGoOnVacationDialog::MarkClosed() { mState = kClosed; }

cRZString &cTSWinProcGoOnVacationDialog::GetName()
{
    static cRZString name;
    return name;
}

// ---- the hooks' adapters ---------------------------------------------------------------------------------------------

using Adapters = cTSWinProcGoOnVacationDialogAdapters;

bool __fastcall Adapters::QueryInterface(Self *self, void *, uint32_t riid, void **ppv)
{
    return self->Self::QueryInterface(riid, ppv);
}
cTSWinProcGoOnVacationDialog *__fastcall Adapters::DeletingDestructor(Self *self, void *, uint32_t flags)
{
    self->cTSWinProcGoOnVacationDialog::~cTSWinProcGoOnVacationDialog(); // not through the table: this is its slot 5
    if (flags & 1) ::operator delete(self, sizeof(Self));
    return self;
}
bool __fastcall Adapters::OnGenMessage5(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message)
{
    return self->Self::OnGenMessage5(window, message);
}
bool __fastcall Adapters::OnGenMessage6(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message)
{
    return self->Self::OnGenMessage6(window, message);
}
bool __fastcall Adapters::OnCommand(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message)
{
    return self->Self::OnCommand(window, message);
}
bool __fastcall Adapters::OnButtonClick(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message)
{
    return self->Self::OnButtonClick(window, message);
}
bool __fastcall Adapters::AcceptTrip(Self *self) { return self->Self::AcceptTrip(); }
bool __fastcall Adapters::CancelTrip(Self *self) { return self->Self::CancelTrip(); }
void __fastcall Adapters::GatherCandidates(Self *self) { self->Self::GatherCandidates(); }
void __fastcall Adapters::SortByName(Self *self, void *, Entries &entries) { self->Self::SortByName(entries); }
void __fastcall Adapters::SortByRelationship(Self *self, void *, Entries &entries)
{
    self->Self::SortByRelationship(entries);
}
void __fastcall Adapters::SortBySortValue(Self *self, void *, Entries &entries) { self->Self::SortBySortValue(entries); }
void __fastcall Adapters::InitLists(Self *self) { self->Self::InitLists(); }
void __fastcall Adapters::UpdateLists(Self *self, void *, int32_t availableSort, int32_t chosenSort, bool keepSelection)
{
    self->Self::UpdateLists(availableSort, chosenSort, keepSelection);
}
bool __fastcall Adapters::MoveEntry(Self *self, void *, Entries &from, Entries &to, int32_t index)
{
    return self->Self::MoveEntry(from, to, index);
}
void __fastcall Adapters::FillList(Self *self, void *, Entries &entries, cITSWinListBox *list, bool keepSelection)
{
    self->Self::FillList(entries, list, keepSelection);
}
void __fastcall Adapters::UpdatePortrait(Self *self) { self->Self::UpdatePortrait(); }
void __fastcall Adapters::FillDayList(Self *self) { self->Self::FillDayList(); }
void __fastcall Adapters::FillDurationList(Self *self) { self->Self::FillDurationList(); }
void __fastcall Adapters::UpdateCost(Self *self) { self->Self::UpdateCost(); }

void __fastcall Adapters::SetTarget(cITSObjectDialog *face, void *, cTSObject *target)
{
    static_cast<Self *>(face)->Self::SetTarget(target);
}
void __fastcall Adapters::Bind(cITSObjectDialog *face, void *, cITSObjectHandle *object, const void *parameters)
{
    static_cast<Self *>(face)->Self::Bind(object, parameters);
}
bool __fastcall Adapters::Show(cITSObjectDialog *face) { return static_cast<Self *>(face)->Self::Show(); }
void __fastcall Adapters::Accept(cITSObjectDialog *face) { static_cast<Self *>(face)->Self::Accept(); }
void __fastcall Adapters::MarkClosed(cITSObjectDialog *face) { static_cast<Self *>(face)->Self::MarkClosed(); }
cRZString *__fastcall Adapters::GetName(cITSObjectDialog *face) { return &static_cast<Self *>(face)->Self::GetName(); }
