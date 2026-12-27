// cTSWinProcLotCatalog (src/ui/cTSWinProcLotCatalog.h). Built /O1 as the game's.
#include "ui/cTSWinProcLotCatalog.h"

#include "game/vtable.h"
#include "gz/LoadUIScript.h"
#include "gz/cGZWin.h"
#include "gz/cGZMessageServer2.h"
#include "gz/cIGZMessage2Standard.h"
#include "ifaces/cIGZWin.h"
#include "rz/RZMessageServer.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters2.h"
#include "rz/TopCallersA.h"
#include "rz/cRZString.h"
#include "rz/cRZVariant.h"
#include "ts/cITSGameStateController.h"
#include "ts/cITSGlobals.h"
#include "ts/cTSLotInfo.h"
#include "ts/cTSNeighborhood.h"
#include "ts/cTSUserToolPlaceLotFromInventory.h"
#include "ui/NeighborhoodDialogParts.h"
#include "ui/cGZWinMsgBox.h"
#include "ui/cTSMainToolbar.h"
#include "ui/cTSUICommandTargetWindow.h"
#include "ui/cTSUserToolHandler.h"

#pragma comment(linker, "/alternatename:_cTSWinProcLotCatalog_Constructor=??0cTSWinProcLotCatalog@@QAE@XZ")
#pragma comment(linker, "/alternatename:_cTSWinProcLotCatalog_Destructor=??1cTSWinProcLotCatalog@@UAE@XZ")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcLotCatalog_vftable=??_7cTSWinProcLotCatalog@@6BcRZWinProc4@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcLotCatalog_grid_vftable=??_7cTSWinProcLotCatalog@@6BcITSWinProcGrid@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcLotCatalog_msgtarget_vftable=??_7cTSWinProcLotCatalog@@6BcIGZMessageTarget@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcLotCatalog_face_vftable=??_7cTSWinProcLotCatalog@@6BcITSWinProcLotCatalog@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcLotCatalog_msgtarget2_vftable=??_7cTSWinProcLotCatalog@@6BcIGZMessageTarget2@@@")

using namespace nhood_ui; // the kinds of neighbourhoods and lots

namespace {

constexpr uint32_t kUnknownIid = 1;
constexpr uint32_t kWinProcIid = 0x22e85d8e;
constexpr uint32_t kMessageTarget2Iid = 0x452294aa;
constexpr uint32_t kMoveInTool = 0x89628273; // cTSUserToolNeighborhoodMoveIn
constexpr uint32_t kPlaceLotTool = cTSUserToolPlaceLotFromInventory::kClassId;

constexpr uint16_t kTexts = 0x83, kRemoveEmptyLot = 0xf, kRemoveFamilyLotFormat = 0x18; // the format takes the family's name

cITSMainToolbar *Toolbar() { return static_cast<cITSMainToolbar *>(GetCachedSingletonB()); }
cITSLotCatalog *Catalog(cITSGlobals *globals) { return static_cast<cITSLotCatalog *>(globals->GetLotCatalog()); }
cITSNeighborhoodInfo *CurrentNeighborhood() { return GameStateController()->GetNeighborhoodInfo(); }

// The kind of the families (cITSFamily slot 57) that live in this kind of neighbourhood.
uint32_t FamilyKindIn(uint32_t neighborhoodKind)
{
    return neighborhoodKind == kUniversity ? kUniversity : kMainNeighborhood;
}

bool HasSecretSociety(cITSNeighborhood *neighborhood)
{
    if (!neighborhood) return false;
    for (auto *lot = static_cast<cITSLotInfo *>(neighborhood->RewindLots()); lot;
         lot = static_cast<cITSLotInfo *>(neighborhood->NextLot())) {
        if (As<cITSBaseLotInfo>(lot->GetBaseLotInfo())->GetLotType() == kSecretSociety) return true;
    }
    return false;
}

// Whether a lot for this can stand in this kind of neighbourhood.
bool GoesInto(uint32_t neighborhoodKind, uint32_t lotType)
{
    const bool isApartment = lotType == kApartmentBuilding || lotType == kApartment;
    if (neighborhoodKind == kUniversity) return !isApartment;
    if (neighborhoodKind >= kFirstVacation && neighborhoodKind <= kLastVacation && isApartment) return false;
    switch (lotType) {
    case kDormitory:
    case kGreekHouse:
    case kSecretSociety:
    case kHiddenVacationLot:
    case kHobbyLot:
    case kWitchesLot: return false;
    default: return true;
    }
}

} // namespace

// ---- life ------------------------------------------------------------------------------------------------------------

cTSWinProcLotCatalog::cTSWinProcLotCatalog() {}

cTSWinProcLotCatalog::~cTSWinProcLotCatalog() noexcept {}

