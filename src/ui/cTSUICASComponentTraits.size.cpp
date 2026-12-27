// cTSUICASComponentTraits (src/ui/cTSUICASComponentTraits.h).
#include "ui/cTSUICASComponentTraits.h"

#include "ui/cIGZWinGen.h"

#pragma comment(linker, "/alternatename:_ts2_cTSUICASComponentTraits_vftable=??_7cTSUICASComponentTraits@nTSUICAS@@6BcGZWin@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSUICASComponentTraits_handler_vftable=??_7cTSUICASComponentTraits@nTSUICAS@@6BcITSUIWinHandler@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSUICASComponentTraits_component_vftable=??_7cTSUICASComponentTraits@nTSUICAS@@6BcITSUICASComponent@1@@")
#pragma comment(linker, "/alternatename:_ts2_cTSUICASComponentTraits_filter_vftable=??_7cTSUICASComponentTraits@nTSUICAS@@6BcIGZWinMessageFilter@@@")

extern "C" const OwnedVTable ts2_cTSUICASComponentTraits_vftable;
extern "C" const OwnedVTable ts2_cTSUICASComponentTraits_handler_vftable;
extern "C" const OwnedVTable ts2_cTSUICASComponentTraits_component_vftable;
extern "C" const OwnedVTable ts2_cTSUICASComponentTraits_filter_vftable;

namespace nTSUICAS {

const void *cTSUICASComponentTraits::OwnVTable() { return &ts2_cTSUICASComponentTraits_vftable; }
const void *cTSUICASComponentTraits::OwnHandlerVTable() { return &ts2_cTSUICASComponentTraits_handler_vftable; }
const void *cTSUICASComponentTraits::OwnComponentVTable() { return &ts2_cTSUICASComponentTraits_component_vftable; }
const void *cTSUICASComponentTraits::OwnFilterVTable() { return &ts2_cTSUICASComponentTraits_filter_vftable; }

cITSUICASComponent *__cdecl cTSUICASComponentTraits::Create() { return new cTSUICASComponentTraits; }

cTSUICASComponentTraits::cTSUICASComponentTraits() {}

cTSUICASComponentTraits::~cTSUICASComponentTraits() noexcept {}

namespace {

constexpr uint32_t kTraitsData = 0xc7; // of a pet's person data: cTSWinProcTraitsCtrl's bits

} // namespace

bool cTSUICASComponentTraits::QueryInterface(uint32_t riid, void **ppv)
{
    if (!ppv) return false;
    if (riid != cITSUICASComponentTraits::kIid) return cTSUICASComponent::QueryInterface(riid, ppv);
    *ppv = static_cast<cITSUICASComponentTraits *>(this);
    AddRef();
    return true;
}

bool cTSUICASComponentTraits::DoMessage(cGZMessage *message)
{
    switch (AsWindowMessage(message)->id) {
    case cTSWinProcRadioGroup::kChoiceChanged: TakeSign(); return true; // the traits' own choices end at their window
    case cTSWinProcTraitsCtrl::kTraitsChanged: TakeTraits(); return true;
    default: return cTSUICASComponent::DoMessage(message);
    }
}

bool cTSUICASComponentTraits::Init(cITSUISimEditor *editor)
{
    if (!cTSUICASComponent::Init(editor)) return false;
    cRZAutoRefCount<cIGZWinGen> window;
    if (GetChildInterfaceRecursive(kTraitsWindow, cIGZWinGen::kIID, window.AsPPVoid())) {
        mTraits = new cTSWinProcTraitsCtrl;
        mTraits->Attach(window.Get(), kFirstTraitWindow);
    }
    if (GetChildInterfaceRecursive(kSignWindow, cIGZWinGen::kIID, window.AsPPVoid())) {
        mSign = new cTSWinProcZodiacCtrl;
        mSign->Attach(window.Get());
    }
    return true;
}

bool cTSUICASComponentTraits::Shutdown()
{
    mTraits = nullptr;
    mSign = nullptr;
    return cTSUICASComponent::Shutdown();
}

bool cTSUICASComponentTraits::Open()
{
    ShowTraits();
    ShowSign();
    return cTSUICASComponent::Open();
}

void cTSUICASComponentTraits::NotifyPanels(uint32_t event)
{
    cTSUICASComponent::NotifyPanels(event);
    if (event & kChangedPersonality) Open();
}

void cTSUICASComponentTraits::TakeTraits()
{
    if (!mSimEditor || !mTraits) return;
    mSimEditor->SetPersonData(kTraitsData, static_cast<int16_t>(mTraits->GetBits()));
    ShowSign();
    mSimEditor->RecordUndoStep(kChangedPersonality);
}

void cTSUICASComponentTraits::TakeSign()
{
    if (!mSimEditor || !mSign) return;
    mSimEditor->SetStarSign(mSign->GetSign());
    ShowTraits();
    mSimEditor->RecordUndoStep(kChangedPersonality);
}

void cTSUICASComponentTraits::ShowTraits()
{
    if (mSimEditor && mTraits) mTraits->SetBits(static_cast<uint32_t>(mSimEditor->GetPersonData(kTraitsData)));
}

void cTSUICASComponentTraits::ShowSign()
{
    if (mSimEditor && mSign) mSign->SetSign(static_cast<int16_t>(mSimEditor->GetStarSign()));
}

} // namespace nTSUICAS
