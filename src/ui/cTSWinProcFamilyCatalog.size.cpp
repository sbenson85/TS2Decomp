// cTSWinProcFamilyCatalog (src/ui/cTSWinProcFamilyCatalog.h). Built /O1 as the game's.
#include "ui/cTSWinProcFamilyCatalog.h"

#include "game/vtable.h"
#include "gz/LoadUIScript.h"
#include "gz/cGZWin.h"
#include "gz/cIGZMessage2Standard.h"
#include "ifaces/cIGZWin.h"
#include "ifaces/cITSNeighborManager.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters2.h"
#include "rz/TopCallersA.h"
#include "rz/cRZString.h"
#include "rz/cRZVariant.h"
#include "ts/cITSGameStateController.h"
#include "ts/cITSGlobals.h"
#include "ts/cTSFamilyManager.h"
#include "ui/NeighborhoodDialogParts.h"
#include "ui/cGZWinMsgBox.h"
#include "ui/cTSMainToolbar.h"
#include "ui/cTSUICommandTargetWindow.h"
#include "ui/cTSUIPropertyTable.h"

#include <algorithm>

#pragma comment(linker, "/alternatename:_cTSWinProcFamilyCatalog_Constructor=??0cTSWinProcFamilyCatalog@@QAE@XZ")
#pragma comment(linker, "/alternatename:_cTSWinProcFamilyCatalog_Destructor=??1cTSWinProcFamilyCatalog@@UAE@XZ")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcFamilyCatalog_vftable=??_7cTSWinProcFamilyCatalog@@6BcRZWinProc4@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcFamilyCatalog_grid_vftable=??_7cTSWinProcFamilyCatalog@@6BcITSWinProcGrid@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcFamilyCatalog_msgtarget_vftable=??_7cTSWinProcFamilyCatalog@@6BcIGZMessageTarget@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcFamilyCatalog_face_vftable=??_7cTSWinProcFamilyCatalog@@6BcITSWinProcFamilyCatalog@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcFamilyCatalog_panel_vftable=??_7cTSWinProcFamilyCatalog@@6BcITSWinProcNeighborhoodSubPanel@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcFamilyCatalog_msgtarget2_vftable=??_7cTSWinProcFamilyCatalog@@6BcIGZMessageTarget2@@@")

namespace {

using FamilyIds = std::vector<int16_t, GZServiceAllocator<int16_t>>;

constexpr uint32_t kUnknownIid = 1;
constexpr uint32_t kWinProcIid = 0x22e85d8e;
constexpr uint32_t kMoveInTool = 0x89628273; // cTSUserToolNeighborhoodMoveIn; its argument is the family's id
constexpr int kElapsedMs = 4;                // cRZStopwatch's mode

constexpr uint32_t kProperties = 0xadc1d541; // the child window with the catalog's properties
constexpr char kPinnedTimeKey[] = "kPostCASDescriptionTimeout";

struct TextId {
    uint16_t mTable, mEntry;
};
constexpr TextId kRemoveFamilyFormat = {0x83, 0x11}; // takes the family's name
constexpr TextId kRemoveStudentsFormat = {0xc9, 0xf};

// The high word is ignored: 0x5c529a and cGZWinMsgBox read only the low one, which asks for Yes and No.
constexpr uint32_t kRemoveFamilyStyle = 0x1030000 | cGZWinMsgBox::kStyleYesNo;

constexpr uint32_t kAllMembers = 3; // cITSFamily::CountMembers

cITSFamilyManager *Families(cITSGlobals *globals) { return As<cITSFamilyManager>(globals->GetFamilyManager()); }
// The current neighbourhood's info, or null.
cITSNeighborhoodInfo *Neighborhood(cITSGlobals *globals)
{
    return As<cITSGameStateController>(globals->GetGameStateController())->GetNeighborhoodInfo();
}
cITSMainToolbar *Toolbar() { return static_cast<cITSMainToolbar *>(GetCachedSingletonB()); }

} // namespace

// ---- life ------------------------------------------------------------------------------------------------------------

cTSWinProcFamilyCatalog::cTSWinProcFamilyCatalog()
{
    mPinnedTime.Construct(kElapsedMs);
    mMessageIds.insert({kMsgFamilyCreated, kMsgFamiliesChanged, kMsgDescribeFamily});
}

