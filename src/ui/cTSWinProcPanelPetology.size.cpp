// cTSWinProcPanelPetology (src/ui/cTSWinProcPanelPetology.h). Built /O1 as the game's.
#include "ui/cTSWinProcPanelPetology.h"

#include "misc/UtilitiesD.h"
#include "rz/StaticGetters2.h"
#include "ui/ChildWindows.h"
#include "ui/RelationshipParts.h" // kButtonClicked
#include "ui/cTSMainToolbar.h"
#include "ui/cTSUCPState.h"
#include "ui/cTSWinProcPanelInterests.h"
#include "ui/cTSWinProcPanelLearnedBehaviors.h"
#include "ui/cTSWinProcPanelMemories.h"
#include "ui/cTSWinProcPanelTraits.h"

#pragma comment(linker, "/alternatename:_cTSWinProcPanelPetology_Constructor=??0cTSWinProcPanelPetology@@QAE@XZ")
#pragma comment(linker, "/alternatename:_cTSWinProcPanelPetology_Destructor=??1cTSWinProcPanelPetology@@UAE@XZ")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcPanelPetology_vftable=??_7cTSWinProcPanelPetology@@6BcRZWinProc4@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcPanelPetology_face_vftable=??_7cTSWinProcPanelPetology@@6BcITSWinProcUCPSubPanel@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcPanelPetology_panel_vftable=??_7cTSWinProcPanelPetology@@6B@")

namespace {

// The children that the tabs' panels are attached to; the tabs' buttons are ButtonOf.
enum PanelHost : uint32_t {
    kTraitsHost = 0x10000000,
    kInterestsHost = 0x20000000,
    kLearnedBehaviorsHost = 0x30000000,
    kMemoriesHost = 0x40000000,
};

constexpr uint32_t kShownPageState = 0xb1548ab0; // a key of the toolbar's cITSUCPState

cITSUCPState *ControlPanelState() { return static_cast<cITSMainToolbar *>(GetCachedSingletonB())->GetControlPanelState(); }

} // namespace

// ---- construction ----------------------------------------------------------------------------------------------------

cTSWinProcPanelPetology::cTSWinProcPanelPetology() {}

cTSWinProcPanelPetology::~cTSWinProcPanelPetology() noexcept {}

cITSWinProcPanelPetology *__cdecl cTSWinProcPanelPetology::Create() { return new cTSWinProcPanelPetology; }

uint32_t __cdecl cTSWinProcPanelPetology::GetClassId() { return kClassId; }

bool cTSWinProcPanelPetology::QueryInterface(uint32_t riid, void **ppv)
{
    if (!ppv) return false;
    if (riid != cITSWinProcPanelPetology::kIid) return cTSWinProcUCPSubPanel::QueryInterface(riid, ppv);
    *ppv = static_cast<cITSWinProcPanelPetology *>(this);
    AddRef();
    return true;
}

// ---- the window ------------------------------------------------------------------------------------------------------

bool cTSWinProcPanelPetology::OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message)
{
    if (!cTSWinProcUCPSubPanel::OnGenMessage5(window, message) || !PanelWindow()) return false;
    AddPanel(kTraits, kTraitsHost, new cTSWinProcPanelTraits);
    AddPanel(kInterests, kInterestsHost, new cTSWinProcPanelInterests(false));
    AddPanel(kMemories, kMemoriesHost, new cTSWinProcPanelMemories);
    AddPanel(kLearnedBehaviors, kLearnedBehaviorsHost, new cTSWinProcPanelLearnedBehaviors);
    if (cITSUCPState *const state = ControlPanelState()) state->GetUint32(kShownPageState, &mShownPage);
    return true;
}

void cTSWinProcPanelPetology::AddPanel(Tab tab, uint32_t window, cITSWinProcUCPSubPanel *panel)
{
    mPanels[tab] = panel;
    AttachChildWinProc(PanelWindow(), window, panel);
}

bool cTSWinProcPanelPetology::OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message)
{
    if (cITSUCPState *const state = ControlPanelState()) state->SetUint32(kShownPageState, mShownPage);
    for (auto &panel : mPanels) panel = nullptr;
    return cTSWinProcUCPSubPanel::OnGenMessage6(window, message);
}

bool cTSWinProcPanelPetology::OnCommand(ifaces::cIGZWin *, WindowMessage *message)
{
    if (message->param1 != relationship_ui::kButtonClicked) return false;
    for (uint32_t tab = 0; tab < kTabCount; ++tab) {
        if (static_cast<uint32_t>(message->param2) != ButtonOf(tab)) continue;
        UnidentifiedPanel12(PageOf(tab));
        return true;
    }
    return false;
}

// ---- the tabs --------------------------------------------------------------------------------------------------------

cITSWinProcUCPSubPanel *cTSWinProcPanelPetology::PanelOf(uint32_t tab) const
{
    return tab < kTabCount ? mPanels[tab].Get() : nullptr;
}

void cTSWinProcPanelPetology::UnidentifiedPanel4() { UnidentifiedPanel12(mShownPage); }

void cTSWinProcPanelPetology::SetWantsShown(uint32_t look)
{
    for (uint32_t tab = 0; tab < kTabCount; ++tab) {
        if (cITSWinProcUCPSubPanel *const panel = PanelOf(tab)) panel->SetWantsShown(look);
    }
}

void cTSWinProcPanelPetology::UnidentifiedPanel12(uint32_t page)
{
    mShownPage = page;
    if (!PanelWindow()) return;
    for (uint32_t tab = 0; tab < kTabCount; ++tab) {
        const bool shown = PageOf(tab) == mShownPage;
        FindChildAndSetEnabled(PanelWindow(), ButtonOf(tab), shown);
        if (cITSWinProcUCPSubPanel *const panel = PanelOf(tab)) panel->SetShown(shown);
    }
}