bool cTSWinProcLotCatalog::QueryInterface(uint32_t riid, void **ppv)
{
    if (!ppv) return false;
    if (riid == cITSWinProcLotCatalog::kIid)
        *ppv = static_cast<cITSWinProcLotCatalog *>(this);
    else if (riid == kMessageTarget2Iid)
        *ppv = static_cast<cIGZMessageTarget2 *>(this);
    else
        return cTSWinProcGrid::QueryInterface(riid, ppv);
    AddRef();
    return true;
}

bool cTSWinProcLotCatalog::OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message)
{
    window->SetFlag(cGZWin::kFlagTimerWindow, 1); // for OnTick
    for (const int expanded : {0, 1}) {
        mThumbMarginX[expanded] = 1;
        mThumbMarginY[expanded] = 1;
    }
    mMaxCells[0] = 4;
    mMaxCells[1] = 8;
    mRows[0] = 1;
    mRows[1] = 2;
    mSelectionChanged = false;
    mMessageIds.insert({kMsgToolChanged, kMsgAllowRemoving});
    mMessageIds.AddNotifications(this, nullptr);
    return cTSWinProcGrid::OnGenMessage5(window, message);
}

bool cTSWinProcLotCatalog::OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message)
{
    mMessageIds.RemoveNotifications(this, nullptr);
    mLots.clear();
    if (mDescription) {
        mDescription->AsPopup()->DestroyWindow();
        mDescription = nullptr;
    }
    return cTSWinProcGrid::OnGenMessage6(window, message);
}

// ---- messages --------------------------------------------------------------------------------------------------------

bool cTSWinProcLotCatalog::OnCommand(ifaces::cIGZWin *window, WindowMessage *message)
{
    if (static_cast<uint32_t>(message->param1) != cTSWinProcLotThumbnail::kLotClicked)
        return cTSWinProcGrid::OnCommand(window, message);
    // The cell's window id is its index.
    if (message->param2 == mSelected) ShowSelection();
    else SelectLot(message->param2);
    ShowDescription(static_cast<uint32_t>(mSelected), message->param3);
    return true;
}

bool cTSWinProcLotCatalog::OnTick(ifaces::cIGZWin *)
{
    if (!mSelectionChanged) return true;
    mSelectionChanged = false;
    if (!HasSelection()) return true;
    cITSMainToolbar *const toolbar = Toolbar();
    if (!toolbar) return true;
    const cRZAutoRefCount<cITSLotCatalogEntry> lot = mLots[mSelected];
    if (!lot) return true;
    cRZString place;
    place.Sprintf("%d;%d", lot->GetIndex(), mListsPermanentLots ? 1 : 0);
    const cRZAutoRefCount<cRZVariant> argument(new cRZVariant(static_cast<const cIGZString &>(place)));
    toolbar->SelectTool(kPlaceLotTool, static_cast<cIGZVariant *>(argument.Get()));
    return true;
}

bool cTSWinProcLotCatalog::DoMessage(void *message)
{
    cRZAutoRefCount<cIGZMessage2Standard> standard;
    if (!static_cast<cIGZUnknown *>(message)->QueryInterface(cIGZMessage2Standard::kIid, standard.AsPPVoid())) return false;
    switch (standard->GetType()) {
    case kMsgAllowRemoving:
        if (standard->HasData1()) EnableRemoveButtons(standard->GetData1() != 1 && !mListsPermanentLots);
        return true;
    case kMsgToolChanged: {
        cITSMainToolbar *const toolbar = Toolbar();
        cITSUserTool *const tool = toolbar ? toolbar->GetToolHandler()->GetCurrentTool() : nullptr;
        // The tool's slot 15 is its class id.
        if (!tool || tool->UnidentifiedSlot15() != kPlaceLotTool) SelectLot(kNoLot);
        return true;
    }
    default:
        return false;
    }
}

// ---- the grid --------------------------------------------------------------------------------------------------------

cRZAutoRefCount<cITSWinProcLotThumbnail> cTSWinProcLotCatalog::ThumbnailOf(const GridCell &cell)
{
    cRZAutoRefCount<cITSWinProcLotThumbnail> thumbnail;
    if (cell.mWinProc) cell.mWinProc->QueryInterface(cITSWinProcLotThumbnail::kIid, thumbnail.AsPPVoid());
    return thumbnail;
}

bool cTSWinProcLotCatalog::PopulateCell(GridCell *cell, uint32_t index)
{
    if (index >= mLots.size()) return false;
    const auto thumbnail = ThumbnailOf(*cell);
    if (!thumbnail) return false;
    thumbnail->SetEntry(mLots[index].Get());
    thumbnail->SetIndex(static_cast<int32_t>(index));
    thumbnail->SetSelected(thumbnail->GetIndex() == mSelected);
    thumbnail->Update();
    return true;
}

