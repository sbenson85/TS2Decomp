#pragma once
// The node templates instantiated on nTSSG::cIObjectV (lane 261125h, cObject G1; layout: sg/cObject.h). The game's
// object classes (cObject, cAnimatable, cLocomotable, cPerson) derive from cBoundedNodeT<cIObjectV, cBoundedNodeImpl>;
// that instantiation and its bases are one more copy of the template bodies, each with its own `this` conventions
// because the interface is a virtual base. Our templates (sg/SGNodeTemplates.h, gz/cAbstractBehaviorTypeMT.h)
// instantiated with cIObjectV give the game's layout (tests/sg_object_layout.cpp); the copy's family-only bodies are
// hooked at their RVAs (src/hook/tables/cObjectTemplates.cpp) to the adapters below, which call the template's body
// qualified.
//
// `this` as the bodies receive it (the vtordisp thunks of each derived class bring the face there first):
//   +0x7c  the cIObject face of a template instance (most node-level slots): the object is face - 0x7c
//   +0x18  the behaviour template's cIObject face (the behaviour slots): the object is face - 0x18
//   +0x10  the behaviour template's aggregate face (QueryInterface, Release): the object is face - 0x10
//   +0xc   the persist face (Read, Write, and every level's QueryInterface): the object is face - 0xc
// The object's vbptr (+4) places the virtual bases; in a cObject that is its own table ({-4, 0x138, 0x140}), so the
// same bodies serve every class of the family.
//
// Each level's Read / Write call that level's Impl (cObjectGraphNodeImpl's at the object-graph level, and so on up to
// cBoundedNodeImpl's): the adapters name the level's Impl, as our templates define Read / Write once (in effect only
// the bounded level's is reached; the others are in the intermediate vtables a constructor writes).
#include "game/owned.h"
#include "sg/SGNodeTemplates.h"
#include "sg/cObject.h"

#include <cstdint>

// The behaviour cell of cAbstractBehaviorTypeT<cIObjectV, cRefSingleThreaded> (0x25b090's cache).
TS2_OWNED_STATIC(nGZEvent::cIConnectionManager *, 10cca18);

