// cTSUICASComponentSimBin (src/ui/cTSUICASComponentSimBin.h).
#include "ui/cTSUICASComponentSimBin.h"

#include "ui/cITSUISimEditor.h"

#pragma comment(linker, "/alternatename:_ts2_cTSUICASComponentSimBin_vftable=??_7cTSUICASComponentSimBin@nTSUICAS@@6BcGZWin@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSUICASComponentSimBin_handler_vftable=??_7cTSUICASComponentSimBin@nTSUICAS@@6BcITSUIWinHandler@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSUICASComponentSimBin_component_vftable=??_7cTSUICASComponentSimBin@nTSUICAS@@6BcITSUICASComponent@1@@")
#pragma comment(linker, "/alternatename:_ts2_cTSUICASComponentSimBin_filter_vftable=??_7cTSUICASComponentSimBin@nTSUICAS@@6BcIGZWinMessageFilter@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSUICASComponentSimBin_bin_vftable=??_7cTSUICASComponentSimBin@nTSUICAS@@6B@")

extern "C" const OwnedVTable ts2_cTSUICASComponentSimBin_vftable;
extern "C" const OwnedVTable ts2_cTSUICASComponentSimBin_handler_vftable;
extern "C" const OwnedVTable ts2_cTSUICASComponentSimBin_component_vftable;
extern "C" const OwnedVTable ts2_cTSUICASComponentSimBin_filter_vftable;
extern "C" const OwnedVTable ts2_cTSUICASComponentSimBin_bin_vftable;

namespace nTSUICAS {

const void *cTSUICASComponentSimBin::OwnVTable() { return &ts2_cTSUICASComponentSimBin_vftable; }
const void *cTSUICASComponentSimBin::OwnHandlerVTable() { return &ts2_cTSUICASComponentSimBin_handler_vftable; }
const void *cTSUICASComponentSimBin::OwnComponentVTable() { return &ts2_cTSUICASComponentSimBin_component_vftable; }
const void *cTSUICASComponentSimBin::OwnFilterVTable() { return &ts2_cTSUICASComponentSimBin_filter_vftable; }
const void *cTSUICASComponentSimBin::OwnBinVTable() { return &ts2_cTSUICASComponentSimBin_bin_vftable; }

cITSUICASComponent *__cdecl cTSUICASComponentSimBin::Create() { return new cTSUICASComponentSimBin; }

cTSUICASComponentSimBin::cTSUICASComponentSimBin() {}

cTSUICASComponentSimBin::~cTSUICASComponentSimBin() noexcept {}

bool cTSUICASComponentSimBin::QueryInterface(uint32_t riid, void **ppv)
{
    if (riid != cITSUICASComponentSimBin::kIid) return cTSUICASComponentBin::QueryInterface(riid, ppv);
    if (!ppv) return false;
    *ppv = static_cast<cITSUICASComponentSimBin *>(this);
    cTSUICASComponentSimBin::AddRef();
    return true;
}

bool cTSUICASComponentSimBin::Init(cITSUISimEditor *editor)
{
    constexpr auto kOnGenderTab = static_cast<cTSUIButtonHandler>(&cTSUICASComponentSimBin::OnGenderTab);
    constexpr auto kOnAgeTab = static_cast<cTSUIButtonHandler>(&cTSUICASComponentSimBin::OnAgeTab);

    cTSUICASComponentBin::Init(editor);
    AddTabGroup(&mGenderTabs);
    mGenderTabs.Init(Self(), this, kFirstGenderTab, kGenderTabCount, kFirstGenderTab);
    for (uint32_t i = 0; i < kGenderTabCount; ++i) mGenderTabs.SetHandlers(kFirstGenderTab + i, kOnGenderTab, kOnGenderTab);
    AddTabGroup(&mAgeTabs);
    mAgeTabs.Init(Self(), this, kFirstAgeTab, kAgeTabCount, kFirstAgeTab + kEditorAdult);
    for (uint32_t i = 0; i < kAgeTabCount; ++i) mAgeTabs.SetHandlers(kFirstAgeTab + i, kOnAgeTab, kOnAgeTab);
    return true;
}

bool cTSUICASComponentSimBin::Open()
{
    if (!IsActive()) {
        SetVisible(true);
        mAgeTabs.Select(kFirstAgeTab + mSimEditor->GetAgeCode(), true, false); // nothing for an age without a tab
        mGenderTabs.Select(mSimEditor->GetGenderCode() == 1 ? kFirstGenderTab : kFirstGenderTab + 1, true, false);
        mSimEditor->Refresh(true, true);
        SetItemsChanged(true);
    }
    return cTSUICASComponentBin::Open();
}

bool cTSUICASComponentSimBin::Close()
{
    Hide();
    return cTSUICASComponentBin::Close();
}

void cTSUICASComponentSimBin::OnGenderTab(uint32_t tabId)
{
    if (mGenderTabs.GetSelected() != tabId) return;
    mSimEditor->SetGenderCode(tabId == kFirstGenderTab ? 1 : 0);
    ShowOtherSims();
}

void cTSUICASComponentSimBin::OnAgeTab(uint32_t tabId)
{
    if (mAgeTabs.GetSelected() != tabId) return;
    mSimEditor->SetAgeCode(tabId - kFirstAgeTab);
    ShowOtherSims();
}

void cTSUICASComponentSimBin::ShowOtherSims()
{
    SetItemsChanged(true);
    mSimEditor->Refresh(true, true);
    Open();
}

bool __fastcall cTSUICASComponentSimBinAdapters::QueryInterface(cTSUICASComponentSimBin *self, void *, uint32_t riid, void **ppv)
{
    return self->cTSUICASComponentSimBin::QueryInterface(riid, ppv);
}

} // namespace nTSUICAS
