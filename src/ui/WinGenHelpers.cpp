#include "ui/WinGenHelpers.h"

#include "gz/cGZWinProcMgr.h"
#include "gz/cIGZWin.h" // WindowMessage
#include "rz/ServiceGetters.h"
#include "ui/cGZWinGen.h"

#include <algorithm>

namespace {

constexpr int32_t kLargestGutter = 255;

} // namespace

// 0xb6e560
bool __cdecl QueryWinGen(cIGZUnknown *window, cRZAutoRefCount<cIGZWinGen> &gen)
{
    return window && window->QueryInterface(cIGZWinGen::kIID, gen.AsPPVoid());
}

// 0xb6e440
bool __cdecl SetWinGenFlag(cIGZUnknown *window, uint32_t mask, bool on)
{
    cRZAutoRefCount<cIGZWinGen> gen;
    return QueryWinGen(window, gen) && gen->SetGenFlag(mask, on);
}

// 0xb6e4c0
bool __cdecl SetWinGenGutters(cIGZUnknown *window, int32_t x, int32_t y)
{
    cRZAutoRefCount<cIGZWinGen> gen;
    return QueryWinGen(window, gen) && gen->SetGutters(std::clamp(x, 0, kLargestGutter), std::clamp(y, 0, kLargestGutter));
}

// 0xb6e330
bool __cdecl SetWinGenAttachment(cIGZUnknown *window, uint32_t id, cIGZUnknown *object)
{
    cRZAutoRefCount<cIGZWinGen> gen;
    if (!QueryWinGen(window, gen)) return false;
    gen->SetAttachment(id, object);
    return true;
}

// 0xb6e3b0
bool __cdecl UpdateWinGenLayout(cIGZUnknown *window)
{
    cRZAutoRefCount<cIGZWinGen> gen;
    if (!QueryWinGen(window, gen)) return false;
    WindowMessage message{cGZWinGen::kUpdateLayoutMessage, gen->GetWindow()->GetID(), 0, 0};
    gen->GetWindow()->DoMessage(reinterpret_cast<cGZMessage *>(&message));
    return true;
}

// 0xb6dac0
bool __cdecl CreateProcWithWindow(uint32_t classId, uint32_t iid, void **window)
{
    cRZAutoRefCount<cIGZWinProcMgr> manager;
    QueryServiceInto<cGZWinProcMgr::kServiceId, cIGZWinProcMgr::kIid>(manager.AsPPVoid());
    return manager && manager->CreateProcForDefaultWindow(classId, iid, window);
}

// 0xb6db40
bool __cdecl AttachProcToNewWindow(cIGZUnknown *proc, uint32_t iid, void **window)
{
    cRZAutoRefCount<cIGZWinProcMgr> manager;
    QueryServiceInto<cGZWinProcMgr::kServiceId, cIGZWinProcMgr::kIid>(manager.AsPPVoid());
    return manager && manager->AttachProcToDefaultWindow(proc, iid, window);
}
