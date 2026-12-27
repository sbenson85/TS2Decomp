#include "hook/hooks.h"
#include "sg/cObjectPrimitives.h"

namespace {

using nTSSG::cObjectPrimitivesBodies;

template <class F> void *Fn(F f) { return reinterpret_cast<void *>(f); }

// nTSSG::cObject's primitive bodies (lane 261126f; src/sg/cObjectPrimitives.h).
const HookSpec kHooks[] = {
    {"nTSSG_cObject_RunPrimitive", 0x2616c0, 32, 0x4db0c074, Fn(&cObjectPrimitivesBodies::RunPrimitive)},
    {"nTSSG_cObject_MakeNewCharacter", 0x267ee0, 32, 0x4f0f63a9, Fn(&cObjectPrimitivesBodies::MakeNewCharacter)},
    {"nTSSG_cObject_ChangeLight", 0x267990, 32, 0xccf6e3d6, Fn(&cObjectPrimitivesBodies::ChangeLight)},
    {"nTSSG_cObject_ChangeOutfit", 0x267c50, 32, 0x480e9714, Fn(&cObjectPrimitivesBodies::ChangeOutfit)},
    {"nTSSG_cObject_RayTrace", 0x268b70, 32, 0x2c9572d6, Fn(&cObjectPrimitivesBodies::RayTrace)},
};
REGISTER_HOOKS(kHooks);

} // namespace
