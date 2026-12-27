#include "hook/hooks.h"
#include "sg/cTSCameraGenericController.h"

namespace {

using A = cTSCameraGenericControllerAdapters;
using Traits = cTSCameraGenericControllerBehaviorTraits;

// cTSCameraGenericController (lane 261123h): every camera controller's base part. The game's four constructors
// (0xb45b70, 0xb4df80, 0xcbf920, 0xcc1fa0) call ours; the bodies below are reached through the controllers' vtables and
// thunks (each delivers the static `this` the adapter takes, src/sg/cTSCameraGenericController.h). Not hooked: the folded
// bodies (SetPosition 0x411b70 is also called by nTSSG::cDiffusionManager::ApplySettings) and the vtordisp thunks.
const HookSpec kHooks[] = {
    {"cTSCameraGenericController_Constructor", 0xb4d290, 32, 0x9da45a44,
     const_cast<void *>(CameraGenericControllerConstructor())},
    {"cTSCameraGenericController_DeletingDestructor", 0xb4d480, 32, 0xc5f6f729, reinterpret_cast<void *>(&A::Delete)},
    {"cTSCameraGenericController_SetOrientation", 0xb4dad0, 32, 0xa1546ebd, reinterpret_cast<void *>(&A::SetOrientation)},
    {"cTSCameraGenericController_AddMessageId", 0xb4d570, 8, 0x25fd6780, reinterpret_cast<void *>(&A::AddMessageId)},
    {"cTSCameraGenericController_QueryInterface", 0xb4d880, 32, 0x78cf02ec, reinterpret_cast<void *>(&A::QueryInterface)},
    {"cTSCameraGenericController_GetEventAttribute", 0xb4d5a0, 32, 0x44150bbb,
     reinterpret_cast<void *>(&A::GetEventAttribute)},
    // The template cAbstractBehaviorTypeT<cGenericControllerV, cRefSingleThreaded>'s bodies.
    {"cTSCameraGenericController_Release", 0xb49f70, 32, 0x4b672ba4, reinterpret_cast<void *>(&A::Release)},
    {"cTSCameraGenericController_OnEvent", 0xb480c0, 32, 0x1dc4e866, reinterpret_cast<void *>(&A::OnEvent)},
    {"cTSCameraGenericController_NotifyListeners", 0xb4ab50, 32, 0x4dfe35b8, reinterpret_cast<void *>(&A::NotifyListeners)},
    {"cTSCameraGenericController_AskListeners", 0xb47ec0, 32, 0xf006cc8c, reinterpret_cast<void *>(&A::AskListeners)},
    {"cTSCameraGenericController_Connect", 0xb46dd0, 32, 0xa408ba2e, reinterpret_cast<void *>(&A::Connect)},
    {"cTSCameraGenericController_Disconnect", 0xb46f60, 32, 0xffca1a31, reinterpret_cast<void *>(&A::Disconnect)},
    {"cTSCameraGenericController_GetEventCount", 0xb49a40, 32, 0x8ff279cf, reinterpret_cast<void *>(&A::GetEventCount)},
    {"cTSCameraGenericController_GetEventIds", 0xb46720, 32, 0x9f4eb9f1, reinterpret_cast<void *>(&A::GetEventIds)},
    {"cTSCameraGenericController_GetEventManager", 0xb46e10, 32, 0xe98ee658, reinterpret_cast<void *>(&A::GetEventManager)},
    {"cTSCameraGenericController_EventRegistry", 0xb49da0, 32, 0x2512e76b, reinterpret_cast<void *>(&Traits::RegistryFor)},
    {"cTSCameraGenericController_RegisterEvents", 0xb45960, 32, 0x8ac53df6, reinterpret_cast<void *>(&A::RegisterEvents)},
    // The generic face.
    {"cTSCameraGenericController_Shutdown", 0xb4db50, 32, 0x0dc48c63, reinterpret_cast<void *>(&A::Shutdown)},
    {"cTSCameraGenericController_SetManager", 0xb4da80, 32, 0xf5e01dcc, reinterpret_cast<void *>(&A::SetManager)},
    {"cTSCameraGenericController_SetName", 0xb4dac0, 9, 0x1c50d953, reinterpret_cast<void *>(&A::SetName)},
    {"cTSCameraGenericController_CopyParams", 0xb4d9d0, 32, 0xa3e49a2c, reinterpret_cast<void *>(&A::CopyParams)},
    {"cTSCameraGenericController_EnableMessages", 0xb4d950, 32, 0x6f067819, reinterpret_cast<void *>(&A::EnableMessages)},
    {"cTSCameraGenericController_Reset", 0xb4d910, 32, 0x4185044f, reinterpret_cast<void *>(&A::Reset)},
    {"cTSCameraGenericController_Update", 0xb4dbb0, 32, 0x80a80baf, reinterpret_cast<void *>(&A::Update)},
    {"cTSCameraGenericController_RegisterBindings", 0xb4d6b0, 32, 0x9ef8adf2, reinterpret_cast<void *>(&A::RegisterBindings)},
    {"cTSCameraGenericController_GetPosition", 0xb4db90, 22, 0x4e2539a7, reinterpret_cast<void *>(&A::GetPosition)},
    {"cTSCameraGenericController_GetOrientation", 0xb4d850, 14, 0x76cbb2e4, reinterpret_cast<void *>(&A::GetOrientation)},
    {"cTSCameraGenericController_HasParam", 0xb4d7e0, 32, 0xae3c1aed, reinterpret_cast<void *>(&A::HasParam)},
    {"cTSCameraGenericController_GetParam", 0xb4d760, 32, 0x971a0cb7, reinterpret_cast<void *>(&A::GetParam)},
};
REGISTER_HOOKS(kHooks);

} // namespace
