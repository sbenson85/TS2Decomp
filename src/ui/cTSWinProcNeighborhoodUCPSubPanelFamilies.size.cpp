// The neighbourhood panel's page of families (src/ui/cTSWinProcNeighborhoodUCPSubPanelFamilies.h). Built /O1 as the game's.
#include "ui/cTSWinProcNeighborhoodUCPSubPanelFamilies.h"
#include "ui/cTSWinProcSendSimsToCollege.h"

#include "game/vtable.h"
#include "gz/cGZMessageServer2.h"
#include "gz/cGZWin.h"
#include "gz/cIGZMessage2Standard.h"
#include "rz/StaticGetters2.h"
#include "rz/cRZString.h"
#include "ts/cITSGameStateController.h"
#include "ts/cTSGameStateControllerParts.h"
#include "ts/cTSNeighborhoodInfo.h"
#include "ts/cTSNeighborhoodManager.h"
#include "ts/cTSUserToolEvictFamily.h"
#include "ui/NeighborhoodDialogParts.h"
#include "ui/NeighborhoodPanelParts.h"
#include "ui/cTSUIServiceManager.h"
#include "ui/cTSWinProcFamilyThumbnail.h"
#include "ui/cTSWinProcLotInfoDialog.h" // cITSUIDialogManager

#pragma comment(linker, "/alternatename:_cTSWinProcNeighborhoodUCPSubPanelFamilies_Constructor=??0cTSWinProcNeighborhoodUCPSubPanelFamilies@@QAE@XZ")
#pragma comment(linker, "/alternatename:_cTSWinProcNeighborhoodUCPSubPanelFamilies_Destructor=??1cTSWinProcNeighborhoodUCPSubPanelFamilies@@UAE@XZ")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcNeighborhoodUCPSubPanelFamilies_vftable=??_7cTSWinProcNeighborhoodUCPSubPanelFamilies@@6BcRZWinProc4@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcNeighborhoodUCPSubPanelFamilies_panel_vftable=??_7cTSWinProcNeighborhoodUCPSubPanelFamilies@@6BcITSWinProcNeighborhoodSubPanel@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcNeighborhoodUCPSubPanelFamilies_face_vftable=??_7cTSWinProcNeighborhoodUCPSubPanelFamilies@@6BcITSWinProcNeighborhoodUCPSubPanelFamilies@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcNeighborhoodUCPSubPanelFamilies_msgtarget_vftable=??_7cTSWinProcNeighborhoodUCPSubPanelFamilies@@6BcIGZMessageTarget2@@@")

using Window = ifaces::cIGZWin;
using Page = cTSWinProcNeighborhoodUCPSubPanelFamilies;

namespace {

constexpr uint32_t kMessageIds[] = {nhood_panel::kMsgPickTool, cTSWinProcFamilyThumbnail::kFamilyClicked,
                                    Page::kMsgFamilyRemoved, gsc::kMsgPutLotIntoCatalog};

// The lots Create-a-Sim is entered through.
constexpr const char *kCreateASimLot = "CAS!";
constexpr const char *kUniversityCreateASimLot = "YACAS!";

constexpr int32_t kAnyCategory = -1;

cIGZMessageServer2 *MessageServer() { return static_cast<cIGZMessageServer2 *>(GetCachedMessageServer()); }

cITSNeighborhoodInfo *CurrentNeighborhood() { return nhood_ui::GameStateController()->GetNeighborhoodInfo(); }

bool IsUniversity(cITSNeighborhoodInfo *neighborhood) { return neighborhood->GetKind() == nhood_ui::kUniversity; }

// Whether the Sims of this neighbourhood have a university to go to.
bool HasUniversity(cITSNeighborhoodInfo *neighborhood)
{
    if (IsUniversity(neighborhood)) return true;
    cITSNeighborhoodManager *const manager = nhood_ui::NeighborhoodManager();
    const char *const prefix = neighborhood->GetFilePrefix()->ToChar();
    return manager && manager->CountNamed(prefix, nhood_ui::kUniversity, kAnyCategory) != 0;
}

} // namespace