cTSWinProcFamilyCatalog::~cTSWinProcFamilyCatalog() noexcept {}

bool cTSWinProcFamilyCatalog::QueryInterface(uint32_t riid, void **ppv)
{
    if (!ppv) return false;
    if (riid == cITSWinProcFamilyCatalog::kIid)
        *ppv = static_cast<cITSWinProcFamilyCatalog *>(this);
    else if (riid == cITSWinProcNeighborhoodSubPanel::kIid)
        *ppv = static_cast<cITSWinProcNeighborhoodSubPanel *>(this);
    else
        return cTSWinProcGrid::QueryInterface(riid, ppv);
    AddRef();
    return true;
}

bool cTSWinProcFamilyCatalog::OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message)
{
    for (const int expanded : {0, 1}) {
        mThumbMarginX[expanded] = 1;
        mThumbMarginY[expanded] = 1;
    }
    mMaxCells[0] = 4;
    mMaxCells[1] = 8;
    mRows[0] = 1;
    mRows[1] = 2;
    cTSUIPropertyTable properties;
    if (properties.LoadFromChild(As<cIGZWin>(window), kProperties) && properties.Has(kPinnedTimeKey))
        mPinnedMs = properties.GetNumber(kPinnedTimeKey, false);
    if (!cTSWinProcGrid::OnGenMessage5(window, message)) return false;
    mMessageIds.AddNotifications(this, nullptr);
    return true;
}

bool cTSWinProcFamilyCatalog::OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message)
{
    mMessageIds.RemoveNotifications(this, nullptr);
    if (mDescription) {
        mDescription->AsPopup()->DestroyWindow();
        mDescription = nullptr;
    }
    return cTSWinProcGrid::OnGenMessage6(window, message);
}

// ---- messages --------------------------------------------------------------------------------------------------------

bool cTSWinProcFamilyCatalog::OnCommand(ifaces::cIGZWin *window, WindowMessage *message)
{
    if (static_cast<uint32_t>(message->param1) != cTSWinProcFamilyThumbnail::kFamilyClicked)
        return cTSWinProcGrid::OnCommand(window, message);
    // The cell's window id is its index.
    const auto cellIndex = static_cast<uint32_t>(message->param2);
    const auto familyId = static_cast<uint32_t>(message->param3);
    SelectFamily(familyId, false);
    ShowDescription(familyId, cellIndex, false);
    return true;
}

// A pinned description goes back to hiding when the mouse leaves.
bool cTSWinProcFamilyCatalog::OnTick(ifaces::cIGZWin *)
{
    if (mPinnedTime.IsRunning() && mPinnedTime.Elapsed() > mPinnedMs) {
        if (mDescription) mDescription->AsPopup()->SetAutoHide(true);
        mPinnedTime.Stop();
        mPinnedTime.mAccumulated = 0; // 0x1c95dd: the next time starts from nothing
        mWindow->SetFlag(cGZWin::kFlagTimerWindow, 0);
    }
    return true;
}

bool cTSWinProcFamilyCatalog::DoMessage(void *message)
{
    if (!message) return false;
    cRZAutoRefCount<cIGZMessage2Standard> standard;
    if (!static_cast<cIGZUnknown *>(message)->QueryInterface(cIGZMessage2Standard::kIid, standard.AsPPVoid())) return false;
    switch (standard->GetType()) {
    case kMsgFamilyCreated: {
        cITSGlobals *const globals = TSGlobals();
        cITSFamilyManager *const families = globals ? Families(globals) : nullptr;
        if (!families) return true;
        const uint32_t familyId = standard->GetData1();
        if (familyId == kNoFamily) return true;
        Refresh();
        for (const int16_t id : mFamilyIds) {
            cITSFamily *const family = families->GetFamily(id);
            if (family && family->GetFamilyId() == familyId) return SelectFamily(static_cast<uint32_t>(id), true);
        }
        return true;
    }
    case kMsgFamiliesChanged:
        SetFamilyToSelect(kNoFamily);
        Refresh();
        return true;
    case kMsgDescribeFamily:
        if (standard->HasData1() && standard->HasData2()) ShowDescription(standard->GetData2(), standard->GetData1(), true);
        return true;
    default:
        return false;
    }
}

