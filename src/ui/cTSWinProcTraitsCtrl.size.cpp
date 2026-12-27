// cTSWinProcTraitsCtrl (src/ui/cTSWinProcTraitsCtrl.h). Built /O1 as the game's.
#include "ui/cTSWinProcTraitsCtrl.h"

#include "game/vtable.h"
#include "gz/cIGZWin.h"
#include "misc/UtilitiesE.h" // PostWindowMessageWords
#include "ui/cIGZWinGen.h"

#pragma comment(linker, "/alternatename:_ts2_cTSWinProcTraitsCtrl_vftable=??_7cTSWinProcTraitsCtrl@@6B@")

extern "C" const OwnedVTable ts2_cTSWinProcTraitsCtrl_vftable;
const void *cTSWinProcTraitsCtrl::OwnVTable() { return &ts2_cTSWinProcTraitsCtrl_vftable; }

cTSWinProcTraitsCtrl::cTSWinProcTraitsCtrl() {}

cTSWinProcTraitsCtrl::~cTSWinProcTraitsCtrl() noexcept {}

int32_t cTSWinProcTraitsCtrl::Attach(cIGZUnknown *window, uint32_t firstId)
{
    if (!window || !static_cast<cIGZWinGen *>(window)->SetWinProc(this)) return -1;
    int32_t count = 0;
    for (uint32_t i = 0; i < kTraits; ++i) {
        cRZAutoRefCount<cIGZWinGen> child;
        if (!mWindow->GetChildInterface(firstId + i, cIGZWinGen::kIID, child.AsPPVoid())) continue;
        mTraits[i] = new cTSWinProcRadioGroup;
        mTraits[i]->Attach(child.Get(), kFirstEnd, kSecondEnd, kNeither);
        ++count;
    }
    SetBits(0);
    return count;
}

uint32_t cTSWinProcTraitsCtrl::GetBits() const
{
    uint32_t bits = 0;
    for (uint32_t i = 0; i < kTraits; ++i) {
        if (!mTraits[i]) continue;
        const uint32_t selected = mTraits[i]->GetSelected();
        if (selected == kFirstEnd) bits |= 1u << (2 * i);
        else if (selected == kSecondEnd) bits |= 2u << (2 * i);
    }
    return bits;
}

void cTSWinProcTraitsCtrl::SetBits(uint32_t bits)
{
    for (uint32_t i = 0; i < kTraits; ++i) {
        if (!mTraits[i]) continue;
        const uint32_t trait = bits >> (2 * i);
        mTraits[i]->Select(trait & 1 ? kFirstEnd : trait & 2 ? kSecondEnd : kNeither);
    }
}

bool cTSWinProcTraitsCtrl::DoWinProcMessage(ifaces::cIGZWin *window, WindowMessage *message)
{
    if (message->id != cTSWinProcRadioGroup::kChoiceChanged) return cRZWinProc4::DoWinProcMessage(window, message);
    TellParent();
    return true;
}

bool cTSWinProcTraitsCtrl::OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *)
{
    if (!window) return false;
    mWindow = As<cIGZWin>(window);
    return true;
}

bool cTSWinProcTraitsCtrl::OnGenMessage6(ifaces::cIGZWin *, WindowMessage *)
{
    for (auto &trait : mTraits) trait = nullptr;
    mWindow = nullptr;
    return true;
}

void cTSWinProcTraitsCtrl::TellParent()
{
    PostWindowMessageWords(As<cIGZWin>(mWindow->GetParent()), kTraitsChanged, GetBits(), 0, 0);
}
