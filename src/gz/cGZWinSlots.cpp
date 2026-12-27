// cGZWin's speed-built bodies, like the original's drawing path: slot 138, the queued draws and the buffer's
// transparency (the rest of the slots are in cGZWinSlots.size.cpp).
#include "gz/cGZWin.h"
#include "gz/cGZLegacyHandlers.h"
#include "gz/cIGZBuffer.h"
#include "ifaces/cIGZWin.h"
#include "rz/MiscHelpersB.h"

namespace {

// The UI defaults' colour id for the transparent colour of window buffers.
constexpr uint32_t kBufferTransparentColor = 0x8963f6c;

} // namespace

// 0x931ca0 (92 bytes): the window, then its buffer. A window whose parent is not drawn into a buffer (or that
// draws itself) then draws the windows queued while it drew, and drops them from the state.
bool cGZWin::DrawTreeInto(WinDrawState *state)
{
    uint32_t queuedBefore = state->queuedCount;
    bool drawn = DrawWindow(state) && DrawBuffer(state);
    if ((mFlags & kFlagDrawsItself) || !mParent || !reinterpret_cast<cGZWin *>(mParent)->mDrawsIntoWindowBuffer)
        state->DrawQueuedFrom(queuedBefore);
    return drawn;
}

// 0x930e20 (80 bytes): the count read once; a window drawn may queue more (the vector is indexed, not iterated,
// as it may grow), which stay queued past the count and are dropped with the rest.
void cGZWin::WinDrawState::DrawQueuedFrom(uint32_t first)
{
    const uint32_t count = queuedCount;
    for (uint32_t i = first; i < count; ++i) queued[i]->DrawTreeInto(this);
    queued.erase(queued.begin() + first, queued.end());
    queuedCount = first;
}

// 0x933f60 (81 bytes): with `on`, the UI defaults' transparent colour; false without a buffer or the service.
bool cGZWin::ApplyBufferTransparency(bool on)
{
    if (!mBuffer) return false;
    if (on) {
        auto *defaults = static_cast<cIGZUIDefaults *>(GetCachedServiceObjectB());
        if (!defaults) return false;
        mBuffer->SetTransparency(defaults->GetColor(kBufferTransparentColor));
    } else {
        mBuffer->RemoveTransparency();
    }
    return true;
}

// Hook-table adapters (src/hook/tables/cGZWin.cpp) for the members defined in this file.
bool __fastcall cGZWinAdapters::DrawTreeInto(cGZWin *self, void *, cGZWin::WinDrawState *state)
{
    [[msvc::forceinline_calls]] return self->cGZWin::DrawTreeInto(state);
}