// ---- the grid --------------------------------------------------------------------------------------------------------

cRZAutoRefCount<cITSWinProcFamilyThumbnail> cTSWinProcFamilyCatalog::ThumbnailOf(const GridCell &cell)
{
    cRZAutoRefCount<cITSWinProcFamilyThumbnail> thumbnail;
    if (cell.mWinProc) cell.mWinProc->QueryInterface(cITSWinProcFamilyThumbnail::kIid, thumbnail.AsPPVoid());
    return thumbnail;
}

bool cTSWinProcFamilyCatalog::PopulateCell(GridCell *cell, uint32_t index)
{
    if (index >= mFamilyIds.size()) return false;
    const auto thumbnail = ThumbnailOf(*cell);
    if (!thumbnail) return false;
    thumbnail->SetFamily(static_cast<uint32_t>(mFamilyIds[index]));
    thumbnail->SetSelected(thumbnail->GetFamilyId() == mSelected);
    return true;
}

bool cTSWinProcFamilyCatalog::CreateCell(ifaces::cIGZWin *window, GridCell *cell)
{
    const cRZAutoRefCount<cITSWinProcFamilyThumbnail> thumbnail(new cTSWinProcFamilyThumbnail);
    cRZAutoRefCount<cIGZWinProc> procedure;
    if (!thumbnail->QueryInterface(kWinProcIid, procedure.AsPPVoid()) ||
        !LoadUIScript(cTSWinProcFamilyThumbnail::kScript, As<cIGZUnknown>(window), procedure.Get(), nullptr, true)) {
        return false;
    }
    cell->mWindow = As<ifaces::cIGZWin>(thumbnail->GetWindow());
    thumbnail->QueryInterface(kUnknownIid, cell->mWinProc.AsPPVoid());
    return cell->mWindow && cell->mWinProc;
}

bool cTSWinProcFamilyCatalog::OnGridCommand(ifaces::cIGZWin *window, const WindowMessage *message)
{
    if (message->param2 != kRemoveFamilyButton) return cTSWinProcGrid::OnGridCommand(window, message);
    RemoveSelectedFamily();
    return true;
}

// Removes the selected family and its Sims from the neighbourhood, if the player agrees.
void cTSWinProcFamilyCatalog::RemoveSelectedFamily()
{
    cITSGlobals *const globals = TSGlobals();
    if (!globals) return;
    cITSMainToolbar *const toolbar = Toolbar();
    if (!toolbar) return;
    ifaces::cITSNeighborManager *const neighbors = globals->GetNeighborManager();
    cITSNeighborhood *const neighborhood = globals->GetNeighborhood();
    cITSFamilyManager *const families = Families(globals);
    if (!neighbors || !neighborhood || !families) return;
    cITSFamily *const family = families->GetFamily(static_cast<int32_t>(mSelected));
    if (!family) return;

    const bool students = Neighborhood(globals)->GetKind() == nhood_ui::kUniversity;
    const TextId &format = students ? kRemoveStudentsFormat : kRemoveFamilyFormat;
    cRZString question;
    question.Sprintf(nhood_ui::TableText(format.mTable, format.mEntry).mString.ToChar(), family->GetName()->ToChar());
    const cRZString noTitle;
    if (toolbar->ShowDialog(&question, &noTitle, kRemoveFamilyStyle, 0, nullptr) != cGZWinMsgBox::kButtonYes) return;

    // ORIGINAL-BUG: a member who is no neighbour is never taken out, and the loop (0x5d8a24..0x5d8a5d) does not end.
    while (static_cast<int32_t>(family->CountMembers(kAllMembers)) > 0) {
        if (auto *const member = neighbors->FindNeighborByKey(*family->GetMemberIdSlot(0))) {
            families->RemoveNeighborFromFamily(member, family);
            neighbors->RetireNeighbor(member, 1);
        }
    }
    if (families->RemoveFamily(family) == 0 && mFamilyToSelect == mSelected) SetFamilyToSelect(kNoFamily);
    Refresh();
}

