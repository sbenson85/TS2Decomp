#include "hook/hooks.h"
#include "sg/cObjectSlots.h"

namespace {

using nTSSG::cObjectSlotBodies;

template <class F> void *Fn(F f) { return reinterpret_cast<void *>(f); }

// nTSSG::cObject's own bodies (lane 261125l, cObject G3; src/sg/cObjectSlots.h): primary slots 1 and 2, and the small
// cIObject slots. The derived classes' vtordisp thunks reach the same bodies. Left out: the bodies under 5 bytes
// (slots 126 0x25b7e0 and 134 0x25dd60) and the shared getter of slot 133.
const HookSpec kHooks[] = {
    // primary table
    {"nTSSG_cObject_ApplyTranslationAttributes", 0x258690, 32, 0x9513b02b, Fn(&cObjectSlotBodies::ApplyTranslationAttributes)},
    {"nTSSG_cObject_ApplyRotationAttribute", 0x258770, 32, 0x144e0de3, Fn(&cObjectSlotBodies::ApplyRotationAttribute)},
    // cIObject slots 77-134
    {"nTSSG_cObject_ResetOptions", 0x25d680, 30, 0x75f8318c, Fn(&cObjectSlotBodies::ResetOptions)},
    {"nTSSG_cObject_ZeroLastDetailFrame", 0x25c4e0, 32, 0x4ede9139, Fn(&cObjectSlotBodies::ZeroLastDetailFrame)},
    {"nTSSG_cObject_CallPrimary9", 0x266b30, 30, 0xe83b4dd7, Fn(&cObjectSlotBodies::CallPrimary9)},
    {"nTSSG_cObject_LoadAttribute47", 0x269cc0, 22, 0xa01d213e, Fn(&cObjectSlotBodies::LoadAttribute47)},
    {"nTSSG_cObject_SetOption", 0x266ae0, 32, 0x85a2c9ac, Fn(&cObjectSlotBodies::SetOption)},
    {"nTSSG_cObject_ResetState", 0x265930, 32, 0x82e6af39, Fn(&cObjectSlotBodies::ResetState)},
    {"nTSSG_cObject_SetUnidentified117", 0x265970, 10, 0x4d769d1b, Fn(&cObjectSlotBodies::SetUnidentified117)},
    {"nTSSG_cObject_GetHolderId", 0x25cc40, 5, 0x36ab227d, Fn(&cObjectSlotBodies::GetHolderId)},
    {"nTSSG_cObject_SetHolderId", 0x266790, 32, 0x1ff71f7b, Fn(&cObjectSlotBodies::SetHolderId)},
    {"nTSSG_cObject_ClearHolderId", 0x25a020, 26, 0xcde2916a, Fn(&cObjectSlotBodies::ClearHolderId)},
    {"nTSSG_cObject_IsOutside", 0x25dcd0, 7, 0xf0a18022, Fn(&cObjectSlotBodies::IsOutside)},
    {"nTSSG_cObject_GetOutsideSupport", 0x25dce0, 7, 0xb701faf2, Fn(&cObjectSlotBodies::GetOutsideSupport)},
    {"nTSSG_cObject_SetAllOptionsShown", 0x265670, 13, 0x2528c194, Fn(&cObjectSlotBodies::SetAllOptionsShown)},
    {"nTSSG_cObject_InvalidateLastDetailFrame", 0x264850, 8, 0x3a14e57a, Fn(&cObjectSlotBodies::InvalidateLastDetailFrame)},
    {"nTSSG_cObject_GetOwner", 0x2675e0, 7, 0x9e3604e6, Fn(&cObjectSlotBodies::GetOwner)},
    {"nTSSG_cObject_GetWorldHeading", 0x25cc50, 32, 0x1064ca6d, Fn(&cObjectSlotBodies::GetWorldHeading)},
    {"nTSSG_cObject_HasName", 0x25dd10, 7, 0x0463029c, Fn(&cObjectSlotBodies::HasName)},
    {"nTSSG_cObject_GetName", 0x264910, 30, 0x8199e2ca, Fn(&cObjectSlotBodies::GetName)},
    {"nTSSG_cObject_GetFlagBit0", 0x25d900, 6, 0x73d3fa2d, Fn(&cObjectSlotBodies::GetFlagBit0)},
    {"nTSSG_cObject_TestOption", 0x26b160, 32, 0x9ccc8174, Fn(&cObjectSlotBodies::TestOption)},
    {"nTSSG_cObject_GetShadow", 0x266bc0, 7, 0x5bc6e9e7, Fn(&cObjectSlotBodies::GetShadow)},
    {"nTSSG_cObject_IsShadowEnabled", 0x25d4a0, 27, 0x9452397b, Fn(&cObjectSlotBodies::IsShadowEnabled)},
    {"nTSSG_cObject_GetAllOptionsShown", 0x25d910, 7, 0x8b23f73c, Fn(&cObjectSlotBodies::GetAllOptionsShown)},
    {"nTSSG_cObject_HasHolderId", 0x25dab0, 30, 0x71da15b7, Fn(&cObjectSlotBodies::HasHolderId)},
};
REGISTER_HOOKS(kHooks);

} // namespace
