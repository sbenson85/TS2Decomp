#include "gz/cRZAutoRefCount.h"
#include "hook/hooks.h"

namespace {

using Counted = cRZAutoRefCount<cIGZUnknown>;

// The image's one out-of-line cRZAutoRefCount<T>::operator= (every T folded into it; src/gz/cRZAutoRefCount.h, lane
// 261126f). Only slots 1 and 2 of the held objects are called, so the cIGZUnknown instantiation serves them all.
const HookSpec kHooks[] = {
    {"FUN_a0257cb0", 0x257cb0, 32, 0xcfc7176f,
     MemberAddress(static_cast<Counted &(Counted::*)(const Counted &)>(&Counted::operator=))},
};
REGISTER_HOOKS(kHooks);

} // namespace
