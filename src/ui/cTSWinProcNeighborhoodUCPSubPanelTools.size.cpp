// The neighbourhood panel's page of lots (src/ui/cTSWinProcNeighborhoodUCPSubPanelTools.h). Built /O1 as the game's.
#include "ui/cTSWinProcNeighborhoodUCPSubPanelTools.h"

#include "game/vtable.h"
#include "gz/cGZMessageServer2.h"
#include "gz/cIGZMessage2Standard.h"
#include "gz/cIGZWin.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters2.h"
#include "rz/cRZVariant.h"
#include "ts/UserTools.h"
#include "ts/cITSGameStateController.h"
#include "ts/cITSGlobals.h"
#include "ts/cTSNeighborhoodInfo.h"
#include "ts/cTSUserToolBulldozeLot.h"
#include "ts/cTSUserToolMoveLot.h"
#include "ts/cTSUserToolMoveLotToCatalog.h"
#include "ts/cTSUserToolPlaceNewLot.h"
#include "ui/NeighborhoodDialogParts.h"
#include "ui/NeighborhoodPanelParts.h"
#include "ui/cTSUICommandManager.h" // IsWindowVisibleInHierarchy
#include "ui/cTSUserToolHandler.h"

#pragma comment(linker, "/alternatename:_cTSWinProcNeighborhoodUCPSubPanelTools_Constructor=??0cTSWinProcNeighborhoodUCPSubPanelTools@@QAE@XZ")
#pragma comment(linker, "/alternatename:_cTSWinProcNeighborhoodUCPSubPanelTools_Destructor=??1cTSWinProcNeighborhoodUCPSubPanelTools@@UAE@XZ")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcNeighborhoodUCPSubPanelTools_vftable=??_7cTSWinProcNeighborhoodUCPSubPanelTools@@6BcRZWinProc4@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcNeighborhoodUCPSubPanelTools_panel_vftable=??_7cTSWinProcNeighborhoodUCPSubPanelTools@@6BcITSWinProcNeighborhoodSubPanel@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcNeighborhoodUCPSubPanelTools_face_vftable=??_7cTSWinProcNeighborhoodUCPSubPanelTools@@6BcITSWinProcNeighborhoodUCPSubPanelTools@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcNeighborhoodUCPSubPanelTools_msgtarget_vftable=??_7cTSWinProcNeighborhoodUCPSubPanelTools@@6BcIGZMessageTarget2@@@")

using Window = ifaces::cIGZWin;
using Page = cTSWinProcNeighborhoodUCPSubPanelTools;
using Lots = cITSWinProcLotCatalog;

namespace {

constexpr uint32_t kMessageIds[] = {Page::kMsgLotCatalogChanged, Page::kMsgNewLotToolDone, nhood_panel::kMsgPickTool};

cIGZMessageServer2 *MessageServer() { return static_cast<cIGZMessageServer2 *>(GetCachedMessageServer()); }

// Puts the grid into its place in the part's window.
void AttachGrid(Window *page, uint32_t partWindow, cITSWinProcLotCatalog *grid)
{
    cRZAutoRefCount<Window> part;
    page->GetChildInterfaceRecursive(partWindow, cIGZWin::kIid, part.AsPPVoid());
    if (!part) return;
    cRZAutoRefCount<cIGZWinGen> place;
    part->GetChildInterfaceRecursive(Page::kGridWindow, cIGZWinGen::kIID, place.AsPPVoid());
    if (place) nhood_panel::GiveWinProc(place.Get(), grid);
}

// The class of the toolbar's tool; 0 without one.
uint32_t CurrentToolClass()
{
    cITSMainToolbar *const toolbar = nhood_panel::Toolbar();
    cITSUserTool *const tool = toolbar ? toolbar->GetToolHandler()->GetCurrentTool() : nullptr;
    return tool ? tool->UnidentifiedSlot15() : 0;
}

} // namespace

// ---- life ------------------------------------------------------------------------------------------------------------

