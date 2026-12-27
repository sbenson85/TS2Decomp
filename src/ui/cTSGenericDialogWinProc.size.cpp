// The procedure of a dialog of buttons (src/ui/cTSGenericDialogWinProc.h). Built /O1 as the game's.
#include "ui/cTSGenericDialogWinProc.h"

#include "game/vtable.h"
#include "gz/cGZWinMgrW32.h"
#include "misc/UtilitiesC.h" // GetCachedServiceObjectD
#include "ui/NeighborhoodPanelParts.h"

#include <bit>

#pragma comment(linker, "/alternatename:_ts2_cTSGenericDialogWinProc_vftable=??_7cTSGenericDialogWinProc@nTSUI@@6B@")

namespace nTSUI {

namespace {
constexpr uint32_t kEndModal = 0xf; // the input event that ends a window's modal run: the window and the answer
}

cTSGenericDialogWinProc *__cdecl cTSGenericDialogWinProc::Create() { return new cTSGenericDialogWinProc; }

bool cTSGenericDialogWinProc::QueryInterface(uint32_t riid, void **ppv)
{
    if (riid != 1 && riid != cIGZWinProc::kIid) return false;
    *ppv = static_cast<cIGZWinProc *>(this);
    AddRef();
    return true;
}

uint32_t cTSGenericDialogWinProc::Release()
{
    if (mRefCount > 1) return --mRefCount;
    delete this;
    return 0;
}

bool cTSGenericDialogWinProc::DoWinProcMessage(ifaces::cIGZWin *window, WindowMessage *message)
{
    if (message->id != WindowMessage::kCommand || message->param1 != nhood_panel::kCommandButtonClick) return false;
    auto *const windows = static_cast<cIGZWinMgr *>(GetCachedServiceObjectD());
    windows->SendInputEvent(kEndModal, std::bit_cast<uintptr_t>(window), static_cast<uint32_t>(message->param2));
    return true;
}

} // namespace nTSUI

// ---- The game's RVAs ------------------------------------------------------------------------------------------------

using Adapters = cTSGenericDialogWinProcAdapters;

uint32_t __fastcall Adapters::Release(Self *self) { return self->Self::Release(); }
bool __fastcall Adapters::DoWinProcMessage(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message)
{
    return self->Self::DoWinProcMessage(window, message);
}