// ---- life ------------------------------------------------------------------------------------------------------------

cTSWinProcNeighborhoodUCPSubPanelFamilies::cTSWinProcNeighborhoodUCPSubPanelFamilies() {}

cTSWinProcNeighborhoodUCPSubPanelFamilies::~cTSWinProcNeighborhoodUCPSubPanelFamilies() noexcept {}

cITSWinProcNeighborhoodUCPSubPanelFamilies *__cdecl cTSWinProcNeighborhoodUCPSubPanelFamilies::Create()
{
    return new cTSWinProcNeighborhoodUCPSubPanelFamilies;
}

bool cTSWinProcNeighborhoodUCPSubPanelFamilies::QueryInterface(uint32_t riid, void **ppv)
{
    if (ppv == nullptr) return false;
    if (riid == cITSWinProcNeighborhoodUCPSubPanelFamilies::kIid)
        *ppv = static_cast<cITSWinProcNeighborhoodUCPSubPanelFamilies *>(this);
    else if (riid == cIGZMessageTarget2::kMessageTarget2Iid) *ppv = static_cast<cIGZMessageTarget2 *>(this);
    else return cTSWinProcNeighborhoodSubPanel::QueryInterface(riid, ppv);
    AddRef();
    return true;
}

bool cTSWinProcNeighborhoodUCPSubPanelFamilies::OnGenMessage5(Window *window, WindowMessage *)
{
    for (const uint32_t id : kMessageIds) MessageServer()->AddNotification(this, id);
    if (window == nullptr) return false;
    cRZAutoRefCount<cIGZWinGen> gridWindow;
    window->GetChildInterface(kGridWindow, cIGZWinGen::kIID, gridWindow.AsPPVoid());
    if (gridWindow) {
        mCatalog = new cTSWinProcFamilyCatalog;
        nhood_panel::GiveWinProc(gridWindow.Get(), mCatalog.Get());
    }
    return true;
}

bool cTSWinProcNeighborhoodUCPSubPanelFamilies::OnGenMessage6(Window *, WindowMessage *)
{
    for (const uint32_t id : kMessageIds) MessageServer()->RemoveNotification(this, id);
    mCatalog = nullptr;
    return true;
}

// ---- showing ---------------------------------------------------------------------------------------------------------

void cTSWinProcNeighborhoodUCPSubPanelFamilies::Refresh()
{
    if (mCatalog) mCatalog->AsSubPanel()->Refresh();
}

void cTSWinProcNeighborhoodUCPSubPanelFamilies::SetFamilyToSelect(uint32_t familyId)
{
    if (mCatalog) mCatalog->SetFamilyToSelect(familyId);
}

void cTSWinProcNeighborhoodUCPSubPanelFamilies::SetMoveOutButtonsOn(bool on)
{
    nhood_panel::SetButtonOn(mWindow.Get(), kMoveOutButton, on);
    nhood_panel::SetButtonOn(mWindow.Get(), kMoveStudentsOutButton, on);
}

void cTSWinProcNeighborhoodUCPSubPanelFamilies::SetShown(bool shown)
{
    cITSNeighborhoodInfo *const neighborhood = CurrentNeighborhood();
    const bool isUniversity = IsUniversity(neighborhood);
    if (mWindow) mWindow->SetFlag(cGZWin::kFlagVisible, shown);
    nhood_panel::ShowChild(mWindow.Get(), kNewFamilyButton, !isUniversity);
    nhood_panel::ShowChild(mWindow.Get(), kNewStudentsButton, isUniversity);
    nhood_panel::ShowChild(mWindow.Get(), kMoveOutButton, !isUniversity);
    nhood_panel::ShowChild(mWindow.Get(), kMoveStudentsOutButton, isUniversity);
    nhood_panel::EnableChild(mWindow.Get(), kSendToCollegeButton, HasUniversity(neighborhood));
    if (shown) {
        SetMoveOutButtonsOn(false);
        Refresh();
    } else if (mCatalog) {
        mCatalog->SetFamilyToSelect(cTSWinProcFamilyCatalog::kNoFamily);
        mCatalog->HideDescription();
    }
}

