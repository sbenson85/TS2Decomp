// cTSWinProcZodiacCtrl (src/ui/cTSWinProcZodiacCtrl.h). Built /O1 as the game's.
#include "ui/cTSWinProcZodiacCtrl.h"

#include "game/vtable.h"
#include "gz/cGZWin.h" // SetChildFlagNotify
#include "gz/cIGZWin.h"
#include "gz/cIGZWinBtn.h"
#include "rz/cRZString.h"
#include "ts/ZodiacNames.h"

#pragma comment(linker, "/alternatename:_ts2_cTSWinProcZodiacCtrl_vftable=??_7cTSWinProcZodiacCtrl@@6B@")

extern "C" const OwnedVTable ts2_cTSWinProcZodiacCtrl_vftable;
const void *cTSWinProcZodiacCtrl::OwnVTable() { return &ts2_cTSWinProcZodiacCtrl_vftable; }

cTSWinProcZodiacCtrl::cTSWinProcZodiacCtrl() {}

cTSWinProcZodiacCtrl::~cTSWinProcZodiacCtrl() noexcept {}

bool cTSWinProcZodiacCtrl::Attach(cIGZUnknown *window)
{
    constexpr uint32_t kFirstSign = kSignButtons | 1;
    if (cTSWinProcRadioGroup::Attach(window, kFirstSign, kSignButtons | kZodiacSignCount, kFirstSign) != kZodiacSignCount)
        return false;
    mWindow->GetChildInterfaceRecursive(kSignName, cIGZWin::kIid, mName.AsPPVoid());
    ShowPicture();
    ShowName();
    return true;
}

// The low word of the button's id is the sign (0x75e567).
uint16_t cTSWinProcZodiacCtrl::GetSign() const { return static_cast<uint16_t>(GetSelected()); }

void cTSWinProcZodiacCtrl::SetSign(int16_t sign)
{
    Select(kSignButtons | sign);
    ShowPicture();
    ShowName();
}

bool cTSWinProcZodiacCtrl::OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message)
{
    mName = nullptr;
    return cTSWinProcRadioGroup::OnGenMessage6(window, message);
}

void cTSWinProcZodiacCtrl::OnButton(uint32_t id)
{
    cTSWinProcRadioGroup::OnButton(id);
    ShowPicture();
    ShowName();
}

void cTSWinProcZodiacCtrl::ShowPicture()
{
    const uint16_t shown = GetSign();
    for (uint32_t sign = 1; sign <= kZodiacSignCount; ++sign)
        SetChildFlagNotify(As<ifaces::cIGZWin>(mWindow.Get()), kSignPictures | sign, sign == shown, 0);
}

void cTSWinProcZodiacCtrl::ShowName()
{
    if (!mName) return;
    const cRZString name(GetZodiacSignName(static_cast<int16_t>(GetSign())));
    mName->SetCaption(&name);
}
