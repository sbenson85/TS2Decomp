// cTSWinProcPhoneBookDialog (src/ui/cTSWinProcPhoneBookDialog.h).
#include "ui/cTSWinProcPhoneBookDialog.h"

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
#include "ifaces/cTSTreeStackElem.h"
#include "misc/UtilitiesC.h"
#include "rz/MiscHelpersA.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters2.h"
#include "rz/cRZLanguageManager.h"
#include "rz/cRZLanguageUtility.h"
#include "rz/cRZUnknownList.h"
#include "ts/cITSGlobals.h"
#include "ts/cTSLotInfo.h"
#include "ts/cTSObjectFileRef.h"
#include "ts/cTSObjectSelector.h"
#include "ts/cTSPerson.h"
#include "ui/cIGZLegacyImage.h"
#include "ui/cTSMainToolbar.h"
#include "ui/cTSUIPaintingService.h"
#include "ui/cTSUIWinListBox.h"

#include <bit>
#include <algorithm>
#include <iterator>

#pragma comment(linker, "/alternatename:_cTSWinProcPhoneBookDialog_Constructor=??0cTSWinProcPhoneBookDialog@@QAE@XZ")
#pragma comment(linker, "/alternatename:_cTSWinProcPhoneBookDialog_Destructor=??1cTSWinProcPhoneBookDialog@@UAE@XZ")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcPhoneBookDialog_vftable=??_7cTSWinProcPhoneBookDialog@@6BcRZWinProc4@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcPhoneBookDialog_face_vftable=??_7cTSWinProcPhoneBookDialog@@6BcITSWinProcPhoneBookDialog@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcPhoneBookDialog_object_dialog_vftable=??_7cTSWinProcPhoneBookDialog@@6BcITSObjectDialog@@@")

namespace {

using vacation_ui::TableText;
using ObjectIds = cTSWinProcPhoneBookDialog::ObjectIds;

constexpr uint16_t kDialogTextTable = 0x12d; // the dialog primitive's private strings
constexpr uint32_t kFlagEnabled = 2;         // the window's flag for SetFlag

constexpr uint32_t kMarginColumnWidth = 3;
constexpr uint32_t kNameColumnMargin = 0x21; // the width of a list the name column leaves for the others
constexpr uint32_t kIconColumnWidth = 15;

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

// The family that has the Sim as a member, or null.
ifaces::cITSFamily *FindFamilyOf(uint32_t personDataId, ifaces::cITSFamilyManager *families, const ObjectIds &familyIds)
{
    for (const int16_t id : familyIds) {
        ifaces::cITSFamily *const family = families->GetFamily(static_cast<uint32_t>(id));
        if (family && family->HasMemberId(personDataId)) return family;
    }
    return nullptr;
}

// Gives the entry what the Sim is to the caller, from the list of those the latter knows.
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

} // namespace

// ---- construction ----------------------------------------------------------------------------------------------------

cTSWinProcPhoneBookDialog::cTSWinProcPhoneBookDialog() {}

cTSWinProcPhoneBookDialog::~cTSWinProcPhoneBookDialog() noexcept {}

bool cTSWinProcPhoneBookDialog::QueryInterface(uint32_t riid, void **ppv)
{
    if (!ppv) return false;
    if (riid == cITSObjectDialog::kIID) {
        *ppv = static_cast<cITSObjectDialog *>(this);
    } else if (riid == cITSWinProcPhoneBookDialog::kIID) {
        *ppv = static_cast<cITSWinProcPhoneBookDialog *>(this);
    } else {
        return cRZWinProc4::QueryInterface(riid, ppv);
    }
    AddRef();
    return true;
}

// ---- the window's messages -------------------------------------------------------------------------------------------

bool cTSWinProcPhoneBookDialog::DoWinProcMessage(ifaces::cIGZWin *window, WindowMessage *message)
{
    if (message->id == WindowMessage::kKeyDown && message->param1 == kKeyEscape) return CancelChoice();
    if (message->id == WindowMessage::kFocusGained) return true;
    return cRZWinProc4::DoWinProcMessage(window, message);
}

bool cTSWinProcPhoneBookDialog::OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *)
{
    mWindow = window;
    if (!mWindow) return false;
    mWindow->GetChildInterfaceRecursive(kAcceptButton, cIGZWinBtn::kIID, mAcceptBtn.AsPPVoid());
    mWindow->GetChildInterfaceRecursive(kCancelButton, cIGZWinBtn::kIID, mCancelBtn.AsPPVoid());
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
    return true;
}

bool cTSWinProcPhoneBookDialog::OnGenMessage6(ifaces::cIGZWin *, WindowMessage *)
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
    mEntriesById.clear();
    mEntries.clear();
    return true;
}

