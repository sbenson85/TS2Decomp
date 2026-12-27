#include "hook/hooks.h"
#include "sg/cTSCameraMayaController.h"

namespace {

using A = cTSCameraMayaControllerAdapters;
using Self = cTSCameraMayaController;
using Registry = cTSCameraMayaControllerRegistry;

// cTSCameraMayaController (lane 261127g): the Maya-style camera. The factory (also stored by src/rz/COMDirectorData.cpp as
// the class's factory RVA), the constructor, the destructor and the registry are ours; the bodies below are reached
// through the class's vtables and its vtordisp thunks (each delivers the static `this` the adapter takes,
// src/sg/cTSCameraMayaController.h). Not hooked: the thunks; every other slot stays Mouse's or the generic class's.
const HookSpec kHooks[] = {
    {"cTSCameraMayaController_Constructor", 0xcc12b0, 32, 0x7784d99a, const_cast<void *>(CameraMayaControllerConstructor())},
    {"cTSCameraMayaController_Destructor", 0xcc13d0, 32, 0xc1acaec8, const_cast<void *>(CameraMayaControllerDestructor())},
    {"cTSCameraMayaController_DeletingDestructor", 0xcc1480, 32, 0xbdb35c10, reinterpret_cast<void *>(&A::Delete)},
    {"cTSCameraMayaController_Create", 0xcc1b30, 32, 0x6f12b1a3, reinterpret_cast<void *>(&Self::Create)},
    // The registry (the holder's constructor builds the object nothing reads; its work is RegisterHeldEvents).
    {"cTSCameraMayaController_RegistryFor", 0xcc1e00, 32, 0xf66c6f63, reinterpret_cast<void *>(&Registry::RegistryFor)},
    {"cTSCameraMayaController_RegisterEvents", 0xcc1070, 32, 0x816b8684, reinterpret_cast<void *>(&Registry::RegisterEvents)},
    {"cTSCameraMayaController_HolderConstruct", 0xcc1160, 32, 0xd1074be8, reinterpret_cast<void *>(&A::HolderConstruct)},
    // The behaviour face (+0xf4).
    {"cTSCameraMayaController_OnQuery", 0xcc1bf0, 32, 0xc6c740f2, reinterpret_cast<void *>(&A::OnQuery)},
    {"cTSCameraMayaController_GetEventCount", 0xcc1d70, 32, 0x8ff279cf, reinterpret_cast<void *>(&A::GetEventCount)},
    {"cTSCameraMayaController_GetEventIds", 0xcc14c0, 32, 0x9f4eb9f1, reinterpret_cast<void *>(&A::GetEventIds)},
    {"cTSCameraMayaController_GetEventAttribute", 0xcc1740, 32, 0x44150bbb, reinterpret_cast<void *>(&A::GetEventAttribute)},
    // The generic face (+0xfc).
    {"cTSCameraMayaController_RegisterBindings", 0xcc1870, 32, 0x2643f3b6, reinterpret_cast<void *>(&A::RegisterBindings)},
};
REGISTER_HOOKS(kHooks);

} // namespace