void cTSWinProcFamilyCatalog::OnSizeChanged()
{
    if (mDescription && mDescription->AsPopup()->IsShown()) {
        mDescription->AsPopup()->SetAvoidRect(mWindow->GetScreenAreaPtr());
        PlaceDescription();
    }
    // The window's user data is the window to tell.
    if (mWindow && mWindow->GetUserData()) {
        SendWindowMessageValues(reinterpret_cast<ifaces::cIGZWin *>(mWindow->GetUserData()), WindowMessage::kCommand,
                                kSizeChanged, 0, 0);
    }
}

// ---- the families ----------------------------------------------------------------------------------------------------

// 0x5d7c5a
void cTSWinProcFamilyCatalog::Refresh()
{
    uint32_t chosen = 0;
    if (mFamilyToSelect != kNoFamily) {
        SelectFamily(mFamilyToSelect, true);
        chosen = mFamilyToSelect;
    } else {
        mSelected = kNoFamily;
    }
    EnableRemoveButtons(false);
    ListFamilies();
    UpdateLayout();
    SelectInTool(chosen);
}

void cTSWinProcFamilyCatalog::ListFamilies()
{
    mFamilyIds.clear();
    cITSGlobals *const globals = TSGlobals();
    uint32_t kind = nhood_ui::kMainNeighborhood;
    if (cITSNeighborhoodInfo *const info = Neighborhood(globals)) {
        if (info->GetKind() == nhood_ui::kUniversity) kind = nhood_ui::kUniversity;
    }
    cITSFamilyManager *const families = Families(globals);
    if (!families) return;
    FamilyIds homeless;
    families->GetHomelessFamilyIds(&homeless);
    for (const int16_t id : homeless) {
        cITSFamily *const family = families->GetFamily(id);
        if (family && family->GetField0C() == kind) mFamilyIds.push_back(id);
    }
}

// 0x5d7e6a
bool cTSWinProcFamilyCatalog::SelectFamily(uint32_t familyId, bool scrollTo)
{
    mSelected = familyId;
    if (scrollTo && familyId != 0) {
        const auto found = std::find(mFamilyIds.begin(), mFamilyIds.end(), static_cast<int32_t>(familyId));
        if (found != mFamilyIds.end() && mVisibleCellCount)
            SetPage(static_cast<uint32_t>(found - mFamilyIds.begin()) / mVisibleCellCount);
    } else {
        for (uint32_t i = 0; i < mVisibleCellCount; ++i) {
            if (const auto thumbnail = ThumbnailOf(mCells[i])) thumbnail->SetSelected(thumbnail->GetFamilyId() == mSelected);
        }
    }
    if (mSelected != 0) SelectInTool(mSelected);
    EnableRemoveButtons(mSelected != 0);
    return true;
}

void cTSWinProcFamilyCatalog::SelectInTool(uint32_t familyId)
{
    cITSMainToolbar *const toolbar = Toolbar();
    if (!toolbar) return;
    const cRZAutoRefCount<cRZVariant> argument(new cRZVariant(static_cast<int32_t>(familyId)));
    toolbar->SelectTool(kMoveInTool, static_cast<cIGZVariant *>(argument.Get()));
}

void cTSWinProcFamilyCatalog::EnableRemoveButtons(bool enabled)
{
    for (const int expanded : {1, 0})
        if (mCornerWin[expanded]) SetWindowEnabled(mCornerWin[expanded].Get(), kRemoveFamilyButton, enabled);
}

// ---- the description -------------------------------------------------------------------------------------------------

// 0x5d8395
void cTSWinProcFamilyCatalog::ShowDescription(uint32_t familyId, uint32_t cellIndex, bool pinned)
{
    if (!mWindow) return;
    if (!mDescription) {
        mDescription = new cTSWinProcFamilyDescription;
        if (!mDescription->AsPopup()->LoadWindow()) mDescription = nullptr;
    }
    if (!mDescription) return;
    cITSWinProcPopup *const popup = mDescription->AsPopup();
    cITSGlobals *const globals = TSGlobals();
    cITSFamilyManager *const families = globals ? Families(globals) : nullptr;
    cITSFamily *const family = families ? families->GetFamily(static_cast<int32_t>(familyId)) : nullptr;
    if (!family) {
        popup->Hide();
        return;
    }
    PlaceDescription();
    popup->SetAvoidRect(mWindow->GetScreenAreaPtr());
    mDescription->SetFamily(family);
    popup->SetParentWindow(As<cIGZUnknown>(mWindow.Get()));
    popup->SetAutoHide(!pinned);
    if (cellIndex < mVisibleCellCount && !pinned) {
        popup->RequestShow(mCells[cellIndex].mWindow.Get(), kDescriptionDelayMs);
        return;
    }
    popup->Show();
    if (pinned) {
        mWindow->SetFlag(cGZWin::kFlagTimerWindow, 1); // for OnTick
        mPinnedTime.Start();
    }
}

