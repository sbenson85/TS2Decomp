// cTSWinProcPanelMotives (src/ui/cTSWinProcPanelMotives.h).
#include "ui/cTSWinProcPanelMotives.h"

#include "game/vtable.h"
#include "gz/cGZWin.h"
#include "gz/cIGZCOM.h"
#include "gz/cIGZWin.h"
#include "gz/cIGZWinProc.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters.h"
#include "ts/cITSGlobals.h"
#include "ts/cTSPerson.h"
#include "ui/MotiveSimKinds.h"
#include "ui/cIGZWinGen.h"
#include "ui/cTSUIBridge.h"
#include "ui/cTSUICommandManager.h"
#include "ui/cTSWinProcVanityDialog.h"

#pragma comment(linker, "/alternatename:_cTSWinProcPanelMotives_Constructor=??0cTSWinProcPanelMotives@@QAE@XZ")
#pragma comment(linker, "/alternatename:_cTSWinProcPanelMotives_Destructor=??1cTSWinProcPanelMotives@@UAE@XZ")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcPanelMotives_vftable=??_7cTSWinProcPanelMotives@@6BcRZWinProc4@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcPanelMotives_face_vftable=??_7cTSWinProcPanelMotives@@6BcITSWinProcUCPSubPanel@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcPanelMotives_motives_vftable=??_7cTSWinProcPanelMotives@@6B@")

namespace {

using Panel = cTSWinProcPanelMotives;

// The interface's messages.
constexpr uint32_t kMsgPersonInfoChanged = 0x4c4f2887;    // what cTSUIBridge sends for its kPersonInfoChanged
constexpr uint32_t kMsgAgeChanged = 0x326eea86;           // and for its kAgeChanged

constexpr uint32_t kWinProcIid = 0x22e85d8e;

// The motives (cTSMotives) the bars show.
enum Motive : uint32_t {
    kScratch = 1, // for dogs, to chew
    kEnergy = 5,
    kComfort = 6,
    kHunger = 7,
    kHygiene = 8,
    kBladder = 9,
    kEnvironment = 0xd,
    kSocial = 0xe,
    kFun = 0xf,
};
// The person data of the needs that are no motives.
constexpr uint32_t kServoPowerData = 0x68;
constexpr uint32_t kSunlightData = 0x6f;

struct Bar {
    uint32_t mView, mBar, mNeed;
    bool mIsMotive = true;
};
constexpr Bar kBars[] = {
    {Panel::kToddlerView, 0xa1, kHunger},
    {Panel::kToddlerView, 0xa7, kHygiene},
    {Panel::kToddlerView, 0xa3, kBladder},
    {Panel::kToddlerView, 0xa4, kEnergy},
    {Panel::kToddlerView, 0xa5, kFun},
    {Panel::kToddlerView, 0xa6, kSocial},

    {Panel::kChildView, 0xa1, kHunger},
    {Panel::kChildView, 0xa2, kComfort},
    {Panel::kChildView, 0xa7, kHygiene},
    {Panel::kChildView, 0xa3, kBladder},
    {Panel::kChildView, 0xa4, kEnergy},
    {Panel::kChildView, 0xa5, kFun},
    {Panel::kChildView, 0xa6, kSocial},

    {Panel::kServoView, 0xa9, kServoPowerData, false},
    {Panel::kServoView, 0xa5, kFun},
    {Panel::kServoView, 0xa6, kSocial},
    {Panel::kServoView, 0xa8, kEnvironment},

    {Panel::kPlantSimView, 0xa1, kSunlightData, false},
    {Panel::kPlantSimView, 0xa2, kHygiene}, // their water
    {Panel::kPlantSimView, 0xa3, kSocial},  // their love

    {Panel::kPetView, 0xa1, kHunger},
    {Panel::kPetView, 0xa2, kComfort},
    {Panel::kPetView, 0xa7, kHygiene},
    {Panel::kPetView, 0xa3, kBladder},
    {Panel::kPetView, 0xa4, kEnergy},
    {Panel::kPetView, 0xa5, kFun},
    {Panel::kPetView, 0xa6, kSocial},
    {Panel::kPetView, 0xa8, kScratch},

    {Panel::kYoungPetView, 0xa1, kHunger},
    {Panel::kYoungPetView, 0xa2, kComfort},
    {Panel::kYoungPetView, 0xa3, kBladder},
    {Panel::kYoungPetView, 0xa4, kEnergy},
    {Panel::kYoungPetView, 0xa6, kSocial},

    {Panel::kSimView, 0xa1, kHunger},
    {Panel::kSimView, 0xa2, kComfort},
    {Panel::kSimView, 0xa7, kHygiene},
    {Panel::kSimView, 0xa3, kBladder},
    {Panel::kSimView, 0xa4, kEnergy},
    {Panel::kSimView, 0xa5, kFun},
    {Panel::kSimView, 0xa6, kSocial},
    {Panel::kSimView, 0xa8, kEnvironment},

    {Panel::kFamiliarView, 0xa1, kHunger},
    {Panel::kFamiliarView, 0xa2, kComfort},
    {Panel::kFamiliarView, 0xa7, kHygiene},
    {Panel::kFamiliarView, 0xa4, kEnergy},
    {Panel::kFamiliarView, 0xa5, kFun},
    {Panel::kFamiliarView, 0xa6, kSocial},
    {Panel::kFamiliarView, 0xa8, kScratch},
};

bool IsPetsView(uint32_t view)
{
    return view == Panel::kPetView || view == Panel::kYoungPetView || view == Panel::kFamiliarView;
}

} // namespace

