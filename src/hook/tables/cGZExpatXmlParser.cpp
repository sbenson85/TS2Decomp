#include "gz/cGZExpatXmlParser.h"
#include "hook/hooks.h"

namespace {

using Counted = cRZAutoRefCount<cIGZUnknown>;

// cGZExpatXmlParser (lane 261206l). Only the framework factory is hooked: the constructor is reached from it alone, and
// every other function of the class through the object's vtable, so they are in effect through their callers (traps).
// 0x1ab60e is cRZAutoRefCount<T>::operator=(T *), out of line here and in cFreshCellPlayer / cFreshPlayer (every T folded
// into it; only slots 1 and 2 of the held object are called, so the cIGZUnknown instantiation serves them all).
const HookSpec kHooks[] = {
    {"FUN_a01ab2a4", 0x1ab2a4, 25, 0x04ed424a, &cGZExpatXmlParserAdapters::Create},
    {"FUN_a01ab60e", 0x1ab60e, 32, 0xd1f6defe,
     MemberAddress(static_cast<Counted &(Counted::*)(cIGZUnknown *)>(&Counted::operator=))},
};
REGISTER_HOOKS(kHooks);

} // namespace
