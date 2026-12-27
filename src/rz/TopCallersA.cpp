#include "rz/TopCallersA.h"

#include "ifaces/cIGZWin.h"

#include <new>

namespace nTSWorld {

bool cWorldDBMessageData::QueryInterface(uint32_t riid, void **ppv)
{
    if (ppv == nullptr || riid != 1) return false;
    *ppv = this;
    AddRef();
    return true;
}

uint32_t cWorldDBMessageData::Release()
{
    if (--mRefCount != 0) return mRefCount;
    // The original stores the base vtable, then frees the block with operator delete (0x824624 -> free). The class has
    // no destructor slot, so the block is freed directly.
    ::operator delete(this);
    return 0;
}

} // namespace nTSWorld

uint8_t __cdecl SetWindowEnabled(ifaces::cIGZWin *window, uint32_t id, uint32_t enabled)
{
    // The original passes full dwords (`id` to slot 39, `enabled` to slot 83), but compares only
    // the low byte of the child's IsFlagSet answer (al) against `enabled`.
    auto *child = static_cast<ifaces::cIGZWin *>(window->GetChildWindowFromIDRecursive(id));
    if (!child) return 0;
    if (static_cast<uint8_t>(child->IsFlagSet(2)) != static_cast<uint8_t>(enabled)) child->SetFlag(2, enabled);
    return 1;
}
