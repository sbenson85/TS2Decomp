#include "hook/hooks.h"
#include "sg/cObjectTemplates.h"

namespace {

using nTSSG::object_templates::cObjectTemplateAdapters;

template <class F> void *Fn(F f) { return reinterpret_cast<void *>(f); }

// The node templates instantiated on nTSSG::cIObjectV (lane 261125h, cObject G1; src/sg/cObjectTemplates.h): the
// family-only bodies of cAbstractBehaviorTypeT<cIObjectV> and cObjectGraphNodeT / cCompositionTreeNodeT /
// cTransformNodeT / cBoundedNodeT<cIObjectV, cBoundedNodeImpl>, reached from the vtables of cObject, cAnimatable,
// cLocomotable and cPerson (through their vtordisp thunks) and the template constructors'. Left out: the shared_vf
// bodies, the thunks, the destructors and Clones (G5), AddRef 0x258280 and the registry slots 12 / 13 (folded).
const HookSpec kHooks[] = {
    // cAbstractBehaviorTypeT<cIObjectV, cRefSingleThreaded>
    {"cIObjectV_Behavior_QueryInterface", 0x2636d0, 32, 0x7f8d9c29, Fn(&cObjectTemplateAdapters::BehaviorQueryInterface)},
    {"cIObjectV_Behavior_Release", 0x2641e0, 32, 0x4dea8e59, Fn(&cObjectTemplateAdapters::BehaviorRelease)},
    {"cIObjectV_Behavior_OnEvent", 0x25d0c0, 32, 0x10a0adca, Fn(&cObjectTemplateAdapters::BehaviorOnEvent)},
    {"cIObjectV_Behavior_OnQuery", 0x25d190, 19, 0xe6376e97, Fn(&cObjectTemplateAdapters::BehaviorOnQuery)},
    {"cIObjectV_Behavior_NotifyListeners", 0x265430, 32, 0x4dfe35b8, Fn(&cObjectTemplateAdapters::BehaviorNotifyListeners)},
    {"cIObjectV_Behavior_AskListeners", 0x25c520, 32, 0xf006cc8c, Fn(&cObjectTemplateAdapters::BehaviorAskListeners)},
    {"cIObjectV_Behavior_Connect", 0x25b050, 32, 0xceb08a76, Fn(&cObjectTemplateAdapters::BehaviorConnect)},
    {"cIObjectV_Behavior_Disconnect", 0x25b780, 32, 0x292b02f8, Fn(&cObjectTemplateAdapters::BehaviorDisconnect)},
    {"cIObjectV_Behavior_IsActive", 0x25d490, 7, 0x3d7a7d0d, Fn(&cObjectTemplateAdapters::BehaviorIsActive)},
    {"cIObjectV_Behavior_GetEventAttribute", 0x2598a0, 32, 0x44150bbb, Fn(&cObjectTemplateAdapters::BehaviorGetEventAttribute)},
    {"cIObjectV_Behavior_GetEventManager", 0x25b090, 32, 0x16e5dae6, Fn(&cObjectTemplateAdapters::GetEventManager)},
    // cObjectGraphNodeT
    {"cIObjectV_Graph_QueryInterface", 0x263860, 32, 0xc02c8a13, Fn(&cObjectTemplateAdapters::GraphQueryInterface)},
    {"cIObjectV_Graph_OnQuery", 0x25d1c0, 32, 0xdcb8c01d, Fn(&cObjectTemplateAdapters::GraphOnQuery)},
    {"cIObjectV_Graph_GetReferent", 0x258c60, 12, 0xd9d3f419, Fn(&cObjectTemplateAdapters::GraphGetReferent)},
    {"cIObjectV_Graph_SetTagHandle", 0x2668d0, 32, 0xaa2ea321, Fn(&cObjectTemplateAdapters::GraphSetTagHandle)},
    {"cIObjectV_Graph_SetTag", 0x266910, 32, 0x07cb0b36, Fn(&cObjectTemplateAdapters::GraphSetTag)},
    {"cIObjectV_Graph_AddExtension", 0x258210, 32, 0x48be282e, Fn(&cObjectTemplateAdapters::GraphAddExtension)},
    {"cIObjectV_Graph_RemoveExtension", 0x264320, 8, 0xb3358d16, Fn(&cObjectTemplateAdapters::GraphRemoveExtension)},
    {"cIObjectV_Graph_Read", 0x263b30, 32, 0x1dbca330, Fn(&cObjectTemplateAdapters::GraphRead)},
    {"cIObjectV_Graph_Write", 0x26b790, 32, 0xe79f63a8, Fn(&cObjectTemplateAdapters::GraphWrite)},
    // cCompositionTreeNodeT
    {"cIObjectV_Tree_QueryInterface", 0x2637d0, 32, 0xecccd9b7, Fn(&cObjectTemplateAdapters::TreeQueryInterface)},
    {"cIObjectV_Tree_OnEvent", 0x25d130, 32, 0x73aeef8c, Fn(&cObjectTemplateAdapters::TreeOnEvent)},
    {"cIObjectV_Tree_NotifyListeners", 0x265560, 32, 0x41aa1a3d, Fn(&cObjectTemplateAdapters::TreeNotifyListeners)},
    {"cIObjectV_Tree_AskListeners", 0x25c670, 32, 0xddb3ccbc, Fn(&cObjectTemplateAdapters::TreeAskListeners)},
    {"cIObjectV_Tree_GetFromParent31", 0x265410, 15, 0xaaae439d, Fn(&cObjectTemplateAdapters::TreeGetSceneConst)},
    {"cIObjectV_Tree_GetFromParent32", 0x2653f0, 18, 0x47deb5fb, Fn(&cObjectTemplateAdapters::TreeGetScene)},
    {"cIObjectV_Tree_GetChildren", 0x25a000, 22, 0xa0b51744, Fn(&cObjectTemplateAdapters::TreeGetChildren)},
    {"cIObjectV_Tree_MakeIterator43", 0x259bf0, 32, 0xf9993d1f, Fn(&cObjectTemplateAdapters::TreeMakeIterator43)},
    {"cIObjectV_Tree_MakeIterator44", 0x259bc0, 32, 0xf9993d1f, Fn(&cObjectTemplateAdapters::TreeMakeIterator44)},
    {"cIObjectV_Tree_AddChild", 0x257f70, 32, 0xb60c2293, Fn(&cObjectTemplateAdapters::TreeAddChild)},
    {"cIObjectV_Tree_RemoveChild", 0x2642d0, 32, 0x8dc963b9, Fn(&cObjectTemplateAdapters::TreeRemoveChild)},
    {"cIObjectV_Tree_SetLink", 0x266a80, 32, 0xd78d9133, Fn(&cObjectTemplateAdapters::TreeSetLink)},
    {"cIObjectV_Tree_TestFlag", 0x267640, 22, 0x2b0b34fa, Fn(&cObjectTemplateAdapters::TreeTestFlag)},
    {"cIObjectV_Tree_MakeIterator51", 0x258c30, 25, 0x109731bb, Fn(&cObjectTemplateAdapters::TreeMakeIterator51)},
    {"cIObjectV_Tree_HasChildren", 0x25d230, 8, 0x5e057522, Fn(&cObjectTemplateAdapters::TreeHasChildren)},
    {"cIObjectV_Tree_Read", 0x263af0, 32, 0x06165439, Fn(&cObjectTemplateAdapters::TreeRead)},
    {"cIObjectV_Tree_Write", 0x26b750, 32, 0x1f7490f5, Fn(&cObjectTemplateAdapters::TreeWrite)},
    // cTransformNodeT
    {"cIObjectV_Transform_QueryInterface", 0x263900, 32, 0x63db4b00, Fn(&cObjectTemplateAdapters::TransformQueryInterface)},
    {"cIObjectV_Transform_SetAttribute", 0x26b6e0, 32, 0x8a018449, Fn(&cObjectTemplateAdapters::TransformSetAttribute)},
    {"cIObjectV_Transform_SetLimit", 0x265630, 32, 0x779ee855, Fn(&cObjectTemplateAdapters::TransformSetLimit)},
    {"cIObjectV_Transform_SetTransformParts", 0x2669b0, 32, 0xea40520b, Fn(&cObjectTemplateAdapters::TransformSetTransformParts)},
    {"cIObjectV_Transform_SetTransform", 0x266970, 32, 0xa8fd7800, Fn(&cObjectTemplateAdapters::TransformSetTransform)},
    {"cIObjectV_Transform_SetTranslation", 0x266a20, 32, 0xab17cbfd, Fn(&cObjectTemplateAdapters::TransformSetTranslation)},
    {"cIObjectV_Transform_SetRotation", 0x2659b0, 32, 0x12d1cfd6, Fn(&cObjectTemplateAdapters::TransformSetRotation)},
    {"cIObjectV_Transform_GetLocalTransform", 0x267740, 30, 0xa236062f, Fn(&cObjectTemplateAdapters::TransformGetLocalTransform)},
    {"cIObjectV_Transform_Read", 0x263b70, 32, 0x0a9830a9, Fn(&cObjectTemplateAdapters::TransformRead)},
    {"cIObjectV_Transform_Write", 0x26b7d0, 32, 0xee63b0c2, Fn(&cObjectTemplateAdapters::TransformWrite)},
    // cBoundedNodeT
    {"cIObjectV_Bounded_QueryInterface", 0x263760, 32, 0x62f43d8a, Fn(&cObjectTemplateAdapters::BoundedQueryInterface)},
    {"cIObjectV_Bounded_GetWorldTransform", 0x25cd00, 32, 0x49a6c73d, Fn(&cObjectTemplateAdapters::BoundedGetWorldTransform)},
    {"cIObjectV_Bounded_OnContentChanged", 0x269c60, 32, 0x231550c4, Fn(&cObjectTemplateAdapters::BoundedOnContentChanged)},
    {"cIObjectV_Bounded_SetBoundFlag", 0x2658f0, 32, 0x01ecff3a, Fn(&cObjectTemplateAdapters::BoundedSetBoundFlag)},
    {"cIObjectV_Bounded_SetHolder", 0x265a10, 17, 0xd8752c38, Fn(&cObjectTemplateAdapters::BoundedSetHolder)},
    {"cIObjectV_Bounded_GetBoundBoxIn", 0x25f0e0, 32, 0x5ccbcb56, Fn(&cObjectTemplateAdapters::BoundedGetBoundBoxIn)},
    {"cIObjectV_Bounded_GetBoundBox", 0x25f110, 32, 0xda90ff81, Fn(&cObjectTemplateAdapters::BoundedGetBoundBox)},
    {"cIObjectV_Bounded_Read", 0x263ab0, 32, 0xd5fba0fc, Fn(&cObjectTemplateAdapters::BoundedRead)},
    {"cIObjectV_Bounded_Write", 0x26b710, 32, 0x9e53b6a9, Fn(&cObjectTemplateAdapters::BoundedWrite)},
};
REGISTER_HOOKS(kHooks);

} // namespace
