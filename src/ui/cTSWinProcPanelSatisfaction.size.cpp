// cTSWinProcPanelSatisfaction (src/ui/cTSWinProcPanelSatisfaction.h). Built /O1 as the game's.
#include "ui/cTSWinProcPanelSatisfaction.h"

#include "game/vtable.h"
#include "gz/cGZWin.h"
#include "gz/cIGZMessage2Standard.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters.h"
#include "ui/PanelJobParts.h" // FindDescendant
#include "ui/cITSWinProcFillBar.h"
#include "ui/cTSUIBridge.h"
#include "ui/cTSUICommandManager.h"

#include <algorithm>
#include <iterator>

#pragma comment(linker, "/alternatename:_cTSWinProcPanelSatisfaction_Constructor=??0cTSWinProcPanelSatisfaction@@QAE@XZ")
#pragma comment(linker, "/alternatename:_cTSWinProcPanelSatisfaction_Destructor=??1cTSWinProcPanelSatisfaction@@UAE@XZ")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcPanelSatisfaction_vftable=??_7cTSWinProcPanelSatisfaction@@6BcRZWinProc4@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcPanelSatisfaction_face_vftable=??_7cTSWinProcPanelSatisfaction@@6BcITSWinProcUCPSubPanel@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcPanelSatisfaction_panel_vftable=??_7cTSWinProcPanelSatisfaction@@6BcITSWinProcPanelSatisfaction@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcPanelSatisfaction_target_vftable=??_7cTSWinProcPanelSatisfaction@@6BcIGZMessageTarget2@@@")

namespace {

constexpr uint32_t kMsgObjectDeleted = 0x82;           // a game message; data 1 is the object id
constexpr uint32_t kMsgSatisfactionChanged = 0xf533fdd3; // what cTSUIBridge sends for its kRefreshSatisfaction

// Commands (param1) of the panel's windows.
constexpr uint32_t kMouseEntered = 0x1000;
constexpr uint32_t kMouseLeft = 0x2000;

constexpr uint32_t kPopupDelay = 500; // milliseconds

constexpr uint32_t kSatisfactionData = 0x25; // of the Sim, from -100 to 100
constexpr int16_t kLeastSatisfaction = -100;
// The levels below the middle one start at these values, but for the first; those from the middle on end at the others.
constexpr int16_t kLowerLevels[] = {-80, -60, -40, -20, -5};
constexpr int16_t kUpperLevels[] = {5, 20, 40, 60, 80, 100};
constexpr int32_t kNoLevel = -1;

// The level of a satisfaction, from 0; kNoLevel for one that is out of range.
int32_t LevelOf(int16_t satisfaction)
{
    if (satisfaction < kLeastSatisfaction) return kNoLevel;
    const auto lower = std::upper_bound(std::begin(kLowerLevels), std::end(kLowerLevels), satisfaction);
    if (lower != std::end(kLowerLevels)) return static_cast<int32_t>(lower - std::begin(kLowerLevels));
    const auto upper = std::lower_bound(std::begin(kUpperLevels), std::end(kUpperLevels), satisfaction);
    if (upper == std::end(kUpperLevels)) return kNoLevel;
    return static_cast<int32_t>(std::size(kLowerLevels) + (upper - std::begin(kUpperLevels)));
}

} // namespace

// ---- construction ----------------------------------------------------------------------------------------------------

cTSWinProcPanelSatisfaction::cTSWinProcPanelSatisfaction()
{
    mWindowMessages.mIds.insert(kMsgSatisfactionChanged);
    mMessageIds.insert(kMsgObjectDeleted);
}

cTSWinProcPanelSatisfaction::~cTSWinProcPanelSatisfaction() noexcept {}

cITSWinProcPanelSatisfaction *__cdecl cTSWinProcPanelSatisfaction::Create() { return new cTSWinProcPanelSatisfaction; }

bool cTSWinProcPanelSatisfaction::QueryInterface(uint32_t riid, void **ppv)
{
    if (!ppv) return false;
    if (riid == kMessageTargetIid) *ppv = static_cast<cIGZMessageTarget2 *>(this);
    else if (riid == cITSWinProcPanelSatisfaction::kIid) *ppv = static_cast<cITSWinProcPanelSatisfaction *>(this);
    else return cTSWinProcUCPSubPanel::QueryInterface(riid, ppv);
    AddRef();
    return true;
}

// ---- the window ------------------------------------------------------------------------------------------------------

bool cTSWinProcPanelSatisfaction::OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message)
{
    if (!cTSWinProcUCPSubPanel::OnGenMessage5(window, message) || !PanelWindow()) return false;
    mWindowMessages.AddNotifications(nullptr, As<cIGZUnknown>(window));
    mMessageIds.AddNotifications(this, nullptr);
    return true;
}