namespace nTSSG {

// The family's behaviour traits: its own connection-manager cell; the transform family's registry (0x2598a0 asks
// 0x2640f0 with id 0); the shared "missing" record (behavior_mt::gMissingRecord: the copy's 0xff8314 holds the same
// words).
struct cObjectBehaviorTraits {
    static constexpr uint32_t kEventManagerCell = 0x10cca18;
    static nGZEvent::cIConnectionManager *&EventManagerCell() { return ts2_rva_10cca18; }
    static nGZEvent::cEventAttributeMap *Registry() { return nGZSceneGraph::TransformNodeEventRegistry(); }
};

namespace object_templates {

using nGZSceneGraph::cBoundedNodeImpl;
using Behavior = nGZEvent::cAbstractBehaviorTypeST<cIObjectV, cObjectBehaviorTraits>;
using GraphNode = nGZSceneGraph::cObjectGraphNodeT<cIObjectV, cBoundedNodeImpl, cObjectBehaviorTraits>;
using TreeNode = nGZSceneGraph::cCompositionTreeNodeT<cIObjectV, cBoundedNodeImpl, cObjectBehaviorTraits>;
using TransformNode = nGZSceneGraph::cTransformNodeT<cIObjectV, cBoundedNodeImpl, cObjectBehaviorTraits>;
using BoundedNode = nGZSceneGraph::cBoundedNodeT<cIObjectV, cBoundedNodeImpl, cObjectBehaviorTraits>;

constexpr uint32_t kNodeFace = 0x7c;          // cIObject in a node template instance
constexpr uint32_t kBehaviorFace = 0x18;      // cIObject in the behaviour template instance
constexpr uint32_t kBehaviorAggregate = 0x10; // the aggregate in the behaviour template instance
constexpr uint32_t kPersistFace = 0xc;        // cIGZPersistSerializableReferent in a node template instance

using nGZEvent::cEventAttribute;
using nGZEvent::cAttributeValue;
using nGZSceneGraph::cBoundBox;
using nGZSceneGraph::cChildRange;
using nGZSceneGraph::cICompositionTreeNode;
using nGZSceneGraph::cICompositionTreeTraversal;
using nGZSceneGraph::cIExtension;
using nGZSceneGraph::cRigidTransform;
using nGZSceneGraph::cLimitTransform;
using nGZSceneGraph::cTransform34;

// The hooks' entry points (thiscall bodies as __fastcall: `face` in ecx, edx unused).
struct cObjectTemplateAdapters {
    // ---- the behaviour template (cAbstractBehaviorTypeT<cIObjectV>) ----
    static bool __fastcall BehaviorQueryInterface(void *face, void *, uint32_t iid, void **out); // 0x2636d0
    static uint32_t __fastcall BehaviorRelease(void *face, void *);                               // 0x2641e0
    static void __fastcall BehaviorOnEvent(void *face, void *, uint32_t type, uint32_t arg1, void *data,
                                           cIGZUnknown *sender); // 0x25d0c0
    static bool __fastcall BehaviorOnQuery(void *face, void *, uint32_t type, uint32_t arg1, void *data); // 0x25d190
    static void __fastcall BehaviorNotifyListeners(void *face, void *, uint32_t type, uint32_t arg1,
                                                   void *data); // 0x265430
    static bool __fastcall BehaviorAskListeners(void *face, void *, uint32_t type, uint32_t arg1, void *data); // 0x25c520
    static void __fastcall BehaviorConnect(void *face, void *, uint32_t event, cIGZUnknown *target,
                                           uint32_t targetEvent); // 0x25b050
    static void __fastcall BehaviorDisconnect(void *face, void *, uint32_t event, cIGZUnknown *target,
                                              uint32_t targetEvent); // 0x25b780
    static uint32_t __fastcall BehaviorIsActive(void *face, void *); // 0x25d490
    static cEventAttribute *__fastcall BehaviorGetEventAttribute(void *face, void *, cEventAttribute *out,
                                                                 uint32_t event); // 0x2598a0
    static nGZEvent::cIConnectionManager *__cdecl GetEventManager(); // 0x25b090 (thiscall, `this` unused)

    // ---- cObjectGraphNodeT ----
    static bool __fastcall GraphQueryInterface(void *persist, void *, uint32_t iid, void **out); // 0x263860
    // 0x25d1c0: the Impl's query hook first (shared 0x147110, which answers false), then the behaviour's.
    static bool __fastcall GraphOnQuery(void *face, void *, uint32_t type, uint32_t arg1, void *data);
    static cIGZPersistSerializableReferent *__fastcall GraphGetReferent(void *face, void *); // 0x258c60
    static void __fastcall GraphSetTagHandle(void *face, void *, uint32_t handle);           // 0x2668d0
    static void __fastcall GraphSetTag(void *face, void *, const char *tag);                 // 0x266910
    static void __fastcall GraphAddExtension(void *face, void *, cIExtension *extension);    // 0x258210
    static void __fastcall GraphRemoveExtension(void *face, void *, cIExtension *extension); // 0x264320
    static void __fastcall GraphRead(void *persist, void *, ifaces::cIGZPersistReader *reader);  // 0x263b30
    static void __fastcall GraphWrite(void *persist, void *, ifaces::cIGZPersistWriter *writer); // 0x26b790

