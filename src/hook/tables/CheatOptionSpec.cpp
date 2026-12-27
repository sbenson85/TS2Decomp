#include "hook/hooks.h"
#include "ts/CheatOptionSpec.h"

#include <new>

namespace {

// 0xaf88a0 (__thiscall, ret 4): the spec as the game's code constructs it in place.
CheatOptionSpec *__fastcall ConstructSpec(void *self, void *, bool helpOption)
{
    return new (self) CheatOptionSpec(helpOption);
}

// 0x2b3ef0 (__thiscall): destroys the spec without freeing its storage.
void __fastcall DestroySpec(CheatOptionSpec *self, void *)
{
    self->~CheatOptionSpec();
}

const HookSpec kHooks[] = {
    {"CheatOptionSpec_ctor", 0xaf88a0, 32, 0x2ac5c755, reinterpret_cast<void *>(&ConstructSpec)},
    {"CheatOptionSpec_dtor", 0x2b3ef0, 32, 0x0b3a8a67, reinterpret_cast<void *>(&DestroySpec)},
    {"CheatOptionSpec_Define", 0xaf90e0, 32, 0xcda849a6, MemberAddress<&CheatOptionSpec::Define>()},
    {"CheatOptionSpec_Parse", 0xafb500, 32, 0xc795af81, MemberAddress<&CheatOptionSpec::Parse>()},
    {"CheatOptionSpec_Help", 0xafa670, 32, 0xe95dea81, MemberAddress<&CheatOptionSpec::Help>()},
};
REGISTER_HOOKS(kHooks);

} // namespace
