// The dialog that changes a pet's looks (src/ui/cTSWinProcPetVanityDialog.h). Built /O1 as the game's.
#include "ui/cTSWinProcPetVanityDialog.h"

#include "game/vtable.h"
#include "ifaces/cITSFamilyManager.h"
#include "rz/Singleton_20ddfb.h"
#include "ts/cITSGlobals.h"
#include "ts/cTSFamily.h"
#include "ts/cTSNeighbor.h"
#include "ui/ClothingDialogShared.h" // kPersonDataFamily
#include "ui/NeighborLookup.h"
#include "ui/cITSUICASComponentOverlays.h"
#include "ui/cTSUIWinHandler.h"

#pragma comment(linker, "/alternatename:_ts2_cTSWinProcPetVanityDialog_vftable=??_7cTSWinProcPetVanityDialog@@6BcRZUnknown@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcPetVanityDialog_editor_vftable=??_7cTSWinProcPetVanityDialog@@6BcTSUISimEditorBase@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcPetVanityDialog_dialog_vftable=??_7cTSWinProcPetVanityDialog@@6BcTSWinProcBaseDialog@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcPetVanityDialog_objectdialog_vftable=??_7cTSWinProcPetVanityDialog@@6BcITSObjectDialog@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcPetVanityDialog_face_vftable=??_7cTSWinProcPetVanityDialog@@6B@")

using nTSUICAS::cITSUICASComponent;
using nTSUICAS::cITSUICASComponentOverlays;
using namespace pet_editor;

cITSWinProcPetVanityDialog *__cdecl cTSWinProcPetVanityDialog::Create() { return new cTSWinProcPetVanityDialog; }

cTSWinProcPetVanityDialog::cTSWinProcPetVanityDialog() : cTSWinProcSimEditorDialog(kFeatureBodyParts) {}
cTSWinProcPetVanityDialog::~cTSWinProcPetVanityDialog() noexcept = default;

bool cTSWinProcPetVanityDialog::QueryInterface(uint32_t riid, void **ppv)
{
    if (ppv == nullptr) return false;
    if (riid != cITSWinProcPetVanityDialog::kIid) return cTSWinProcSimEditorDialog::QueryInterface(riid, ppv);
    *ppv = static_cast<cITSWinProcPetVanityDialog *>(this);
    AddRef();
    return true;
}

bool cTSWinProcPetVanityDialog::OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message)
{
    if (!cTSWinProcSimEditorDialog::OnGenMessage5(window, message)) return false;
    OfferBoughtOverlays();
    OpenPanel(kHeadPanel);
    UpdateButtons();
    return true;
}

void cTSWinProcPetVanityDialog::OfferBoughtOverlays()
{
    cITSUICASComponent *const panel = GetPanel(kOverlayPanel);
    if (!panel) return;
    cRZAutoRefCount<cITSUICASComponentOverlays> overlays;
    panel->QueryInterface(cITSUICASComponentOverlays::kIid, overlays.AsPPVoid());
    const int32_t petId = GetNeighborId();
    if (!overlays || petId == 0) return;
    const cRZAutoRefCount<cITSNeighbor> pet(NeighborById(petId));
    if (!pet) return;
    const auto familyId = static_cast<int16_t>(pet->GetAttribute(clothing::kPersonDataFamily));
    const cRZAutoRefCount<cITSFamily> family(As<cITSFamily>(TSGlobals()->GetFamilyManager()->GetFamily(familyId)));
    if (family) overlays->SetHousehold(family.Get());
}

bool cTSWinProcPetVanityDialog::OnCommandId(uint32_t id)
{
    if (id < ButtonOfPanel(kHeadPanel) || id > ButtonOfPanel(kFeaturePanel))
        return cTSWinProcSimEditorDialog::OnCommandId(id);
    ChoosePanel(PanelOfButton(id));
    return true;
}

void cTSWinProcPetVanityDialog::ChoosePanel(uint32_t id)
{
    if (GetOpenPanelId() != id) OpenPanel(id);
    UpdateButtons();
}

void cTSWinProcPetVanityDialog::UpdateButtons() { ShowOpenPanel(this, kHeadPanel, kFeaturePanel, GetOpenPanelId()); }

bool cTSWinProcPetVanityDialog::OnCommandA()
{
    const cTSUIWaitCursor wait;
    SaveEditedSim();
    return cTSWinProcSimEditorDialog::OnCommandA();
}
