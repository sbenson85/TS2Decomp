// cTSUIActionQueue (src/ui/cTSUIActionQueue.h). Built /O1 as the game's.
#include "ui/cTSUIActionQueue.h"

#include "game/vtable.h"
#include "gz/cGZSndSys.h"
#include "gz/cGZWinMgrW32.h"
#include "gz/cIGZWin.h"
#include "ifaces/GscObjectTable.h"
#include "ifaces/cITSGameStateController.h"
#include "misc/UtilitiesC.h" // GetCachedServiceObjectD
#include "rz/ServiceGetters.h"
#include "rz/Singleton_20ddfb.h"
#include "simantics/cTSInteraction.h"
#include "ts/cITSGlobals.h"
#include "ts/cTSPerson.h"
#include "ui/cTSUINotificationQueue.h" // LoadUIPropertyTable
#include "ui/cTSUIPropertyTable.h"
#include "ui/cTSWinActionQueueIcon.h"

#include <algorithm>
#include <vector>

#pragma comment(linker, "/alternatename:_cTSUIActionQueue_Constructor=??0cTSUIActionQueue@@QAE@XZ")
#pragma comment(linker, "/alternatename:_cTSUIActionQueue_Destructor=??1cTSUIActionQueue@@UAE@XZ")
#pragma comment(linker, "/alternatename:_ts2_cTSUIActionQueue_vftable=??_7cTSUIActionQueue@@6BcTSUIService@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSUIActionQueue_queue_vftable=??_7cTSUIActionQueue@@6BcITSUIActionQueue@@@")

namespace {

constexpr uint32_t kLotMode = 0x0bea28c2; // of cITSGameStateController::GetModeId

constexpr uint32_t kScript = 0xccd02691; // its first window's children hold the properties
constexpr char kLocationX[] = "kLocationX";
constexpr char kLocationY[] = "kLocationY";
constexpr char kIconMarginX[] = "kIconMarginX";

constexpr int kPooledIcons = 12; // made ahead
constexpr int32_t kPanelMargin = 8;

using InteractionRef = cRZAutoRefCount<cITSInteraction>;

cIGZWinMgr *WindowManager() { return static_cast<cIGZWinMgr *>(GetCachedServiceObjectD()); }
cIGZSndSys *SoundSystem() { return static_cast<cIGZSndSys *>(GetCachedSoundProbe()); }
uint32_t QueuedSound() { return ts2_rva_10de538; }

void ReadNumber(const cTSUIPropertyTable &properties, const char *key, int32_t &value)
{
    if (properties.Has(key)) value = static_cast<int32_t>(properties.GetNumber(key, false));
}

// What the Sim is doing, in the order of the icons.
std::vector<InteractionRef> InteractionsOf(cITSPerson &person)
{
    std::vector<InteractionRef> interactions;
    if (cITSInteraction *const current = person.GetCurrentInteraction()) interactions.emplace_back(current);
    if (cITSInteraction *const selected = person.GetSelectedInteraction()) interactions.emplace_back(selected);
    for (uint32_t i = 0; i < person.GetPendingCount(); ++i) interactions.emplace_back(person.GetPendingAt(i));
    for (uint32_t i = 0; i < person.GetActionQueueCount(); ++i) interactions.emplace_back(person.GetActionAt(i));
    return interactions;
}

} // namespace

cITSUIActionQueue *__cdecl cTSUIActionQueue::Create() { return new cTSUIActionQueue; }

cTSUIActionQueue::cTSUIActionQueue() {}

cTSUIActionQueue::~cTSUIActionQueue() noexcept {}

bool cTSUIActionQueue::QueryInterface(uint32_t riid, void **ppv)
{
    if (!ppv) return false;
    if (riid != cITSUIActionQueue::kIid) return cTSUIService::QueryInterface(riid, ppv);
    *ppv = static_cast<cITSUIActionQueue *>(this);
    AddRef();
    return true;
}

bool cTSUIActionQueue::Shutdown()
{
    DestroyIcons();
    mPrepared = false;
    return true;
}

// ---- the queue -------------------------------------------------------------------------------------------------------

bool cTSUIActionQueue::OnTick(uint32_t)
{
    cITSGlobals *const globals = TSGlobals();
    if (!globals || !globals->GetGameStateController()) return true;

    cITSPerson *person = nullptr;
    ifaces::cITSGameStateController *const state = globals->GetGameStateController();
    if (state->GetModeId() == kLotMode && !state->IsBuildModeOnly()) {
        if (!Prepare()) return true;
        if (ifaces::GscObjectTable *const objects = globals->GetObjectTable())
            person = As<cITSPerson>(objects->GetSelectedPerson());
    }
    if (!person) {
        RecycleIcons();
        return true;
    }

    std::list<IconRef> icons;
    for (const InteractionRef &interaction : InteractionsOf(*person)) {
        if (!interaction || !interaction->HasGroup()) continue;
        IconRef icon;
        if (FindIcon(interaction.Get(), cITSWinActionQueueIcon::kIid, icon.AsPPVoid(), true) ||
            MakeIcon(interaction.Get(), cITSWinActionQueueIcon::kIid, icon.AsPPVoid()))
            icons.push_back(icon);
    }
    RecycleIcons(); // what is left shows interactions that are gone
    mIcons.swap(icons);
    Arrange();
    return true;
}