bool cTSWinProcPanelSatisfaction::OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message)
{
    mPerson = nullptr;
    if (mPopup) {
        mPopup->AsPopup()->DestroyWindow();
        mPopup = nullptr;
    }
    mWindowMessages.RemoveNotifications(nullptr, As<cIGZUnknown>(window));
    mMessageIds.RemoveNotifications(this, nullptr);
    return cTSWinProcUCPSubPanel::OnGenMessage6(window, message);
}

bool cTSWinProcPanelSatisfaction::DoWinProcMessage(ifaces::cIGZWin *window, WindowMessage *message)
{
    const bool isNews = message->id == cITSWinProcFillBar::kValueChanged || message->id == kMsgSatisfactionChanged;
    if (!isNews || !IsWindowVisibleInHierarchy(As<cIGZWin>(window))) return cRZWinProc4::DoWinProcMessage(window, message);
    ShowLevel();
    return true;
}

bool cTSWinProcPanelSatisfaction::DoMessage(void *message)
{
    if (!IsWindowVisibleInHierarchy(PanelWindow()) || !message) return false;
    cRZAutoRefCount<cIGZMessage2Standard> standard;
    if (!static_cast<cIGZUnknown *>(message)->QueryInterface(cIGZMessage2Standard::kIid, standard.AsPPVoid())) return false;
    if (standard->GetType() != kMsgObjectDeleted) return false;
    if (mPerson && static_cast<int16_t>(mPerson->GetSimObject()->GetObjectId()) == static_cast<int32_t>(standard->GetData1()))
        mPerson = nullptr;
    return true;
}

bool cTSWinProcPanelSatisfaction::OnCommand(ifaces::cIGZWin *, WindowMessage *message)
{
    switch (message->param1) {
    case kMouseEntered: ShowPopup(); return true;
    case kMouseLeft: HidePopup(); return true;
    case cITSWinProcFillBar::kValueChanged: return ShowSelectedSim();
    default: return false;
    }
}

void cTSWinProcPanelSatisfaction::SetWantsShown(uint32_t first)
{
    if (!PanelWindow()) return;
    SetChildFlagNotify(PanelWindowArg(), kWantsHiddenBackground, first ^ 1, 0);
    SetChildFlagNotify(PanelWindowArg(), kWantsShownBackground, first, 0);
}

// ---- the Sim ---------------------------------------------------------------------------------------------------------

bool cTSWinProcPanelSatisfaction::ShowSelectedSim()
{
    cITSGlobals *const globals = TSGlobals();
    auto *const bridge = globals ? static_cast<cITSUIBridge *>(globals->GetUIBridge()) : nullptr;
    if (bridge) mPerson = bridge->GetSelectedPerson();
    ShowLevel();
    HidePopup();
    return true;
}

bool cTSWinProcPanelSatisfaction::ShowLevel()
{
    if (!PanelWindow() || !mPerson) return false;
    const int32_t level = LevelOf(mPerson->GetSimObject()->GetOwnerWord(kSatisfactionData));
    for (uint32_t i = 0; i < kLevelCount; ++i) SetChildFlagNotify(PanelWindowArg(), kFirstLevel + i, 0, 0);
    if (level != kNoLevel) SetChildFlagNotify(PanelWindowArg(), kFirstLevel + level, 1, 0);
    return true;
}

// ---- the popup -------------------------------------------------------------------------------------------------------

void cTSWinProcPanelSatisfaction::ShowPopup()
{
    if (!PanelWindow() || !mPerson) return;
    if (!mPopup) {
        mPopup = new cTSWinProcSatisfactionPopUp;
        if (!mPopup->AsPopup()->LoadWindow()) mPopup = nullptr;
        if (!mPopup) return;
    }
    cITSWinProcPopup *const popup = mPopup->AsPopup();
    if (cIGZWin *const anchor = panel_job::FindDescendant(As<cIGZWin>(PanelWindow()->GetParent()), kPopupAnchor)) {
        const auto *const area = reinterpret_cast<const cGZRect *>(anchor->GetScreenAreaPtr());
        popup->SetAnchorPosition(area->left, area->bottom, anchor->GetWidth());
    }
    popup->SetAvoidRect(PanelWindow()->GetScreenAreaPtr());
    popup->SetParentWindow(As<cIGZUnknown>(PanelWindow()));
    popup->RequestShow(PanelWindowArg(), kPopupDelay);
}

void cTSWinProcPanelSatisfaction::HidePopup()
{
    if (mPopup) mPopup->AsPopup()->Hide();
}