// ---- construction ----------------------------------------------------------------------------------------------------

cTSWinProcPanelMotives::cTSWinProcPanelMotives()
{
    mMessages.mIds.insert(kMsgPersonInfoChanged);
    mMessages.mIds.insert(kMsgAgeChanged);
}

cTSWinProcPanelMotives::~cTSWinProcPanelMotives() noexcept {}

cITSWinProcPanelMotives *cTSWinProcPanelMotives::Create() { return new cTSWinProcPanelMotives; }

bool cTSWinProcPanelMotives::QueryInterface(uint32_t riid, void **ppv)
{
    if (!ppv) return false;
    if (riid != cITSWinProcPanelMotives::kIid) return cTSWinProcUCPSubPanel::QueryInterface(riid, ppv);
    *ppv = static_cast<cITSWinProcPanelMotives *>(this);
    AddRef();
    return true;
}

// ---- the window ------------------------------------------------------------------------------------------------------

bool cTSWinProcPanelMotives::OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message)
{
    if (!cTSWinProcUCPSubPanel::OnGenMessage5(window, message)) return false;
    mMessages.AddNotifications(nullptr, As<cIGZUnknown>(window));
    if (!PanelWindow()) return false;
    for (const Bar &bar : kBars) AddBar(bar.mView, bar.mBar, bar.mNeed, bar.mIsMotive);
    return true;
}

bool cTSWinProcPanelMotives::OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message)
{
    mMessages.RemoveNotifications(nullptr, As<cIGZUnknown>(window));
    mBars.clear();
    return cTSWinProcUCPSubPanel::OnGenMessage6(window, message);
}

bool cTSWinProcPanelMotives::DoWinProcMessage(ifaces::cIGZWin *window, WindowMessage *message)
{
    const bool isOurs = message->id == kMsgPersonInfoChanged || message->id == kMsgAgeChanged;
    if (!isOurs || !IsWindowVisibleInHierarchy(As<cIGZWin>(window))) return cRZWinProc4::DoWinProcMessage(window, message);
    Refresh();
    return true;
}

