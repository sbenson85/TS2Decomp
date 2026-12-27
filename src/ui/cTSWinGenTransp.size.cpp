#include "ui/cTSWinGenTransp.h"

#include "ifaces/cIGZWin.h"

#pragma comment(linker, "/alternatename:_ts2_cTSWinGenTransp_vftable=??_7cTSWinGenTransp@@6BcGZWin@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinGenTransp_cIGZWinGen_vftable=??_7cTSWinGenTransp@@6BcIGZWinGen@@@")

cTSWinGenTransp::cTSWinGenTransp() = default;
cTSWinGenTransp::~cTSWinGenTransp() noexcept = default;

cIGZWinGen *__cdecl cTSWinGenTransp::Create() { return new cTSWinGenTransp; }

bool cTSWinGenTransp::IsBufferPixelTransparent(int32_t x, int32_t y)
{
    void *hit = nullptr;
    ChildList *const block = LockChildren();
    if (!block->windows.empty()) {
        AddOffset(&x, &y); // the children are asked in screen coordinates
        for (ifaces::cIGZWin *child : block->windows) {
            if (child->IsFlagSet(kFlagVisible) && !child->IsFlagSet(kFlagIgnoresMouse) && child->ContainsScreenPoint(x, y)) {
                hit = child->FindActiveWindowAt(x, y);
                if (hit) break;
            }
        }
    }
    UnlockChildren(block);
    return hit == nullptr;
}
