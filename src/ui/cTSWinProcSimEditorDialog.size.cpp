// cTSWinProcSimEditorDialog (ui/cTSWinProcSimEditorDialog.h). Built /O1 as the game's.
#include "ui/cTSWinProcSimEditorDialog.h"

#include "cas/cITSCASBodyPartSystem.h"
#include "cas/cTSSimOutfitData.h"
#include "gz/cGZWin.h"
#include "gz/cIGZWin.h" // WindowMessage
#include "ifaces/cIGZWin.h"
#include "ts/cTSNeighbor.h"
#include "ts/cTSObject.h"
#include "ui/NeighborLookup.h"
#include "ui/NeighborOutfit.h"
#include "ui/cTSUIWinHandler.h"

#pragma comment(linker, "/alternatename:_cTSWinProcSimEditorDialog_Constructor=??0cTSWinProcSimEditorDialog@@QAE@I@Z")
#pragma comment(linker, "/alternatename:_cTSWinProcSimEditorDialog_Destructor=??1cTSWinProcSimEditorDialog@@UAE@XZ")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcSimEditorDialog_vftable=??_7cTSWinProcSimEditorDialog@@6BcRZUnknown@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcSimEditorDialog_editor_vftable=??_7cTSWinProcSimEditorDialog@@6BcTSUISimEditorBase@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcSimEditorDialog_dialog_vftable=??_7cTSWinProcSimEditorDialog@@6BcTSWinProcBaseDialog@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcSimEditorDialog_objectdialog_vftable=??_7cTSWinProcSimEditorDialog@@6BcITSObjectDialog@@@")

namespace {

using nTSUICAS::cITSUICASComponent;

// StoreOutfit's and SaveSim's outfit jobs, by who wears the outfit.
constexpr uint32_t kStoreHumanLook = 1;
constexpr uint32_t kStorePetLook = 3;

constexpr uint32_t kWholeOutfit = ~0u; // CopyFrom's aspects

} // namespace

cTSWinProcSimEditorDialog::cTSWinProcSimEditorDialog(uint32_t features) : cTSUISimEditorLite(features) {}

cTSWinProcSimEditorDialog::~cTSWinProcSimEditorDialog() noexcept {}

// ---- the neighbour ----

void cTSWinProcSimEditorDialog::Bind(cITSObjectHandle *object, const void *parameters)
{
    cTSWinProcBaseObjectDialog::Bind(object, parameters);
    if (cTSObject *const target = GetTarget()) SetNeighborId(target->GetArgument(0), false);
}

void cTSWinProcSimEditorDialog::SetNeighborId(int32_t neighborId, bool load)
{
    if (mNeighborId == neighborId) return;
    mNeighborId = neighborId;
    if (load) LoadOutfit();
}

bool cTSWinProcSimEditorDialog::LoadOutfit()
{
    const int32_t id = GetNeighborId();
    if (id == 0) return false;
    const cRZAutoRefCount<cITSNeighbor> neighbor(NeighborById(id));
    if (!neighbor) return false;
    cRZAutoRefCount<Outfit> outfit;
    if (!OutfitOfNeighbor(neighbor.Get(), outfit.AsPPVoid())) return false;
    SetOutfit(outfit.Get());
    if (mBody) mBody->SaveSnapshot(static_cast<int32_t>(neighbor->GetPersonDataId()));
    return true;
}

int32_t cTSWinProcSimEditorDialog::CreateSim(uint32_t age, uint32_t gender)
{
    return mNeighborId = cTSUISimEditorLite::CreateSim(age, gender);
}

int32_t cTSWinProcSimEditorDialog::CopySim(int32_t neighborId)
{
    return mNeighborId = cTSUISimEditorLite::CopySim(neighborId);
}

void cTSWinProcSimEditorDialog::SaveEditedSim()
{
    SimEditorData *const edited = GetEditedSim();
    const int32_t id = GetNeighborId();
    if (!edited || id == 0) return;
    SimEditorData neighbor;
    neighbor.SetNeighborById(id);
    if (!neighbor.mOutfit) return;
    neighbor.mOutfit->CopyFrom(edited->mOutfit.Get(), kWholeOutfit);
    const uint32_t job = neighbor.mOutfit->GetSpecies() == nTSCASCore::kSpeciesHuman ? kStoreHumanLook : kStorePetLook;
    if (mBody) SaveSim(&neighbor, job);
    else neighbor.StoreOutfit(true, job);
}

// ---- the window ----

bool cTSWinProcSimEditorDialog::OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message)
{
    if (!cTSWinProcBaseObjectDialog::OnGenMessage5(window, message)) return false;
    Init();
    LoadOutfit();
    DialogWindow()->SetFlag(cGZWin::kFlagTimerWindow, 1); // for DoWinProcMessage's ticks
    AttachSimView();
    CreatePanels();
    mPanels.Init(this);
    return true;
}

