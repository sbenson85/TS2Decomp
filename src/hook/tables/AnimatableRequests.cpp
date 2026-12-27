// nTSSG::cAnimatable's request list and blend choices (sg/AnimatableRequestList.cpp, sg/AnimatableBlendChoice.cpp) and
// the animation name prefixes its slots 25 and 40 use (sg/AnimatableAnimPrefix.cpp); lane 261127c. Each body is hooked once at its RVA; the vtordisp thunks of cAnimatable, cLocomotable and cPerson that reach
// it are not hook points.
#include "hook/hooks.h"
#include "sg/AnimatableAnimPrefix.h"
#include "sg/cAnimatableFaces.h"

namespace {
using nTSSG::animatable_faces::cAnimatableAdapters;
template <class F> void *Fn(F f) { return reinterpret_cast<void *>(f); }
const HookSpec kHooks[] = {
    {"cAnimatable_PushBack", 0x26bf00, 32, 0x684a22eb, Fn(&cAnimatableAdapters::PushBack)},
    {"cAnimatable_RequestAt", 0x26d530, 16, 0x3583da24, Fn(&cAnimatableAdapters::RequestAt)},
    {"cAnimatable_FindByFlags", 0x26d5c0, 32, 0x7a7215a7, Fn(&cAnimatableAdapters::FindByFlags)},
    {"cAnimatable_Find", 0x26db00, 32, 0x5c56ea81, Fn(&cAnimatableAdapters::Find)},
    {"cAnimatable_FindByName", 0x26d9a0, 32, 0x77906ba9, Fn(&cAnimatableAdapters::FindByName)},
    {"cAnimatable_AnimRequestFor", 0x26d550, 32, 0x7a7215a7, Fn(&cAnimatableAdapters::AnimRequestFor)},
    {"cAnimatable_TopRequest", 0x26d850, 32, 0x9e036a1c, Fn(&cAnimatableAdapters::TopRequest)},
    {"cAnimatable_IndexOf", 0x270c40, 32, 0x35275095, Fn(&cAnimatableAdapters::IndexOf)},
    {"cAnimatable_Count", 0x2721e0, 13, 0x50770631, Fn(&cAnimatableAdapters::Count)},
    {"cAnimatable_ShiftTimes", 0x26dbc0, 32, 0xb7a6bc14, Fn(&cAnimatableAdapters::ShiftTimes)},
    {"cAnimatable_BlendMode", 0x26db80, 32, 0x27de5a3f, Fn(&cAnimatableAdapters::BlendMode)},
    {"cAnimatable_BandCode", 0x26e080, 32, 0xbdd54604, Fn(&cAnimatableAdapters::BandCode)},
    {"nTSSG_AnimPrefixFor", 0x270660, 32, 0xaf1abcb6, Fn(&nTSSG::AnimPrefixFor)},
    {"nTSSG_AnimPrefixToFor", 0x270750, 32, 0xaf1abcb6, Fn(&nTSSG::AnimPrefixToFor)},
};
REGISTER_HOOKS(kHooks);
} // namespace
