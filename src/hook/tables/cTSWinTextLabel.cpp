#include "hook/hooks.h"
#include "ui/cTSWinTextLabel.h"

#include <cstdint>

namespace {

// The game's objects (their vtables the game's) reach our members through these: virtual members are hooked through
// qualified calls, never their member pointers. The game calls through the cGZWin face at +4.
bool __fastcall ContainsScreenPoint(cGZWin *self, void *, int32_t x, int32_t y)
{
    return static_cast<cTSWinTextLabel *>(self)->cTSWinTextLabel::ContainsScreenPoint(x, y);
}

const HookSpec kHooks[] = {
    {"cTSWinTextLabel_ContainsScreenPoint", 0x62a6c4, 32, 0xb0b21fa9, reinterpret_cast<void *>(&ContainsScreenPoint)},
    {"cTSWinTextLabel_Create", 0x62a689, 32, 0x2168d89b, reinterpret_cast<void *>(&cTSWinTextLabel::Create)},
};
REGISTER_HOOKS(kHooks);

} // namespace
