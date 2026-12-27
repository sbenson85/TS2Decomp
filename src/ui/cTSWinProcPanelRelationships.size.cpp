// cTSWinProcPanelRelationships (src/ui/cTSWinProcPanelRelationships.h). Built /O1 as the game's.
#include "ui/cTSWinProcPanelRelationships.h"

#include "game/vtable.h"
#include "gz/LoadUIScript.h"
#include "gz/cGZScriptableControlSet.h"
#include "gz/cGZWin.h"
#include "gz/cGZWinMgrW32.h"
#include "gz/cIGZWin.h"
#include "ifaces/cIGZWin.h"
#include "misc/UtilitiesC.h"
#include "misc/UtilitiesD.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters.h"
#include "rz/StaticGetters2.h"
#include "rz/TopCallersA.h"
#include "rz/cRZUnknownList.h"
#include "simantics/cEdithObjectModule.h"
#include "simantics/cTSInteraction.h"
#include "ts/cTSObject.h"
#include "ts/cTSObjectSelector.h"
#include "ui/RelationshipParts.h"
#include "ui/cIGZWinGen.h"
#include "ui/cITSWinProcPOVFamilyTree.h"
#include "ui/cTSMainToolbar.h"
#include "ui/cTSUICommandManager.h"
#include "ui/cTSUICommandTargetWindow.h"
#include "ui/cTSWinProcRelationshipThumbnail.h"

#include <algorithm>
#include <cstring>

#pragma comment(linker, "/alternatename:_cTSWinProcPanelRelationships_Constructor=??0cTSWinProcPanelRelationships@@QAE@XZ")
#pragma comment(linker, "/alternatename:_cTSWinProcPanelRelationships_Destructor=??1cTSWinProcPanelRelationships@@UAE@XZ")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcPanelRelationships_vftable=??_7cTSWinProcPanelRelationships@@6BcRZWinProc4@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcPanelRelationships_grid_vftable=??_7cTSWinProcPanelRelationships@@6BcITSWinProcGrid@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcPanelRelationships_msgtarget_vftable=??_7cTSWinProcPanelRelationships@@6BcIGZMessageTarget@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcPanelRelationships_face_vftable=??_7cTSWinProcPanelRelationships@@6BcITSWinProcUCPSubPanel@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcPanelRelationships_panel_vftable=??_7cTSWinProcPanelRelationships@@6BcITSWinProcPanelRelationships@@@")

namespace {

using Panel = cTSWinProcPanelRelationships;
using Info = cITSUIBridgeRelationshipInfo;

// The interface's message that cTSUIBridge sends when the selected Sim's relationships have changed.
constexpr uint32_t kMsgRelationshipsChanged = 0x3abe8f7f;
constexpr uint32_t kMsgSizeChanged = 0x2c6b2ef8; // a command (WindowMessage::kCommand) for the size listener

constexpr uint32_t kUnknownIid = 1;
constexpr uint32_t kWinProcIid = 0x22e85d8e;

constexpr int32_t kLeastLevel = 5; // of kind 1, for Panel::kLevels

struct FilterButton {
    uint32_t mButton;
    int32_t mFilter;
};
constexpr FilterButton kFilterButtons[] = {{Panel::kHouseholdButton, Panel::kHousehold},
                                           {Panel::kFamilyButton, Panel::kFamily},
                                           {Panel::kFriendsButton, Panel::kFriends},
                                           {Panel::kLevelsButton, Panel::kLevels},
                                           {Panel::kAllButton, Panel::kAll}};

// The parts of the panel's frame while the wants and fears are shown beside it, and while they are not: collapsed and
// expanded, left and right.
constexpr uint32_t kWantsShownFrame[] = {0x10a1, 0x10a3, 0x20a1, 0x20a3};
constexpr uint32_t kWantsHiddenFrame[] = {0x1001, 0x1003, 0x2001, 0x2003};

// Whom an interaction is with: the person data id, 0 for no person or no interaction. The game asks for an object type
// that cITSObjectSelector::IsPortalType is true of.
uint32_t InteractionPartner(cITSInteraction *interaction)
{
    if (!interaction) return 0;
    cITSObject *const object = static_cast<cITSObject *>(interaction->GetGroupObject());
    if (!object || !object->GetObjectInfo() || !object->GetObjectInfo()->IsPortalType()) return 0;
    return static_cast<uint32_t>(object->GetObjectInfo()->GetGUID());
}

bool IsOnLot(cIEdithObjectModule *objects, Info *relationship)
{
    cITSPerson *const person = As<cITSPerson>(objects->FindPersonByGuid(relationship->GetPersonDataId()));
    return person && person->GetSimObject()->IsAvailable();
}

} // namespace

