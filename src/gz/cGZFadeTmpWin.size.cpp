#include "gz/cGZFadeTmpWin.h"

#include <new>
#include "ifaces/cIGZVariant.h"
#include "ifaces/cIGZWinMgr.h"
#include "rz/QueryInterfaces.h"
#include "rz/cRZVariant.h"

#pragma comment(linker, "/alternatename:_ts2_cGZFadeTmpWin_vftable=??_7cGZFadeTmpWin@@6B@")

// 0x92fda9 (68 bytes): the no-fade-out property needs only to be present, so its variant stays empty.
cGZFadeTmpWin::cGZFadeTmpWin()
{
    SetProperty(kNoFadeOutProperty, As<ifaces::cIGZVariant>(new cRZVariant()));
    SetFlag(kFlagTimerWindow, 1);
}

// 0x930f46 (27 bytes): the manager destroys the window (deferred while it is dispatching) once the fade is over.
bool cGZFadeTmpWin::OnTick(uint32_t)
{
    if (!IsFading()) mWinMgr->DestroyWindow(this);
    return true;
}

// ---- cGZFadeTmpWinAdapters: the hook rows' entry points ----

cGZFadeTmpWin *__fastcall cGZFadeTmpWinAdapters::Construct(void *memory, void *)
{
    return ::new (memory) cGZFadeTmpWin();
}

bool __fastcall cGZFadeTmpWinAdapters::OnTick(cGZFadeTmpWin *self, void *, uint32_t time)
{
    [[msvc::forceinline_calls]] return self->cGZFadeTmpWin::OnTick(time);
}