cTSWinProcNeighborhoodUCPSubPanelTools::cTSWinProcNeighborhoodUCPSubPanelTools() {}

cTSWinProcNeighborhoodUCPSubPanelTools::~cTSWinProcNeighborhoodUCPSubPanelTools() noexcept {}

cITSWinProcNeighborhoodUCPSubPanelTools *__cdecl cTSWinProcNeighborhoodUCPSubPanelTools::Create()
{
    return new cTSWinProcNeighborhoodUCPSubPanelTools;
}

bool cTSWinProcNeighborhoodUCPSubPanelTools::QueryInterface(uint32_t riid, void **ppv)
{
    if (ppv == nullptr) return false;
    if (riid == cITSWinProcNeighborhoodUCPSubPanelTools::kIid)
        *ppv = static_cast<cITSWinProcNeighborhoodUCPSubPanelTools *>(this);
    else if (riid == cIGZMessageTarget2::kMessageTarget2Iid) *ppv = static_cast<cIGZMessageTarget2 *>(this);
    else return cTSWinProcNeighborhoodSubPanel::QueryInterface(riid, ppv);
    AddRef();
    return true;
}

bool cTSWinProcNeighborhoodUCPSubPanelTools::OnGenMessage5(Window *window, WindowMessage *)
{
    if (window == nullptr) return false;
    mCatalog = new cTSWinProcLotCatalog;
    mPermanentCatalog = new cTSWinProcLotCatalog;
    mShownCatalog = mCatalog;
    AttachGrid(window, kLotsWindow, mCatalog.Get());
    AttachGrid(window, kPermanentLotsWindow, mPermanentCatalog.Get());
    if (cIGZMessageServer2 *const server = MessageServer()) {
        for (const uint32_t id : kMessageIds) server->AddNotification(this, id);
    }
    mPart = kLots;
    mList = Lots::kAllLots;
    return true;
}

bool cTSWinProcNeighborhoodUCPSubPanelTools::OnGenMessage6(Window *, WindowMessage *)
{
    if (cIGZMessageServer2 *const server = MessageServer()) {
        for (const uint32_t id : kMessageIds) server->RemoveNotification(this, id);
    }
    mShownCatalog = nullptr;
    mCatalog = nullptr;
    mPermanentCatalog = nullptr;
    return true;
}

// ---- showing ---------------------------------------------------------------------------------------------------------

void cTSWinProcNeighborhoodUCPSubPanelTools::Refresh()
{
    if (mShownCatalog && mWindow) {
        const bool hasOccupied = mShownCatalog->HasLots(Lots::kOccupiedLots);
        const bool hasEmpty = mShownCatalog->HasLots(Lots::kEmptyLots);
        const bool hasPermanent = mShownCatalog->HasLots(Lots::kPermanentLots);
        const bool hasAny = hasOccupied || hasEmpty;
        // Nobody lives in a vacation neighbourhood.
        const bool canListOccupied = hasOccupied && !nhood_ui::GameStateController()->GetNeighborhoodInfo()->IsKind567();
        nhood_panel::EnableChild(mWindow.Get(), kLotsButton, hasAny);
        nhood_panel::EnableChild(mWindow.Get(), kOccupiedLotsButton, canListOccupied);
        nhood_panel::EnableChild(mWindow.Get(), kEmptyLotsButton, hasEmpty);
        nhood_panel::EnableChild(mWindow.Get(), kAllLotsButton, hasAny);
        nhood_panel::EnableChild(mWindow.Get(), kPermanentLotsButton, hasPermanent);
        if (!hasAny) mPart = kNewLots;
        else if ((mList == Lots::kOccupiedLots && !canListOccupied) || (mList == Lots::kEmptyLots && !hasEmpty))
            mList = Lots::kAllLots;
    }
    ShowPart(mPart);
}

