// cTSWinProcInventoryPanelBase (src/ui/cTSWinProcInventoryPanelBase.h).
#include "ui/cTSWinProcInventoryPanelBase.h"

#include "game/vtable.h"
#include "ifaces/GscObjectTable.h"
#include "ifaces/cIGZWin.h"
#include "misc/UtilitiesD.h" // FindChildAndSetEnabled
#include "rz/Singleton_20ddfb.h"
#include "rz/TopCallersA.h" // SetWindowEnabled
#include "ts/cITSGlobals.h"
#include "ts/cTSInventory.h"
#include "ts/cTSPerson.h"
#include "ts/cTSWantSimulator.h"
#include "ui/cTSUICommandManager.h" // IsWindowVisibleInHierarchy

#include <vector>

#pragma comment(linker, "/alternatename:_ts2_cTSWinProcInventoryPanelBase_vftable=??_7cTSWinProcInventoryPanelBase@@6BcRZWinProc4@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcInventoryPanelBase_grid_vftable=??_7cTSWinProcInventoryPanelBase@@6BcITSWinProcGrid@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcInventoryPanelBase_msgtarget_vftable=??_7cTSWinProcInventoryPanelBase@@6BcIGZMessageTarget@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcInventoryPanelBase_catalog_vftable=??_7cTSWinProcInventoryPanelBase@@6B@")
#pragma comment(linker, "/alternatename:_cTSWinProcInventoryPanelBase_Constructor=??0cTSWinProcInventoryPanelBase@@QAE@PAVcITSWinProcPanelRewards@@@Z")
#pragma comment(linker, "/alternatename:_cTSWinProcInventoryPanelBase_Destructor=??1cTSWinProcInventoryPanelBase@@UAE@XZ")

namespace {

constexpr uint32_t kWindowIid = 0x22ba0121;
constexpr uint32_t kFlagVisible = 1; // cIGZWin::SetFlag

} // namespace

cTSWinProcInventoryPanelBase::cTSWinProcInventoryPanelBase(cITSWinProcPanelRewards *panel) : mPanel(panel)
{
    mNotifications.mIds.insert(kMsgLayoutChanged);
    SetFlags(kFlagAllowHorizontalResizing, false);
}

cTSWinProcInventoryPanelBase::~cTSWinProcInventoryPanelBase() noexcept {}

bool cTSWinProcInventoryPanelBase::QueryInterface(uint32_t riid, void **ppv)
{
    if (!ppv) return false;
    if (riid != cITSWinProcRewardsCatalog::kIID && riid != kUnidentifiedCatalogIID)
        return cTSWinProcGrid2::QueryInterface(riid, ppv);
    *ppv = static_cast<cITSWinProcRewardsCatalog *>(this);
    AddRef();
    return true;
}

bool cTSWinProcInventoryPanelBase::DoWinProcMessage(ifaces::cIGZWin *window, WindowMessage *message)
{
    if (IsWindowVisibleInHierarchy(As<cIGZWin>(window)) && message->id == kMsgLayoutChanged) {
        UpdateLayout();
        return true;
    }
    return cTSWinProcGrid2::DoWinProcMessage(window, message);
}

bool cTSWinProcInventoryPanelBase::OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message)
{
    if (!cTSWinProcGrid2::OnGenMessage5(window, message)) return false;
    mNotifications.AddNotifications(nullptr, As<cIGZUnknown>(window));
    return true;
}

bool cTSWinProcInventoryPanelBase::OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message)
{
    mNotifications.RemoveNotifications(nullptr, As<cIGZUnknown>(window));
    return cTSWinProcGrid2::OnGenMessage6(window, message);
}

void cTSWinProcInventoryPanelBase::OnSizeChanged() { mPanel->RefreshModeControls(); }

cITSPerson *cTSWinProcInventoryPanelBase::GetPerson()
{
    auto *const object = static_cast<cIGZUnknown *>(TSGlobals()->GetObjectTable()->FindObject(mPersonId));
    cRZAutoRefCount<cITSPerson> person;
    if (!object || !object->QueryInterface(cITSPerson::kIid, person.AsPPVoid())) return nullptr;
    return person.Get(); // the object table keeps it
}