bool cTSWinProcLotCatalog::CreateCell(ifaces::cIGZWin *window, GridCell *cell)
{
    const cRZAutoRefCount<cITSWinProcLotThumbnail> thumbnail(new cTSWinProcLotThumbnail);
    cRZAutoRefCount<cIGZWinProc> procedure;
    if (!thumbnail->QueryInterface(kWinProcIid, procedure.AsPPVoid()) ||
        !LoadUIScript(kCellScript, As<cIGZUnknown>(window), procedure.Get(), nullptr, true)) {
        return false;
    }
    cell->mWindow = As<ifaces::cIGZWin>(thumbnail->GetWindow());
    thumbnail->QueryInterface(kUnknownIid, cell->mWinProc.AsPPVoid());
    return cell->mWindow && cell->mWinProc;
}

void cTSWinProcLotCatalog::HideCell(GridCell *cell)
{
    if (cell->mWindow) cell->mWindow->Hide();
    if (const auto thumbnail = ThumbnailOf(*cell)) thumbnail->SetEntry(nullptr);
}

bool cTSWinProcLotCatalog::OnGridCommand(ifaces::cIGZWin *window, const WindowMessage *message)
{
    if (message->param2 != kRemoveLotButton || !HasSelection()) return cTSWinProcGrid::OnGridCommand(window, message);
    RemoveSelectedLot();
    return true;
}

// Removes the selected lot from the catalogue, with the family that lives there, if the player agrees.
void cTSWinProcLotCatalog::RemoveSelectedLot()
{
    cITSLotCatalogEntry *const lot = mLots[mSelected].Get();
    cRZString question;
    if (cITSFamily *const family = lot->GetFamily())
        question.Sprintf(TableText(kTexts, kRemoveFamilyLotFormat).mString.ToChar(), family->GetName()->ToChar());
    else
        question.Copy(TableText(kTexts, kRemoveEmptyLot).mString);
    const cRZString noTitle;
    if (Toolbar()->ShowDialog(&question, &noTitle, cGZWinMsgBox::kStyleYesNo, 0, nullptr) == cGZWinMsgBox::kButtonYes) {
        Catalog(TSGlobals())->RemoveEntry(lot);
        ListLots(mList);
        SelectLot(kNoLot);
    }
    const auto message = NewMessage(kMsgAskedToRemove);
    message->SetData1(kMoveInTool);
    static_cast<cIGZMessageServer2 *>(GetCachedMessageServer())->MessageSend(message.Get());
}

void cTSWinProcLotCatalog::OnSizeChanged()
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

// ---- the lots --------------------------------------------------------------------------------------------------------

void cTSWinProcLotCatalog::ListLots(List list)
{
    HideDescription();
    mList = list;
    SelectLot(kNoLot);
    mListsPermanentLots = list == kPermanentLots;
    mLots.clear();

    cITSLotCatalog *catalog = nullptr;
    uint32_t neighborhoodKind = kMainNeighborhood;
    bool canHaveSociety = false; // one is enough for a university
    if (cITSGlobals *const globals = TSGlobals()) {
        catalog = Catalog(globals);
        neighborhoodKind = CurrentNeighborhood()->GetKind();
        canHaveSociety = neighborhoodKind == kUniversity &&
                         !HasSecretSociety(static_cast<cITSNeighborhood *>(globals->GetNeighborhood()));
    }
    if (catalog) catalog->ScanLotPackages();
    for (uint32_t i = 0; catalog && i < catalog->GetLotCount(mListsPermanentLots); ++i) {
        const cRZAutoRefCount<cITSLotCatalogEntry> lot(catalog->GetLot(mListsPermanentLots, i));
        if (!lot) continue;
        const uint32_t type = lot->GetBaseLotInfo()->GetLotType();
        cITSFamily *const family = lot->GetFamily();
        const bool familyFits = family && family->GetField0C() == FamilyKindIn(neighborhoodKind);
        bool isListed = false;
        switch (list) {
        case kAllLots: isListed = !family || (familyFits && !CurrentNeighborhood()->IsKind567()); break; // no vacation homes
        case kOccupiedLots: isListed = familyFits; break;
        case kEmptyLots: isListed = !family; break;
        case kPermanentLots: isListed = type != kSecretSociety || canHaveSociety; break;
        }
        if (isListed && GoesInto(neighborhoodKind, type)) mLots.push_back(lot);
    }
    UpdateLayout();
}

bool cTSWinProcLotCatalog::IsShown()
{
    return mWindow->IsVisible();
}