// ---- the orders of the list ------------------------------------------------------------------------------------------

// 0x65e7fc
bool RelationshipsByLevel::operator()(Info *a, Info *b) const { return a && b && a->GetLevel0() > b->GetLevel0(); }

// 0x65e82a
bool RelationshipsByCloseness::operator()(Info *a, Info *b) const
{
    if (!a || !b) return false;
    if (mPerson) {
        for (cITSInteraction *const interaction : {mPerson->GetCurrentInteraction(), mPerson->GetSelectedInteraction()}) {
            const uint32_t partner = InteractionPartner(interaction);
            if (partner == 0) continue;
            if (partner == a->GetPersonDataId()) return true;
            if (partner == b->GetPersonDataId()) return false;
        }
    }
    if (cIEdithObjectModule *const objects = As<cIEdithObjectModule>(TSGlobals()->GetObjectTable())) {
        const bool aIsHere = IsOnLot(objects, a);
        const bool bIsHere = IsOnLot(objects, b);
        if (aIsHere != bIsHere) return aIsHere;
    }
    if (a->GetLifetimeScore() != b->GetLifetimeScore()) return a->GetLifetimeScore() > b->GetLifetimeScore();
    // ORIGINAL-BUG: only the low byte of the comparison is looked at.
    const auto order =
        static_cast<int8_t>(_stricmp(a->GetDescription()->ToChar(), b->GetDescription()->ToChar()));
    if (order != 0) return order < 0;
    return _stricmp(a->GetFirstName()->ToChar(), b->GetFirstName()->ToChar()) < 0;
}

// ---- construction ----------------------------------------------------------------------------------------------------

cTSWinProcPanelRelationships::cTSWinProcPanelRelationships()
{
    mWindowMessages.mIds.insert(kMsgRelationshipsChanged);
}

cTSWinProcPanelRelationships::~cTSWinProcPanelRelationships() noexcept {}

cITSWinProcPanelRelationships *__cdecl cTSWinProcPanelRelationships::Create()
{
    return new cTSWinProcPanelRelationships;
}

uint32_t __cdecl cTSWinProcPanelRelationships::GetClassId() { return kClassId; }

bool cTSWinProcPanelRelationships::QueryInterface(uint32_t riid, void **ppv)
{
    if (!ppv) return false;
    if (riid == cITSWinProcPanelRelationships::kIid) *ppv = static_cast<cITSWinProcPanelRelationships *>(this);
    else if (riid == cITSWinProcUCPSubPanel::kIID) *ppv = static_cast<cITSWinProcUCPSubPanel *>(this);
    else return cTSWinProcGrid::QueryInterface(riid, ppv);
    AddRef();
    return true;
}

// ---- the window ------------------------------------------------------------------------------------------------------

bool cTSWinProcPanelRelationships::OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message)
{
    for (int look = 0; look < 2; ++look) mThumbMarginX[look] = mThumbMarginY[look] = 0;
    mMaxCells[0] = 5;
    mMaxCells[1] = 10;
    mRows[0] = 1;
    mRows[1] = 2;
    SetFlags(kFlagAllowHorizontalResizing, false);
    if (!cTSWinProcGrid::OnGenMessage5(window, message)) return false;
    mWindowMessages.AddNotifications(nullptr, As<cIGZUnknown>(window));
    if (cITSGlobals *const globals = TSGlobals()) mBridge = static_cast<cITSUIBridge *>(globals->GetUIBridge());
    return true;
}

bool cTSWinProcPanelRelationships::OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message)
{
    mWindowMessages.RemoveNotifications(nullptr, As<cIGZUnknown>(window));
    mRelationships.clear();
    if (mDescription) {
        mDescription->AsPopup()->DestroyWindow();
        mDescription = nullptr;
    }
    return cTSWinProcGrid::OnGenMessage6(window, message);
}

bool cTSWinProcPanelRelationships::DoWinProcMessage(ifaces::cIGZWin *window, WindowMessage *message)
{
    if (message->id != kMsgRelationshipsChanged) return cTSWinProcGrid::DoWinProcMessage(window, message);
    if (IsWindowVisibleInHierarchy(As<cIGZWin>(window))) SetFilter(mFilter);
    return true;
}

bool cTSWinProcPanelRelationships::OnCommand(ifaces::cIGZWin *window, WindowMessage *message)
{
    if (message->param1 != relationship_ui::kDescribePerson) return cTSWinProcGrid::OnCommand(window, message);
    ShowDescription(message->param2);
    return true;
}

