#include "hook/hooks.h"
#include "sg/cObjectBones.h"

namespace {

using nTSSG::cObjectBonesBodies;

template <class F> void *Fn(F f) { return reinterpret_cast<void *>(f); }

// nTSSG::cObject's per-frame bones step and its helpers (lane 261126b; src/sg/cObjectBones.h). 0x266b20 is a jump to
// 0x266620, not a hook point of its own.
const HookSpec kHooks[] = {
    {"nTSSG_SendWorldChangedMessage", 0x269ce0, 32, 0x86c1b74e, Fn(&nTSSG::SendWorldChangedMessage)},
    {"nTSSG_cObject_SyncKind13Hidden", 0x266700, 32, 0x99aba0f0, Fn(&cObjectBonesBodies::SyncKind13Hidden)},
    {"nTSSG_cObject_SyncKind8Footprint", 0x265680, 32, 0x5f11201e, Fn(&cObjectBonesBodies::SyncKind8Footprint)},
    {"nTSSG_cObject_OtherObjectScale", 0x262880, 32, 0xa0da8682, Fn(&cObjectBonesBodies::OtherObjectScale)},
    {"nTSSG_cObject_ApplyShownToFloor", 0x265780, 32, 0xd084807c, Fn(&cObjectBonesBodies::ApplyShownToFloor)},
    {"nTSSG_cObject_SendRouteMessage", 0x266620, 32, 0x52f04935, Fn(&cObjectBonesBodies::SendRouteMessage)},
    {"nTSSG_HasFlag4bKind93", 0x25d8d0, 32, 0x10cf5d79, Fn(&nTSSG::HasFlag4bKind93)},
    {"nTSSG_IsSnowExempt", 0x266bd0, 32, 0xc3c2dbfc, Fn(&nTSSG::IsSnowExempt)},
    {"nTSSG_cObject_AnySegmentOutside", 0x25d920, 32, 0x52e0aa2a, Fn(&cObjectBonesBodies::AnySegmentOutside)},
    {"nTSSG_cObject_IsOutdoorsInSnow", 0x25dad0, 32, 0x45be3ff5, Fn(&cObjectBonesBodies::IsOutdoorsInSnow)},
    // Lane 261126g.
    {"nTSSG_cObject_ObjectFade", 0x25a4b0, 32, 0x8d465f3f, Fn(&cObjectBonesBodies::ObjectFade)},
    {"nTSSG_cObject_UpdateShownBones", 0x26a700, 32, 0x0e4280a0, Fn(&cObjectBonesBodies::UpdateShownBones)},
};
REGISTER_HOOKS(kHooks);

} // namespace