    // ---- cCompositionTreeNodeT ----
    static bool __fastcall TreeQueryInterface(void *persist, void *, uint32_t iid, void **out); // 0x2637d0
    static void __fastcall TreeOnEvent(void *face, void *, uint32_t type, uint32_t arg1, void *data,
                                       cIGZUnknown *sender);                                          // 0x25d130
    static void __fastcall TreeNotifyListeners(void *face, void *, uint32_t type, uint32_t arg1, void *data); // 0x265560
    static bool __fastcall TreeAskListeners(void *face, void *, uint32_t type, uint32_t arg1, void *data);    // 0x25c670
    static nGZSceneGraph::cISceneNode *__fastcall TreeGetSceneConst(void *face, void *);    // 0x265410
    static nGZSceneGraph::cISceneNode *__fastcall TreeGetScene(void *face, void *);         // 0x2653f0
    static cChildRange *__fastcall TreeGetChildren(void *face, void *, cChildRange *out);   // 0x25a000
    static void *__fastcall TreeMakeIterator43(void *face, void *, void *out, uint32_t a, const void *filter); // 0x259bf0
    static void *__fastcall TreeMakeIterator44(void *face, void *, void *out, uint32_t a, const void *filter); // 0x259bc0
    static void __fastcall TreeAddChild(void *face, void *, cICompositionTreeNode *child);            // 0x257f70
    static void __fastcall TreeRemoveChild(void *face, void *, cICompositionTreeNode *child);         // 0x2642d0
    static void __fastcall TreeSetLink(void *face, void *, uint32_t kind, cICompositionTreeNode *node); // 0x266a80
    static bool __fastcall TreeTestFlag(void *face, void *, uint32_t bit);                            // 0x267640
    static void *__fastcall TreeMakeIterator51(void *face, void *, void *out, uint32_t a);            // 0x258c30
    static bool __fastcall TreeHasChildren(void *face, void *);                                       // 0x25d230
    static void __fastcall TreeRead(void *persist, void *, ifaces::cIGZPersistReader *reader);        // 0x263af0
    static void __fastcall TreeWrite(void *persist, void *, ifaces::cIGZPersistWriter *writer);       // 0x26b750

    // ---- cTransformNodeT ----
    static bool __fastcall TransformQueryInterface(void *persist, void *, uint32_t iid, void **out); // 0x263900
    static void __fastcall TransformSetAttribute(void *face, void *, uint32_t id, uint32_t extra,
                                                 const cAttributeValue *record);                 // 0x26b6e0
    static void __fastcall TransformSetLimit(void *face, void *, uint32_t limit);                // 0x265630
    static void __fastcall TransformSetTransformParts(void *face, void *, const float *translation,
                                                      const float *rotation);                    // 0x2669b0
    static void __fastcall TransformSetTransform(void *face, void *, const cRigidTransform *transform); // 0x266970
    static void __fastcall TransformSetTranslation(void *face, void *, const float *translation);     // 0x266a20
    static void __fastcall TransformSetRotation(void *face, void *, const float *rotation);           // 0x2659b0
    static cRigidTransform *__fastcall TransformGetLocalTransform(void *face, void *, cRigidTransform *out); // 0x267740
    static void __fastcall TransformRead(void *persist, void *, ifaces::cIGZPersistReader *reader);   // 0x263b70
    static void __fastcall TransformWrite(void *persist, void *, ifaces::cIGZPersistWriter *writer);  // 0x26b7d0

    // ---- cBoundedNodeT ----
    static bool __fastcall BoundedQueryInterface(void *persist, void *, uint32_t iid, void **out);         // 0x263760
    static cRigidTransform *__fastcall BoundedGetWorldTransform(void *face, void *, cRigidTransform *out); // 0x25cd00
    static void __fastcall BoundedOnContentChanged(void *face, void *, const cRigidTransform *transform,
                                                   const cLimitTransform *limits, uint32_t count);    // 0x269c60
    static void __fastcall BoundedSetBoundFlag(void *face, void *, bool value);                       // 0x2658f0
    static void __fastcall BoundedSetHolder(void *face, void *, void *holder, uint32_t data);         // 0x265a10
    static cBoundBox *__fastcall BoundedGetBoundBoxIn(void *face, void *, cBoundBox *out,
                                                      const cTransform34 *frame);                     // 0x25f0e0
    static cBoundBox *__fastcall BoundedGetBoundBox(void *face, void *, cBoundBox *out);              // 0x25f110
    static void __fastcall BoundedRead(void *persist, void *, ifaces::cIGZPersistReader *reader);     // 0x263ab0
    static void __fastcall BoundedWrite(void *persist, void *, ifaces::cIGZPersistWriter *writer);    // 0x26b710
};

} // namespace object_templates
} // namespace nTSSG