bool cTSWinProcPanelRelationships::OnGridCommand(ifaces::cIGZWin *window, const WindowMessage *message)
{
    const auto button = static_cast<uint32_t>(message->param2);
    for (const FilterButton &entry : kFilterButtons) {
        if (entry.mButton != button) continue;
        HideDescription();
        SetFilter(entry.mFilter);
        return true;
    }
    if (button != kFamilyTreeButton) return cTSWinProcGrid::OnGridCommand(window, message);
    ShowFamilyTree();
    return true;
}

void cTSWinProcPanelRelationships::OnSizeChanged()
{
    if (mDescription && mDescription->AsPopup()->IsShown()) PlaceDescription();
    if (mSizeListener) SendWindowMessageValues(mSizeListener, WindowMessage::kCommand, kMsgSizeChanged, 0, 0);
}

// ---- the cells -------------------------------------------------------------------------------------------------------

cRZAutoRefCount<cITSWinProcRelationshipThumbnail> cTSWinProcPanelRelationships::ThumbnailOf(const GridCell &cell)
{
    cRZAutoRefCount<cITSWinProcRelationshipThumbnail> thumbnail;
    if (cell.mWinProc) cell.mWinProc->QueryInterface(cITSWinProcRelationshipThumbnail::kIid, thumbnail.AsPPVoid());
    return thumbnail;
}

bool cTSWinProcPanelRelationships::PopulateCell(GridCell *cell, uint32_t index)
{
    if (index >= mRelationships.size()) return false;
    const cRZAutoRefCount<cITSWinProcRelationshipThumbnail> thumbnail = ThumbnailOf(*cell);
    if (!thumbnail) return false;
    thumbnail->SetRelationship(mRelationships[index].Get(), mFilter == kLevels || mFilter == kAll);
    thumbnail->SetSelected(thumbnail->GetId() == mSelectedId);
    return true;
}

bool cTSWinProcPanelRelationships::CreateCell(ifaces::cIGZWin *window, GridCell *cell)
{
    const cRZAutoRefCount<cITSWinProcRelationshipThumbnail> thumbnail(new cTSWinProcRelationshipThumbnail);
    cRZAutoRefCount<cIGZWinProc> procedure;
    if (!thumbnail->QueryInterface(kWinProcIid, procedure.AsPPVoid()) ||
        !LoadUIScript(kCellScript, As<cIGZUnknown>(window), procedure.Get(), nullptr, true))
        return false;
    cell->mWindow = As<ifaces::cIGZWin>(thumbnail->GetWindow());
    thumbnail->QueryInterface(kUnknownIid, cell->mWinProc.AsPPVoid());
    return cell->mWindow && cell->mWinProc;
}

void cTSWinProcPanelRelationships::HideCell(GridCell *cell)
{
    if (cell->mWindow) As<cIGZWin>(cell->mWindow.Get())->Hide();
    if (const auto thumbnail = ThumbnailOf(*cell)) thumbnail->SetRelationship(nullptr, false);
}

// ---- the list --------------------------------------------------------------------------------------------------------

void cTSWinProcPanelRelationships::UpdateFilterButtons(ifaces::cIGZWin *container)
{
    if (!container) return;
    SetWindowEnabled(container, kLevelsButton, mLevelsAvailable);
    for (const FilterButton &entry : kFilterButtons)
        FindChildAndSetEnabled(container, entry.mButton, mFilter == entry.mFilter);
}

bool cTSWinProcPanelRelationships::PassesFilter(Info *relationship) const
{
    if (relationship->IsGhost() || relationship->IsUnknown()) return false;
    switch (mFilter) {
    case kHousehold: return relationship->IsInHousehold();
    case kFamily: return relationship->IsFamily();
    case kFriends:
        return relationship->IsFriend() || relationship->IsBestFriend() ||
               relationship->GetValueRatioB() > relationship_ui::kLeastRatio;
    case kLevels: return relationship->GetLevel1() >= kLeastLevel;
    default: return true;
    }
}

