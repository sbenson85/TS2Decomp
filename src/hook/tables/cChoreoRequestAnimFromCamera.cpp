#include "hook/hooks.h"
#include "sg/cChoreoRequestAnimFromCamera.h"

namespace {

using nTSSG::cChoreoRequestAnimFromCameraAdapters;
#define CRAC_ADAPTER(name) reinterpret_cast<void *>(&cChoreoRequestAnimFromCameraAdapters::name)

// nTSSG::cChoreoRequestAnimFromCamera (lane 261124s). The constructor is the compiler's (named by /alternatename in
// src/sg/cChoreoRequestAnimFromCamera.cpp). QueryInterface's body 0x2bc440 is not a function start in the tools (its
// vtordisp thunk 0x2bc436 falls into it): the CRC is hand-computed (tools/hookcrc.py checks it).
const HookSpec kHooks[] = {
    {"cChoreoRequestAnimFromCamera_Construct", 0x2bbed0, 32, 0xdeab633e, const_cast<uint8_t *>(&nTSSG::AN_cChoreoRequestAnimFromCamera_Constructor)},
    {"cChoreoRequestAnimFromCamera_Destruct", 0x2bc010, 32, 0xdcfa2eb9, CRAC_ADAPTER(Destruct)},
    {"cChoreoRequestAnimFromCamera_DeletingDestructor", 0x2bc080, 32, 0x2ace87ec, CRAC_ADAPTER(DeletingDestructor)},
    {"cChoreoRequestAnimFromCameraUnknown_QueryInterface", 0x2bc440, 32, 0x3545d862, CRAC_ADAPTER(QueryInterface)},
    {"cChoreoRequestAnimFromCameraFace_Update", 0x2bc100, 32, 0x801b1927, CRAC_ADAPTER(Update)},
    {"nTSSG_cChoreoRequestAnimFromCamera_Create", 0x2bc2e0, 32, 0x6d41c5b8, reinterpret_cast<void *>(&nTSSG::cChoreoRequestAnimFromCamera::Create)},
};
REGISTER_HOOKS(kHooks);

} // namespace