bool cTSWinProcLotCatalog::HasLots(List list)
{
    cITSGlobals *const globals = TSGlobals();
    if (!globals) return false;
    cITSLotCatalog *const catalog = Catalog(globals);
    const uint32_t familyKind = FamilyKindIn(CurrentNeighborhood()->GetKind());
    if (!catalog) return false;
    catalog->ScanLotPackages();
    const bool permanent = list == kPermanentLots;
    for (uint32_t i = 0; i < catalog->GetLotCount(permanent); ++i) {
        const cRZAutoRefCount<cITSLotCatalogEntry> lot(catalog->GetLot(permanent, i));
        if (!lot) continue;
        cITSFamily *const family = lot->GetFamily();
        switch (list) {
        case kOccupiedLots:
            if (family && family->GetField0C() == familyKind) return true;
            break;
        case kEmptyLots:
            if (!family) return true;
            break;
        case kAllLots:
        case kPermanentLots: return true;
        }
    }
    return false;
}

void cTSWinProcLotCatalog::SelectLot(int32_t index)
{
    mSelected = index;
    EnableRemoveButtons(HasSelection() && !mListsPermanentLots);
    ShowSelection();
    mSelectionChanged = true;
}

void cTSWinProcLotCatalog::EnableRemoveButtons(bool enabled)
{
    for (const int expanded : {1, 0})
        if (mCornerWin[expanded]) SetWindowEnabled(mCornerWin[expanded].Get(), kRemoveLotButton, enabled);
}

void cTSWinProcLotCatalog::ShowSelection()
{
    for (uint32_t i = 0; i < mVisibleCellCount; ++i)
        if (const auto thumbnail = ThumbnailOf(mCells[i])) thumbnail->SetSelected(thumbnail->GetIndex() == mSelected);
}

// ---- the description -------------------------------------------------------------------------------------------------

void cTSWinProcLotCatalog::ShowDescription(uint32_t index, uint32_t cellIndex)
{
    if (!mWindow) return;
    if (!mDescription) {
        mDescription = new cTSWinProcLotDescription;
        if (!mDescription->AsPopup()->LoadWindow()) mDescription = nullptr;
    }
    if (!mDescription) return;
    cITSWinProcPopup *const popup = mDescription->AsPopup();
    if (index >= mLots.size()) {
        popup->Hide();
        return;
    }
    PlaceDescription();
    popup->SetAvoidRect(mWindow->GetScreenAreaPtr());
    mDescription->SetEntry(mLots[index].Get());
    popup->SetParentWindow(As<cIGZUnknown>(mWindow.Get()));
    if (cellIndex < mVisibleCellCount) popup->RequestShow(mCells[cellIndex].mWindow.Get(), kDescriptionDelayMs);
    else popup->Show();
}

// Puts the popup under the grid's header, as wide as the row of cells.
void cTSWinProcLotCatalog::PlaceDescription()
{
    ifaces::cIGZWin *const cells = mThumbArea[mExpanded].Get();
    ifaces::cIGZWin *const header = mHeaderWin[mExpanded].Get();
    if (!cells || !header) return;
    const int32_t left = cells->GetScreenAreaPtr()[0];
    const auto width = static_cast<uint32_t>(cells->GetWidth());
    const int32_t bottom = header->GetScreenAreaPtr()[3];
    mDescription->AsPopup()->SetAnchorPosition(left, bottom, width);
}

void cTSWinProcLotCatalog::HideDescription()
{
    if (mDescription) mDescription->AsPopup()->Hide();
}

// ---- the panel's page ------------------------------------------------------------------------------------------------

void cTSWinProcLotCatalog::Show()
{
    if (mWindow) mWindow->SetVisible(1);
}

void cTSWinProcLotCatalog::Hide()
{
    if (mWindow) mWindow->Hide();
}

// ---- the game's RVAs -------------------------------------------------------------------------------------------------

using Adapters = cTSWinProcLotCatalogAdapters;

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
void __fastcall Adapters::HideCell(Self *self, void *, Self::GridCell *cell) { self->Self::HideCell(cell); }
bool __fastcall Adapters::OnGridCommand(Self *self, void *, ifaces::cIGZWin *window, const WindowMessage *message)
{
    return self->Self::OnGridCommand(window, message);
}
void __fastcall Adapters::OnSizeChanged(Self *self) { self->Self::OnSizeChanged(); }
void __fastcall Adapters::ListLots(Face *face, void *, Face::List list) { static_cast<Self *>(face)->Self::ListLots(list); }
bool __fastcall Adapters::HasLots(Face *face, void *, Face::List list)
{
    return static_cast<Self *>(face)->Self::HasLots(list);
}
bool __fastcall Adapters::DoMessage(cIGZMessageTarget2 *face, void *, void *message)
{
    return static_cast<Self *>(face)->Self::DoMessage(message);
}