void cTSWinProcPanelRelationships::ListRelationships()
{
    mRelationships.clear();
    if (!mBridge) return;
    const cRZAutoRefCount<cITSPerson> person(mBridge->GetSelectedPerson());
    if (!person) return;
    const cRZAutoRefCount<cRZUnknownList> list(new cRZUnknownList);
    if (!mBridge->ListRelationships(person.Get(), list.Get())) return;
    for (uint32_t i = 0; i < list->Size(); ++i) {
        cRZAutoRefCount<Info> relationship;
        if (list->GetItem(i, Info::kIid, relationship.AsPPVoid()) && PassesFilter(relationship.Get()))
            mRelationships.push_back(relationship);
    }
    using Entry = cRZAutoRefCount<Info>;
    if (mFilter == kLevels) {
        std::sort(mRelationships.begin(), mRelationships.end(),
                  [](const Entry &a, const Entry &b) { return RelationshipsByLevel()(a.Get(), b.Get()); });
    } else {
        const RelationshipsByCloseness closer{person.Get()};
        std::sort(mRelationships.begin(), mRelationships.end(),
                  [&closer](const Entry &a, const Entry &b) { return closer(a.Get(), b.Get()); });
    }
}

void cTSWinProcPanelRelationships::SetFilter(int32_t filter)
{
    mFilter = filter;
    for (const auto &container : mContainerWin) UpdateFilterButtons(container.Get());
    const size_t oldCount = mRelationships.size();
    ListRelationships();
    if (mVisibleCellCount == 0 || mRelationships.size() != oldCount) UpdateLayout();
    else SetPage(mCurrentPage);
    if (mDescription && mDescription->AsPopup()->IsShown()) ShowDescription(mSelectedId);
}

void cTSWinProcPanelRelationships::UnidentifiedPanel4()
{
    HideDescription();
    SetFilter(mFilter);
}

void cTSWinProcPanelRelationships::UnidentifiedPanel13(cITSPerson *person)
{
    const bool available = person && person->IsHuman() && !person->IsToddler() && !person->IsChild();
    if (available == mLevelsAvailable) return;
    mLevelsAvailable = available;
    if (!available && mFilter == kLevels) mFilter = kAll;
    UnidentifiedPanel4();
}

RZUnknownSlot *cTSWinProcPanelRelationships::SetFirst(void *object)
{
    mSizeListener = static_cast<ifaces::cIGZWin *>(object);
    return nullptr; // the caller ignores it
}

void cTSWinProcPanelRelationships::SetWantsShown(uint32_t look)
{
    if (!mWindow) return;
    for (const uint32_t part : kWantsShownFrame) SetChildFlagNotify(mWindow.Get(), part, look, 0);
    for (const uint32_t part : kWantsHiddenFrame) SetChildFlagNotify(mWindow.Get(), part, look ^ 1, 0);
}

// ---- the description -------------------------------------------------------------------------------------------------

// Below the header, as wide as the cells and clear of them.
void cTSWinProcPanelRelationships::PlaceDescription()
{
    cIGZWin *const cells = As<cIGZWin>(mThumbArea[mExpanded].Get());
    cIGZWin *const header = As<cIGZWin>(mHeaderWin[mExpanded].Get());
    if (header && cells) {
        const int32_t left = cells->GetScreenAreaPtr()[0];
        mDescription->AsPopup()->SetAnchorPosition(left, header->GetScreenAreaPtr()[3], cells->GetWidth());
    }
    cIGZWin *const avoided = cells ? cells : As<cIGZWin>(mWindow.Get());
    mDescription->AsPopup()->SetAvoidRect(avoided->GetScreenAreaPtr());
}

void cTSWinProcPanelRelationships::ShowDescription(uint32_t personDataId)
{
    if (!mWindow) return;
    const auto found = std::find_if(mRelationships.begin(), mRelationships.end(), [personDataId](const auto &entry) {
        return entry && entry->GetPersonDataId() == personDataId;
    });
    if (found == mRelationships.end()) {
        mSelectedId = 0;
        if (mDescription) mDescription->AsPopup()->Hide();
        return;
    }
    mSelectedId = personDataId;
    if (!mDescription) {
        mDescription = new cTSWinProcRelationshipDescription;
        if (!mDescription->AsPopup()->LoadWindow()) mDescription = nullptr;
    }
    if (!mDescription) return;
    for (uint32_t i = 0; i < mVisibleCellCount; ++i) {
        if (const auto thumbnail = ThumbnailOf(mCells[i])) thumbnail->SetSelected(thumbnail->GetId() == mSelectedId);
    }
    if (!mDescription->AsPopup()->IsShown()) PlaceDescription();
    mDescription->SetRelationship(found->Get());
    mDescription->AsPopup()->SetParentWindow(As<cIGZUnknown>(mWindow.Get()));
    mDescription->AsPopup()->Show();
}

