#include "ui/UIWinProcs.h"
#include "gz/PadSlots.h"
#include "gz/cIGZUnknown.h"

namespace {

// The cGZWinMsgBoxAt252 face sits at +0xfc of its primary object.
constexpr ptrdiff_t kMsgBoxFaceOffset = 0xfc;

// cGZWinMsgBox primary slot 5 (Teardown, +0x14). The original (0x9529e5) tail-jumps directly to [eax+0x14], passing
// full eax through unchanged. tests/ui_win_procs.cpp (ForwardToTeardown, lines 106/119) asserts full 32-bit eax
// pass-through against gMsgBoxSlot5Result, so this wrapper returns uint32_t instead of bool.
class cIGZWinRawTeardown : public padslots::PadAfter<cIGZUnknown, 2> {
public:
    virtual uint32_t TeardownRaw() = 0; // slot 5 (+0x14)
};

} // namespace

// 0x9529e5 (11 bytes): add ecx, -0xfc; mov eax, [ecx]; jmp [eax+0x14]; slot 5 of cIGZWin is Teardown
uint32_t cGZWinMsgBoxAt252::ForwardToTeardown()
{
    auto *const window = reinterpret_cast<cIGZWinRawTeardown *>(reinterpret_cast<uint8_t *>(this) - kMsgBoxFaceOffset);
    return window->TeardownRaw();
}
