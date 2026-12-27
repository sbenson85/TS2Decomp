// cTSWinProcPanelChemistry (src/ui/cTSWinProcPanelChemistry.h). Built /O1 as the game's.
#include "ui/cTSWinProcPanelChemistry.h"

#include "game/vtable.h"
#include "gz/cGZWin.h"
#include "ifaces/cIGZWin.h"
#include "rz/Singleton_20ddfb.h"
#include "ts/cITSGlobals.h"
#include "ts/cTSPerson.h"
#include "ui/cTSUIBridge.h"
#include "ui/cTSUICommandManager.h"

#include <algorithm>

#pragma comment(linker, "/alternatename:_cTSWinProcPanelChemistry_Constructor=??0cTSWinProcPanelChemistry@@QAE@XZ")
#pragma comment(linker, "/alternatename:_cTSWinProcPanelChemistry_Destructor=??1cTSWinProcPanelChemistry@@UAE@XZ")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcPanelChemistry_vftable=??_7cTSWinProcPanelChemistry@@6BcRZWinProc4@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcPanelChemistry_face_vftable=??_7cTSWinProcPanelChemistry@@6BcITSWinProcUCPSubPanel@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcPanelChemistry_panel_vftable=??_7cTSWinProcPanelChemistry@@6B@")

namespace {

constexpr uint32_t kMsgChemistryChanged = 0xfabce39a; // what cTSUIBridge sends for its kSelectedPersonChanged

// What the person data words `words` turn on.
cTSAttractionPtrVector AttractionsOf(cITSPerson *person, const AttractionData (&words)[3])
{
    cTSAttractionPtrVector attractions;
    auto *const manager = static_cast<cITSAttractionManager *>(TSGlobals()->GetAttractionManager());
    for (const AttractionData word : words) {
        manager->GetFlaggedAttractions(word, static_cast<uint16_t>(person->GetPersonData(word, 1)), &attractions);
    }
    return attractions;
}

} // namespace

// ---- construction ----------------------------------------------------------------------------------------------------

cTSWinProcPanelChemistry::cTSWinProcPanelChemistry() { mWindowMessages.mIds.insert(kMsgChemistryChanged); }

cTSWinProcPanelChemistry::~cTSWinProcPanelChemistry() noexcept {}

bool cTSWinProcPanelChemistry::QueryInterface(uint32_t riid, void **ppv)
{
    if (!ppv) return false;
    if (riid == cITSWinProcPanelChemistry::kIid) *ppv = static_cast<cITSWinProcPanelChemistry *>(this);
    else if (riid == cITSWinProcUCPSubPanel::kIID) *ppv = static_cast<cITSWinProcUCPSubPanel *>(this);
    else return cTSWinProcUCPSubPanel::QueryInterface(riid, ppv);
    AddRef();
    return true;
}

// ---- the window ------------------------------------------------------------------------------------------------------

bool cTSWinProcPanelChemistry::OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message)
{
    mWindow = As<cIGZWin>(window);
    if (!mWindow) return false;
    mThumbnails.resize(kThumbnailCount);
    for (uint32_t i = 0; i < kThumbnailCount; ++i) {
        cRZAutoRefCount<ifaces::cIGZWin> child;
        if (!mWindow->GetChildInterfaceRecursive(kFirstThumbnail + i, cIGZWin::kIid, child.AsPPVoid())) continue;
        mThumbnails[i] = new cTSWinProcChemistryThumbnail;
        mThumbnails[i]->OnGenMessage5(child.Get(), message);
    }
    mWindowMessages.AddNotifications(nullptr, As<cIGZUnknown>(window));
    return true;
}

bool cTSWinProcPanelChemistry::OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message)
{
    mWindowMessages.RemoveNotifications(nullptr, As<cIGZUnknown>(window));
    mWindow = nullptr;
    mThumbnails.clear();
    return cTSWinProcUCPSubPanel::OnGenMessage6(window, message);
}

bool cTSWinProcPanelChemistry::DoWinProcMessage(ifaces::cIGZWin *window, WindowMessage *message)
{
    if (message->id != kMsgChemistryChanged) return cRZWinProc4::DoWinProcMessage(window, message);
    if (IsWindowVisibleInHierarchy(As<cIGZWin>(window))) ShowAttractions();
    return true;
}

// ---- the attractions -------------------------------------------------------------------------------------------------

void cTSWinProcPanelChemistry::ShowAttractions()
{
    cITSGlobals *const globals = TSGlobals();
    if (globals && globals->GetUIBridge() && globals->GetAttractionManager()) {
        const cRZAutoRefCount<cITSPerson> person(
            static_cast<cITSUIBridge *>(globals->GetUIBridge())->GetSelectedPerson());
        if (person) {
            ShowInThumbnails(0, kTurnOnCount, AttractionsOf(person.Get(), {kTurnOns1, kTurnOns2, kTurnOns3}));
            ShowInThumbnails(kTurnOnCount, kThumbnailCount - kTurnOnCount,
                             AttractionsOf(person.Get(), {kTurnOffs1, kTurnOffs2, kTurnOffs3}));
        } else {
            ShowInThumbnails(0, kThumbnailCount, {});
        }
    }
    Redraw();
}

void cTSWinProcPanelChemistry::ShowInThumbnails(uint32_t first, uint32_t count, const cTSAttractionPtrVector &attractions)
{
    const auto end = std::min<uint32_t>(first + count, static_cast<uint32_t>(mThumbnails.size()));
    for (uint32_t i = first; i < end; ++i) {
        const uint32_t attraction = i - first;
        if (mThumbnails[i]) mThumbnails[i]->SetAttraction(attraction < attractions.size() ? attractions[attraction] : nullptr);
    }
}

void cTSWinProcPanelChemistry::Redraw()
{
    if (mWindow) mWindow->Invalidate();
}

// ---- the user control panel's side -----------------------------------------------------------------------------------

void cTSWinProcPanelChemistry::SetShown(bool shown)
{
    if (mWindow) {
        if (shown) mWindow->SetVisible(1);
        else mWindow->Hide();
    }
    if (shown) UnidentifiedPanel4();
}

bool cTSWinProcPanelChemistry::IsShown() { return mWindow && mWindow->IsVisible(); }

void cTSWinProcPanelChemistry::SetWantsShown(uint32_t look)
{
    if (!mWindow) return;
    auto *const window = As<ifaces::cIGZWin>(mWindow.Get());
    SetChildFlagNotify(window, kWantsShownFrameA, look, 0);
    SetChildFlagNotify(window, kWantsHiddenFrameA, look ^ 1, 0);
    SetChildFlagNotify(window, kWantsShownFrameB, look, 0);
    SetChildFlagNotify(window, kWantsHiddenFrameB, look ^ 1, 0);
}