// ---- commands and messages -------------------------------------------------------------------------------------------

bool cTSWinProcNeighborhoodUCPSubPanelFamilies::OnCommand(Window *window, WindowMessage *message)
{
    switch (message->param1) {
    case nhood_panel::kCommandButtonClick: return OnButtonClick(window, message);
    case static_cast<int32_t>(cTSWinProcFamilyCatalog::kSizeChanged):
        if (mWindow && mCatalog) {
            if (Window *const grid = mCatalog->AsSubPanel()->GetWindow()) mWindow->SetWidth(grid->GetRight());
        }
        return true;
    default: return false;
    }
}

void cTSWinProcNeighborhoodUCPSubPanelFamilies::GoToCreateASim()
{
    const auto message = nhood_ui::NewMessage(gsc::kMsgRequestLot);
    message->SetData1(0);
    message->SetData2(cTSWinProcFamilyCatalog::kNoFamily);
    message->SetString(new cRZString(IsUniversity(CurrentNeighborhood()) ? kUniversityCreateASimLot : kCreateASimLot));
    nhood_ui::PostMessage(message);
}

bool cTSWinProcNeighborhoodUCPSubPanelFamilies::OnButtonClick(Window *, WindowMessage *message)
{
    switch (static_cast<uint32_t>(message->param2)) {
    case kNewFamilyButton:
    case kNewStudentsButton:
        GoToCreateASim();
        return true;
    case kMoveOutButton:
    case kMoveStudentsOutButton: {
        const bool isOn = message->param3 != 0;
        SetFamilyToSelect(cTSWinProcFamilyCatalog::kNoFamily);
        Refresh();
        if (cITSMainToolbar *const toolbar = nhood_panel::Toolbar())
            toolbar->SelectTool(isOn ? cTSUserToolEvictFamily::kClassId : nhood_panel::kMoveInTool, nullptr);
        return true;
    }
    case kSendToCollegeButton: {
        auto *const dialogs = static_cast<cITSUIDialogManager *>(GetUIServiceManager()->GetService2());
        const cRZAutoRefCount<cITSWinProcSendSimsToCollege> dialog(dialogs->CreateSendSimsToCollege());
        dialog->ShowModal();
        return true;
    }
    default: return false;
    }
}

bool cTSWinProcNeighborhoodUCPSubPanelFamilies::DoMessage(void *message)
{
    auto *const unknown = static_cast<cIGZUnknown *>(message);
    cRZAutoRefCount<cIGZMessage2Standard> standard;
    if (unknown == nullptr || !unknown->QueryInterface(cIGZMessage2Standard::kIid, standard.AsPPVoid())) return false;
    switch (standard->GetType()) {
    case kMsgFamilyRemoved:
        Refresh();
        return true;
    case nhood_panel::kMsgPickTool:
        SetMoveOutButtonsOn(standard->GetData1() == cTSUserToolEvictFamily::kClassId);
        return false;
    case cTSWinProcFamilyThumbnail::kFamilyClicked:
    case gsc::kMsgPutLotIntoCatalog:
        SetMoveOutButtonsOn(false);
        return true;
    default:
        return false;
    }
}

// ---- The game's RVAs ------------------------------------------------------------------------------------------------

using Adapters = cTSWinProcNeighborhoodUCPSubPanelFamiliesAdapters;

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
void __fastcall Adapters::SetShown(Panel *face, void *, bool shown) { static_cast<Self *>(face)->Self::SetShown(shown); }
void __fastcall Adapters::SetFamilyToSelect(Face *face, void *, uint32_t familyId)
{
    static_cast<Self *>(face)->Self::SetFamilyToSelect(familyId);
}
bool __fastcall Adapters::DoMessage(cIGZMessageTarget2 *face, void *, void *message)
{
    return static_cast<Self *>(face)->Self::DoMessage(message);
}
