// cTSWinProcPanelSimology (src/ui/cTSWinProcPanelSimology.h). Built /O1 as the game's.
#include "ui/cTSWinProcPanelSimology.h"

#include "app/AppInit.h"
#include "gz/cIGZWinBtn.h"
#include "misc/UtilitiesD.h"
#include "rz/StaticGetters2.h"
#include "rz/TopCallersA.h"
#include "ts/NeighborQueries.h"
#include "ts/cTSPerson.h"
#include "ui/ChildWindows.h"
#include "ui/RelationshipParts.h" // kButtonClicked
#include "ui/VacationDialogParts.h"
#include "ui/cTSMainToolbar.h"
#include "ui/cTSUCPState.h"
#include "ui/cTSWinProcPanelChemistry.h"
#include "ui/cTSWinProcPanelHobbyEnthusiasm.h"
#include "ui/cTSWinProcPanelInterests.h"
#include "ui/cTSWinProcPanelMemories.h"
#include "ui/cTSWinProcPanelPersonality.h"

#pragma comment(linker, "/alternatename:_cTSWinProcPanelSimology_Constructor=??0cTSWinProcPanelSimology@@QAE@XZ")
#pragma comment(linker, "/alternatename:_cTSWinProcPanelSimology_Destructor=??1cTSWinProcPanelSimology@@UAE@XZ")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcPanelSimology_vftable=??_7cTSWinProcPanelSimology@@6BcRZWinProc4@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcPanelSimology_face_vftable=??_7cTSWinProcPanelSimology@@6BcITSWinProcUCPSubPanel@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcPanelSimology_panel_vftable=??_7cTSWinProcPanelSimology@@6B@")

namespace {

// The children that the tabs' panels are attached to; the tabs' buttons are ButtonOf.
enum PanelHost : uint32_t {
    kPersonalityHost = 0x10000000,
    kInterestsHost = 0x20000000,
    kMemoriesHost = 0x30000000,
    kChemistryHost = 0xa0000000,
    kHobbiesHost = 0xb0000000,
};

constexpr uint32_t kShownPageState = 0x8db06169; // a key of the toolbar's cITSUCPState
constexpr uint32_t kHobbiesOption = 0x2000;      // HasOptionBits: the pack with hobbies is there

struct TextId {
    uint16_t mTable, mEntry;
    uint32_t mGroup;
};
constexpr TextId kNoHobbiesText = {0xbb41, 0x4e, 0x7fa7dc7c};

cITSUCPState *ControlPanelState() { return static_cast<cITSMainToolbar *>(GetCachedSingletonB())->GetControlPanelState(); }

} // namespace

// ---- construction ----------------------------------------------------------------------------------------------------

cTSWinProcPanelSimology::cTSWinProcPanelSimology() {}

cTSWinProcPanelSimology::~cTSWinProcPanelSimology() noexcept {}

cITSWinProcPanelSimology *__cdecl cTSWinProcPanelSimology::Create() { return new cTSWinProcPanelSimology; }

uint32_t __cdecl cTSWinProcPanelSimology::GetClassId() { return kClassId; }

bool cTSWinProcPanelSimology::QueryInterface(uint32_t riid, void **ppv)
{
    if (!ppv) return false;
    if (riid != cITSWinProcPanelSimology::kIid) return cTSWinProcUCPSubPanel::QueryInterface(riid, ppv);
    *ppv = static_cast<cITSWinProcPanelSimology *>(this);
    AddRef();
    return true;
}

// ---- the window ------------------------------------------------------------------------------------------------------

bool cTSWinProcPanelSimology::OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message)
{
    if (!cTSWinProcUCPSubPanel::OnGenMessage5(window, message) || !PanelWindow()) return false;
    AddPanel(kPersonality, kPersonalityHost, new cTSWinProcPanelPersonality);
    AddPanel(kInterests, kInterestsHost, new cTSWinProcPanelInterests(true));
    AddPanel(kMemories, kMemoriesHost, new cTSWinProcPanelMemories);
    AddPanel(kChemistry, kChemistryHost, new cTSWinProcPanelChemistry);
    AddPanel(kHobbies, kHobbiesHost, new cTSWinProcPanelHobbyEnthusiasm(true));
    if (cITSUCPState *const state = ControlPanelState()) state->GetUint32(kShownPageState, &mShownPage);
    return true;
}

void cTSWinProcPanelSimology::AddPanel(Tab tab, uint32_t window, cITSWinProcUCPSubPanel *panel)
{
    mPanels[tab] = panel;
    AttachChildWinProc(PanelWindow(), window, panel);
}

bool cTSWinProcPanelSimology::OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message)
{
    if (cITSUCPState *const state = ControlPanelState()) state->SetUint32(kShownPageState, mShownPage);
    for (auto &panel : mPanels) panel = nullptr;
    return cTSWinProcUCPSubPanel::OnGenMessage6(window, message);
}

bool cTSWinProcPanelSimology::OnCommand(ifaces::cIGZWin *, WindowMessage *message)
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

cITSWinProcUCPSubPanel *cTSWinProcPanelSimology::PanelOf(uint32_t tab) const
{
    return tab < kTabCount ? mPanels[tab].Get() : nullptr;
}

void cTSWinProcPanelSimology::UnidentifiedPanel4() { UnidentifiedPanel12(mShownPage); }

void cTSWinProcPanelSimology::SetWantsShown(uint32_t look)
{
    for (uint32_t tab = 0; tab < kTabCount; ++tab) {
        if (cITSWinProcUCPSubPanel *const panel = PanelOf(tab)) panel->SetWantsShown(look);
    }
}

void cTSWinProcPanelSimology::UnidentifiedPanel12(uint32_t page)
{
    mShownPage = page;
    if (!PanelWindow()) return;
    for (uint32_t tab = 0; tab < kTabCount; ++tab) {
        const bool shown = PageOf(tab) == mShownPage;
        SetWindowEnabled(PanelWindowArg(), ButtonOf(tab), mAvailable[tab]);
        FindChildAndSetEnabled(PanelWindow(), ButtonOf(tab), shown);
        if (cITSWinProcUCPSubPanel *const panel = PanelOf(tab)) panel->SetShown(shown);
    }
    if (!static_cast<uint8_t>(appinit::HasOptionBits(kHobbiesOption))) DisableHobbies();
}

void cTSWinProcPanelSimology::DisableHobbies()
{
    SetWindowEnabled(PanelWindowArg(), ButtonOf(kHobbies), 0);
    cRZAutoRefCount<cIGZWinBtn> button;
    if (PanelWindow()->GetChildInterface(ButtonOf(kHobbies), cIGZWinBtn::kIID, button.AsPPVoid())) {
        const vacation_ui::TableText text(kNoHobbiesText.mTable, kNoHobbiesText.mEntry, kNoHobbiesText.mGroup);
        button->SetTooltip(text.AsInterface());
    }
}

void cTSWinProcPanelSimology::UnidentifiedPanel13(cITSPerson *person)
{
    const bool tooYoung = person && (person->IsToddler() || person->IsChild());
    const bool hasChemistry = !tooYoung && !IsBigfoot(reinterpret_cast<ifaces::cITSPerson *>(person));
    if (hasChemistry == mAvailable[kChemistry]) return;
    mAvailable[kChemistry] = hasChemistry;
    if (!hasChemistry && mShownPage == PageOf(kChemistry)) mShownPage = PageOf(kPersonality);
    UnidentifiedPanel12(mShownPage);
}