void cTSWinProcNeighborhoodUCPSubPanelTools::ShowPart(Part part)
{
    mPart = part;
    if (!mWindow) return;
    Window *const window = mWindow.Get();
    const bool isNew = part == kNewLots || part == kNewBeachLots;
    nhood_panel::SetButtonOn(window, kNewLotsButton, isNew);
    nhood_panel::SetButtonOn(window, kPlainSizesButton, part == kNewLots);
    nhood_panel::SetButtonOn(window, kBeachSizesButton, part == kNewBeachLots);
    nhood_panel::SetButtonOn(window, kLotsButton, part == kLots);
    nhood_panel::SetButtonOn(window, kPermanentLotsButton, part == kPermanentLots);

    nhood_panel::ShowChild(window, kNewLotsControls, isNew);
    nhood_panel::ShowChild(window, kLotsControls, part == kLots);
    nhood_panel::ShowChild(window, kPermanentLotsControls, part == kPermanentLots);
    nhood_panel::ShowChild(window, kNewLotsWindow, isNew);
    nhood_panel::ShowChild(window, kPlainSizes, part == kNewLots);
    nhood_panel::ShowChild(window, kBeachSizes, part == kNewBeachLots);
    nhood_panel::ShowChild(window, kLotsWindow, part == kLots);
    nhood_panel::ShowChild(window, kPermanentLotsWindow, part == kPermanentLots);

    if (part == kLots) {
        ShowList(mList);
    } else if (part == kPermanentLots) {
        ShowList(Lots::kPermanentLots);
    } else {
        ClearSizeButtons();
        SelectTool(nhood_panel::kMoveInTool, nullptr);
    }
    FitWidth();
}

void cTSWinProcNeighborhoodUCPSubPanelTools::ShowList(List list)
{
    mList = list;
    if (!mWindow) return;
    nhood_panel::SetButtonOn(mWindow.Get(), kOccupiedLotsButton, list == Lots::kOccupiedLots);
    nhood_panel::SetButtonOn(mWindow.Get(), kEmptyLotsButton, list == Lots::kEmptyLots);
    nhood_panel::SetButtonOn(mWindow.Get(), kAllLotsButton, list == Lots::kAllLots);
    mShownCatalog = list == Lots::kPermanentLots ? mPermanentCatalog : mCatalog;
    if (mShownCatalog) mShownCatalog->ListLots(list);
}

void cTSWinProcNeighborhoodUCPSubPanelTools::FitWidth()
{
    if (!mWindow) return;
    uint32_t partWindow;
    cITSWinProcLotCatalog *grid = nullptr;
    switch (mPart) {
    case kLots:
        partWindow = kLotsWindow;
        grid = mCatalog.Get();
        break;
    case kNewLots:
        partWindow = kNewLotsWindow;
        break;
    case kPermanentLots:
        partWindow = kPermanentLotsWindow;
        grid = mPermanentCatalog.Get();
        break;
    default:
        return;
    }
    auto *const part = As<Window>(mWindow->GetChildWindowFromIDRecursive(partWindow));
    if (part == nullptr) return;
    if (Window *const gridWindow = grid ? grid->GetWindow() : nullptr) part->SetWidth(gridWindow->GetRight());
    mWindow->SetWidth(part->GetRight());
}

// ---- tools -----------------------------------------------------------------------------------------------------------

void cTSWinProcNeighborhoodUCPSubPanelTools::CheckToolButton(uint32_t toolClass)
{
    nhood_panel::SetButtonOn(mWindow.Get(), kMoveLotButton, toolClass == cTSUserToolMoveLot::kClassId);
    nhood_panel::SetButtonOn(mWindow.Get(), kBulldozeButton, toolClass == cTSUserToolBulldozeLot::kClassId);
    nhood_panel::SetButtonOn(mWindow.Get(), kLotToCatalogButton, toolClass == cTSUserToolMoveLotToCatalog::kClassId);
}

void cTSWinProcNeighborhoodUCPSubPanelTools::CheckSizeButton(uint32_t button)
{
    for (uint32_t each = kFirstSizeButton; each < kSizeButtonsEnd; ++each)
        nhood_panel::SetButtonOn(mWindow.Get(), each, each == button);
}