cITSInventory *cTSWinProcInventoryPanelBase::GetInventory()
{
    const cRZAutoRefCount<cITSPerson> person(GetPerson());
    return person ? As<cITSInventory>(person->GetSimInventory()) : nullptr;
}

void cTSWinProcInventoryPanelBase::RecheckWants()
{
    if (!TSGlobals() || !TSGlobals()->GetWantFearService() || !TSGlobals()->GetObjectTable()) return;
    cITSWantSimulator *const wants = TSGlobals()->GetWantFearService();
    for (cITSPerson *person : *static_cast<std::vector<cITSPerson *> *>(TSGlobals()->GetObjectTable()->GetPersonsVector())) {
        if (person) wants->RecheckWants(static_cast<int16_t>(person->GetSimRow()));
    }
}

uint16_t cTSWinProcInventoryPanelBase::LoadItemObject(cITSPerson *person, uint32_t recordId)
{
    return person ? static_cast<uint16_t>(person->LoadFromSimInventory(static_cast<int32_t>(recordId))) : uint16_t{0};
}

void cTSWinProcInventoryPanelBase::UpdateButtons()
{
    if (!mWindow) return;
    UpdateUseButton(kCollapsedControls);
    UpdateUseButton(kExpandedControls);
}

// ORIGINAL-BUG: the expanded controls' button has another id (0x200a, as cTSWinProcInventoryNew's 0x66ea35 knows), so there
// is none here to find and it stays as it was.
void cTSWinProcInventoryPanelBase::UpdateUseButton(uint32_t controls)
{
    cRZAutoRefCount<ifaces::cIGZWin> half;
    if (!mWindow->GetChildInterface(controls, kWindowIid, half.AsPPVoid())) return;
    SetWindowEnabled(half.Get(), kUseButton, mItemsEnabled && !mSelectedIds.empty());
    FindChildAndSetEnabled(half.Get(), kUseButton, false);
}

void cTSWinProcInventoryPanelBase::UpdateLayout()
{
    if (mWindow) cTSWinProcGrid2::UpdateLayout();
}

void cTSWinProcInventoryPanelBase::SetVisible(bool visible)
{
    if (mWindow) mWindow->SetFlag(kFlagVisible, visible);
    if (visible) UpdateLayout();
}

// ---- the hooks' adapters ---------------------------------------------------------------------------------------------

using Adapters = cTSWinProcInventoryPanelBaseAdapters;

bool __fastcall Adapters::QueryInterface(Self *self, void *, uint32_t riid, void **ppv)
{
    return self->Self::QueryInterface(riid, ppv);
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
void __fastcall Adapters::OnSizeChanged(Self *self) { self->Self::OnSizeChanged(); }
void __fastcall Adapters::SetItemsEnabled(Self *self, void *, bool enabled) { self->Self::SetItemsEnabled(enabled); }
bool __fastcall Adapters::IsEmpty(Self *self) { return self->Self::IsEmpty(); }
int16_t __fastcall Adapters::GetPersonId(Self *self) { return self->Self::GetPersonId(); }
void __fastcall Adapters::SetPersonId(Self *self, void *, int16_t personId) { self->Self::SetPersonId(personId); }
cITSPerson *__fastcall Adapters::GetPerson(Self *self) { return self->Self::GetPerson(); }
cITSInventory *__fastcall Adapters::GetInventory(Self *self) { return self->Self::GetInventory(); }
bool __fastcall Adapters::IsItemLocked(Self *self, void *, uint32_t index) { return self->Self::IsItemLocked(index); }
bool __fastcall Adapters::IsItemUsable(Self *self, void *, uint32_t index) { return self->Self::IsItemUsable(index); }
void __fastcall Adapters::RecheckWants(Self *self) { self->Self::RecheckWants(); }
uint32_t __fastcall Adapters::LoadItemObject(Self *self, void *, cITSPerson *person, uint32_t recordId)
{
    return self->Self::LoadItemObject(person, recordId); // the whole eax, as the original widens it
}
