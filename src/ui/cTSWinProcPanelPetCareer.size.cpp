// cTSWinProcPanelPetCareer (src/ui/cTSWinProcPanelPetCareer.h). Built /O1 as the game's.
#include "ui/cTSWinProcPanelPetCareer.h"

#include "game/vtable.h"
#include "gz/cGZWin.h"
#include "gz/cIGZCOM.h"
#include "rz/StaticGetters.h"
#include "ui/PanelJobParts.h"
#include "ui/PetPanelParts.h"
#include "ui/cIGZWinGen.h"
#include "ui/cTSUICommandManager.h"

#pragma comment(linker, "/alternatename:_cTSWinProcPanelPetCareer_Constructor=??0cTSWinProcPanelPetCareer@@QAE@XZ")
#pragma comment(linker, "/alternatename:_cTSWinProcPanelPetCareer_Destructor=??1cTSWinProcPanelPetCareer@@UAE@XZ")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcPanelPetCareer_vftable=??_7cTSWinProcPanelPetCareer@@6BcRZWinProc4@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcPanelPetCareer_face_vftable=??_7cTSWinProcPanelPetCareer@@6BcITSWinProcUCPSubPanel@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcPanelPetCareer_panel_vftable=??_7cTSWinProcPanelPetCareer@@6BcITSWinProcPanelPetCareer@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcPanelPetCareer_target_vftable=??_7cTSWinProcPanelPetCareer@@6BcIGZMessageTarget2@@@")

using panel_job::FindDescendant;

namespace {

constexpr uint32_t kMsgCareerChanged = 0x3abe58e6; // what cTSUIBridge sends when the selected pet's job has changed

constexpr uint32_t kDaysId = 0x0c1fc410; // the buttons in kWorkDays follow it
constexpr uint32_t kTodayMark = 0x0c1fc421;
constexpr int32_t kMostPerformance = 100; // and as far below 0

} // namespace

// ---- construction ----------------------------------------------------------------------------------------------------

cTSWinProcPanelPetCareer::cTSWinProcPanelPetCareer()
{
    mWindowMessages.mIds.insert(kMsgCareerChanged);
    mMessageIds.insert(pet_panel::kMsgObjectDeleted);
}

cTSWinProcPanelPetCareer::~cTSWinProcPanelPetCareer() noexcept {}

cITSWinProcPanelPetCareer *__cdecl cTSWinProcPanelPetCareer::Create() { return new cTSWinProcPanelPetCareer; }

uint32_t __cdecl cTSWinProcPanelPetCareer::GetClassId() { return kClassId; }

bool cTSWinProcPanelPetCareer::QueryInterface(uint32_t riid, void **ppv)
{
    if (!ppv) return false;
    if (riid == cITSWinProcPanelPetCareer::kIid) *ppv = static_cast<cITSWinProcPanelPetCareer *>(this);
    else if (riid == pet_panel::kMessageTargetIid) *ppv = static_cast<cIGZMessageTarget2 *>(this);
    else return cTSWinProcUCPSubPanel::QueryInterface(riid, ppv);
    AddRef();
    return true;
}

// ---- the window ------------------------------------------------------------------------------------------------------

bool cTSWinProcPanelPetCareer::OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message)
{
    if (!cTSWinProcUCPSubPanel::OnGenMessage5(window, message) || !PanelWindow()) return false;
    mWindowMessages.AddNotifications(nullptr, As<cIGZUnknown>(window));
    mMessageIds.AddNotifications(this, nullptr);
    AttachPerformanceBar();
    mWorkDays.Attach(FindDescendant(PanelWindow(), kWorkDays), kDaysId, kTodayMark);
    cRZAutoRefCount<cIGZWinGen> gridHost;
    if (PanelWindow()->GetChildInterfaceRecursive(kBehaviorGrid, cIGZWinGen::kIID, gridHost.AsPPVoid())) {
        mBehaviorGrid = new cTSWinProcLearnedBehaviorsGrid;
        mBehaviorGrid->AttachToWindow(As<ifaces::cIGZWinGen>(gridHost.Get()), 0);
    }
    mBehaviorList.Attach(PanelWindowArg(), kBehaviorList);
    return true;
}

void cTSWinProcPanelPetCareer::AttachPerformanceBar()
{
    cRZAutoRefCount<cIGZWinGen> host;
    if (!PanelWindow()->GetChildInterfaceRecursive(kPerformanceBar, cIGZWinGen::kIID, host.AsPPVoid())) return;
    GZCOM()->GetClassObject(cITSWinProcGradientFillBar::kClassId, cITSWinProcGradientFillBar::kIid,
                            mPerformanceBar.AsPPVoid());
    if (!mPerformanceBar) return;
    mPerformanceBar->SetOrientation(cITSWinProcFillBar::kVertical);
    mPerformanceBar->SetStyle(cITSWinProcFillBar::kFromBottom);
    mPerformanceBar->SetMin(-kMostPerformance);
    mPerformanceBar->SetMax(kMostPerformance);
    host->SetWinProc(mPerformanceBar->AsWinProc());
}

bool cTSWinProcPanelPetCareer::OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message)
{
    mWindowMessages.RemoveNotifications(nullptr, As<cIGZUnknown>(window));
    mMessageIds.RemoveNotifications(this, nullptr);
    mPerformanceBar = nullptr;
    mPerson = nullptr;
    return cTSWinProcUCPSubPanel::OnGenMessage6(window, message);
}

bool cTSWinProcPanelPetCareer::DoWinProcMessage(ifaces::cIGZWin *window, WindowMessage *message)
{
    if (message->id != kMsgCareerChanged) return cRZWinProc4::DoWinProcMessage(window, message);
    if (IsWindowVisibleInHierarchy(As<cIGZWin>(window))) ShowPet(false);
    return true;
}

bool cTSWinProcPanelPetCareer::DoMessage(void *message)
{
    return pet_panel::ForgetDeletedPerson(PanelWindow(), message, mPerson);
}

// ---- the pet ---------------------------------------------------------------------------------------------------------

void cTSWinProcPanelPetCareer::UnidentifiedPanel4()
{
    cITSUIBridge *const bridge = pet_panel::UIBridge();
    mPerson = bridge ? bridge->GetSelectedPerson() : nullptr;
    if (mBehaviorGrid) mBehaviorGrid->SetSimAlias(mPerson.Get(), true);
    mBehaviorList.SetPerson(mPerson.Get(), true);
    ShowPet(true);
}
