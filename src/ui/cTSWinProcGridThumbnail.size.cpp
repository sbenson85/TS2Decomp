// cTSWinProcGridThumbnail (src/ui/cTSWinProcGridThumbnail.h).
#include "ui/cTSWinProcGridThumbnail.h"

#include "game/vtable.h"
#include "gz/cIGZWin.h"
#include "gz/cRZKeyboard.h"
#include "ifaces/cIGZWin.h"
#include "ifaces/cIGZWinMgr.h"
#include "misc/UtilitiesE.h" // PostWindowMessageWords
#include "ts/cTSSimSystem.h" // GetCachedWinMgr
#include "ui/cTSWinProcGrid.h"

#pragma comment(linker, "/alternatename:_ts2_cTSWinProcGridThumbnail_vftable=??_7cTSWinProcGridThumbnail@@6B@")
#pragma comment(linker, "/alternatename:_cTSWinProcGridThumbnail_Constructor=??0cTSWinProcGridThumbnail@@QAE@XZ")
#pragma comment(linker, "/alternatename:_cTSWinProcGridThumbnail_Destructor=??1cTSWinProcGridThumbnail@@UAE@XZ")

namespace {

// The modifier keys held down now, none without a window manager or its keyboard.
uint32_t HeldModifierKeys()
{
    auto *const manager = static_cast<ifaces::cIGZWinMgr *>(GetCachedWinMgr());
    cIGZKeyboard *const keyboard = manager ? static_cast<cIGZKeyboard *>(manager->GetKeyboard()) : nullptr;
    return keyboard ? keyboard->GetModifiers() : 0;
}

} // namespace

cTSWinProcGridThumbnail::cTSWinProcGridThumbnail() {}

cTSWinProcGridThumbnail::~cTSWinProcGridThumbnail() noexcept {}

bool cTSWinProcGridThumbnail::QueryInterface(uint32_t riid, void **ppv)
{
    if (riid != kIID || !ppv) return cRZWinProc4::QueryInterface(riid, ppv);
    *ppv = this;
    AddRef();
    return true;
}

bool cTSWinProcGridThumbnail::OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *)
{
    if (!window) return false;
    mWindow = window;
    mWindow->GetChildInterface(GetPictureId(), cIGZWinBitmap::kIID, mPicture.AsPPVoid());
    mWindow->GetChildInterface(GetButtonId(), cIGZWinBtn::kIID, mButton.AsPPVoid());
    return true;
}

bool cTSWinProcGridThumbnail::OnGenMessage6(ifaces::cIGZWin *, WindowMessage *)
{
    mButton = nullptr;
    mPicture = nullptr;
    mWindow = nullptr;
    return true;
}

bool cTSWinProcGridThumbnail::OnCommand(ifaces::cIGZWin *, WindowMessage *message)
{
    if (message->param1 != static_cast<int32_t>(kCommandButtonClick) || !mButton) return false;
    auto *const button = As<ifaces::cIGZWin>(mButton->GetWindow());
    if (static_cast<uint32_t>(message->param2) != button->GetID()) return false;
    auto *const cell = static_cast<ifaces::cIGZWin *>(button->GetParent());
    if (!cell) return false;
    auto *const grid = static_cast<cIGZWin *>(cell->GetParent());
    if (!grid) return false;
    PostWindowMessageWords(grid, cTSWinProcGrid::kMsgItemSelected, GetItemId(), HeldModifierKeys(), GetItemData());
    return true;
}

void cTSWinProcGridThumbnail::SetSelected(bool selected)
{
    if (!mButton) return;
    if (selected) {
        mButton->SetOn();
    } else {
        mButton->SetOff();
    }
}

bool cTSWinProcGridThumbnail::SetTooltip(const cIGZString *text) { return mButton && mButton->SetTooltip(text); }

void cTSWinProcGridThumbnail::FindButton()
{
    mWindow->GetChildInterface(GetButtonId(), cIGZWinBtn::kIID, mButton.AsPPVoid());
}

// ---- the hooks' adapters ---------------------------------------------------------------------------------------------

using Adapters = cTSWinProcGridThumbnailAdapters;

bool __fastcall Adapters::OnGenMessage5(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message)
{
    return self->Self::OnGenMessage5(window, message);
}
bool __fastcall Adapters::OnGenMessage6(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message)
{
    return self->Self::OnGenMessage6(window, message);
}
bool __fastcall Adapters::OnCommand(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message)
{
    return self->Self::OnCommand(window, message);
}
bool __fastcall Adapters::SetTooltip(Self *self, void *, const cIGZString *text) { return self->SetTooltip(text); }
