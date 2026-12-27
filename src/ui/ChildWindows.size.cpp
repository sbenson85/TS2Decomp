// src/ui/ChildWindows.h
#include "ui/ChildWindows.h"

#include "gz/cIGZWin.h"
#include "gz/cIGZWinProc.h"
#include "gz/cRZAutoRefCount.h"
#include "ifaces/cIGZWin.h"
#include "ui/cIGZWinGen.h"

bool __cdecl AttachChildWinProc(cIGZWin *parent, uint32_t id, cIGZUnknown *object)
{
    cRZAutoRefCount<cIGZWinGen> window;
    if (!parent->GetChildInterface(id, cIGZWinGen::kIID, window.AsPPVoid())) return false;
    cRZAutoRefCount<cIGZWinProc> winProc;
    if (!object->QueryInterface(cIGZWinProc::kIid, winProc.AsPPVoid())) return false;
    return window->SetWinProc(winProc.Get());
}

bool __cdecl IsChildVisible(cIGZWin *parent, uint32_t id)
{
    ifaces::cIGZWin *const child = parent->GetChildWindowFromIDRecursive(id);
    return child && child->IsFlagSet(1);
}
