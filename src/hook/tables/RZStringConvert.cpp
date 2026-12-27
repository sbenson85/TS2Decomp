#include "hook/hooks.h"
#include "rz/RZStringConvert.h"

// cRZString's text into the standard strings (src/rz/RZStringConvert.cpp).
namespace {

const HookSpec kHooks[] = {
    {"rzstring_CopyText", 0x1ad324, 18, 0xba6d7ec6, reinterpret_cast<void *>(&rzstring::CopyText)},
    {"rzstring_CopyWidened", 0x1ad336, 32, 0x84041dfb, reinterpret_cast<void *>(&rzstring::CopyWidened)},
};
REGISTER_HOOKS(kHooks);

} // namespace