bool cTSWinProcSimEditorDialog::OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message)
{
    Shutdown();
    mSimView.Detach();
    mPanels.Clear();
    return cTSWinProcBaseObjectDialog::OnGenMessage6(window, message);
}

bool cTSWinProcSimEditorDialog::AttachSimView()
{
    if (!mSimView.Attach(DialogWindow())) return false;
    mSimView.SetOutfit(mSim.mOutfit.Get(), 0, 0, false);
    return true;
}

void cTSWinProcSimEditorDialog::CreatePanels()
{
    const uint32_t first = GetFirstPanelId();
    const uint32_t last = GetLastPanelId();
    for (uint32_t id = first; id <= last; ++id) {
        cRZAutoRefCount<cITSUICASComponent> panel;
        if (DialogWindow()->GetChildInterfaceRecursive(id, cITSUICASComponent::kIid, panel.AsPPVoid()))
            mPanels.Add(panel.Get());
    }
}

void cTSWinProcSimEditorDialog::OpenPanel(uint32_t id)
{
    const cTSUIWaitCursor wait;
    mPanels.SelectWindow(id);
}

uint32_t cTSWinProcSimEditorDialog::GetOpenPanelId()
{
    cITSUICASComponent *const panel = mPanels.GetActive();
    return panel ? panel->GetWindow()->GetID() : 0;
}

bool cTSWinProcSimEditorDialog::DoWinProcMessage(ifaces::cIGZWin *window, WindowMessage *message)
{
    if (message->id != WindowMessage::kTick) return cRZWinProc4::DoWinProcMessage(window, message);
    mSimView.Update();
    for (int32_t i = 0; i < mPanels.GetCount(); ++i) mPanels.Get(i)->Update(1);
    if (const int32_t changes = GetChanges()) {
        OnEdited(changes);
        ClearChanged();
    }
    return false;
}

void cTSWinProcSimEditorDialog::OnEdited(int32_t) { mSimView.SetOutfit(mSim.mOutfit.Get(), 0, 0, false); }

void cTSWinProcSimEditorDialog::NotifyComponentChange(uint32_t what)
{
    if (cITSUICASComponent *const panel = mPanels.GetActive()) panel->NotifyPanels(what);
}

void cTSWinProcSimEditorDialog::ApplyBodyToModel()
{
    cTSUISimEditorLite::ApplyBodyToModel();
    mSimView.ApplySpeciesSettings();
}

// ---- hooks' entry points ----

namespace {
cTSWinProcSimEditorDialog *Dialog(cTSUISimEditorBase *face) { return static_cast<cTSWinProcSimEditorDialog *>(face); }
cTSWinProcSimEditorDialog *Dialog(cTSWinProcBaseObjectDialog *face)
{
    return static_cast<cTSWinProcSimEditorDialog *>(face);
}
cTSWinProcSimEditorDialog *Dialog(cITSObjectDialog *face) { return static_cast<cTSWinProcSimEditorDialog *>(face); }
} // namespace

using Adapters = cTSWinProcSimEditorDialogAdapters;
bool __fastcall Adapters::LoadOutfit(Self *self) { return self->Self::LoadOutfit(); }
void __fastcall Adapters::SetNeighborId(Self *self, void *, int32_t neighborId, bool load)
{
    self->Self::SetNeighborId(neighborId, load);
}
int32_t __fastcall Adapters::GetNeighborId(Self *self) { return self->Self::GetNeighborId(); }
void __fastcall Adapters::NotifyComponentChange(EditorFace *face, void *, uint32_t what)
{
    Dialog(face)->Self::NotifyComponentChange(what);
}
void __fastcall Adapters::ApplyBodyToModel(EditorFace *face) { Dialog(face)->Self::ApplyBodyToModel(); }
int32_t __fastcall Adapters::CreateSim(EditorFace *face, void *, uint32_t age, uint32_t gender)
{
    return Dialog(face)->Self::CreateSim(age, gender);
}
int32_t __fastcall Adapters::CopySim(EditorFace *face, void *, int32_t neighborId)
{
    return Dialog(face)->Self::CopySim(neighborId);
}
void __fastcall Adapters::SaveEditedSim(EditorFace *face) { Dialog(face)->Self::SaveEditedSim(); }
bool __fastcall Adapters::DoWinProcMessage(DialogFace *face, void *, ifaces::cIGZWin *window, WindowMessage *message)
{
    return Dialog(face)->Self::DoWinProcMessage(window, message);
}
bool __fastcall Adapters::OnGenMessage5(DialogFace *face, void *, ifaces::cIGZWin *window, WindowMessage *message)
{
    return Dialog(face)->Self::OnGenMessage5(window, message);
}
bool __fastcall Adapters::OnGenMessage6(DialogFace *face, void *, ifaces::cIGZWin *window, WindowMessage *message)
{
    return Dialog(face)->Self::OnGenMessage6(window, message);
}
void __fastcall Adapters::Bind(cITSObjectDialog *face, void *, cITSObjectHandle *object, const void *parameters)
{
    Dialog(face)->Self::Bind(object, parameters);
}