void cTSUIActionQueue::Arrange()
{
    int32_t left = mLeft, columnTop = mTop;
    cITSWinActionQueueIcon *firstOfRow = nullptr, *lastOfColumn = nullptr;
    for (const IconRef &icon : mIcons) {
        if (icon->IsSubQueued()) {
            columnTop += icon->AsIGZWin()->GetHeight();
            if (!lastOfColumn) columnTop += icon->GetSubQueueGap();
            icon->SlideTo(mLeft, columnTop);
            lastOfColumn = icon.Get();
        } else {
            icon->SlideTo(left, mTop);
            left += icon->AsIGZWin()->GetWidth() + mSpacing;
            if (!firstOfRow) firstOfRow = icon.Get();
        }
        if (mVisible) icon->Show();
    }

    // The column is joined from the row's first icon down to its last one. One without a row is joined throughout.
    const bool hasBoth = firstOfRow && lastOfColumn;
    for (const IconRef &icon : mIcons) {
        if (icon->IsSubQueued()) icon->SetLinked(!hasBoth || icon.Get() != lastOfColumn);
        else icon->SetLinked(hasBoth && icon.Get() == firstOfRow);
    }
}

bool cTSUIActionQueue::Add(cITSInteraction *interaction)
{
    if (!interaction) return false;
    IconRef icon;
    if (!MakeIcon(interaction, cITSWinActionQueueIcon::kIid, icon.AsPPVoid())) return false;
    if (cIGZWinMgr *const windows = WindowManager()) {
        int32_t x = 0, y = 0;
        windows->GetCursorPos(&x, &y);
        icon->SlideTo(x, y);
    }
    mIcons.push_back(icon);
    if (SoundSystem()) SoundSystem()->PostEvent(1, QueuedSound(), 0, 0, 0);
    return true;
}

void cTSUIActionQueue::SetVisible(bool visible)
{
    mVisible = visible;
    for (const IconRef &icon : mIcons) {
        if (mVisible) icon->Show();
        else icon->Remove();
    }
}

void cTSUIActionQueue::KeepRightOf(int32_t x) { mLeft = std::max(mScriptLeft, x + kPanelMargin); }

// ---- the icons -------------------------------------------------------------------------------------------------------

bool cTSUIActionQueue::Prepare()
{
    if (mPrepared) return true;
    mScriptLeft = 60;
    mTop = 10;
    mSpacing = 5;
    cTSUIPropertyTable properties;
    if (LoadUIPropertyTable(&properties, kScript, 0)) {
        ReadNumber(properties, kLocationX, mScriptLeft);
        ReadNumber(properties, kLocationY, mTop);
        ReadNumber(properties, kIconMarginX, mSpacing);
    }
    mLeft = mScriptLeft;

    for (int i = 0; i < kPooledIcons; ++i) {
        const IconRef icon(new cTSWinActionQueueIcon);
        if (icon->Init()) mPool.push_back(icon);
    }
    mPrepared = true;
    return true;
}

bool cTSUIActionQueue::MakeIcon(cITSInteraction *interaction, uint32_t riid, void **ppv)
{
    if (!interaction) return false;
    IconRef icon;
    if (mPool.empty()) {
        icon = new cTSWinActionQueueIcon;
    } else {
        icon = mPool.front();
        mPool.pop_front();
    }
    return icon->Init() && icon->SetInteraction(interaction) && icon->QueryInterface(riid, ppv);
}

bool cTSUIActionQueue::FindIcon(cITSInteraction *interaction, uint32_t riid, void **ppv, bool remove)
{
    if (!interaction) return false;
    const auto found = std::find_if(mIcons.begin(), mIcons.end(),
                                    [&](const IconRef &icon) { return icon->ShowsInteraction(interaction); });
    if (found == mIcons.end()) return false;
    const IconRef icon(*found);
    if (remove) mIcons.erase(found);
    return icon->QueryInterface(riid, ppv);
}

void cTSUIActionQueue::RecycleIcons()
{
    for (const IconRef &icon : mIcons) {
        icon->Remove();
        mPool.push_back(icon);
    }
    mIcons.clear();
}

void cTSUIActionQueue::DestroyIcons()
{
    RecycleIcons();
    for (const IconRef &icon : mPool) {
        if (cIGZWinMgr *const windows = WindowManager()) windows->DestroyWindow(icon->AsIGZWin());
    }
    mPool.clear();
}
