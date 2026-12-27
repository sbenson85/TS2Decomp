#include "sg/cObjectTemplates.h"

#include "sg/cTransformNode.h" // node_family::BuildIterator43 / 44 / 51

#include <cstdint>
#include <type_traits>

namespace nTSSG::object_templates {

namespace {

static_assert(sizeof(Behavior) == 0x20, "cAbstractBehaviorTypeST<cIObjectV> size");
static_assert(sizeof(GraphNode) == 0x84, "cObjectGraphNodeT<cIObjectV> size");
static_assert(sizeof(TreeNode) == 0x84, "cCompositionTreeNodeT<cIObjectV> size");
static_assert(sizeof(TransformNode) == 0x84, "cTransformNodeT<cIObjectV> size");
static_assert(sizeof(BoundedNode) == 0x84, "cBoundedNodeT<cIObjectV> size");
static_assert(sizeof(cIGZPersistSerializableReferent) == 4, "persist referent face size");
static_assert(kPersistFace == 0xc, "cIGZPersistSerializableReferent sits at +0xc after cAbstractBehaviorTypeST's non-virtual base");

// Non-virtual base recovery: cIGZPersistSerializableReferent is a direct non-virtual base of every node template (+0xc).
template <class Node> Node *NodeFromPersistFace(void *persist)
{
    static_assert(std::is_base_of_v<cIGZPersistSerializableReferent, Node>,
                  "Node must derive non-virtually from cIGZPersistSerializableReferent");
    return static_cast<Node *>(static_cast<cIGZPersistSerializableReferent *>(persist));
}

// Virtual-base thunk `this` adjusters: the MSVC vtordisp thunks of every class in the cObject family (cObject,
// cAnimatable, cLocomotable, cPerson) adjust `ecx` to the template's own virtual-base face offset before jumping to
// the template body. C++ forbids static_cast down from a virtual base, so these recover the template subobject from
// the thunk's adjusted face pointer.
Behavior *BehaviorFromAggregateFace(void *aggregate)
{
    return reinterpret_cast<Behavior *>(static_cast<uint8_t *>(aggregate) - kBehaviorAggregate);
}

Behavior *BehaviorFromObjectFace(void *face)
{
    return reinterpret_cast<Behavior *>(static_cast<uint8_t *>(face) - kBehaviorFace);
}

template <class Node> Node *NodeFromObjectFace(void *face)
{
    return reinterpret_cast<Node *>(static_cast<uint8_t *>(face) - kNodeFace);
}

} // namespace

// ---- the behaviour template ----

// The behaviour template's own QueryInterface (our templates fold it into the object-graph level's, whose tail it is):
// 1 and the behaviour iid answer the cIObject face, counted; the behaviour-type iid answers it uncounted.
bool __fastcall cObjectTemplateAdapters::BehaviorQueryInterface(void *face, void *, uint32_t iid, void **out)
{
    Behavior *const self = BehaviorFromAggregateFace(face);
    if (!out) return false;
    if (iid == 1 || iid == nGZSceneGraph::node_detail::kIidBehavior) {
        *out = static_cast<cIObject *>(self);
        self->AddRef();
        return true;
    }
    if (iid == nGZSceneGraph::node_detail::kIidBehaviorType) {
        *out = static_cast<cIObject *>(self);
        return true;
    }
    return false;
}

uint32_t __fastcall cObjectTemplateAdapters::BehaviorRelease(void *face, void *)
{
    [[msvc::forceinline_calls]] return BehaviorFromAggregateFace(face)->Behavior::Release();
}

void __fastcall cObjectTemplateAdapters::BehaviorOnEvent(void *face, void *, uint32_t type, uint32_t arg1, void *data,
                                                         cIGZUnknown *sender)
{
    [[msvc::forceinline_calls]] BehaviorFromObjectFace(face)->Behavior::OnEvent(type, arg1, data, sender);
}

bool __fastcall cObjectTemplateAdapters::BehaviorOnQuery(void *face, void *, uint32_t type, uint32_t arg1, void *data)
{
    [[msvc::forceinline_calls]] return BehaviorFromObjectFace(face)->Behavior::OnQuery(type, arg1, data);
}

void __fastcall cObjectTemplateAdapters::BehaviorNotifyListeners(void *face, void *, uint32_t type, uint32_t arg1,
                                                                 void *data)
{
    [[msvc::forceinline_calls]] BehaviorFromObjectFace(face)->Behavior::NotifyListeners(type, arg1, data);
}

bool __fastcall cObjectTemplateAdapters::BehaviorAskListeners(void *face, void *, uint32_t type, uint32_t arg1,
                                                              void *data)
{
    [[msvc::forceinline_calls]] return BehaviorFromObjectFace(face)->Behavior::AskListeners(type, arg1, data);
}

void __fastcall cObjectTemplateAdapters::BehaviorConnect(void *face, void *, uint32_t event, cIGZUnknown *target,
                                                         uint32_t targetEvent)
{
    [[msvc::forceinline_calls]] BehaviorFromObjectFace(face)->Behavior::Connect(event, target, targetEvent);
}

void __fastcall cObjectTemplateAdapters::BehaviorDisconnect(void *face, void *, uint32_t event, cIGZUnknown *target,
                                                            uint32_t targetEvent)
{
    [[msvc::forceinline_calls]] BehaviorFromObjectFace(face)->Behavior::Disconnect(event, target, targetEvent);
}

uint32_t __fastcall cObjectTemplateAdapters::BehaviorIsActive(void *face, void *)
{
    [[msvc::forceinline_calls]] return BehaviorFromObjectFace(face)->Behavior::IsActive();
}

cEventAttribute *__fastcall cObjectTemplateAdapters::BehaviorGetEventAttribute(void *face, void *, cEventAttribute *out,
                                                                               uint32_t event)
{
    [[msvc::forceinline_calls]] *out = BehaviorFromObjectFace(face)->Behavior::GetEventAttribute(event);
    return out;
}

nGZEvent::cIConnectionManager *__cdecl cObjectTemplateAdapters::GetEventManager() { return Behavior::GetEventManager(); }

// ---- cObjectGraphNodeT ----

bool __fastcall cObjectTemplateAdapters::GraphQueryInterface(void *persist, void *, uint32_t iid, void **out)
{
    [[msvc::forceinline_calls]] return NodeFromPersistFace<GraphNode>(persist)->GraphNode::QueryInterface(iid, out);
}

bool __fastcall cObjectTemplateAdapters::GraphOnQuery(void *face, void *, uint32_t type, uint32_t arg1, void *data)
{
    // The Impl's query hook (shared 0x147110) answers false for every node, so only the behaviour's remains.
    [[msvc::forceinline_calls]] return NodeFromObjectFace<GraphNode>(face)
        ->nGZEvent::cAbstractBehaviorTypeST<cIObjectV, cObjectBehaviorTraits>::OnQuery(type, arg1, data);
}

cIGZPersistSerializableReferent *__fastcall cObjectTemplateAdapters::GraphGetReferent(void *face, void *)
{
    [[msvc::forceinline_calls]] return NodeFromObjectFace<GraphNode>(face)->GraphNode::GetReferent();
}

void __fastcall cObjectTemplateAdapters::GraphSetTagHandle(void *face, void *, uint32_t handle)
{
    [[msvc::forceinline_calls]] NodeFromObjectFace<GraphNode>(face)->GraphNode::SetTagHandle(handle);
}

void __fastcall cObjectTemplateAdapters::GraphSetTag(void *face, void *, const char *tag)
{
    [[msvc::forceinline_calls]] NodeFromObjectFace<GraphNode>(face)->GraphNode::SetTag(tag);
}

void __fastcall cObjectTemplateAdapters::GraphAddExtension(void *face, void *, cIExtension *extension)
{
    [[msvc::forceinline_calls]] NodeFromObjectFace<GraphNode>(face)->GraphNode::AddExtension(extension);
}

void __fastcall cObjectTemplateAdapters::GraphRemoveExtension(void *face, void *, cIExtension *extension)
{
    [[msvc::forceinline_calls]] NodeFromObjectFace<GraphNode>(face)->GraphNode::RemoveExtension(extension);
}

void __fastcall cObjectTemplateAdapters::GraphRead(void *persist, void *, ifaces::cIGZPersistReader *reader)
{
    GraphNode *const self = NodeFromPersistFace<GraphNode>(persist);
    self->mImpl.nGZSceneGraph::cObjectGraphNodeImpl::Read(self, reader);
}

void __fastcall cObjectTemplateAdapters::GraphWrite(void *persist, void *, ifaces::cIGZPersistWriter *writer)
{
    GraphNode *const self = NodeFromPersistFace<GraphNode>(persist);
    self->mImpl.nGZSceneGraph::cObjectGraphNodeImpl::Write(self, writer);
}

// ---- cCompositionTreeNodeT ----

bool __fastcall cObjectTemplateAdapters::TreeQueryInterface(void *persist, void *, uint32_t iid, void **out)
{
    [[msvc::forceinline_calls]] return NodeFromPersistFace<TreeNode>(persist)->TreeNode::QueryInterface(iid, out);
}

void __fastcall cObjectTemplateAdapters::TreeOnEvent(void *face, void *, uint32_t type, uint32_t arg1, void *data,
                                                     cIGZUnknown *sender)
{
    [[msvc::forceinline_calls]] NodeFromObjectFace<TreeNode>(face)->TreeNode::OnEvent(type, arg1, data, sender);
}

void __fastcall cObjectTemplateAdapters::TreeNotifyListeners(void *face, void *, uint32_t type, uint32_t arg1,
                                                             void *data)
{
    [[msvc::forceinline_calls]] NodeFromObjectFace<TreeNode>(face)->TreeNode::NotifyListeners(type, arg1, data);
}

bool __fastcall cObjectTemplateAdapters::TreeAskListeners(void *face, void *, uint32_t type, uint32_t arg1, void *data)
{
    [[msvc::forceinline_calls]] return NodeFromObjectFace<TreeNode>(face)->TreeNode::AskListeners(type, arg1, data);
}

nGZSceneGraph::cISceneNode *__fastcall cObjectTemplateAdapters::TreeGetSceneConst(void *face, void *)
{
    [[msvc::forceinline_calls]] return NodeFromObjectFace<TreeNode>(face)->TreeNode::GetSceneConst();
}

nGZSceneGraph::cISceneNode *__fastcall cObjectTemplateAdapters::TreeGetScene(void *face, void *)
{
    [[msvc::forceinline_calls]] return NodeFromObjectFace<TreeNode>(face)->TreeNode::GetScene();
}

cChildRange *__fastcall cObjectTemplateAdapters::TreeGetChildren(void *face, void *, cChildRange *out)
{
    [[msvc::forceinline_calls]] *out = NodeFromObjectFace<TreeNode>(face)->TreeNode::GetChildren();
    return out;
}

// 43 / 44 / 51: the Impl's iterator builders, as every composition-family node's (node_family, sg/cTransformNode.h).
void *__fastcall cObjectTemplateAdapters::TreeMakeIterator43(void *face, void *, void *out, uint32_t a, const void *filter)
{
    TreeNode *const self = NodeFromObjectFace<TreeNode>(face);
    return nGZSceneGraph::node_family::BuildIterator43(&self->mImpl, out, self, a, filter);
}

void *__fastcall cObjectTemplateAdapters::TreeMakeIterator44(void *face, void *, void *out, uint32_t a, const void *filter)
{
    TreeNode *const self = NodeFromObjectFace<TreeNode>(face);
    return nGZSceneGraph::node_family::BuildIterator44(&self->mImpl, out, self, a, filter);
}

void *__fastcall cObjectTemplateAdapters::TreeMakeIterator51(void *face, void *, void *out, uint32_t a)
{
    TreeNode *const self = NodeFromObjectFace<TreeNode>(face);
    return nGZSceneGraph::node_family::BuildIterator51(&self->mImpl, out, a);
}

void __fastcall cObjectTemplateAdapters::TreeAddChild(void *face, void *, cICompositionTreeNode *child)
{
    [[msvc::forceinline_calls]] NodeFromObjectFace<TreeNode>(face)->TreeNode::AddChild(child);
}

void __fastcall cObjectTemplateAdapters::TreeRemoveChild(void *face, void *, cICompositionTreeNode *child)
{
    [[msvc::forceinline_calls]] NodeFromObjectFace<TreeNode>(face)->TreeNode::RemoveChild(child);
}

void __fastcall cObjectTemplateAdapters::TreeSetLink(void *face, void *, uint32_t kind, cICompositionTreeNode *node)
{
    [[msvc::forceinline_calls]] NodeFromObjectFace<TreeNode>(face)->TreeNode::SetLink(kind, node);
}

bool __fastcall cObjectTemplateAdapters::TreeTestFlag(void *face, void *, uint32_t bit)
{
    [[msvc::forceinline_calls]] return NodeFromObjectFace<TreeNode>(face)->TreeNode::TestFlag(bit);
}

bool __fastcall cObjectTemplateAdapters::TreeHasChildren(void *face, void *)
{
    [[msvc::forceinline_calls]] return NodeFromObjectFace<TreeNode>(face)->TreeNode::HasChildren();
}

void __fastcall cObjectTemplateAdapters::TreeRead(void *persist, void *, ifaces::cIGZPersistReader *reader)
{
    TreeNode *const self = NodeFromPersistFace<TreeNode>(persist);
    self->mImpl.nGZSceneGraph::cCompositionTreeNodeImpl::Read(self, reader);
}

void __fastcall cObjectTemplateAdapters::TreeWrite(void *persist, void *, ifaces::cIGZPersistWriter *writer)
{
    TreeNode *const self = NodeFromPersistFace<TreeNode>(persist);
    self->mImpl.nGZSceneGraph::cCompositionTreeNodeImpl::Write(self, writer);
}

// ---- cTransformNodeT ----

bool __fastcall cObjectTemplateAdapters::TransformQueryInterface(void *persist, void *, uint32_t iid, void **out)
{
    [[msvc::forceinline_calls]] return NodeFromPersistFace<TransformNode>(persist)->TransformNode::QueryInterface(iid, out);
}

void __fastcall cObjectTemplateAdapters::TransformSetAttribute(void *face, void *, uint32_t id, uint32_t extra,
                                                               const cAttributeValue *record)
{
    [[msvc::forceinline_calls]] NodeFromObjectFace<TransformNode>(face)->TransformNode::SetAttribute(id, extra, record);
}

void __fastcall cObjectTemplateAdapters::TransformSetLimit(void *face, void *, uint32_t limit)
{
    [[msvc::forceinline_calls]] NodeFromObjectFace<TransformNode>(face)->TransformNode::SetLimit(limit);
}

void __fastcall cObjectTemplateAdapters::TransformSetTransformParts(void *face, void *, const float *translation,
                                                                    const float *rotation)
{
    [[msvc::forceinline_calls]] NodeFromObjectFace<TransformNode>(face)->TransformNode::SetTransformParts(translation, rotation);
}

void __fastcall cObjectTemplateAdapters::TransformSetTransform(void *face, void *, const cRigidTransform *transform)
{
    [[msvc::forceinline_calls]] NodeFromObjectFace<TransformNode>(face)->TransformNode::SetTransform(transform);
}

void __fastcall cObjectTemplateAdapters::TransformSetTranslation(void *face, void *, const float *translation)
{
    [[msvc::forceinline_calls]] NodeFromObjectFace<TransformNode>(face)->TransformNode::SetTranslation(translation);
}

void __fastcall cObjectTemplateAdapters::TransformSetRotation(void *face, void *, const float *rotation)
{
    [[msvc::forceinline_calls]] NodeFromObjectFace<TransformNode>(face)->TransformNode::SetRotation(rotation);
}

cRigidTransform *__fastcall cObjectTemplateAdapters::TransformGetLocalTransform(void *face, void *, cRigidTransform *out)
{
    [[msvc::forceinline_calls]] *out = NodeFromObjectFace<TransformNode>(face)->TransformNode::GetLocalTransform();
    return out;
}

void __fastcall cObjectTemplateAdapters::TransformRead(void *persist, void *, ifaces::cIGZPersistReader *reader)
{
    TransformNode *const self = NodeFromPersistFace<TransformNode>(persist);
    self->mImpl.nGZSceneGraph::cTransformNodeImpl::Read(self, reader);
}

void __fastcall cObjectTemplateAdapters::TransformWrite(void *persist, void *, ifaces::cIGZPersistWriter *writer)
{
    TransformNode *const self = NodeFromPersistFace<TransformNode>(persist);
    self->mImpl.nGZSceneGraph::cTransformNodeImpl::Write(self, writer);
}

// ---- cBoundedNodeT ----

bool __fastcall cObjectTemplateAdapters::BoundedQueryInterface(void *persist, void *, uint32_t iid, void **out)
{
    [[msvc::forceinline_calls]] return NodeFromPersistFace<BoundedNode>(persist)->BoundedNode::QueryInterface(iid, out);
}

cRigidTransform *__fastcall cObjectTemplateAdapters::BoundedGetWorldTransform(void *face, void *, cRigidTransform *out)
{
    [[msvc::forceinline_calls]] *out = NodeFromObjectFace<BoundedNode>(face)->BoundedNode::GetWorldTransform();
    return out;
}

void __fastcall cObjectTemplateAdapters::BoundedOnContentChanged(void *face, void *, const cRigidTransform *transform,
                                                                 const cLimitTransform *limits, uint32_t count)
{
    [[msvc::forceinline_calls]] NodeFromObjectFace<BoundedNode>(face)->BoundedNode::OnContentChanged(transform, limits, count);
}

void __fastcall cObjectTemplateAdapters::BoundedSetBoundFlag(void *face, void *, bool value)
{
    [[msvc::forceinline_calls]] NodeFromObjectFace<BoundedNode>(face)->BoundedNode::SetBoundFlag(value);
}

void __fastcall cObjectTemplateAdapters::BoundedSetHolder(void *face, void *, void *holder, uint32_t data)
{
    [[msvc::forceinline_calls]] NodeFromObjectFace<BoundedNode>(face)->BoundedNode::SetHolder(holder, data);
}

cBoundBox *__fastcall cObjectTemplateAdapters::BoundedGetBoundBoxIn(void *face, void *, cBoundBox *out,
                                                                    const cTransform34 *frame)
{
    [[msvc::forceinline_calls]] *out = NodeFromObjectFace<BoundedNode>(face)->BoundedNode::GetBoundBoxIn(frame);
    return out;
}

cBoundBox *__fastcall cObjectTemplateAdapters::BoundedGetBoundBox(void *face, void *, cBoundBox *out)
{
    [[msvc::forceinline_calls]] *out = NodeFromObjectFace<BoundedNode>(face)->BoundedNode::GetBoundBox();
    return out;
}

void __fastcall cObjectTemplateAdapters::BoundedRead(void *persist, void *, ifaces::cIGZPersistReader *reader)
{
    BoundedNode *const self = NodeFromPersistFace<BoundedNode>(persist);
    self->mImpl.nGZSceneGraph::cBoundedNodeImpl::Read(self, reader);
}

void __fastcall cObjectTemplateAdapters::BoundedWrite(void *persist, void *, ifaces::cIGZPersistWriter *writer)
{
    BoundedNode *const self = NodeFromPersistFace<BoundedNode>(persist);
    self->mImpl.nGZSceneGraph::cBoundedNodeImpl::Write(self, writer);
}

} // namespace nTSSG::object_templates
