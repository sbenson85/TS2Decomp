#include "hook/hooks.h"
#include "sg/cChoreoQueue.h"

namespace {

using nGZSceneDBAnim::cChoreoQueueAdapters;

#define CQ_ADAPTER(name) reinterpret_cast<void *>(&cChoreoQueueAdapters::name)

// cChoreoQueue (lane 261124v, row CH-1). The constructor is the compiler's (named by /alternatename in
// src/sg/cChoreoQueue.cpp); nTSSG::cCustomChoreoQueue calls it and the destructor directly. The face bodies run after
// the image's vtordisp thunks (this = the face), the referent's QueryInterface and GetTypeInfo with this = +0xc,
// cIExtension's IsKindOf and GetTypeName with this = +0x144. Unhooked: the bodies folded with other classes'
// (SetOutletMask 0x326070, IKObjectAt 0x9d3e10, Scale 0x284f70, IKObjectCount 0x9d3fc0, Skeleton 0x2b6330, RootRot
// 0x2b6310, LookAtClassId 0x2b6ec0, IKVectorCount 0x26fc00, Tick 0x7d8120, IKTargetCount 0x9d3f10), OutletMask 0x9d30c0 (4 bytes), the
// thunks and the library's (0x9d14d0, the IK target map's insert).
const HookSpec kHooks[] = {
    {"cChoreoQueue_Construct", 0x9d1970, 32, 0xbe76b304,
     const_cast<uint8_t *>(&nGZSceneDBAnim::AN_cChoreoQueue_Constructor)},
    {"cChoreoQueue_Create", 0x9d3030, 32, 0x60a7090c, reinterpret_cast<void *>(&nGZSceneDBAnim::cChoreoQueue::Create)},
    {"cChoreoQueue_Destruct", 0x9d1e60, 32, 0xe70f2f5a, CQ_ADAPTER(Destruct)},
    {"cChoreoQueue_DeletingDestructor", 0x9d2080, 32, 0x5552841b, CQ_ADAPTER(DeletingDestructor)},
    {"cChoreoQueue_QueryInterface", 0x9d40a0, 32, 0x4237644a, CQ_ADAPTER(QueryInterface)},
    {"cChoreoQueue_GetTypeInfo", 0x9d5610, 32, 0x27b1996a, CQ_ADAPTER(GetTypeInfo)},
    {"cChoreoQueue_IsKindOf", 0x9d54f0, 32, 0xdba7423e, CQ_ADAPTER(IsKindOf)},
    {"cChoreoQueue_GetTypeName", 0x9d3000, 6, 0xc2ea9da4, CQ_ADAPTER(GetTypeName)},
    {"cChoreoQueue_ClassId", 0x9d30b0, 6, 0x6416a291, CQ_ADAPTER(ClassId)},
    {"cChoreoQueue_Stop", 0x9d5390, 32, 0x91650d05, CQ_ADAPTER(Stop)},
    {"cChoreoQueue_Update", 0x9d2a00, 32, 0xc7a5b00c, CQ_ADAPTER(Update)},
    {"cChoreoQueue_OnTimerWrap", 0x9d5530, 32, 0x7a203e7a, CQ_ADAPTER(OnTimerWrap)},
    {"cChoreoQueue_SetManager", 0x9d4d40, 13, 0xd778f407, CQ_ADAPTER(SetManager)},
    {"cChoreoQueue_AttachedAt", 0x9d2fd0, 16, 0xa602949b, CQ_ADAPTER(AttachedAt)},
    {"cChoreoQueue_Attach", 0x9d2820, 32, 0x684a22eb, CQ_ADAPTER(Attach)},
    {"cChoreoQueue_DetachAt", 0x9d47c0, 32, 0x72f999f2, CQ_ADAPTER(DetachAt)},
    {"cChoreoQueue_RequestAt", 0x9d2f10, 16, 0x14785f34, CQ_ADAPTER(RequestAt)},
    {"cChoreoQueue_AddRequest", 0x9d23f0, 32, 0x2f07d806, CQ_ADAPTER(AddRequest)},
    {"cChoreoQueue_DeactivateAll", 0x9d4220, 32, 0xdff00245, CQ_ADAPTER(DeactivateAll)},
    {"cChoreoQueue_RemoveCancelled", 0x9d4990, 32, 0xd3a1ea4e, CQ_ADAPTER(RemoveCancelled)},
    {"cChoreoQueue_CancelDone", 0x9d3d30, 32, 0x5ac79a2b, CQ_ADAPTER(CancelDone)},
    {"cChoreoQueue_CancelAllButLatestDone", 0x9d3d70, 32, 0x7ae4b0b1, CQ_ADAPTER(CancelAllButLatestDone)},
    {"cChoreoQueue_HandlerAt", 0x9d2ef0, 16, 0x583ff275, CQ_ADAPTER(HandlerAt)},
    {"cChoreoQueue_AddHandler", 0x9d22d0, 32, 0xfcf700d7, CQ_ADAPTER(AddHandler)},
    {"cChoreoQueue_RemoveHandlerAt", 0x9d46c0, 32, 0xddcca17c, CQ_ADAPTER(RemoveHandlerAt)},
    {"cChoreoQueue_ClientAt", 0x9d2eb0, 16, 0xf519f84c, CQ_ADAPTER(ClientAt)},
    {"cChoreoQueue_AddClient", 0x9d20b0, 32, 0x684a22eb, CQ_ADAPTER(AddClient)},
    {"cChoreoQueue_RemoveClientAt", 0x9d44c0, 32, 0x72f999f2, CQ_ADAPTER(RemoveClientAt)},
    {"cChoreoQueue_QueuedAt", 0x9d2ed0, 16, 0xdfec6961, CQ_ADAPTER(QueuedAt)},
    {"cChoreoQueue_AddQueued", 0x9d2170, 32, 0xfcf700d7, CQ_ADAPTER(AddQueued)},
    {"cChoreoQueue_RemoveQueuedAt", 0x9d45a0, 32, 0x23b701e2, CQ_ADAPTER(RemoveQueuedAt)},
    {"cChoreoQueue_ClearQueued", 0x9d4110, 32, 0xf2a56d38, CQ_ADAPTER(ClearQueued)},
    {"cChoreoQueue_InsertRaw", 0x9d28e0, 32, 0x8a4cbf3f, CQ_ADAPTER(InsertRaw)},
    {"cChoreoQueue_EraseRaw", 0x9d48a0, 32, 0x49e5d4e3, CQ_ADAPTER(EraseRaw)},
    {"cChoreoQueue_SetSkipFlag", 0x9d4dc0, 13, 0x770602bd, CQ_ADAPTER(SetSkipFlag)},
    {"cChoreoQueue_SetScale", 0x9d5350, 17, 0xf123a5df, CQ_ADAPTER(SetScale)},
    {"cChoreoQueue_SetMorphWeight", 0x9d4de0, 32, 0x7627aca8, CQ_ADAPTER(SetMorphWeight)},
    {"cChoreoQueue_RemoveMorph", 0x9d4bd0, 32, 0x6c44af8f, CQ_ADAPTER(RemoveMorph)},
    {"cChoreoQueue_ClearMorphs", 0x9d4460, 32, 0xf71398f9, CQ_ADAPTER(ClearMorphs)},
    {"cChoreoQueue_RefreshNodes", 0x9d3b00, 32, 0x48d91065, CQ_ADAPTER(RefreshNodes)},
    {"cChoreoQueue_SetTransforms", 0x9d3a90, 32, 0x7e69b92c, CQ_ADAPTER(SetTransforms)},
    {"cChoreoQueue_PlaceSkeletonAt", 0x9d56c0, 32, 0x2dd0d15f, CQ_ADAPTER(PlaceSkeletonAt)},
    {"cChoreoQueue_SetBillboard", 0x9d4c50, 32, 0xe8b1d2fc, CQ_ADAPTER(SetBillboard)},
    {"cChoreoQueue_SetEnabled", 0x9d5370, 13, 0x40f109a0, CQ_ADAPTER(SetEnabled)},
    {"cChoreoQueue_CollectIKTargets", 0x9d3260, 32, 0x3f290ce7, CQ_ADAPTER(CollectIKTargets)},
    {"cChoreoQueue_ClearIKTargets", 0x9d2f30, 32, 0x0f64cd69, CQ_ADAPTER(ClearIKTargets)},
    {"cChoreoQueue_SetIKTargetWord", 0x9d4d60, 32, 0xae8ba2c5, CQ_ADAPTER(SetIKTargetWord)},
    {"cChoreoQueue_FirstIKTarget", 0x9d2d40, 32, 0xd8c772b3, CQ_ADAPTER(FirstIKTarget)},
    {"cChoreoQueue_NextIKTarget", 0x9d3ec0, 32, 0x5ea51c09, CQ_ADAPTER(NextIKTarget)},
    {"cChoreoQueue_IKTargetFull", 0x9d2e40, 32, 0x796f8aad, CQ_ADAPTER(IKTargetFull)},
    {"cChoreoQueue_IKTargetPair", 0x9d2de0, 32, 0x69dcc2a5, CQ_ADAPTER(IKTargetPair)},
    {"cChoreoQueue_IKTargetNode", 0x9d2d90, 32, 0x37961587, CQ_ADAPTER(IKTargetNode)},
    {"cChoreoQueue_GetManager", 0x9d29f0, 7, 0xa71c98d0, CQ_ADAPTER(GetManager)},
    {"cChoreoQueue_IndexOfAttached", 0x9d3220, 32, 0xc3c54080, CQ_ADAPTER(IndexOfAttached)},
    {"cChoreoQueue_AttachedCount", 0x9d3fa0, 16, 0x16a88957, CQ_ADAPTER(AttachedCount)},
    {"cChoreoQueue_IndexOfRequest", 0x9d31d0, 32, 0x530ae410, CQ_ADAPTER(IndexOfRequest)},
    {"cChoreoQueue_RequestCount", 0x9d3f80, 16, 0x3dda45fd, CQ_ADAPTER(RequestCount)},
    {"cChoreoQueue_FindHandler", 0x9d4010, 32, 0x58455099, CQ_ADAPTER(FindHandler)},
    {"cChoreoQueue_IndexOfHandler", 0x9d3190, 32, 0x0adf4ac4, CQ_ADAPTER(IndexOfHandler)},
    {"cChoreoQueue_HandlerCount", 0x9d3f60, 16, 0x69d0d2ee, CQ_ADAPTER(HandlerCount)},
    {"cChoreoQueue_IndexOfClient", 0x9d3110, 32, 0xfedecd09, CQ_ADAPTER(IndexOfClient)},
    {"cChoreoQueue_ClientCount", 0x9d3f20, 16, 0x2af9d7e5, CQ_ADAPTER(ClientCount)},
    {"cChoreoQueue_IndexOfQueued", 0x9d3150, 32, 0xc27d8669, CQ_ADAPTER(IndexOfQueued)},
    {"cChoreoQueue_QueuedCount", 0x9d3f40, 16, 0x024871dd, CQ_ADAPTER(QueuedCount)},
    {"cChoreoQueue_SkipFlag", 0x9d3e00, 7, 0x020ce253, CQ_ADAPTER(SkipFlag)},
    {"cChoreoQueue_MorphWeight", 0x9d3e30, 32, 0x71933478, CQ_ADAPTER(MorphWeight)},
    {"cChoreoQueue_MorphCount", 0x9d3fe0, 21, 0x2da69157, CQ_ADAPTER(MorphCount)},
    {"cChoreoQueue_LocalTransform", 0x9d4000, 7, 0xa124ab90, CQ_ADAPTER(LocalTransform)},
    {"cChoreoQueue_WorldTransform", 0x9d30d0, 7, 0xfde631dc, CQ_ADAPTER(WorldTransform)},
    {"cChoreoQueue_HasSkeleton", 0x9d3d00, 11, 0x91910a36, CQ_ADAPTER(HasSkeleton)},
    {"cChoreoQueue_HeadLocalTransform", 0x9d3e80, 7, 0xf9d7f3d9, CQ_ADAPTER(HeadLocalTransform)},
    {"cChoreoQueue_VectorAt", 0x9d3e90, 16, 0x16a37ab6, CQ_ADAPTER(VectorAt)},
    {"cChoreoQueue_Billboard", 0x9d29e0, 7, 0xa173781f, CQ_ADAPTER(Billboard)},
    {"cChoreoQueue_Enabled", 0x9d3d20, 7, 0x9c1351af, CQ_ADAPTER(Enabled)},
    {"cChoreoQueue_HasNoIKTargets", 0x9d3ce0, 8, 0x20f1d034, CQ_ADAPTER(HasNoIKTargets)},
};

#undef CQ_ADAPTER

REGISTER_HOOKS(kHooks);

} // namespace
