#include "hook/hooks.h"
#include "sg/cChoreoRequest.h"

namespace {

using nGZSceneDBAnim::cChoreoRequestAdapters;
#define CR_ADAPTER(name) reinterpret_cast<void *>(&cChoreoRequestAdapters::name)

// cChoreoRequest (lane 261124s). The constructor is the compiler's (named by /alternatename in
// src/sg/cChoreoRequest.cpp); the face bodies run after the image's vtordisp thunks (the subclasses' thunks too, which
// adjust to the base part's face), so each row takes the adapter that finds the object from the face. The shared
// bodies (cChoreoRequest.h marks them) are folded across unrelated classes and stay unhooked, as do the 4-byte getters
// (AttachTransform, PlacedTransform, SkeletonLocalTransform, HasStarted, IsSynced, IsTopLevel).
const HookSpec kHooks[] = {
    {"cChoreoRequest_Construct", 0x9d5e80, 32, 0x357b23f6, const_cast<uint8_t *>(&nGZSceneDBAnim::AN_cChoreoRequest_Constructor)},
    {"cChoreoRequest_Destruct", 0x9d6070, 32, 0x9c724336, CR_ADAPTER(Destruct)},
    {"cChoreoRequest_DeletingDestructor", 0x9d61f0, 32, 0x3e2fb2d7, CR_ADAPTER(DeletingDestructor)},
    {"cChoreoRequestUnknown_QueryInterface", 0x9d6c50, 32, 0xc4d8d45b, CR_ADAPTER(QueryInterface)},
    {"cChoreoRequestUnknown_AddRef", 0x9d62a0, 14, 0xb7e6c178, CR_ADAPTER(AddRef)},
    {"cChoreoRequestUnknown_Release", 0x9d6cd0, 32, 0xe5445d96, CR_ADAPTER(Release)},
    {"cChoreoRequestFace_Read", 0x9d68a0, 32, 0xb15b91d4, CR_ADAPTER(Read)},
    {"cChoreoRequestFace_Write", 0x9d6d20, 32, 0x190867b8, CR_ADAPTER(Write)},
    {"cChoreoRequestFace_Update", 0x9d62c0, 32, 0xed59cffd, CR_ADAPTER(Update)},
    {"cChoreoRequestFace_UpdateEvents", 0x9d7320, 32, 0x89cbed8e, CR_ADAPTER(UpdateEvents)},
    {"cChoreoRequestFace_ShiftTimes", 0x9d72c0, 32, 0x992b001f, CR_ADAPTER(ShiftTimes)},
    {"cChoreoRequestFace_SetNode", 0x9d6f70, 13, 0x8c153968, CR_ADAPTER(SetNode)},
    {"cChoreoRequestFace_Cancel", 0x9d6be0, 32, 0x4e4d9666, CR_ADAPTER(Cancel)},
    {"cChoreoRequestFace_SetState", 0x9d6220, 32, 0xcfed6a75, CR_ADAPTER(SetState)},
    {"cChoreoRequestFace_SetSource", 0x9d6f90, 32, 0xd0490e9c, CR_ADAPTER(SetSource)},
    {"cChoreoRequestFace_SetAnimation", 0x9d6f20, 32, 0xe7420351, CR_ADAPTER(SetAnimation)},
    {"cChoreoRequestFace_SetStartTick", 0x9d7210, 13, 0x344c3bea, CR_ADAPTER(SetStartTick)},
    {"cChoreoRequestFace_SetProgress", 0x9d7170, 17, 0x75c9f6fc, CR_ADAPTER(SetProgress)},
    {"cChoreoRequestFace_SetProgressEnd", 0x9d7000, 17, 0x8186d2ef, CR_ADAPTER(SetProgressEnd)},
    {"cChoreoRequestFace_SetWeight", 0x9d7230, 17, 0xddaa53ae, CR_ADAPTER(SetWeight)},
    {"cChoreoRequestFace_SetMirrored", 0x9d70d0, 13, 0x311ccfb0, CR_ADAPTER(SetMirrored)},
    {"cChoreoRequestFace_SetTransform54", 0x9d7110, 32, 0x72fc9f15, CR_ADAPTER(SetAttachment)},
    {"cChoreoRequestFace_SetTransform74", 0x9d71e0, 30, 0x5017403b, CR_ADAPTER(SetPlacedTransform)},
    {"cChoreoRequestFace_SetTransform90", 0x9d71b0, 30, 0xfe62fb58, CR_ADAPTER(SetSkeletonLocalTransform)},
    {"cChoreoRequestFace_SetEventHandler", 0x9d7020, 32, 0xf5bb07ea, CR_ADAPTER(SetEventHandler)},
    {"cChoreoRequestFace_SetFlagBC", 0x9d7090, 10, 0x6a5ce2bb, CR_ADAPTER(SetTopLevel)},
    {"cChoreoRequestFace_State", 0x9d72b0, 7, 0x5794afe8, CR_ADAPTER(State)},
    {"cChoreoRequestFace_StateWasSet", 0x9d66a0, 7, 0xcdc1a992, CR_ADAPTER(StateWasSet)},
    {"cChoreoRequestFace_IsRunning", 0x9d6830, 11, 0x7ef58103, CR_ADAPTER(IsRunning)},
    {"cChoreoRequestFace_StartTick", 0x9d72a0, 7, 0x0b5635a4, CR_ADAPTER(StartTick)},
    {"cChoreoRequestFace_Progress", 0x9d6c40, 7, 0x8f6c86fb, CR_ADAPTER(Progress)},
    {"cChoreoRequestFace_ProgressEnd", 0x9d6650, 7, 0x7aec203b, CR_ADAPTER(ProgressEnd)},
    {"cChoreoRequestFace_Weight", 0x9d7480, 7, 0x2e4d3e7d, CR_ADAPTER(Weight)},
    {"cChoreoRequestFace_IsMirrored", 0x9d6890, 7, 0x6ce01114, CR_ADAPTER(IsMirrored)},
    {"cChoreoRequestFace_Repeats", 0x9d6850, 30, 0x6a2bf701, CR_ADAPTER(Repeats)},
    {"cChoreoRequestFace_EventHandler", 0x9d6660, 7, 0xae464f27, CR_ADAPTER(EventHandler)},
    {"cChoreoRequestFace_IsDone", 0x9d66b0, 32, 0xda0a7df9, CR_ADAPTER(IsDone)},
};
REGISTER_HOOKS(kHooks);

} // namespace