bool cTSWinProcPhoneBookDialog::OnCommand(ifaces::cIGZWin *window, WindowMessage *message)
{
    return message->param1 == static_cast<int32_t>(kCommandButtonClick) && OnButtonClick(window, message);
}

bool cTSWinProcPhoneBookDialog::OnButtonClick(ifaces::cIGZWin *window, WindowMessage *message)
{
    if (!window) return false;
    switch (message->param2) {
    case kAcceptButton: return AcceptChoice();
    case kCancelButton: return CancelChoice();
    default: return false;
    }
}

// ---- the dialog ------------------------------------------------------------------------------------------------------

bool cTSWinProcPhoneBookDialog::AcceptChoice()
{
    if (!mWindow) return false;
    ServiceCallWithHeld(mWindow.Get(), 1);
    mState = kCommandA;
    return true;
}

bool cTSWinProcPhoneBookDialog::CancelChoice()
{
    if (!mWindow) return false;
    ServiceCallWithHeld(mWindow.Get(), 0);
    mState = kCommandB;
    return true;
}

bool cTSWinProcPhoneBookDialog::OnAfterModal()
{
    if (mWindow) mWindow->Teardown();
    return true;
}

bool cTSWinProcPhoneBookDialog::LoadDialog()
{
    if (!mWindow) vacation_ui::LoadScriptWindow(mScriptInstance, this);
    return static_cast<bool>(mWindow);
}

void cTSWinProcPhoneBookDialog::SetAcceptEnabled(uint32_t enabled)
{
    if (mAcceptBtn) mAcceptBtn->GetWindow()->SetFlag(kFlagEnabled, enabled);
}

// ---- the Sims to choose from -----------------------------------------------------------------------------------------

void cTSWinProcPhoneBookDialog::GatherEntries()
{
    mEntriesById.clear();
    mEntries.clear();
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
        cRZAutoRefCount<cITSPerson> caller;
        if (mTarget->QueryInterface(cITSPerson::kIid, caller.AsPPVoid()))
            bridge->ListKnownSims(caller.Get(), knownSims.Get());
    }
    ObjectIds familyIds;
    if (families) families->GetFamilyIds(&familyIds);

    const ObjectIds *const candidates = GetIdList();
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
        cRZString displayName;
        neighbor->GetDisplayName(&displayName);
        entry->SetHouseholdName(displayName);

        ifaces::cITSFamily *const family = FindFamilyOf(personDataId, families, familyIds);
        if (family && family->GetHomeLot() != 0 && neighborhood) {
            auto *const lot = As<cITSLotInfo>(neighborhood->GetLot(static_cast<int32_t>(family->GetHomeLot())));
            if (lot) entry->SetExtraText(*static_cast<const cIGZString *>(lot->GetEffectiveBaseName()));
        }
        SetRelationship(*entry.Get(), personDataId, *knownSims.Get());

        if (mEntriesById.emplace(personDataId, entry).second) mEntries.push_back(entry);
    }
}

cITSUIPhoneBookEntryNeighbor *cTSWinProcPhoneBookDialog::FindEntry(uint32_t personDataId)
{
    const auto found = mEntriesById.find(personDataId);
    return found != mEntriesById.end() ? found->second.Get() : nullptr;
}

void cTSWinProcPhoneBookDialog::SortByName()
{
    std::sort(mEntries.begin(), mEntries.end(), [](const EntryRef &a, const EntryRef &b) {
        return a && b &&
               appinit::LanguageManager()->GetLanguageUtility(0)->Compare(a->GetHouseholdName(), b->GetHouseholdName(),
                                                                          false) < 0;
    });
}

void cTSWinProcPhoneBookDialog::SortByRelationship()
{
    std::sort(mEntries.begin(), mEntries.end(),
              [](const EntryRef &a, const EntryRef &b) { return a && b && a->CompareByRelationship(b.Get()) < 0; });
}

void cTSWinProcPhoneBookDialog::SortBySortValue()
{
    std::sort(mEntries.begin(), mEntries.end(),
              [](const EntryRef &a, const EntryRef &b) { return a && b && a->CompareBySortValue(b.Get()) < 0; });
}

// ---- what the dialogs share ------------------------------------------------------------------------------------------

ObjectIds *cTSWinProcPhoneBookDialog::GetIdList() const
{
    return static_cast<ObjectIds *>(mStackObject->GetCinematicTarget(0));
}

cRZString cTSWinProcPhoneBookDialog::GetTextOr(size_t index, uint16_t defaultEntry) const
{
    if (mTexts[index].Strlen() != 0) return mTexts[index];
    return TableText(kTextTable, defaultEntry, kTextGroup).mString;
}

