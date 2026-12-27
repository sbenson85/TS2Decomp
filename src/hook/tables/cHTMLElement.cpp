#include "hook/hooks.h"
#include "ui/cHTMLElement.h"

namespace {

const HookSpec kHooks[] = {
    {"cHTMLElement_vf7", 0x9892c0, 32, 0xae76610a, reinterpret_cast<void *>(&cHTMLElementAdapters::HitTest)},
    {"FUN_a05bbc56", 0x5bbc56, 32, 0x39b6aff6, MemberAddress(&HTMLRect::Contains)},
    {"cHTMLElement_vf0", 0x97e660, 32, 0x9caefcc3, reinterpret_cast<void *>(&cHTMLElementAdapters::DeletingDestructor)},
    {"FUN_a098853f", 0x98853f, 32, 0xc66a69fe, reinterpret_cast<void *>(&cHTMLElementAdapters::Construct)},
    {"FUN_a0988ecd", 0x988ecd, 32, 0xea8bda9b, reinterpret_cast<void *>(&cHTMLElementAdapters::AddBounds)},
};
REGISTER_HOOKS(kHooks);

} // namespace