void cTSWinProcNeighborhoodUCPSubPanelTools::SelectTool(uint32_t toolClass, cIGZUnknown *argument)
{
    if (mWindow) CheckToolButton(toolClass);
    if (cITSMainToolbar *const toolbar = nhood_panel::Toolbar()) toolbar->SelectTool(toolClass, argument);
}

// ---- commands and messages -------------------------------------------------------------------------------------------

bool cTSWinProcNeighborhoodUCPSubPanelTools::OnCommand(Window *window, WindowMessage *message)
{
    switch (message->param1) {
    case nhood_panel::kCommandButtonClick: return OnButtonClick(window, message);
    case static_cast<int32_t>(cTSWinProcLotCatalog::kSizeChanged): FitWidth(); return true;
    default: return false;
    }
}

bool cTSWinProcNeighborhoodUCPSubPanelTools::OnButtonClick(Window *, WindowMessage *message)
{
    const uint32_t button = static_cast<uint32_t>(message->param2);
    if (button >= kFirstSizeButton && button < kSizeButtonsEnd) {
        CheckSizeButton(button);
        const cRZAutoRefCount<cRZVariant> preset(new cRZVariant(button - kFirstSizeButton));
        SelectTool(cTSUserToolPlaceNewLot::kClassId, preset.Get());
        return false;
    }
    switch (button) {
    case kMoveLotButton: SelectTool(cTSUserToolMoveLot::kClassId, nullptr); return true;
    case kBulldozeButton: SelectTool(cTSUserToolBulldozeLot::kClassId, nullptr); return true;
    case kLotToCatalogButton: SelectTool(cTSUserToolMoveLotToCatalog::kClassId, nullptr); return true;
    case kLotsButton: ShowPart(kLots); return true;
    case kNewLotsButton:
    case kPlainSizesButton: ShowPart(kNewLots); return true;
    case kBeachSizesButton: ShowPart(kNewBeachLots); return true;
    case kPermanentLotsButton: ShowPart(kPermanentLots); return true;
    case kOccupiedLotsButton: ShowList(Lots::kOccupiedLots); return true;
    case kEmptyLotsButton: ShowList(Lots::kEmptyLots); return true;
    case kAllLotsButton: ShowList(Lots::kAllLots); return true;
    default: return false;
    }
}

bool cTSWinProcNeighborhoodUCPSubPanelTools::DoMessage(void *message)
{
    auto *const unknown = static_cast<cIGZUnknown *>(message);
    cRZAutoRefCount<cIGZMessage2Standard> standard;
    if (unknown == nullptr || !unknown->QueryInterface(cIGZMessage2Standard::kIid, standard.AsPPVoid())) return false;
    switch (standard->GetType()) {
    case kMsgLotCatalogChanged:
        if (IsWindowVisibleInHierarchy(As<cIGZWin>(mWindow.Get()))) Refresh();
        return true;
    case nhood_panel::kMsgPickTool:
        CheckToolButton(standard->GetData1());
        return true;
    case kMsgNewLotToolDone:
        // Picking another size starts the same tool again.
        if (CurrentToolClass() != cTSUserToolPlaceNewLot::kClassId) ClearSizeButtons();
        return true;
    default:
        return false;
    }
}

// ---- The game's RVAs ------------------------------------------------------------------------------------------------

using Adapters = cTSWinProcNeighborhoodUCPSubPanelToolsAdapters;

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
bool __fastcall Adapters::OnButtonClick(Self *self, void *, Window *window, WindowMessage *message)
{
    return self->Self::OnButtonClick(window, message);
}
void __fastcall Adapters::Refresh(Panel *face) { static_cast<Self *>(face)->Self::Refresh(); }
bool __fastcall Adapters::DoMessage(cIGZMessageTarget2 *face, void *, void *message)
{
    return static_cast<Self *>(face)->Self::DoMessage(message);
}