bool cTSWinProcPhoneBookDialog::InitListBox(uint32_t id, uint32_t iid, void **out)
{
    const vacation_ui::ListStyle style{mFont.Get(),
                                       mRowHeight,
                                       mScrollbarArrows.Get(),
                                       mScrollbarContainer.Get(),
                                       mScrollbarThumb.Get(),
                                       mColors.mSelectedRow};
    return vacation_ui::SetUpListBox(mWindow.Get(), id, style, iid, out);
}

void cTSWinProcPhoneBookDialog::InitSimList(uint32_t id, cRZAutoRefCount<cITSWinListBox> &list)
{
    if (!InitListBox(id, cITSWinListBox::kIid, list.AsPPVoid())) return;
    list->AddColumn(kMarginColumnWidth);
    list->AddColumn(static_cast<uint32_t>(list->AsIGZWin()->GetWidth()) - kNameColumnMargin);
    list->AddColumn(kIconColumnWidth);
    list->AddColumn(kIconColumnWidth);
}

// A list box keeps a cell's data as a 32-bit word (cITSWinListBox slots 22 and 24), here an object's address.
void cTSWinProcPhoneBookDialog::AddRow(cITSWinListBox *list, const void *cellData, uint32_t rowKey)
{
    const cRZString empty;
    list->AddTextRow(&empty, nullptr, std::bit_cast<uint32_t>(cellData), rowKey);
}

void cTSWinProcPhoneBookDialog::AddTextToLastRow(cITSWinListBox *list, const cIGZString *text,
                                                 const void *cellData) const
{
    list->AddTextCellWithColors(list->GetRowCount() - 1, text, mColors.mText, nullptr,
                                std::bit_cast<uint32_t>(cellData));
}

void cTSWinProcPhoneBookDialog::AddIconToLastRow(cITSWinListBox *list, cIGZBuffer *icon)
{
    if (icon) {
        list->AddImageCell(list->GetRowCount() - 1, icon, 0, true);
    } else {
        const cRZString empty;
        list->AddTextCell(list->GetRowCount() - 1, &empty, nullptr, 0);
    }
}

cIGZBuffer *cTSWinProcPhoneBookDialog::GetRomanceIcon(cITSUIPhoneBookEntryNeighbor &entry) const
{
    if (entry.GetUnidentified8E() && mLoveIcon) return mLoveIcon.Get();
    return entry.GetUnidentified8F() ? mCrushIcon.Get() : nullptr;
}

// ---- cITSObjectDialog ------------------------------------------------------------------------------------------------

void cTSWinProcPhoneBookDialog::SetTarget(cTSObject *target)
{
    mState = kIdle;
    mTarget = As<ifaces::cTSObject>(target);
}

cTSObject *cTSWinProcPhoneBookDialog::GetTarget() { return As<cTSObject>(mTarget); }

void cTSWinProcPhoneBookDialog::Bind(cITSObjectHandle *object, const void *parameters)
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

bool cTSWinProcPhoneBookDialog::Show()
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

void cTSWinProcPhoneBookDialog::Accept()
{
    CancelChoice();
    mState = kClosed;
}

void cTSWinProcPhoneBookDialog::MarkClosed() { mState = kClosed; }

cRZString &cTSWinProcPhoneBookDialog::GetName()
{
    static cRZString name;
    return name;
}

// ---- the hooks' adapters ---------------------------------------------------------------------------------------------

using Adapters = cTSWinProcPhoneBookDialogAdapters;

bool __fastcall Adapters::QueryInterface(Self *self, void *, uint32_t riid, void **ppv)
{
    return self->Self::QueryInterface(riid, ppv);
}
cTSWinProcPhoneBookDialog *__fastcall Adapters::DeletingDestructor(Self *self, void *, uint32_t flags)
{
    self->cTSWinProcPhoneBookDialog::~cTSWinProcPhoneBookDialog(); // not through the table: this is its slot 5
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
bool __fastcall Adapters::AcceptChoice(Self *self) { return self->Self::AcceptChoice(); }
bool __fastcall Adapters::CancelChoice(Self *self) { return self->Self::CancelChoice(); }
void __fastcall Adapters::GatherEntries(Self *self) { self->Self::GatherEntries(); }
void __fastcall Adapters::SortByName(Self *self) { self->Self::SortByName(); }
void __fastcall Adapters::SortByRelationship(Self *self) { self->Self::SortByRelationship(); }
void __fastcall Adapters::SortBySortValue(Self *self) { self->Self::SortBySortValue(); }
cITSUIPhoneBookEntryNeighbor *__fastcall Adapters::FindEntry(Self *self, void *, uint32_t personDataId)
{
    return self->Self::FindEntry(personDataId);
}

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