bool cTSWinProcPanelMotives::AddBar(uint32_t view, uint32_t bar, uint32_t need, bool isMotive)
{
    if (!PanelWindow()) return false;
    ifaces::cIGZWin *const viewWindow = PanelWindow()->GetChildWindowFromID(view);
    if (!viewWindow) return false;
    cRZAutoRefCount<cIGZWinGen> barWindow;
    if (!As<cIGZWin>(viewWindow)->GetChildInterface(bar, cIGZWinGen::kIID, barWindow.AsPPVoid())) return false;

    cRZAutoRefCount<cITSWinProcMotiveBar> motiveBar;
    const auto isMade = static_cast<uint8_t>(
        GZCOM()->GetClassObject(cITSWinProcMotiveBar::kClassId, cITSWinProcMotiveBar::kIID, motiveBar.AsPPVoid()));
    if (!isMade) return false;
    if (isMotive) motiveBar->SetMotive(need, !IsPetsView(view));
    else motiveBar->SetPersonData(need);

    cRZAutoRefCount<cIGZWinProc> winProc;
    if (!motiveBar->QueryInterface(kWinProcIid, winProc.AsPPVoid()) || !barWindow->SetWinProc(winProc.Get())) return false;
    mBars.push_back(motiveBar);
    return true;
}

// ---- the selected Sim ------------------------------------------------------------------------------------------------

void cTSWinProcPanelMotives::ShowView(uint32_t view, bool shown)
{
    SetChildFlagNotify(As<ifaces::cIGZWin>(PanelWindow()), view, shown, 0);
}

void cTSWinProcPanelMotives::Refresh()
{
    cITSGlobals *const globals = TSGlobals();
    auto *const bridge = globals ? static_cast<cITSUIBridge *>(globals->GetUIBridge()) : nullptr;
    cITSPerson *const person = bridge ? bridge->GetSelectedPerson() : nullptr;
    if (!person || !PanelWindow()) return;

    const bool isServo = IsServo(person);
    const bool isPlantSim = HasFixedHair(person);
    const bool isFamiliar = IsFamiliar(person);
    const bool isSpecial = isServo || isPlantSim || isFamiliar;
    ShowView(kToddlerView, !isSpecial && person->IsToddler());
    ShowView(kChildView, !isSpecial && person->IsChild());
    ShowView(kSimView, !isSpecial && person->IsHuman() && !person->IsToddler() && !person->IsChild());
    ShowView(kServoView, isServo);
    ShowView(kPlantSimView, isPlantSim);
    ShowView(kFamiliarView, isFamiliar);
    ShowView(kPetView, !isFamiliar && person->IsPet() && !person->IsYoungPet());
    ShowView(kYoungPetView, !isFamiliar && person->IsYoungPet());

    for (const cRZAutoRefCount<cITSWinProcMotiveBar> &bar : mBars) bar->Refresh();
}

void cTSWinProcPanelMotives::SetWantsShown(uint32_t first)
{
    if (!PanelWindow()) return;
    const bool isFirst = static_cast<uint8_t>(first) != 0;
    ShowView(kWantsShownBackground, isFirst);
    ShowView(kWantsHiddenBackground, !isFirst);
}

// ---- the game's slot RVAs --------------------------------------------------------------------------------------------

using Adapters = cTSWinProcPanelMotivesAdapters;

bool __fastcall Adapters::QueryInterface(Self *self, void *, uint32_t riid, void **ppv)
{
    return self->Self::QueryInterface(riid, ppv);
}
cTSWinProcPanelMotives *__fastcall Adapters::DeletingDestructor(Self *self, void *, uint32_t flags)
{
    self->cTSWinProcPanelMotives::~cTSWinProcPanelMotives();
    if (flags & 1) ::operator delete(self, sizeof(Self));
    return self;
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
void __fastcall Adapters::SetWantsShown(cITSWinProcUCPSubPanel *face, void *, uint32_t first)
{
    static_cast<Self *>(face)->Self::SetWantsShown(first);
}