// Puts the popup under the grid's header, as wide as the row of cells.
void cTSWinProcFamilyCatalog::PlaceDescription()
{
    ifaces::cIGZWin *const cells = mThumbArea[mExpanded].Get();
    ifaces::cIGZWin *const header = mHeaderWin[mExpanded].Get();
    if (!cells || !header) return;
    const int32_t left = cells->GetScreenAreaPtr()[0];
    const auto width = static_cast<uint32_t>(cells->GetWidth());
    const int32_t bottom = header->GetScreenAreaPtr()[3];
    mDescription->AsPopup()->SetAnchorPosition(left, bottom, width);
}

void cTSWinProcFamilyCatalog::HideDescription()
{
    if (mDescription) mDescription->AsPopup()->Hide();
}

// ---- the panel's page ------------------------------------------------------------------------------------------------

void cTSWinProcFamilyCatalog::SetShown(bool shown)
{
    if (!mWindow) return;
    if (shown) {
        mWindow->SetVisible(1);
        Refresh();
    } else {
        mWindow->Hide();
    }
}

bool cTSWinProcFamilyCatalog::IsShown() { return mWindow->IsVisible(); }

// ---- the game's RVAs -------------------------------------------------------------------------------------------------

using Adapters = cTSWinProcFamilyCatalogAdapters;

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
bool __fastcall Adapters::OnTick(Self *self, void *, ifaces::cIGZWin *window) { return self->Self::OnTick(window); }
bool __fastcall Adapters::PopulateCell(Self *self, void *, Self::GridCell *cell, uint32_t index)
{
    return self->Self::PopulateCell(cell, index);
}
bool __fastcall Adapters::CreateCell(Self *self, void *, ifaces::cIGZWin *window, Self::GridCell *cell)
{
    return self->Self::CreateCell(window, cell);
}
bool __fastcall Adapters::OnGridCommand(Self *self, void *, ifaces::cIGZWin *window, const WindowMessage *message)
{
    return self->Self::OnGridCommand(window, message);
}
void __fastcall Adapters::OnSizeChanged(Self *self) { self->Self::OnSizeChanged(); }
Adapters::Panel *__fastcall Adapters::AsSubPanel(cITSWinProcFamilyCatalog *face)
{
    return static_cast<Self *>(face)->Self::AsSubPanel();
}
void __fastcall Adapters::HideDescription(cITSWinProcFamilyCatalog *face)
{
    static_cast<Self *>(face)->Self::HideDescription();
}
void __fastcall Adapters::Refresh(Panel *face) { static_cast<Self *>(face)->Self::Refresh(); }
ifaces::cIGZWin *__fastcall Adapters::GetWindow(Panel *face) { return static_cast<Self *>(face)->Self::GetWindow(); }
void __fastcall Adapters::SetShown(Panel *face, void *, bool shown) { static_cast<Self *>(face)->Self::SetShown(shown); }
bool __fastcall Adapters::IsShown(Panel *face) { return static_cast<Self *>(face)->Self::IsShown(); }
bool __fastcall Adapters::DoMessage(cIGZMessageTarget2 *face, void *, void *message)
{
    return static_cast<Self *>(face)->Self::DoMessage(message);
}
bool __fastcall Adapters::SelectFamily(Self *self, void *, uint32_t familyId, bool scrollTo)
{
    return self->SelectFamily(familyId, scrollTo);
}
void __fastcall Adapters::ShowDescription(Self *self, void *, uint32_t familyId, uint32_t cellIndex, bool pinned)
{
    self->ShowDescription(familyId, cellIndex, pinned);
}