void cTSWinProcPanelRelationships::HideDescription()
{
    if (!mDescription) return;
    mDescription->AsPopup()->Hide();
    mSelectedId = 0;
    for (uint32_t i = 0; i < mVisibleCellCount; ++i) {
        if (const auto thumbnail = ThumbnailOf(mCells[i])) thumbnail->SetSelected(false);
    }
}

// ---- the family tree -------------------------------------------------------------------------------------------------

void cTSWinProcPanelRelationships::ShowFamilyTree()
{
    if (!mBridge) return;
    const cRZAutoRefCount<cITSPerson> person(mBridge->GetSelectedPerson());
    if (!person) return;
    cRZAutoRefCount<cIGZScriptableControlSet> controls;
    cRZAutoRefCount<cITSWinProcPOVFamilyTree> tree;
    if (!static_cast<uint8_t>(GZCOM()->GetClassObject(cITSWinProcPOVFamilyTree::kClassId,
                                                      cITSWinProcPOVFamilyTree::kIid, tree.AsPPVoid())) ||
        !tree)
        return;
    if (!LoadUIScript(kFamilyTreeScript, nullptr, nullptr, controls.AsOut(), true)) return;
    controls->SetOwnsWindows(false);
    const auto personDataId = static_cast<uint32_t>(person->GetSimObject()->GetObjectInfo()->GetGUID());
    tree->SetView(controls->FindWindowById(kTreeWindow), personDataId);
    cIGZUnknown *const window = controls->GetWindowAt(0);
    if (!window) return;
    cRZAutoRefCount<cIGZWinGen> host;
    if (!window->QueryInterface(cIGZWinGen::kIID, host.AsPPVoid())) return;
    host->SetWinProc(tree->AsWinProc());

    cITSMainToolbar *const toolbar = static_cast<cITSMainToolbar *>(GetCachedSingletonB());
    if (toolbar) toolbar->PushPause();
    if (cIGZWinMgr *const manager = static_cast<cIGZWinMgr *>(GetCachedServiceObjectD())) manager->DoModal(window);
    static_cast<cIGZWin *>(window)->Teardown();
    if (toolbar) toolbar->PopPause();
}

// ---- the game's RVAs -------------------------------------------------------------------------------------------------

using Adapters = cTSWinProcPanelRelationshipsAdapters;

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
bool __fastcall Adapters::DoWinProcMessage(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message)
{
    return self->Self::DoWinProcMessage(window, message);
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
bool __fastcall Adapters::PopulateCell(Self *self, void *, Self::GridCell *cell, uint32_t index)
{
    return self->Self::PopulateCell(cell, index);
}
bool __fastcall Adapters::CreateCell(Self *self, void *, ifaces::cIGZWin *window, Self::GridCell *cell)
{
    return self->Self::CreateCell(window, cell);
}
void __fastcall Adapters::HideCell(Self *self, void *, Self::GridCell *cell) { self->Self::HideCell(cell); }
bool __fastcall Adapters::OnGridCommand(Self *self, void *, ifaces::cIGZWin *window, const WindowMessage *message)
{
    return self->Self::OnGridCommand(window, message);
}
void __fastcall Adapters::OnSizeChanged(Self *self) { self->Self::OnSizeChanged(); }
void __fastcall Adapters::UnidentifiedPanel4(cITSWinProcUCPSubPanel *face)
{
    static_cast<Self *>(face)->Self::UnidentifiedPanel4();
}
void __fastcall Adapters::SetWantsShown(cITSWinProcUCPSubPanel *face, void *, uint32_t look)
{
    static_cast<Self *>(face)->Self::SetWantsShown(look);
}
void __fastcall Adapters::UnidentifiedPanel13(cITSWinProcUCPSubPanel *face, void *, cITSPerson *person)
{
    static_cast<Self *>(face)->Self::UnidentifiedPanel13(person);
}
void __fastcall Adapters::SetFilter(Self *self, void *, int32_t filter) { self->SetFilter(filter); }
void __fastcall Adapters::ShowDescription(Self *self, void *, uint32_t personDataId)
{
    self->ShowDescription(personDataId);
}
void __fastcall Adapters::HideDescription(Self *self) { self->HideDescription(); }
void __fastcall Adapters::ShowFamilyTree(Self *self) { self->ShowFamilyTree(); }
bool __fastcall Adapters::ComesFirstByLevel(const RelationshipsByLevel *order, void *, Info *a, Info *b)
{
    return (*order)(a, b);
}
bool __fastcall Adapters::ComesFirstByCloseness(const RelationshipsByCloseness *order, void *, Info *a, Info *b)
{
    return (*order)(a, b);
}
