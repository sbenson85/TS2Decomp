// cTSUICASComponentGenetics (src/ui/cTSUICASComponentGenetics.h).
#include "ui/cTSUICASComponentGenetics.h"

#include "cas/cITSCASBodyPartSystem.h"
#include "ifaces/cIGZWin.h"
#include "rz/ServiceGetters.h"
#include "ui/CASPetPanelParts.h"
#include "ui/cTSUISimEditor.h"

#pragma comment(linker, "/alternatename:_ts2_cTSUICASComponentGenetics_vftable=??_7cTSUICASComponentGenetics@nTSUICAS@@6BcGZWin@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSUICASComponentGenetics_handler_vftable=??_7cTSUICASComponentGenetics@nTSUICAS@@6BcITSUIWinHandler@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSUICASComponentGenetics_component_vftable=??_7cTSUICASComponentGenetics@nTSUICAS@@6BcITSUICASComponent@1@@")
#pragma comment(linker, "/alternatename:_ts2_cTSUICASComponentGenetics_filter_vftable=??_7cTSUICASComponentGenetics@nTSUICAS@@6BcIGZWinMessageFilter@@@")

extern "C" const OwnedVTable ts2_cTSUICASComponentGenetics_vftable;
extern "C" const OwnedVTable ts2_cTSUICASComponentGenetics_handler_vftable;
extern "C" const OwnedVTable ts2_cTSUICASComponentGenetics_component_vftable;
extern "C" const OwnedVTable ts2_cTSUICASComponentGenetics_filter_vftable;

namespace nTSUICAS {

const void *cTSUICASComponentGenetics::OwnVTable() { return &ts2_cTSUICASComponentGenetics_vftable; }
const void *cTSUICASComponentGenetics::OwnHandlerVTable() { return &ts2_cTSUICASComponentGenetics_handler_vftable; }
const void *cTSUICASComponentGenetics::OwnComponentVTable() { return &ts2_cTSUICASComponentGenetics_component_vftable; }
const void *cTSUICASComponentGenetics::OwnFilterVTable() { return &ts2_cTSUICASComponentGenetics_filter_vftable; }

cITSUICASComponent *__cdecl cTSUICASComponentGenetics::Create() { return new cTSUICASComponentGenetics; }

cTSUICASComponentGenetics::cTSUICASComponentGenetics() {}

cTSUICASComponentGenetics::~cTSUICASComponentGenetics() noexcept {}

namespace {

// param3: another message, for this window: a key, forwarded by a child window
constexpr uint32_t kWrappedMessage = 0x1a;

// The windows of the tabs, in their order.
constexpr uint32_t kHairWindow = 0x6cb8a784;
constexpr uint32_t kFaceWindows[] = {0x8cb8a7a5, 0xacb8a7bb, 0x2cb8a844, 0x4cb8a856, 0x4cb8a868, 0xed2a53c1};
static_assert(1 + std::size(kFaceWindows) == cTSUICASComponentGenetics::kTabCount);
// The panels a face tab's window can have.
constexpr uint32_t kFacePanelIds[cTSUICASComponentGenetics::kPanelsPerFaceTab] = {0x4ca50588, 0xacb8a9ae, 0xacb8a9af};

nTSCASCore::cITSCASBodyPartSystem *BodyPartSystem()
{
    return CachedService<nTSCASCore::cITSCASBodyPartSystem, ts2_rva_10faf70, 0xeb7d6513, 0xcb7d64f8>();
}

void AddPanel(cTSUICASComponent *panel, cITSUICASComponent *inner)
{
    nTSUICAS::AddPanel(*panel, inner);
}

void SetOpen(cITSUICASComponent *panel, bool open)
{
    if (open) {
        panel->GetWindow()->SetVisible(true);
        panel->Open();
    } else {
        panel->GetWindow()->Hide();
        panel->Close();
    }
}

} // namespace

bool cTSUICASComponentGenetics::QueryInterface(uint32_t riid, void **ppv)
{
    if (riid != cITSUICASComponentGenetics::kIid) return cTSUICASComponent::QueryInterface(riid, ppv);
    if (!ppv) return false;
    *ppv = static_cast<cITSUICASComponentGenetics *>(this);
    cTSUICASComponentGenetics::AddRef();
    return true;
}

bool cTSUICASComponentGenetics::DoMessage(cGZMessage *message)
{
    if (!IsActivated()) return false;
    if (message->mId == kWrappedMessage) return DoMessage(reinterpret_cast<cGZMessage *>(message->mData3));
    return cTSUICASComponent::DoMessage(message);
}

void cTSUICASComponentGenetics::RefreshItems() { mPartTabs.Select(mPartTabs.GetSelected(), true, true); }

bool cTSUICASComponentGenetics::Init(cITSUISimEditor *editor)
{
    constexpr auto kOnHairTab = static_cast<cTSUIButtonHandler>(&cTSUICASComponentGenetics::OnHairTab);
    constexpr auto kOnFaceTab = static_cast<cTSUIButtonHandler>(&cTSUICASComponentGenetics::OnFaceTab);

    cTSUICASComponent::Init(editor);
    AddTabGroup(&mPartTabs);
    mPartTabs.Init(Self(), this, kHairTab, kTabCount, kHairTab);
    mPartTabs.SetHandlers(kHairTab, kOnHairTab, kOnHairTab);
    mPartTabs.AddWindowToShow(kHairTab, kHairWindow);
    mPartTabs.AddWindowToHide(kHairTab, kHairWindow);
    uint32_t tabId = kHairTab;
    for (const uint32_t window : kFaceWindows) {
        ++tabId;
        mPartTabs.SetHandlers(tabId, kOnFaceTab, kOnFaceTab);
        mPartTabs.AddWindowToShow(tabId, window);
        mPartTabs.AddWindowToHide(tabId, window);
    }

    const cRZAutoRefCount<ifaces::cIGZWin> hairWindow(GetChildWindowFromIDRecursive(kHairWindow));
    if (hairWindow) {
        cRZAutoRefCount<cITSUICASComponent> hair;
        if (hairWindow->GetChildInterfaceRecursive(kHairPanel, cITSUICASComponent::kIid, hair.AsPPVoid())) {
            AddPanel(this, hair.Get());
            hair->GetWindow()->Hide();
        }
    }
    tabId = kHairTab;
    for (const uint32_t window : kFaceWindows) TakeFacePanels(window, ++tabId);
    return true;
}

void cTSUICASComponentGenetics::TakeFacePanels(uint32_t windowId, uint32_t tabId)
{
    const cRZAutoRefCount<ifaces::cIGZWin> window(GetChildWindowFromIDRecursive(windowId));
    if (!window) return;
    FacePanels found;
    for (uint32_t i = 0; i < kPanelsPerFaceTab; ++i) {
        cRZAutoRefCount<cITSUICASComponent> panel;
        if (!window->GetChildInterfaceRecursive(kFacePanelIds[i], cITSUICASComponent::kIid, panel.AsPPVoid())) continue;
        AddPanel(this, panel.Get());
        panel->GetWindow()->Hide();
        found.mPanels[i] = panel.Get();
    }
    mFacePanels[tabId] = found;
}

bool cTSUICASComponentGenetics::Shutdown()
{
    mFacePanels.clear();
    return cTSUICASComponent::Shutdown();
}

bool cTSUICASComponentGenetics::Update(uint32_t time)
{
    cTSUICASComponent::Update(time);
    return true;
}

bool cTSUICASComponentGenetics::Open()
{
    if (!IsActive()) {
        SetItemsChanged(true);
        mPartTabs.Select(kHairTab, true, true);
        mSimEditor->QueueEvent(cTSUISimEditor::kEditSimFace, 0);
    }
    return cTSUICASComponent::Open();
}

bool cTSUICASComponentGenetics::Close()
{
    if (IsActive()) mSimEditor->QueueEvent(cTSUISimEditor::kDoneEditSimFace, 0);
    BodyPartSystem()->PushKind0(""); // the morphs that follow are of no region
    return cTSUICASComponent::Close();
}

void cTSUICASComponentGenetics::OnHairTab(uint32_t tabId)
{
    cRZAutoRefCount<cITSUICASComponent> hair;
    if (GetChildInterfaceRecursive(kHairPanel, cITSUICASComponent::kIid, hair.AsPPVoid()))
        SetOpen(hair.Get(), mPartTabs.GetSelected() == tabId);
}

// 0x5ef4ac, and 0x5ef4a7, which jumps to it.
void cTSUICASComponentGenetics::OnFaceTab(uint32_t tabId)
{
    const auto tab = mFacePanels.find(tabId);
    if (tab == mFacePanels.end()) return;
    for (cITSUICASComponent *const panel : tab->second.mPanels) {
        if (panel) SetOpen(panel, mPartTabs.GetSelected() == tabId);
    }
}

bool __fastcall cTSUICASComponentGeneticsAdapters::QueryInterface(cTSUICASComponentGenetics *self, void *, uint32_t riid, void **ppv)
{
    return self->cTSUICASComponentGenetics::QueryInterface(riid, ppv);
}

} // namespace nTSUICAS
