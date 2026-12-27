// Differential tests of the animation event handlers (lanes 261125i, 261125m, 261125p, 261125t and 261126d):
// nGZSceneDBAnim::cEventHandler, nTSSG::cCustomEventHandler2, nTSSG::cEventHandlerCinematics, nTSSG::cEventHandlerReach
// and nTSSG::cCustomEventHandler (src/sg/cEventHandler.h and the others).
//
// Each side's handler comes from its own factory (the image's 0x9d1340 / 0x2b7f30 / 0x2bafd0 / 0x2ba220 / 0x2b7a70,
// ours Create).
//
//   SG_EventHandler_Slots   for each class: the factory, the object dumped (each word labelled by where it sits in a
//                           reference object of each class the side's factory made: the tables and vbptrs compare by
//                           place, not address), AddRef, then random calls: QueryInterface of a drawn iid (each class's,
//                           1, 0, the class id, a foreign one, 0xffffffff) with the out null, 0 or pre-filled, through the
//                           cIGZUnknown face, the cIEventHandler face or the body directly (the image's RVA on the game
//                           side, our hook entry's adapter on ours, on the cIGZUnknown face: a wrong face adjustment
//                           shows); AddRef / Release pairs through either face; HandleEvents (each class's but
//                           cCustomEventHandler2's, which needs the custom world and has its own test below) through
//                           the face or the body directly, in a drawn world (below). The count (+8) is noted after each. Then one of
//                           three routes destroys it: the last Release, the deleting destructor's body / adapter with
//                           flags 0-3 (whether the block was freed noted), or the destructor's body / adapter, the object
//                           dumped (the tables the destructors leave) and freed by the test.
//   SG_EventHandlerCinematics_HandleEvents  many HandleEvents calls on one cinematics handler, each in a drawn world:
//                           the owner a camera node, an object (with a sound source or none) or neither; the scene-graph
//                           system's cinematic controller or none; the key list's count 0, 1, 2, 3, 5, -1, 0x80000000
//                           from a first key -2..6 (compared signed); each key's value 8, 0x3f6 or a neighbour (7, 9,
//                           0x3f5, 0x3f7, 0, -1); its effect property one of the three skipped names exactly, case
//                           flipped, its last letter changed, truncated, extended, empty, other, or not written; the clip
//                           left (clipEnd - clipTime) at 35, the floats either side of it, 0, -1, 1e30, NaN, infinity.
//                           Every fake's count is noted after each call.
//   SG_EventHandler_Construct  each class's constructor body (the image's / ours, the compiler's) on a block filled
//                           0xcdcdcdcd, 0x5a5a5a5a or 0, with the most-derived flag 1, or 0 with the vbptrs preset from a
//                           reference object of the class (as a subclass's constructor finds them): the return and every
//                           word of the block (labelled as above) compared.
//   SG_CustomEventHandler2_PlayKeySound  PlayKeySound alone: a drawn sim object (person or not, its skeleton and
//                           bone), a drawn name around the "vox" prefix's boundaries; the audio event it builds and sends
//                           noted word by word.
//   SG_EventHandlerReach_HandleEvents  many HandleEvents calls on one reach handler (through the face or the body
//                           directly), each in a drawn world: the owner an object (cIObjectV) whose reach controller
//                           (slot 18) is null, present once or always; the controller's kind, waiting time, target and
//                           position drawn; the object table and its objects, the target's tree owners and sim; the key
//                           list's keys with values around the handler's cases (2, 3, 7, 0x3ed, 0x3f6 and neighbours),
//                           their action / event / sound properties drawn (exact, case flipped, other, missing); the
//                           request's rate (sign, zero), progress, loops, repeats and flags drawn; every fake's count
//                           noted after each call.
//   SG_CustomEventHandler2_KeyOffset  the key-to-clip tick offset: key time, clip time, clip end, delta and elapsed
//                           drawn from edges (0, negative zero, the clip end, NaN, infinity, large), reverse 0 or 1.
//   SG_CustomEventHandler2_HandleEvents  many HandleEvents calls on one cCustomEventHandler2 (through the face or the
//                           body directly), each in the reach world plus the custom world (below): key values on and
//                           around every case (-2..9, 0x3e8-0x3f8: the ignored keys, the events, look, effect, sound and
//                           node index keys), a value
//                           that changes between reads (1/8), each property's text drawn (event and look-state numbers
//                           around the 16-bit and marked-state boundaries, node indexes 0, -1, INT_MIN, INT_MAX, text,
//                           empty), the controller's definition id, tree id (16-bit edges) and listener, the definition
//                           table's records and tree owners, the look request's answer and target (around 0x7fffff00),
//                           the effect owner's and scene node's answers, odd deltas (past 16 bits, negative, NaN, 1e10),
//                           no node / no owner; every fake's count, the stands' arguments and the target noted after
//                           each call.
//   SG_CustomEventHandler_HandleEvents  many HandleEvents calls on one cCustomEventHandler (through the face or the
//                           body directly), each in the handler world plus the custom queue (below): key values on and
//                           around every case (-2, -1, 0-9, 0x3e8-0x3f8: the effect key 8, the custom event key 0x3ed,
//                           the ignored 2, 3, 6, 7, 0x3e9-0x3ec, 0x3ee-0x3f4, 0x3f6 and -1, the rest cEventHandler's),
//                           the queue's answer drawn; the pushed keys, the queue's count and every fake's count noted.
//
// The world's fakes, each as its real producer or consumer:
//   the request: cIChoreoRequest (src/sg/cIChoreoRequest.h; tests/anim_choreo_queue_fx.h's kEventRequest): Node (28),
//     the request's choreography queue; Progress (40) and LoopCount (47), drawn. The queue: a cIChoreoQueue face
//     (cChoreoQueue's, src/sg/cChoreoQueue.h) whose vbptr leads to its cIExtension, an sgfx::MakeExtension fake
//     (GetOwner: the owner below), counted.
//   the owner: the queue's owner node (cIObjectGraphNode); its QueryInterface (cObjectGraphNode's) answers, by the
//     drawn mode, the camera's node (cIViewerRefNode 0x5ca76db6, counted), the object (cIObjectV 0x5d4f2bc3, as
//     cObject's: a vbptr face whose word 1 is its cIGZUnknown, counted, and word 2 its cIObject), or neither. Two
//     modes write and count the out and still answer false (beyond a real QueryInterface: what is released then shows).
//   the object's cIObject: slot 120 (0x2675e0) its sound source, uncounted, or null; the sound source counted.
//   the scene-graph system (cITSSGSystem, the cell 0x10cc458 the service getter reads, always set): slot 54 its
//     cinematic controller (uncounted; a vbptr face whose word 1 is its counted cIGZUnknown) or null.
//   the key list: cIEventKeyList (src/sg/cEventKeyList.h) as cEventKeyList's GetAt (0x9e1b70, the key at the index,
//     uncounted) and Count (0x9e1c82). Every index answers a key (a real list is never asked out of range by its
//     caller, cActiveAnimEvent::UpdateFromRequest; the test's negative first keys would read outside it).
//   the keys: cIEventKey (src/sg/cEventKey.h) as cEventKey's GetValue (12) and GetProperty (14: the property written
//     into the out string through its FromChar, slot 4, as cEventKey's does, or nothing when the key has none).
//   the stands: the effect key handler 0xb3c350 (cdecl: the key, the request, now noted; ours since lane 261125t,
//     sg/EffectKeys.h, tested on its own in tests/anim_effect_keys.cpp, stood in over the image's and ours).
//     cCustomEventHandler2's PlayKeySound 0x2b97b0 is ours since lane 261125m and runs on both sides in its sound world
//     (SoundStands: the framework getter, the scene-graph node search and FixedToPosition stood in, the probe 0x9c5b7e
//     patched).
//   the custom world (SG_CustomEventHandler2_HandleEvents, over the reach world): the globals' object definition table
//     (slot 24; FindRecord, slot 14, by the controller's definition id, slot 37) and its records (slot 18 the tree
//     owner); the controller's tree id (38) and listener (39, Notify 5, or null); the request's look face (QI
//     0x0a6f2e8d: slot 15 the look target); the owner node's effect owner (QI 0x4512dd13), the effect manager getter
//     0xb3c1d0 stood in (slot 6 starts an effect, whose slot 14 starts it), the sim's scene node (slot 9, then slot 14
//     the node's time); the sound key follow-up 0x2b9d90 stood in over the image's and ours (its arguments noted). The
//     effect manager getter is ours since lane 261125t (sg/EffectKeys.h), stood in over the image's and ours.
//   the footstep world (lane 261126d: SG_QueryCounted, SG_FootstepKindOf, SG_FootstepEffectName, SG_RightFootAhead,
//     SG_CustomEventHandler2_SoundKeyFollowUp; over the custom world): the person's species (person data 0xba), its sim
//     (slot 8: attribute 13, position slot 42 into the buffer or its own), the skeleton's three nodes "root_rot",
//     "r_foot" and "l_foot" (the node search 0xae7490 stood in; world transform slot 54), the globals' weather (slot 33:
//     29 intensity, 31 kind), the world DB cell 0x10cc45c (slot 100 the outside support: 9 IsOutsideAt, 15
//     GetWeatherStateAt), the director's COM (0x1ae18d stood in; GetClassObject slot 3) and the effect key handler
//     0xb3c350 stood in. Its narrowings: the director always has the event key class (a null key faults in the
//     original: ORIGINAL-BUG in src); the image's magic static of the key (guard 0x10d91bc) is done (its TLS epoch set
//     to INT_MAX, the guard 5): its first-time branch, which registers the release at exit, is not run (ours is our own
//     function-local static, nTSSG::FootstepEffectKey, cleared with the image's cell at each case's start); the
//     globals and world DB cells are set; the transforms are finite (RotateByQuaternion's narrowing); bool answers by
//     their low byte; slot 38 (human) is drawn apart from the species word.
//   the custom queue (SG_CustomEventHandler_HandleEvents): the game's custom choreography queue (cICustomChoreoQueue,
//     src/sg/cICustomChoreoQueue.h: PushKey slot 0, one argument as cCustomChoreoQueue's 0x2bb920), a face whose vbptr
//     leads to its counted cIExtension; the request's queue's cIExtension (cChoreoQueue's QueryInterface) answers its
//     iid none, counted, written and counted yet false, or null written yet false (the last two beyond a real
//     QueryInterface: what is released then shows).
//   the reach world (SG_EventHandlerReach_HandleEvents): the object's cIObjectV face (ReachObject: slot 1 its queue, 7
//     SetTarget, 18 its animation request, 28 the target's name), the controller (ReachController: its cIAnimRequest, 59 slots), the globals
//     singleton (the cell 0x10cc288), the object table and its objects, the target's tree owners and their sim (slot 241
//     of the wide table: cTSObject's RunTree is past drawfx's 192 slots).
//
// Narrowings (demands the game's callers meet, also in docs/subsystems/animation.md, A10): the request's node is never
// null (the image reads the queue's cIExtension at offset 4 of null); the scene-graph system's cell is set (the
// service getter would ask the framework). For the reach handler: the owner answers cIObjectV or nothing (the modes
// that write the out yet answer false are not drawn: the image releases what it was given); the globals cell 0x10cc288
// is set; the object's target name (slot 28) is never null (a cRZString's text); the controller the object's slot 18
// returns is not counted (the image never releases it); byte and bool arguments are compared by their low byte (the
// callee reads only that). KeyOffset: reverse is 0 or 1 (the callers pass a bool). PlayKeySound: the person path's
// position vectors are left unset by the stand (VectorsUnset: their values come from the image's math, stood in).
// cCustomEventHandler2's HandleEvents: the reach handler's above, and the owner always answers the object; the look
// request's QueryInterface always writes its out; the effect manager getter never returns null. Drawn beyond what the
// game does: a key whose value changes between its reads (the only way to the inner switch's default), and the
// effect owner's and the scene node's answers that write the out yet say no (what is released then shows).
//
// RVAs these tests reach (status entries cite them): cEventHandler 0x9d1340 0x9d1260 0x9d12e0 0x9d1320 0x9d1370
// 0x9d13c0 0x9d1380; cCustomEventHandler2 0x2b7f30 0x2b7db0 0x2b7e60 0x2b7eb0 0x2b7fa0 0x2b9d40 0x2b97b0 0x2b7ed0 0x2b83c0;
// cEventHandlerCinematics 0x2bafd0 0x2bae90 0x2baf60 0x2bafb0 0x2bb040 0x2bb4d0 0x2bb050; cEventHandlerReach 0x2ba220
// 0x2ba0e0 0x2ba1b0 0x2ba200 0x2ba290 0x2bae40 0x2ba2a0; cCustomEventHandler 0x2b7a70 0x2b7930 0x2b79e0 0x2b7a30
// 0x2b7ae0 0x2b7ce0 0x2b7af0; the shared AddRef 0x204940 and Release 0x9d1420 (and the stubs
// 0x2b7a60 0x2b7d40), and the faces' vtordisp thunks the game side's calls through the faces run.
#include "anim_choreo_queue_fx.h"
#include "rz/ServiceGetters.h"
#include "vt_pairs.h"

#include "sg/EffectKeys.h"
#include "sg/cCustomEventHandler.h"
#include "sg/cCustomEventHandler2.h"
#include "sg/cICustomChoreoQueue.h"
#include "sg/cEventHandler.h"
#include "sg/cEventHandlerCinematics.h"
#include "sg/cEventHandlerReach.h"
#include "sg/cEventKey.h"
#include "sg/cEventKeyList.h"
#include "world/WorldTileMath.h"

#include <cctype>
#include <climits>
#include <cmath>
#include <cstddef>
#include <limits>

namespace {

using nGZSceneDBAnim::cEventHandler;
using nGZSceneDBAnim::cEventHandlerAdapters;
using nGZSceneDBAnim::cIEventHandler;
using nGZSceneDBAnim::cIEventKeyList;
using nTSSG::cCustomEventHandler;
using nTSSG::cCustomEventHandler2;
using nTSSG::cCustomEventHandler2Adapters;
using nTSSG::cCustomEventHandlerAdapters;
using nTSSG::cICustomEventHandler;
using nTSSG::cEventHandlerCinematics;
using nTSSG::cEventHandlerCinematicsAdapters;
using nTSSG::cEventHandlerReach;
using nTSSG::cEventHandlerReachAdapters;
using nTSSG::cICustomEventHandler2;
using nTSSG::cIEventHandlerCinematics;
using nTSSG::cIEventHandlerReach;

// ---- the bodies called directly: the image's on the game side, our hook entries' adapters on ours ----
using CtorFn = void *(__fastcall *)(void *, void *, uint32_t);
using QueryFn = bool(__fastcall *)(void *, void *, uint32_t, void **);
using HandleFn = void(__fastcall *)(void *, void *, int32_t, int32_t, float, float, float, bool, cIEventKeyList *, int32_t,
                                    cIChoreoRequest *);
using DeletingFn = void *(__fastcall *)(void *, void *, uint32_t);
using DestructFn = void(__fastcall *)(void *, void *);
using ClassIdBodyFn = uint32_t(__cdecl *)();

template <class Fn> Fn Body(bool original, uint32_t rva, Fn ours) { return original ? gCtx->Original<Fn>(rva) : ours; }
template <class Fn> Fn Code(const void *p) { return reinterpret_cast<Fn>(reinterpret_cast<uintptr_t>(p)); }

struct HandlerClass {
    const char *name;
    uint32_t factory, classIdBody, ctor, dtor, deleting, query, handle; // handle 0: not called here (own test)
    uint32_t size;
    FactoryFn create;
    ClassIdBodyFn classId;
    const void *ctorOurs;
    DestructFn destructOurs;
    DeletingFn deletingOurs;
    QueryFn queryOurs;
    HandleFn handleOurs;
};

const HandlerClass kClasses[] = {
    {"cEventHandler", 0x9d1340, 0x9d1370, 0x9d1260, 0x9d12e0, 0x9d1320, 0x9d13c0, 0x9d1380, cEventHandler::kSize,
     &cEventHandler::Create, &cEventHandler::ClassId, &nGZSceneDBAnim::AN_cEventHandler_Constructor,
     reinterpret_cast<DestructFn>(&cEventHandlerAdapters::Destruct),
     reinterpret_cast<DeletingFn>(&cEventHandlerAdapters::DeletingDestructor), &cEventHandlerAdapters::QueryInterface,
     &cEventHandlerAdapters::HandleEvents},
    {"cCustomEventHandler2", 0x2b7f30, 0x2b7fa0, 0x2b7db0, 0x2b7e60, 0x2b7eb0, 0x2b9d40, 0, cCustomEventHandler2::kSize,
     &cCustomEventHandler2::Create, &cCustomEventHandler2::ClassId, &nTSSG::TS_cCustomEventHandler2_Constructor,
     reinterpret_cast<DestructFn>(&cCustomEventHandler2Adapters::Destruct),
     reinterpret_cast<DeletingFn>(&cCustomEventHandler2Adapters::DeletingDestructor),
     &cCustomEventHandler2Adapters::QueryInterface, nullptr},
    {"cEventHandlerCinematics", 0x2bafd0, 0x2bb040, 0x2bae90, 0x2baf60, 0x2bafb0, 0x2bb4d0, 0x2bb050,
     cEventHandlerCinematics::kSize, &cEventHandlerCinematics::Create, &cEventHandlerCinematics::ClassId,
     &nTSSG::TS_cEventHandlerCinematics_Constructor,
     reinterpret_cast<DestructFn>(&cEventHandlerCinematicsAdapters::Destruct),
     reinterpret_cast<DeletingFn>(&cEventHandlerCinematicsAdapters::DeletingDestructor),
     &cEventHandlerCinematicsAdapters::QueryInterface, &cEventHandlerCinematicsAdapters::HandleEvents},
    // The reach handler's HandleEvents needs an object's world (SG_EventHandlerReach_HandleEvents), so not drawn here.
    {"cEventHandlerReach", 0x2ba220, 0x2ba290, 0x2ba0e0, 0x2ba1b0, 0x2ba200, 0x2bae40, 0, cEventHandlerReach::kSize,
     &cEventHandlerReach::Create, &cEventHandlerReach::ClassId, &nTSSG::TS_cEventHandlerReach_Constructor,
     reinterpret_cast<DestructFn>(&cEventHandlerReachAdapters::Destruct),
     reinterpret_cast<DeletingFn>(&cEventHandlerReachAdapters::DeletingDestructor),
     &cEventHandlerReachAdapters::QueryInterface, nullptr},
    // cCustomEventHandler's HandleEvents runs here in the plain world (no custom event keys drawn); the custom queue's
    // world is SG_CustomEventHandler_HandleEvents's.
    {"cCustomEventHandler", 0x2b7a70, 0x2b7ae0, 0x2b7930, 0x2b79e0, 0x2b7a30, 0x2b7ce0, 0x2b7af0,
     cCustomEventHandler::kSize, &cCustomEventHandler::Create, &cCustomEventHandler::ClassId,
     &nTSSG::TS_cCustomEventHandler_Constructor, reinterpret_cast<DestructFn>(&cCustomEventHandlerAdapters::Destruct),
     reinterpret_cast<DeletingFn>(&cCustomEventHandlerAdapters::DeletingDestructor),
     &cCustomEventHandlerAdapters::QueryInterface, &cCustomEventHandlerAdapters::HandleEvents},
};
constexpr unsigned kClassCount = 5;

constexpr uint32_t kViewerIid = 0x5ca76db6, kObjectVIid = 0x5d4f2bc3;
const uint32_t kQueryIids[] = {1,
                               cIEventHandler::kIid,
                               cICustomEventHandler2::kIid,
                               cIEventHandlerCinematics::kIid,
                               cIEventHandlerReach::kIid,
                               cICustomEventHandler::kIid,
                               0,
                               cEventHandler::kClassId,
                               cCustomEventHandler::kClassId,
                               cEventHandlerCinematics::kClassId,
                               cEventHandlerReach::kClassId,
                               kViewerIid,
                               0xffffffffu};
constexpr unsigned kQueryIidCount = sizeof(kQueryIids) / sizeof(kQueryIids[0]);

// ---- the world's interfaces ----
constexpr Slots<3> PlainSlots() { return Unsettled<3>(); }
constexpr auto kPlainSlots = PlainSlots();
inline constexpr drawfx::Iface kOwnerNode{"OwnerNode", 3, kPlainSlots.data(), false, drawfx::kTestTable};

constexpr Slots<121> ObjectSlots()
{
    auto r = Unsettled<121>();
    r[26] = {0, Ret::Int, true, "GetTag", ""}; // cICompositionTreeNode's (the reach handler's GetNodeTag, 0xae7900)
    r[120] = {0, Ret::Int, true, "SoundSource", ""};
    return r;
}
constexpr auto kObjectSlots = ObjectSlots();
inline constexpr drawfx::Iface kObject{"Object", 121, kObjectSlots.data(), false, drawfx::kTestTable};

constexpr Slots<55> SystemSlots()
{
    auto r = Unsettled<55>();
    r[54] = {0, Ret::Int, true, "CinematicController", ""};
    return r;
}
constexpr auto kSystemSlots = SystemSlots();
inline constexpr drawfx::Iface kSystem{"TSSGSystem", 55, kSystemSlots.data(), false, drawfx::kTestTable};

constexpr Slots<14> KeyListSlots()
{
    auto r = Unsettled<14>();
    r[7] = {1, Ret::Int, true, "GetAt", "u"};
    r[13] = {0, Ret::Int, true, "Count", ""};
    return r;
}
constexpr auto kKeyListSlots = KeyListSlots();
inline constexpr drawfx::Iface kKeyList{"EventKeyList", 14, kKeyListSlots.data(), false, drawfx::kTestTable};

constexpr Slots<15> KeySlots()
{
    auto r = Unsettled<15>();
    r[8] = {1, Ret::Int, true, "SetValue", "u"};          // cEventKey 0x2f472c, ret 4
    r[10] = {2, Ret::Int, true, "SetProperty", "ss"};     // cEventKey 0x9e16c9, ret 8
    r[11] = {0, Ret::Float, true, "GetTime", ""};
    r[12] = {0, Ret::Int, true, "GetValue", ""};
    r[14] = {2, Ret::Int, true, "GetProperty", "sa"};
    return r;
}
constexpr auto kKeySlots = KeySlots();
inline constexpr drawfx::Iface kKey{"EventKey", 15, kKeySlots.data(), false, drawfx::kTestTable};

// The object's cIObjectV face: a vbptr whose word 1 is its cIGZUnknown, word 2 its cIObject.
struct ObjectV {
    void *vt;
    const int32_t *vbptr;
    int32_t vbtable[3];
};

constexpr unsigned kKeys = 6;

struct HandlerWorld {
    Fake owner;             // 2000: value[0] the QueryInterface mode (OwnerQuery)
    Fake viewer;            // 2001 (counted)
    ObjectV objectV;        // tag 2002
    Fake objectUnknown;     // 2003 (counted)
    Fake object;            // 2004: cIObject (slot 120 the sound source)
    Fake sound;             // 2005 (counted)
    Fake system;            // 2006: slot 54 the controller
    sgfx::TagFace controller; // tag 2007
    Fake controllerUnknown; // 2008 (counted)
    sgfx::TagFace queue;    // tag 2009
    Fake ext;               // 2010 (counted; GetOwner the owner)
    Request request;        // faceFake 2011 (tag), base 2012
    Fake list;              // 2013: value[0] the count
    Fake key[kKeys];        // 2020+: value[0] the value, [1] the property's variant, [2] which name
};
HandlerWorld hw;

// The three names the effect keys near the clip's end are skipped for (compared ignoring case), and the property read.
constexpr uint32_t kSkipNames[3] = {0xdb4464, 0xdb4478, 0xdb4490};
constexpr uint32_t kEffectProperty = 0xdb41f4, kSoundProperty = 0xdb43dc;

uint32_t OwnerQuery(Fake &self, const uint32_t *a)
{
    void **const out = reinterpret_cast<void **>(uintptr_t(a[1]));
    const uint32_t mode = self.value[0];
    if (a[0] == kViewerIid && (mode == 0 || mode == 4)) {
        ++hw.viewer.refs;
        if (out) *out = &hw.viewer;
        return mode == 0;
    }
    if (a[0] == kObjectVIid && (mode == 1 || mode == 3)) {
        ++hw.objectUnknown.refs;
        if (out) *out = &hw.objectV;
        return mode == 1;
    }
    return 0;
}

uint32_t HandlerListGetAt(Fake &, const uint32_t *a) { return P(&hw.key[a[0] % kKeys]); }
uint32_t HandlerListCount(Fake &self, const uint32_t *) { return self.value[0]; }
uint32_t KeyValue(Fake &self, const uint32_t *) { return self.value[0]; }

// GetProperty: the property's text written into the out string through its FromChar (slot 4), as cEventKey's does.
uint32_t KeyProperty(Fake &self, const uint32_t *a)
{
    const char *const asked = reinterpret_cast<const char *>(uintptr_t(a[0]));
    const uint32_t variant = self.value[1] % 8;
    if (variant == 7) return 0; // the key has no such property: the out is left as it is
    char text[64] = {};
    if (std::strcmp(asked, GameAddress<const char>(kSoundProperty)) == 0) {
        std::snprintf(text, sizeof(text), "sound %u", self.id);
    } else {
        const char *const name = GameAddress<const char>(kSkipNames[self.value[2] % 3]);
        const size_t n = std::strlen(name);
        switch (variant) {
        case 0: std::snprintf(text, sizeof(text), "%s", name); break;
        case 1: // every letter's case flipped
            for (size_t i = 0; i < n && i < 60; ++i) {
                const unsigned char c = static_cast<unsigned char>(name[i]);
                text[i] = char(std::isupper(c) ? std::tolower(c) : std::toupper(c));
            }
            break;
        case 2: // the last letter changed
            std::snprintf(text, sizeof(text), "%s", name);
            if (n) text[n - 1] = char(text[n - 1] ^ 1);
            break;
        case 3: // truncated by one
            std::snprintf(text, sizeof(text), "%s", name);
            if (n) text[n - 1] = 0;
            break;
        case 4: std::snprintf(text, sizeof(text), "%sx", name); break;
        case 5: break; // empty
        default: std::snprintf(text, sizeof(text), "other"); break;
        }
    }
    void *const out = reinterpret_cast<void *>(uintptr_t(a[1]));
    using FromCharFn = uint32_t(__thiscall *)(void *, const char *);
    reinterpret_cast<FromCharFn>((*static_cast<void ***>(out))[4])(out, text);
    return 0;
}

// ---- PlayKeySound's world (0x2b97b0): the sim object, its person face and skeleton, the audio event it sends ----
constexpr uint32_t kPersonIid = 0x5a69d3d5, kSkeletonClass = 0xfa1c39f7, kSkeletonIid = 0xfa1c39ed;

constexpr Slots<189> SimObjectSlots()
{
    auto r = Unsettled<189>();
    r[6] = {0, Ret::Int, true, "TreeSim", ""}; // shared_vf_1c04e0: its cTSTreeSim face (the reach handler's)
    r[9] = {3, Ret::Int, true, "SceneNode", "uua"}; // (class, iid, out): cCustomEventHandler2's node index keys
    r[12] = {3, Ret::Int, true, "QueryModelInterface", "uua"};
    r[13] = {1, Ret::Int, true, "GetAttribute", "u"};
    r[33] = {0, Ret::Int, true, "GetFixedPosition", ""};
    r[36] = {0, Ret::Int, true, "GetCategory", ""};
    r[42] = {1, Ret::Int, true, "GetPosition", "a"}; // db name GetDefinitionKey (ret 4): the position into the buffer
    r[43] = {0, Ret::Int, true, "GetFacingNotch", ""};
    r[47] = {0, Ret::Int, true, "GetObjectId", ""};
    r[131] = {0, Ret::Int, true, "GetOwnerId", ""};
    r[188] = {0, Ret::Int, true, "IsAvailable", ""};
    return r;
}
constexpr auto kSimObjectSlots = SimObjectSlots();
inline constexpr drawfx::Iface kSimObject{"SimObject", 189, kSimObjectSlots.data(), false, drawfx::kTestTable};

// cITSPerson (cTSPerson's table; arities from the image's rets: slots 8, 19, 38, 40, 47 ret 0, slot 10 ret 8). The bool
// slots answer a full word the callers read the low byte of (drawn with high bytes set).
constexpr Slots<48> PersonSlots()
{
    auto r = Unsettled<48>();
    r[8] = {0, Ret::Int, true, "GetSimObject", ""};
    r[10] = {2, Ret::Int, true, "GetPersonData", "uu"};
    r[19] = {0, Ret::Int, true, "GetAgeCategory", ""};
    r[38] = {0, Ret::Int, true, "IsHuman", ""}; // true for a human
    r[40] = {0, Ret::Int, true, "IsToddler", ""};
    r[47] = {0, Ret::Int, true, "IsYoungPet", ""};
    return r;
}
constexpr auto kPersonSlots = PersonSlots();
inline constexpr drawfx::Iface kPerson{"Person", 48, kPersonSlots.data(), false, drawfx::kTestTable};

// A scene node: slot 54 GetWorldTransform, its 7 floats returned through the hidden pointer (ret 4).
constexpr Slots<55> SceneNodeSlots()
{
    auto r = Unsettled<55>();
    r[54] = {1, Ret::Int, true, "GetWorldTransform", "a"};
    return r;
}
constexpr auto kSceneNodeSlots = SceneNodeSlots();
inline constexpr drawfx::Iface kSceneNode{"SceneNode", 55, kSceneNodeSlots.data(), false, drawfx::kTestTable};

constexpr Slots<4> SoundFrameworkSlots()
{
    auto r = Unsettled<4>();
    r[3] = {3, Ret::Int, true, "GetClassObject", "uua"};
    return r;
}
constexpr auto kSoundFrameworkSlots = SoundFrameworkSlots();
inline constexpr drawfx::Iface kSoundFramework{"SoundFramework", 4, kSoundFrameworkSlots.data(), false,
                                               drawfx::kTestTable};

constexpr Slots<22> AudioEventSlots()
{
    auto r = Unsettled<22>();
    r[5] = {1, Ret::Int, true, "SetEventId", "u"};
    r[12] = {2, Ret::Int, true, "SetUint32", "uu"};
    r[15] = {2, Ret::Int, true, "SetSint32", "uu"};
    r[18] = {2, Ret::Int, true, "SetVector3", "ua"}; // the floats noted by AudioVector
    r[21] = {2, Ret::Int, true, "SetText", "uS"};
    return r;
}
constexpr auto kAudioEventSlots = AudioEventSlots();
inline constexpr drawfx::Iface kAudioEvent{"AudioEvent", 22, kAudioEventSlots.data(), false, drawfx::kTestTable};

constexpr Slots<6> MessageSlots()
{
    auto r = Unsettled<6>();
    r[5] = {1, Ret::Int, true, "SetType", "u"};
    return r;
}
constexpr auto kMessageSlots = MessageSlots();
inline constexpr drawfx::Iface kMessage{"Message", 6, kMessageSlots.data(), false, drawfx::kTestTable};

constexpr Slots<4> ServerSlots()
{
    auto r = Unsettled<4>();
    r[3] = {1, Ret::Int, true, "MessageSend", "a"};
    return r;
}
constexpr auto kServerSlots = ServerSlots();
inline constexpr drawfx::Iface kServer{"MessageServer", 4, kServerSlots.data(), false, drawfx::kTestTable};

// The sim object is hw.sound (2005): value[0] its person answer (0 none, 1 the person, 2 the person written but false),
// value[1] its model answer (0 none, 1 the skeleton, 2 the skeleton written but false). The skeleton's face releases
// through its vbptr (the image's 0x210cfc), so it is an embedded face over a counted base.
struct SoundWorld {
    Fake person;            // 2030: value[0] the 0x40 field's answer, [1] the others' seed
    sgfx::TagFace skeleton; // tag 2031 (faceFake 2032, base 2033)
    Fake skeletonFake, skeletonBase;
    Fake root;              // 2034: the "root_rot" node FindNodeByName finds (when sw.findRoot)
    Fake framework;         // 2035: value[0] the event answer (0 none, 1 the event, 2 the event written but 0)
    Fake event;             // 2036
    Fake message;           // 2037 (the event's cIGZMessage2Standard face)
    Fake server;            // 2038
    int32_t fixed[3];       // the object's 16.16 position (slot 33)
    float converted[3];     // FixedToPosition's answer when it answers its own buffer
    uint32_t probe;         // the sound system probe's answer
    bool findRoot, ownBuffer;
};
SoundWorld sw;

// The person path without a model node: the image sends its stack's leftovers as the position and direction (ours
// zeros), so those floats are not compared there (the header's narrowing).
bool VectorsUnset() { return hw.sound.value[0] == 1 && hw.sound.value[1] != 1; }

uint32_t SimQuery(Fake &self, const uint32_t *a)
{
    void **const out = reinterpret_cast<void **>(uintptr_t(a[1]));
    if (a[0] != kPersonIid || !self.value[0]) return 0;
    ++sw.person.refs;
    *out = &sw.person;
    return self.value[0] == 1;
}
uint32_t SimModel(Fake &self, const uint32_t *a)
{
    void **const out = reinterpret_cast<void **>(uintptr_t(a[2]));
    if (a[0] != kSkeletonClass || a[1] != kSkeletonIid || !self.value[1]) return 0;
    ++sw.skeletonBase.refs;
    *out = &sw.skeleton;
    return self.value[1] == 1;
}
uint32_t PersonData(Fake &self, const uint32_t *a)
{
    if (a[0] == 0x40) return self.value[0];
    return (a[0] * 0x01010101u) ^ self.value[1] ^ (a[1] << 20);
}
// value[0..6]: the transform's floats.
uint32_t NodeTransform(Fake &self, const uint32_t *a)
{
    uint32_t *const out = reinterpret_cast<uint32_t *>(uintptr_t(a[0]));
    for (int i = 0; i < 7; ++i) out[i] = self.value[i];
    return a[0];
}
uint32_t SoundClassObject(Fake &self, const uint32_t *a)
{
    void **const out = reinterpret_cast<void **>(uintptr_t(a[2]));
    if (!self.value[0]) return 0;
    ++sw.event.refs;
    *out = &sw.event;
    return self.value[0] == 1;
}
uint32_t AudioVector(Fake &, const uint32_t *a)
{
    if (VectorsUnset()) {
        drawfx::Note("vector unset", a[0]);
        return 0;
    }
    const float *const v = reinterpret_cast<const float *>(uintptr_t(a[1]));
    drawfx::Note("vector", {a[0], std::bit_cast<uint32_t>(v[0]), std::bit_cast<uint32_t>(v[1]), std::bit_cast<uint32_t>(v[2])});
    return 0;
}

void BuildSoundWorld(drawfx::Cells &cells)
{
    hw.sound.Reset<kSimObject>(2005);
    hw.sound.On(0, &SimQuery);
    hw.sound.On(12, &SimModel);
    hw.sound.Returns(33, sw.fixed);
    sw.person.Reset<kPerson>(2030);
    sw.person.On(10, &PersonData);
    sw.skeletonBase.Reset<sgfx::kUnknown>(2033);
    sw.skeletonFake.Reset<kSceneNode>(2032);
    Embed(sw.skeleton, sw.skeletonFake, sw.skeletonBase, 2031);
    sw.skeletonFake.On(54, &NodeTransform);
    sw.root.Reset<kSceneNode>(2034);
    sw.root.On(54, &NodeTransform);
    sw.framework.Reset<kSoundFramework>(2035);
    sw.framework.On(3, &SoundClassObject);
    sw.event.Reset<kAudioEvent>(2036);
    sw.event.On(18, &AudioVector);
    sw.message.Reset<kMessage>(2037);
    sw.event.AddFace(0xa52294b4, sw.message);
    sw.server.Reset<kServer>(2038);
    cells.Set(0x10f519c, &sw.server);
}

void NoteSoundCounts()
{
    drawfx::Note("sound counts", {uint32_t(hw.sound.refs), uint32_t(sw.person.refs), uint32_t(sw.skeletonBase.refs),
                                  uint32_t(sw.root.refs), uint32_t(sw.framework.refs), uint32_t(sw.event.refs),
                                  uint32_t(sw.message.refs), uint32_t(sw.server.refs)});
}

// The stands: the probe (the image's, read by both sides), the director's framework (ours on our side), the node search
// and the 16.16 conversion (ours, verified: stood in on both sides, as tests/simantics_prims_t17.cpp).
void *__cdecl StandProbe() { return reinterpret_cast<void *>(uintptr_t(sw.probe)); }
void *__cdecl StandSoundFramework() { return &sw.framework; }
nGZSceneGraph::cITransformNode *__cdecl StandFindNode(const char *name, nGZSceneGraph::cICompositionTreeNode *node,
                                                     int32_t skip)
{
    sgfx::NoteText("find node", name);
    drawfx::Note("find in", {drawfx::Ptr(node), uint32_t(skip)});
    return sw.findRoot ? reinterpret_cast<nGZSceneGraph::cITransformNode *>(&sw.root) : nullptr;
}
float *__cdecl StandFixed(float *out, const int32_t *fixed, int32_t level)
{
    drawfx::Note("fixed", {drawfx::Ptr(fixed), uint32_t(fixed[0]), uint32_t(fixed[1]), uint32_t(fixed[2]), uint32_t(level)});
    float *const to = sw.ownBuffer ? sw.converted : out;
    to[0] = float(fixed[0]) / 65536.0f;
    to[1] = float(fixed[1]) / 65536.0f;
    to[2] = float(level) * 3.0f + float(fixed[2] & 0xff);
    return to;
}
struct SoundStands {
    shape::StandIn probe{0x9c5b7e, &GetCachedSoundProbe, &StandProbe};
    shape::StandIn framework{0x1ae18d, &::GZCOM, &StandSoundFramework};
    shape::StandIn find{0xae7490, &nGZSceneGraph::FindNodeByName, &StandFindNode};
    shape::StandIn fixed{0x7dcc00, &worldmath::FixedToPosition, &StandFixed};
};

const uint32_t kFlags[] = {0, 0, 2, 0x10, 0x12, 0x20000, 0xfffd, 0xffef, 0x00030010u, 0x11};
const uint32_t kLevels[] = {1, 2, 0, 0x7fff, 0x8000, 0xffff0003u, 0xabcd0001u};
const int32_t kNotches[] = {0, 1, 2, 3, 4, 5, 6, 7, 8, -1, -9, 1000};
const uint32_t kAvailable[] = {1, 1, 0, 0x100, 0xff};
const uint32_t kGrounded[] = {0, 1, 0x10000, 0x8000};
const float kHeights[] = {2.5f, 0.0f, -0.0f, -1.0f, 1e-30f, -1e-30f, std::numeric_limits<float>::quiet_NaN()};
const float kTurns[][4] = {{0, 0, 0, 1}, {0, 0, 0.70710677f, 0.70710677f}, {0.5f, 0.5f, 0.5f, 0.5f}, {1, 0, 0, 0}};

// Draws the sim object and its world for one PlayKeySound.
void DrawSound(std::mt19937 &rng)
{
    sw.probe = rng() % 8 ? 0x5e5e0000u | (rng() % 0x100) : 0;
    hw.sound.value[0] = rng() % 5 < 2 ? 0 : rng() % 6 ? 1 : 2;
    hw.sound.value[1] = rng() % 4 ? 1 : rng() % 2 ? 0 : 2;
    hw.sound.Returns(13, kFlags[rng() % 10]);
    hw.sound.Returns(36, kLevels[rng() % 7]);
    hw.sound.Returns(43, uint32_t(kNotches[rng() % 12]));
    hw.sound.Returns(47, uint32_t(rng()));
    hw.sound.Returns(131, uint32_t(rng()));
    hw.sound.Returns(188, kAvailable[rng() % 5]);
    sw.person.value[0] = kGrounded[rng() % 4];
    sw.person.value[1] = uint32_t(rng());
    for (Fake *node : {&sw.skeletonFake, &sw.root}) {
        node->value[0] = std::bit_cast<uint32_t>(float(int32_t(rng() % 400) - 200) / 16.0f);
        node->value[1] = std::bit_cast<uint32_t>(float(int32_t(rng() % 400) - 200) / 16.0f);
        node->value[2] = std::bit_cast<uint32_t>(kHeights[rng() % 7]);
        const float *const q = kTurns[rng() % 4];
        for (int i = 0; i < 4; ++i) node->value[3 + i] = std::bit_cast<uint32_t>(q[i]);
    }
    sw.findRoot = rng() % 2 != 0;
    sw.ownBuffer = rng() % 2 != 0;
    for (int32_t &w : sw.fixed) w = int32_t(rng() % 0x400000) - 0x100000;
    sw.framework.value[0] = rng() % 6 ? 1 : rng() % 2 ? 0 : 2;
    drawfx::Note("sound world", {sw.probe, hw.sound.value[0], hw.sound.value[1], uint32_t(sw.findRoot),
                                 uint32_t(sw.ownBuffer), sw.framework.value[0]});
}

void Face(sgfx::TagFace &face, Fake &base, uint32_t tag)
{
    face.vt = nullptr;
    face.vbptr = face.vbtable;
    face.vbtable[0] = -4;
    face.vbtable[1] = int32_t(P(&base) - P(&face.vbptr));
    drawfx::AddRange(&face, sizeof(face), 0x7d000000 | (tag << 8));
}

void BuildHandlerWorld(uint32_t, drawfx::Cells &cells)
{
    hw.owner.Reset<kOwnerNode>(2000);
    hw.owner.On(0, &OwnerQuery);
    hw.viewer.Reset<sgfx::kUnknown>(2001);
    hw.objectUnknown.Reset<sgfx::kUnknown>(2003);
    hw.object.Reset<kObject>(2004);
    hw.objectV.vt = nullptr;
    hw.objectV.vbptr = hw.objectV.vbtable;
    hw.objectV.vbtable[0] = -4;
    hw.objectV.vbtable[1] = int32_t(P(&hw.objectUnknown) - P(&hw.objectV.vbptr));
    hw.objectV.vbtable[2] = int32_t(P(&hw.object) - P(&hw.objectV.vbptr));
    drawfx::AddRange(&hw.objectV, sizeof(hw.objectV), 0x7d000000 | (2002u << 8));
    BuildSoundWorld(cells);
    hw.system.Reset<kSystem>(2006);
    hw.controllerUnknown.Reset<sgfx::kUnknown>(2008);
    Face(hw.controller, hw.controllerUnknown, 2007);
    sgfx::MakeExtension(hw.ext, 2010);
    hw.ext.value[sgfx::kExtOwnerWord] = P(&hw.owner);
    Face(hw.queue, hw.ext, 2009);
    Request &r = hw.request;
    r.base.Reset<sgfx::kUnknown>(2012);
    r.faceFake.Reset<kEventRequest>(2011);
    Embed(r.face, r.faceFake, r.base, 2011);
    r.faceFake.Returns(28, &hw.queue);
    hw.list.Reset<kKeyList>(2013);
    hw.list.On(7, &HandlerListGetAt);
    hw.list.On(13, &HandlerListCount);
    for (unsigned i = 0; i < kKeys; ++i) {
        hw.key[i].Reset<kKey>(2020 + i);
        hw.key[i].On(12, &KeyValue);
        hw.key[i].On(14, &KeyProperty);
    }
    cells.Set(0x10cc458, &hw.system);
}

void NoteCounts()
{
    drawfx::Note("counts", {uint32_t(hw.viewer.refs), uint32_t(hw.objectUnknown.refs), uint32_t(hw.sound.refs),
                            uint32_t(hw.controllerUnknown.refs), uint32_t(hw.ext.refs), uint32_t(hw.request.base.refs),
                            uint32_t(hw.owner.refs)});
    NoteSoundCounts();
}

// ---- a HandleEvents call's draws ----
const int32_t kKeyValues[] = {8, 8, 0x3f6, 0x3f6, 7, 9, 0x3f5, 0x3f7, 0, -1};
const float kClipTimes[] = {0.0f, 100.0f, -2.5f, std::numeric_limits<float>::quiet_NaN()};
const float kLeft[] = {35.0f,
                       35.0f,
                       std::nextafter(35.0f, 0.0f),
                       std::nextafter(35.0f, 100.0f),
                       0.0f,
                       -1.0f,
                       1e30f,
                       std::numeric_limits<float>::quiet_NaN(),
                       std::numeric_limits<float>::infinity()};
const int32_t kFirstKeys[] = {-2, -1, 0, 0, 1, 2, 3, 6};
const uint32_t kCounts[] = {0, 1, 2, 3, 5, 5, 0xffffffffu, 0x80000000u};
const int32_t kNows[] = {0, 1, -1, 1000, INT_MAX};

struct Call {
    int32_t now, elapsed;
    float clipTime, delta, clipEnd;
    bool reverse;
    int32_t firstKey;
};

Call DrawCall(std::mt19937 &rng)
{
    hw.owner.value[0] = rng() % 5;
    hw.object.Returns(120, rng() % 4 ? static_cast<const void *>(&hw.sound) : nullptr);
    hw.system.Returns(54, rng() % 4 ? static_cast<const void *>(&hw.controller) : nullptr);
    hw.request.faceFake.ReturnsFloat(40, float(int32_t(rng() % 200) - 50) / 8.0f);
    hw.request.faceFake.Returns(47, rng() % 5);
    hw.list.value[0] = kCounts[rng() % 8];
    for (Fake &k : hw.key) {
        k.value[0] = uint32_t(kKeyValues[rng() % 10]);
        k.value[1] = rng() % 8;
        k.value[2] = rng() % 3;
    }
    DrawSound(rng);
    Call c{};
    c.now = kNows[rng() % 5];
    c.elapsed = int32_t(rng() % 3000) - 100;
    c.clipTime = kClipTimes[rng() % 4];
    // The clip left: exactly a drawn value when the clip time is 0 (the comparison's boundary), else near it.
    c.clipEnd = c.clipTime + kLeft[rng() % 9];
    c.delta = float(rng() % 64) / 4.0f;
    c.reverse = rng() % 2 != 0;
    c.firstKey = kFirstKeys[rng() % 8];
    drawfx::Note("call", {uint32_t(c.now), uint32_t(c.elapsed), std::bit_cast<uint32_t>(c.clipTime),
                          std::bit_cast<uint32_t>(c.delta), std::bit_cast<uint32_t>(c.clipEnd), uint32_t(c.reverse),
                          uint32_t(c.firstKey), hw.owner.value[0], hw.list.value[0]});
    return c;
}

void Handle(const HandlerClass &k, bool original, void *face, bool direct, const Call &c)
{
    cIEventKeyList *const keys = reinterpret_cast<cIEventKeyList *>(&hw.list);
    cIChoreoRequest *const request = FaceOf(hw.request);
    if (direct)
        Body<HandleFn>(original, k.handle, k.handleOurs)(face, nullptr, c.now, c.elapsed, c.clipTime, c.delta, c.clipEnd,
                                                          c.reverse, keys, c.firstKey, request);
    else
        static_cast<cIEventHandler *>(face)->HandleEvents(c.now, c.elapsed, c.clipTime, c.delta, c.clipEnd, c.reverse,
                                                          keys, c.firstKey, request);
    NoteCounts();
}

// ---- the effect key stand (over the image's and ours, sg/EffectKeys.h; tested on its own below) ----
void __cdecl StandEffect(void *key, void *request, int32_t now)
{
    drawfx::Note("effect key", {drawfx::Ptr(key), drawfx::Ptr(request), uint32_t(now)});
}

// ---- the objects ----
struct Made {
    cIGZUnknown *unknown = nullptr;
    uint8_t *object = nullptr;
};
Made MakeHandler(const HandlerClass &k, bool original)
{
    Made m;
    m.unknown = original ? gCtx->Original<FactoryFn>(k.factory)() : k.create();
    m.object = reinterpret_cast<uint8_t *>(m.unknown) - cEventHandler::kUnknown;
    return m;
}
uint32_t CountOf(const Made &m) { return reinterpret_cast<const uint32_t *>(m.object)[2]; }

// Reference objects of each class (the side's factory's): a word of an object under test is noted by where the same
// word sits in them (class + 1, offset), so the tables and vbptrs compare by place.
struct Refs {
    Made made[kClassCount];
};
Refs MakeRefs(bool original)
{
    Refs r;
    for (unsigned c = 0; c < kClassCount; ++c) {
        r.made[c] = MakeHandler(kClasses[c], original);
        r.made[c].unknown->AddRef();
    }
    return r;
}
void DropRefs(const Refs &r)
{
    for (const Made &m : r.made) m.unknown->Release();
}
void DumpLabelled(const Refs &r, const char *label, const void *block, uint32_t size)
{
    const uint32_t *const words = static_cast<const uint32_t *>(block);
    for (uint32_t o = 0; o < size; o += 4) {
        const uint32_t v = words[o / 4];
        uint32_t found = 0, at = 0;
        for (unsigned c = 0; c < kClassCount && !found && v; ++c)
            for (uint32_t ro = 0; ro < kClasses[c].size && !found; ro += 4) {
                if (ro == 8) continue; // the count
                if (reinterpret_cast<const uint32_t *>(r.made[c].object)[ro / 4] == v) {
                    found = c + 1;
                    at = ro;
                }
            }
        drawfx::Note(label, {o, found, found ? at : v});
    }
}

// The new reference is released through the face the iid names.
void ReleaseAnswer(uint32_t iid, void *out)
{
    if (iid == cIEventHandler::kIid)
        static_cast<cIEventHandler *>(out)->Release();
    else if (iid == cICustomEventHandler2::kIid)
        static_cast<cICustomEventHandler2 *>(out)->Release();
    else if (iid == cIEventHandlerCinematics::kIid)
        static_cast<cIEventHandlerCinematics *>(out)->Release();
    else if (iid == cIEventHandlerReach::kIid)
        static_cast<cIEventHandlerReach *>(out)->Release();
    else if (iid == cICustomEventHandler::kIid)
        static_cast<cICustomEventHandler *>(out)->Release();
    else
        static_cast<cIGZUnknown *>(out)->Release();
}

void Query(const HandlerClass &k, const Made &m, cIEventHandler *face, bool original, std::mt19937 &rng)
{
    const uint32_t iid = kQueryIids[rng() % kQueryIidCount];
    const unsigned fill = rng() % 4;
    void *out = fill == 0 ? nullptr : fill == 1 ? reinterpret_cast<void *>(uintptr_t(0x5e5e0003)) : &hw.sound;
    void **const where = rng() % 6 ? &out : nullptr;
    const unsigned route = rng() % 3;
    bool r;
    if (route == 0)
        r = m.unknown->QueryInterface(iid, where);
    else if (route == 1)
        r = face->QueryInterface(iid, where);
    else
        r = Body<QueryFn>(original, k.query, k.queryOurs)(m.unknown, nullptr, iid, where);
    drawfx::Note("query", {iid, route, fill, uint8_t(r), fill == 1 && out == reinterpret_cast<void *>(uintptr_t(0x5e5e0003))
                                                             ? 0x5e5e0003u
                                                             : drawfx::Ptr(out),
                           CountOf(m)});
    if (r && where) {
        ReleaseAnswer(iid, out);
        drawfx::Note("released", CountOf(m));
    }
}

void Destroy(const HandlerClass &k, const Made &m, const Refs &refs, bool original, std::mt19937 &rng)
{
    const unsigned route = rng() % 3;
    drawfx::Note("destroy route", route);
    void *const object = m.object;
    if (route == 0) {
        drawfx::Note("last release", m.unknown->Release());
    } else if (route == 1) {
        const uint32_t flags = rng() % 4; // bit 0 frees; bit 1 (the array form's) means nothing here
        drawfx::Note("delete flags", flags);
        bool freed = false;
        {
            shape::DeleteRecorder deletes;
            deletes.Begin();
            void *const r = Body<DeletingFn>(original, k.deleting, k.deletingOurs)(object, nullptr, flags);
            deletes.End();
            drawfx::Note("deleted", drawfx::Ptr(r));
            freed = deletes.Deleted(object);
            drawfx::Note("block freed", uint32_t(freed));
        }
        if (!freed) ::operator delete(object);
    } else {
        Body<DestructFn>(original, k.dtor, k.destructOurs)(object, nullptr);
        DumpLabelled(refs, "destroyed", object, k.size);
        ::operator delete(object);
    }
}

// ---- the reach handler's world (0x2ba2a0) ----
// The object's own primary slots (cObject's, the cIObjectV face's table; slots 1 and 18 as cIAnimatable's, the arities
// from the bodies' ret: 0x26cae0 ret 0x78, 0x26d550 ret 4).
constexpr Slots<29> ReachObjectSlots()
{
    auto r = Unsettled<29>();
    r[1] = {30, Ret::Int, true, "QueueEvent", "ssuuuuubbsuuuubuuuuuuuuuubuuuu"};
    r[4] = {1, Ret::Int, true, "SetEndTick", "u"};
    r[5] = {1, Ret::Int, true, "SetControllerValue", "u"};
    r[7] = {2, Ret::Int, true, "SetTarget", "W2s"};
    r[9] = {1, Ret::Int, true, "Attach", "a"};
    r[10] = {1, Ret::Int, true, "Detach", "a"};
    r[18] = {1, Ret::Int, true, "AnimRequest", "a"};
    r[27] = {0, Ret::Int, true, "Target", ""};
    r[28] = {0, Ret::Int, true, "TargetName", ""};
    return r;
}
constexpr auto kReachObjectSlots = ReachObjectSlots();
inline constexpr drawfx::Iface kReachObject{"ReachObject", 29, kReachObjectSlots.data(), false, drawfx::kTestTable};

// The reach controller the object hands out: its animation request (nTSSG::cIAnimRequest, cAnimRequest's arities), a
// vbptr face whose word 1 is its counted base.
constexpr Slots<59> ReachControllerSlots()
{
    auto r = Unsettled<59>();
    r[11] = {1, Ret::Int, true, "SetEventCallback", "u"}; // cCustomEventHandler2's (after a listener's notice)
    r[18] = {1, Ret::Int, true, "SetSyncTick", "u"};
    r[29] = {0, Ret::Int, true, "GetAnimName", ""};
    r[30] = {0, Ret::Int, true, "GetTag", ""};
    r[32] = {0, Ret::Int, true, "GetAnimType", ""};
    r[35] = {1, Ret::Int, true, "GetAnimationKey", "a"};
    r[36] = {0, Ret::Int, true, "GetStackObjectId", ""};
    r[37] = {0, Ret::Int, true, "GetBehaviorGuid", ""}; // 37-39: cCustomEventHandler2's
    r[38] = {0, Ret::Int, true, "GetEventTree", ""};
    r[39] = {0, Ret::Int, true, "GetEventCallback", ""};
    r[40] = {0, Ret::Int, true, "IsFlagKind", ""};
    r[41] = {0, Ret::Int, true, "GetInterruptible", ""};
    r[44] = {0, Ret::Float, true, "GetSyncTime", ""};
    r[45] = {0, Ret::Int, true, "GetBlendIn", ""};
    r[46] = {0, Ret::Int, true, "GetBlendOut", ""};
    r[47] = {0, Ret::Int, true, "GetSyncTick", ""};
    r[52] = {0, Ret::Int, true, "GetStatus", ""};
    r[53] = {0, Ret::Int, true, "GetObjectId", ""};
    r[56] = {0, Ret::Int, true, "GetContainerId", ""};
    r[58] = {3, Ret::Int, true, "GetTreeFrame", "aaa"};
    return r;
}
constexpr auto kReachControllerSlots = ReachControllerSlots();
inline constexpr drawfx::Iface kReachController{"ReachController", 59, kReachControllerSlots.data(), false,
                                                drawfx::kTestTable};

// cITSGlobals (the singleton the cell 0x10cc288 caches): slot 26 its object table.
constexpr Slots<34> GlobalsSlots()
{
    auto r = Unsettled<34>();
    r[33] = {0, Ret::Int, true, "GetWeatherInfo", ""}; // GetWeatherInfo (0x24bde0, ret 0): the weather (SoundKeyFollowUp's)
    r[24] = {0, Ret::Int, true, "GetObjectDefTable", ""}; // cCustomEventHandler2's
    r[26] = {0, Ret::Int, true, "GetObjectTable", ""};
    return r;
}
constexpr auto kGlobalsSlots = GlobalsSlots();
inline constexpr drawfx::Iface kGlobals{"TSGlobals", 34, kGlobalsSlots.data(), false, drawfx::kTestTable};

// The object table: slot 29 the object for an id (as nTSSG::ObjectById, 0x3abe70), uncounted, or null.
constexpr Slots<30> ObjectTableSlots()
{
    auto r = Unsettled<30>();
    r[29] = {1, Ret::Int, true, "ObjectById", "u"};
    return r;
}
constexpr auto kObjectTableSlots = ObjectTableSlots();
inline constexpr drawfx::Iface kObjectTable{"ObjectTable", 30, kObjectTableSlots.data(), false, drawfx::kTestTable};

// A table's object (cTSObject): slot 89 GetTreeOwner, uncounted, or null.
constexpr Slots<90> TableObjectSlots()
{
    auto r = Unsettled<90>();
    r[89] = {0, Ret::Int, true, "GetTreeOwner", ""};
    return r;
}
constexpr auto kTableObjectSlots = TableObjectSlots();
inline constexpr drawfx::Iface kTableObject{"TableObject", 90, kTableObjectSlots.data(), false, drawfx::kTestTable};

// The sim owner's cTSTreeSim face (cTSObject slot 6): slot 27 ClearResult.
constexpr Slots<28> TreeSimSlots()
{
    auto r = Unsettled<28>();
    r[27] = {0, Ret::Int, true, "ClearResult", ""};
    return r;
}
constexpr auto kTreeSimSlots = TreeSimSlots();
inline constexpr drawfx::Iface kTreeSim{"TreeSim", 28, kTreeSimSlots.data(), false, drawfx::kTestTable};

struct ReachWorld {
    Fake object;        // 2040: hw.objectV's table; value[0] the Controller mode, [1] its call count, [2] the tag
                        // text, [3] the target name
    Fake controller;    // 2042: hw.controller's table (its base hw.controllerUnknown)
    Fake globals;       // 2044
    Fake table;         // 2045: value[0] the ids it answers (bit n: id n, 0-3)
    Fake target[3];     // 2046+: value[0] whether it has a tree owner
    Fake treeOwner[3];  // 2050+
    Fake treeSim;       // 2053
    uint32_t targetWords[2]; // the object's current target (slot 27)
};
ReachWorld rw;
void *gSimWide[242]; // hw.sound's table widened to cTSObject's slot 241 (past drawfx::kMaxSlots)

const char *const kTagTexts[] = {nullptr, "", "reach_tag", "Reach Tag 2"};
const char *const kTargetNames[] = {"", "target_a", "Target B"};
const char *const kControllerNames[] = {"", "reach_r", "grab_l"};

// cTSObject slot 241 (0x53d460): runs a tree for an object (tree owner, its id, the tree's name, the event record of
// five words, the tick, 0, 1).
void __fastcall SimRunTree(Fake *self, void *, void *owner, uint32_t id, const char *name, const uint16_t *record,
                           int32_t tick, uint32_t a5, uint32_t a6)
{
    sgfx::NoteText("run tree", name);
    drawfx::Note("tree", {self->id, drawfx::Ptr(owner), id, record[0], record[1], record[2], record[3], record[4],
                          uint32_t(tick), a5, a6});
}

uint32_t ReachController(Fake &self, const uint32_t *)
{
    const uint32_t call = self.value[1]++;
    const bool give = self.value[0] == 0 || (self.value[0] == 2 && call == 0);
    return give ? P(&hw.controller) : 0;
}
uint32_t ReachTag(Fake &, const uint32_t *) { return P(kTagTexts[rw.object.value[2] % 4]); }
uint32_t ReachTargetName(Fake &self, const uint32_t *) { return P(kTargetNames[self.value[3] % 3]); }
uint32_t ReachQueue(Fake &, const uint32_t *) { return 0x5e5e0001u; }
uint32_t ReachSetTarget(Fake &self, const uint32_t *a)
{
    // The object keeps what it was given, so the next Target reads it.
    const uint32_t *const words = reinterpret_cast<const uint32_t *>(uintptr_t(a[0]));
    rw.targetWords[0] = words[0];
    rw.targetWords[1] = words[1];
    self.value[3] = (self.value[3] + 1) % 3;
    return 0;
}
uint32_t ControllerTarget(Fake &self, const uint32_t *a)
{
    uint32_t *const out = reinterpret_cast<uint32_t *>(uintptr_t(a[0]));
    out[0] = self.value[3];
    out[1] = self.value[4];
    return a[0];
}
uint32_t ControllerTriple(Fake &self, const uint32_t *a)
{
    for (int i = 0; i < 3; ++i) *reinterpret_cast<uint32_t *>(uintptr_t(a[i])) = self.value[5 + i];
    return 0;
}
uint32_t TableObject(Fake &self, const uint32_t *a)
{
    return a[0] < 4 && (self.value[0] >> a[0] & 1) ? P(&rw.target[a[0] % 3]) : 0;
}
uint32_t TreeOwner(Fake &self, const uint32_t *)
{
    return self.value[0] ? P(&rw.treeOwner[(self.id - 2046) % 3]) : 0;
}

// GetProperty for the reach keys: "action", "event" and "sound_name", by the key's drawn variant (7: none written).
constexpr uint32_t kActionProperty = 0xdb4314, kEventProperty = 0xdb430c, kSoundNameProperty = 0xdb4328;
uint32_t ReachKeyProperty(Fake &self, const uint32_t *a)
{
    static const char *const kActions[] = {"begin", "end", "BEGIN", "End", "beg", "ends", "", "x"};
    static const char *const kEventTexts[] = {"0", "12", "-3", "abc", "", "70000", "9999", "x"};
    const char *const asked = reinterpret_cast<const char *>(uintptr_t(a[0]));
    const uint32_t variant = self.value[1] % 8;
    if (variant == 7) return 0;
    char text[64] = {};
    if (std::strcmp(asked, GameAddress<const char>(kSoundNameProperty)) == 0)
        std::snprintf(text, sizeof(text), "sound %u", self.id);
    else if (std::strcmp(asked, GameAddress<const char>(kActionProperty)) == 0)
        std::snprintf(text, sizeof(text), "%s", kActions[variant]);
    else if (std::strcmp(asked, GameAddress<const char>(kEventProperty)) == 0)
        std::snprintf(text, sizeof(text), "%s", kEventTexts[variant]);
    else
        std::snprintf(text, sizeof(text), "unknown");
    void *const out = reinterpret_cast<void *>(uintptr_t(a[1]));
    using FromCharFn = uint32_t(__thiscall *)(void *, const char *);
    reinterpret_cast<FromCharFn>((*static_cast<void ***>(out))[4])(out, text);
    return 0;
}

void BuildReachWorld(uint32_t seed, drawfx::Cells &cells)
{
    BuildHandlerWorld(seed, cells);
    rw.object.Reset<kReachObject>(2040);
    rw.object.On(1, &ReachQueue);
    rw.object.On(7, &ReachSetTarget);
    rw.object.On(18, &ReachController);
    rw.object.On(28, &ReachTargetName);
    rw.object.Returns(27, rw.targetWords);
    rw.object.Embed(&hw.objectV);
    rw.controller.Reset<kReachController>(2042);
    rw.controller.On(35, &ControllerTarget);
    rw.controller.On(58, &ControllerTriple);
    rw.controller.Embed(&hw.controller);
    rw.globals.Reset<kGlobals>(2044);
    rw.table.Reset<kObjectTable>(2045);
    rw.globals.Returns(26, &rw.table);
    rw.table.On(29, &TableObject);
    for (unsigned i = 0; i < 3; ++i) {
        rw.target[i].Reset<kTableObject>(2046 + i);
        rw.target[i].On(89, &TreeOwner);
        rw.treeOwner[i].Reset<sgfx::kUnknown>(2050 + i);
    }
    rw.treeSim.Reset<kTreeSim>(2053);
    drawfx::AddRange(rw.targetWords, sizeof(rw.targetWords), 0x7d000000 | (2054u << 8));
    hw.object.On(26, &ReachTag);
    hw.sound.Returns(6, &rw.treeSim);
    for (unsigned i = 0; i < 242; ++i) gSimWide[i] = i < kSimObject.count ? hw.sound.table[i] : nullptr;
    gSimWide[241] = reinterpret_cast<void *>(&SimRunTree);
    hw.sound.vt = gSimWide;
    for (Fake &k : hw.key) k.On(14, &ReachKeyProperty);
    cells.Set(0x10cc288, &rw.globals);
}

void NoteReachCounts()
{
    drawfx::Note("reach counts", {uint32_t(rw.target[0].refs), uint32_t(rw.target[1].refs), uint32_t(rw.target[2].refs),
                                  uint32_t(rw.treeOwner[0].refs), uint32_t(rw.treeOwner[1].refs),
                                  uint32_t(rw.treeOwner[2].refs), uint32_t(rw.treeSim.refs), uint32_t(rw.table.refs),
                                  uint32_t(rw.globals.refs)});
}

const int32_t kReachValues[] = {2, 2, 3, 7, 0x3ed, 0x3ed, 0x3f6, -1, -1, 1, 4, 6, 8, 0x3ec, 0x3ee, 0x3f5, 0x3f7, 0};
const float kKeyTimes[] = {0.0f, 1.5f, 10.0f, -3.0f, 99.0f, std::numeric_limits<float>::quiet_NaN()};
const float kRates[] = {-1.0f, 0.0f, -0.0f, 1.0f, 0.5f, -0.5f, std::numeric_limits<float>::quiet_NaN()};
// 3e7 and -3e7: the percentage leaves int32's range but keeps low bits (the image converts through 64 bits).
const float kProgress[] = {0.0f, 0.5f, 1.0f, 0.123f, 655.36f, -0.01f, 1e10f, -1e10f, 2.5f,
                           std::numeric_limits<float>::quiet_NaN(), 3e7f, -3e7f};
const uint32_t kBools[] = {0, 1, 0, 1, 0x100, 0x201};
const float kWaiting[] = {-1.0f, -1.0f, 0.0f, 1.0f, std::nextafter(-1.0f, 0.0f), std::numeric_limits<float>::quiet_NaN()};
const int32_t kKinds[] = {-1, 0, 0x65, 0x65, 0x66, 0x67, 0x67, 0x68, INT_MIN};
const uint32_t kIds[] = {0, 1, 2, 3, 0xffff, 0x10001, 0xabcd0002u, 0x8003};
const int32_t kTriple[] = {0, -1, 1, 0x7fffffff, INT_MIN, 0x12345};
const char *const kAnimTags[] = {"", "tag_a", "Anim Tag"};

// A reach HandleEvents call's world: drawn over DrawCall's (the owner always an object: the narrowing).
Call DrawReach(std::mt19937 &rng)
{
    const Call c = DrawCall(rng);
    hw.owner.value[0] = rng() % 2 ? 1 : 3;
    for (Fake &k : hw.key) {
        k.value[0] = uint32_t(kReachValues[rng() % 18]);
        k.ReturnsFloat(11, kKeyTimes[rng() % 6]);
    }
    Fake &q = hw.request.faceFake;
    q.Returns(31, kBools[rng() % 6]);
    q.Returns(36, uint32_t(rng() % 4 ? rng() % 5000 : rng()));
    q.ReturnsFloat(40, kProgress[rng() % std::size(kProgress)]);
    q.Returns(46, kBools[rng() % 6]);
    q.Returns(47, rng() % 4 ? rng() % 5 : rng());
    q.Returns(48, rng() % 3 ? 0 : kBools[rng() % 6]);
    q.ReturnsFloat(49, kRates[rng() % 7]);
    q.Returns(61, kBools[rng() % 6]);
    rw.object.value[0] = rng() % 6 == 0 ? 1 : rng() % 6 == 0 ? 2 : 0;
    rw.object.value[1] = 0;
    rw.object.value[2] = rng() % 4;
    rw.object.value[3] = rng() % 3;
    rw.targetWords[0] = rng();
    rw.targetWords[1] = rng();
    Fake &k = rw.controller;
    k.Returns(29, kControllerNames[rng() % 3]);
    k.Returns(36, rng());
    k.Returns(40, kBools[rng() % 6]);
    k.ReturnsFloat(44, kWaiting[rng() % 6]);
    k.Returns(47, rng());
    k.Returns(52, uint32_t(kKinds[rng() % 9]));
    k.Returns(53, kIds[rng() % 8] | (rng() % 2 ? 0 : rng() << 16));
    k.Returns(56, kIds[rng() % 8]);
    k.Returns(30, kAnimTags[rng() % 3]);
    k.Returns(32, rng());
    // Byte answers with junk above the byte: the callers read the byte only.
    k.Returns(41, kBools[rng() % 6] | (rng() % 2 ? 0 : 0x3a5a00u));
    k.Returns(45, kBools[rng() % 6] | (rng() % 2 ? 0 : 0x7f0000u));
    k.Returns(46, kBools[rng() % 6] | (rng() % 2 ? 0 : 0xab00u));
    k.value[3] = rng();
    k.value[4] = rng();
    for (int i = 0; i < 3; ++i) k.value[5 + i] = uint32_t(kTriple[rng() % 6]);
    rw.table.value[0] = rng() % 16;
    for (Fake &t : rw.target) t.value[0] = rng() % 4 != 0;
    drawfx::Note("reach world", {rw.object.value[0], rw.object.value[2], rw.table.value[0], rw.target[0].value[0],
                                 rw.target[1].value[0], rw.target[2].value[0]});
    return c;
}

// ---- cCustomEventHandler2's world (0x2b83c0), over the reach world ----
constexpr uint32_t kLookRequestIid = 0x0a6f2e8d, kEffectOwnerIid = 0x4512dd13;
constexpr uint32_t kSceneNodeClass = 0xbc66baec, kSceneNodeIid = 0x3c66baf1;

// The globals' object definition table (GscObjectDefTable): slot 14 the record for an id, or null.
constexpr Slots<15> DefTableSlots()
{
    auto r = Unsettled<15>();
    r[14] = {1, Ret::Int, true, "FindRecord", "u"};
    return r;
}
constexpr auto kDefTableSlots = DefTableSlots();
inline constexpr drawfx::Iface kDefTable{"ObjectDefTable", 15, kDefTableSlots.data(), false, drawfx::kTestTable};

// An object definition record: slot 18 its tree owner, uncounted, or null.
constexpr Slots<19> DefRecordSlots()
{
    auto r = Unsettled<19>();
    r[18] = {0, Ret::Int, true, "TreeOwner", ""};
    return r;
}
constexpr auto kDefRecordSlots = DefRecordSlots();
inline constexpr drawfx::Iface kDefRecord{"ObjectDefRecord", 19, kDefRecordSlots.data(), false, drawfx::kTestTable};

// The controller's listener (slot 39): slot 5 its notice.
constexpr Slots<6> ListenerSlots()
{
    auto r = Unsettled<6>();
    r[5] = {0, Ret::Int, true, "Notify", ""};
    return r;
}
constexpr auto kListenerSlots = ListenerSlots();
inline constexpr drawfx::Iface kListener{"Listener", 6, kListenerSlots.data(), false, drawfx::kTestTable};

// The request's look face (kLookRequestIid, a vbptr face on a counted base): slot 15 its target.
constexpr Slots<16> LookSlots()
{
    auto r = Unsettled<16>();
    r[15] = {0, Ret::Int, true, "LookTarget", ""};
    return r;
}
constexpr auto kLookSlots = LookSlots();
inline constexpr drawfx::Iface kLook{"LookRequest", 16, kLookSlots.data(), false, drawfx::kTestTable};

// The effect manager (0xb3c1d0's answer): slot 6 starts the named effect at the bone, the effect or null.
constexpr Slots<7> EffectManagerSlots()
{
    auto r = Unsettled<7>();
    r[6] = {3, Ret::Int, true, "StartEffect", "ssu"};
    return r;
}
constexpr auto kEffectManagerSlots = EffectManagerSlots();
inline constexpr drawfx::Iface kEffectManager{"EffectManager", 7, kEffectManagerSlots.data(), false,
                                              drawfx::kTestTable};

constexpr Slots<15> EffectSlots()
{
    auto r = Unsettled<15>();
    r[14] = {2, Ret::Int, true, "Start", "ua"};
    return r;
}
constexpr auto kEffectSlots = EffectSlots();
inline constexpr drawfx::Iface kEffect{"Effect", 15, kEffectSlots.data(), false, drawfx::kTestTable};

// The sim's scene node (cTSObject slot 9's answer, a vbptr face on a counted base): slot 14 sets a node's time.
constexpr Slots<15> SimNodeSlots()
{
    auto r = Unsettled<15>();
    r[14] = {2, Ret::Int, true, "SetNodeTime", "uu"};
    return r;
}
constexpr auto kSimNodeSlots = SimNodeSlots();
inline constexpr drawfx::Iface kSimNode{"SimSceneNode", 15, kSimNodeSlots.data(), false, drawfx::kTestTable};

struct CustomWorld {
    Fake defTable;      // 2060: value[0] the ids it answers (bit n: id n, 0-3)
    Fake record[3];     // 2061+: value[0] whether it has a tree owner
    Fake listener;      // 2064
    sgfx::TagFace lookFace; // tag 2065
    Fake lookFake;      // 2065
    Fake lookBase;      // 2066 (counted)
    Fake effectOwner;   // 2067 (counted)
    Fake manager;       // 2068
    Fake effect;        // 2069
    sgfx::TagFace sceneFace; // tag 2070
    Fake sceneFake;     // 2070
    Fake sceneBase;     // 2071 (counted)
    uint32_t lookMode = 0, effectMode = 0, sceneMode = 0;
};
CustomWorld cw;
const uint8_t *gHandlerObject; // the handler under test (the sound follow-up's `this` is noted from it)

uint32_t CustomOwnerQuery(Fake &self, const uint32_t *a)
{
    if (a[0] != kEffectOwnerIid) return OwnerQuery(self, a);
    // 0 none, 1 the effect face, 2 written yet false (beyond a real QueryInterface: what is released then shows).
    if (cw.effectMode == 0) return 0;
    ++cw.effectOwner.refs;
    *reinterpret_cast<void **>(uintptr_t(a[1])) = &cw.effectOwner;
    return cw.effectMode == 1 ? 1 : 0x100; // bools are read by their low byte
}
// The request's cIGZUnknown: the look face, always written (the narrowing), answered true or false.
uint32_t RequestQuery(Fake &, const uint32_t *a)
{
    if (a[0] != kLookRequestIid) return 0;
    ++cw.lookBase.refs;
    *reinterpret_cast<void **>(uintptr_t(a[1])) = &cw.lookFace;
    return cw.lookMode == 0;
}
uint32_t SimSceneNode(Fake &, const uint32_t *a)
{
    drawfx::Note("scene node asked", {a[0], a[1]});
    if (cw.sceneMode == 0) return 0;
    ++cw.sceneBase.refs;
    *reinterpret_cast<void **>(uintptr_t(a[2])) = &cw.sceneFace;
    return cw.sceneMode == 1 ? 0x301 : 0x200; // the low byte the answer
}
uint32_t FindRecord(Fake &self, const uint32_t *a)
{
    return a[0] < 4 && (self.value[0] >> a[0] & 1) ? P(&cw.record[a[0] % 3]) : 0;
}
uint32_t RecordTreeOwner(Fake &self, const uint32_t *)
{
    return self.value[0] ? P(&rw.treeOwner[(self.id - 2061) % 3]) : 0;
}
// The key's value: value[0] on its first read since the draw, then value[3] when value[4] is set (a value that
// changes between the handler's reads reaches its inner default).
uint32_t CustomKeyValue(Fake &self, const uint32_t *)
{
    const uint32_t read = self.value[5]++;
    return read && self.value[4] ? self.value[3] : self.value[0];
}

// cTSObject slot 240 (shared by the sim's table): runs a tree (tree owner, id, tree id, the record, tick, 0, 1).
void __fastcall SimRunTreeById(Fake *self, void *, void *owner, uint32_t id, uint32_t treeId, const uint16_t *record,
                               int32_t tick, uint32_t a5, uint32_t a6)
{
    drawfx::Note("tree by id", {self->id, drawfx::Ptr(owner), id, treeId, record[0], record[1], record[2], record[3],
                                record[4], uint32_t(tick), a5, a6});
}
// The effect manager getter 0xb3c1d0 (the image's and ours; never null: the narrowing) and the sound key follow-up
// 0x2b9d90 (the image's and ours; tested on its own, SG_CustomEventHandler2_SoundKeyFollowUp).
void *__cdecl StandEffectManager(void *owner)
{
    drawfx::Note("effect manager", drawfx::Ptr(owner));
    return &cw.manager;
}
void __fastcall StandSoundFollowUp(void *handler, void *, void *sim, cRZString *name, void *request, int32_t now)
{
    drawfx::Note("sound follow-up", {P(handler) - P(gHandlerObject), drawfx::Ptr(sim), drawfx::Ptr(request),
                                     uint32_t(now)});
    sgfx::NoteText("follow-up name", name->ToChar());
}

// GetProperty for cCustomEventHandler2's keys, by the key's drawn variant (value[1]; 7: none written) and pick
// (value[6]).
constexpr uint32_t kCustomAction = 0xdb4158, kCustomEvent = 0xdb4144, kCustomSoundName = 0xdb416c,
                   kLookStateProperty = 0xdb4138, kNodeIndexProperty = 0xdb414c, kEffectNameProperty = 0xdb41f4,
                   kBoneNameProperty = 0xdb4200;
uint32_t CustomKeyProperty(Fake &self, const uint32_t *a)
{
    static const char *const kActions[] = {"begin", "end", "BEGIN", "End", "beg", "ends", "", "x"};
    static const char *const kEventTexts[] = {"0", "12", "-3", "abc", "", "70000", "9999", "x"};
    // 0x26b0 / 0x26b1 / 0x26b2 and their neighbours; 75441 (0x126b1) truncates to 0x26b1, 42673 (0xa6b1) is negative
    // as 16 bits.
    static const char *const kLookStates[] = {"9904", "9905", "9906", "9903", "0", "-1", "75441", "42673", "abc",
                                              "9907"};
    static const char *const kNodeIndexes[] = {"0", "-1", "5", "abc", "", "2147483647", "-2147483648", "1"};
    static const char *const kEffectNames[] = {"fx_spark", "", "FX Smoke", "fx_a"};
    static const char *const kBoneNames[] = {"bone_head", "", "r_hand"};
    const char *const asked = reinterpret_cast<const char *>(uintptr_t(a[0]));
    const uint32_t variant = self.value[1] % 8, pick = self.value[6];
    if (variant == 7) return 0;
    char text[64] = {};
    const auto is = [&](uint32_t rva) { return std::strcmp(asked, GameAddress<const char>(rva)) == 0; };
    if (is(kCustomSoundName))
        std::snprintf(text, sizeof(text), pick % 4 ? "sound %u" : "vox %u", self.id);
    else if (is(kCustomAction))
        std::snprintf(text, sizeof(text), "%s", kActions[variant]);
    else if (is(kCustomEvent))
        std::snprintf(text, sizeof(text), "%s", kEventTexts[variant]);
    else if (is(kLookStateProperty))
        std::snprintf(text, sizeof(text), "%s", kLookStates[pick % 10]);
    else if (is(kNodeIndexProperty))
        std::snprintf(text, sizeof(text), "%s", kNodeIndexes[pick % 8]);
    else if (is(kEffectNameProperty))
        std::snprintf(text, sizeof(text), "%s", kEffectNames[pick % 4]);
    else if (is(kBoneNameProperty))
        std::snprintf(text, sizeof(text), "%s", kBoneNames[(pick >> 2) % 3]);
    else
        std::snprintf(text, sizeof(text), "unknown");
    void *const out = reinterpret_cast<void *>(uintptr_t(a[1]));
    using FromCharFn = uint32_t(__thiscall *)(void *, const char *);
    reinterpret_cast<FromCharFn>((*static_cast<void ***>(out))[4])(out, text);
    return 0;
}

void BuildCustomWorld(uint32_t seed, drawfx::Cells &cells)
{
    BuildReachWorld(seed, cells);
    cw.defTable.Reset<kDefTable>(2060);
    cw.defTable.On(14, &FindRecord);
    for (unsigned i = 0; i < 3; ++i) {
        cw.record[i].Reset<kDefRecord>(2061 + i);
        cw.record[i].On(18, &RecordTreeOwner);
    }
    cw.listener.Reset<kListener>(2064);
    cw.lookBase.Reset<sgfx::kUnknown>(2066);
    cw.lookFake.Reset<kLook>(2065);
    Embed(cw.lookFace, cw.lookFake, cw.lookBase, 2065);
    cw.effectOwner.Reset<sgfx::kUnknown>(2067);
    cw.manager.Reset<kEffectManager>(2068);
    cw.effect.Reset<kEffect>(2069);
    cw.sceneBase.Reset<sgfx::kUnknown>(2071);
    cw.sceneFake.Reset<kSimNode>(2070);
    Embed(cw.sceneFace, cw.sceneFake, cw.sceneBase, 2070);
    rw.globals.Returns(24, &cw.defTable);
    hw.owner.On(0, &CustomOwnerQuery);
    hw.request.base.On(0, &RequestQuery);
    hw.sound.On(9, &SimSceneNode);
    gSimWide[240] = reinterpret_cast<void *>(&SimRunTreeById);
    for (Fake &k : hw.key) {
        k.On(12, &CustomKeyValue);
        k.On(14, &CustomKeyProperty);
    }
}

void NoteCustomCounts()
{
    drawfx::Note("custom counts", {uint32_t(cw.lookBase.refs), uint32_t(cw.effectOwner.refs),
                                   uint32_t(cw.sceneBase.refs), uint32_t(cw.listener.refs), uint32_t(cw.manager.refs),
                                   uint32_t(cw.effect.refs), uint32_t(cw.defTable.refs), uint32_t(cw.record[0].refs),
                                   uint32_t(cw.record[1].refs), uint32_t(cw.record[2].refs)});
}

// The keys' values around the handler's cases (each case, its neighbours, both ignored ranges' ends, -1, 0).
const int32_t kCustomValues[] = {2,     3,     3,     4,     4,     6,     7,     8,     8,     0x3ed,
                                 0x3f6, 0x3f7, 0x3f7, -1,    0,     1,     5,     9,     0x3e8, 0x3e9,
                                 0x3ec, 0x3ee, 0x3f0, 0x3f2, 0x3f4, 0x3f5, 0x3f8, -2};
// What a key's value changes to after its first read (the inner default's reach): the event cases and others.
const int32_t kLaterValues[] = {3, 6, 7, 0x3ed, -1, 4, 8, 2, 0, 0x3f6};
const int32_t kLookTargets[] = {0x7fffff00, 0x7fffff00, 0x7fffff01, 0x7ffffeff, 0, 0x12345, -1};
const uint32_t kTreeIds[] = {0, 0, 1, 0x10000, 0xffff, 0x8001, 0x2a0007};
// Deltas past the draws of DrawCall's (a 16-bit truncation's edges, negative, NaN, fractions).
const float kOddDeltas[] = {70000.5f, 65535.9f, 65536.0f, -3.0f, -0.75f, 0.999f, 2.5f,
                            std::numeric_limits<float>::quiet_NaN(), 1e10f};

// A HandleEvents call's world for cCustomEventHandler2: drawn over DrawReach's (the owner an object, as there).
Call DrawCustom(std::mt19937 &rng)
{
    Call c = DrawReach(rng);
    for (Fake &k : hw.key) {
        k.value[0] = uint32_t(kCustomValues[rng() % std::size(kCustomValues)]);
        k.value[3] = uint32_t(kLaterValues[rng() % std::size(kLaterValues)]);
        k.value[4] = rng() % 8 == 0;
        k.value[5] = 0;
        k.value[6] = rng();
    }
    if (rng() % 4 == 0) c.delta = kOddDeltas[rng() % std::size(kOddDeltas)];
    const bool noNode = rng() % 24 == 0, noOwner = rng() % 24 == 0;
    hw.request.faceFake.Returns(28, noNode ? nullptr : static_cast<const void *>(&hw.queue));
    hw.ext.value[sgfx::kExtOwnerWord] = noOwner ? 0 : P(&hw.owner);
    Fake &k = rw.controller;
    k.Returns(37, kIds[rng() % 8]);
    k.Returns(38, kTreeIds[rng() % std::size(kTreeIds)] | (rng() % 3 ? 0 : rng() << 16));
    k.Returns(39, rng() % 2 ? static_cast<const void *>(&cw.listener) : nullptr);
    cw.defTable.value[0] = rng() % 16;
    for (Fake &r : cw.record) r.value[0] = rng() % 4 != 0;
    cw.lookMode = rng() % 3 == 0;
    cw.lookFake.Returns(15, uint32_t(kLookTargets[rng() % std::size(kLookTargets)]));
    cw.effectMode = rng() % 3;
    cw.manager.Returns(6, rng() % 3 ? static_cast<const void *>(&cw.effect) : nullptr);
    cw.sceneMode = rng() % 3;
    drawfx::Note("custom world", {std::bit_cast<uint32_t>(c.delta), uint32_t(noNode), uint32_t(noOwner),
                                  cw.defTable.value[0], cw.lookMode, cw.effectMode, cw.sceneMode});
    return c;
}

// ---- the custom queue world (SG_CustomEventHandler_HandleEvents, over the handler world) ----
// The game's custom choreography queue (cICustomChoreoQueue, src/sg/cICustomChoreoQueue.h; cCustomChoreoQueue's
// PushKey 0x2bb920, ret 4: one argument): a face whose vbptr word 1 leads to its counted cIExtension (base). The
// request's queue's cIExtension (hw.ext, cChoreoQueue's) answers the custom queue's iid by the drawn mode.
constexpr Slots<5> CustomQueueSlots()
{
    auto r = Unsettled<5>();
    r[0] = {1, Ret::Int, true, "PushKey", "a"};
    return r;
}
constexpr auto kCustomQueueSlots = CustomQueueSlots();
inline constexpr drawfx::Iface kCustomQueue{"CustomChoreoQueue", 5, kCustomQueueSlots.data(), false,
                                            drawfx::kTestTable};

struct CustomQueueWorld {
    sgfx::TagFace face; // tag 2031
    Fake faceFake;      // 2031: slot 0 PushKey
    Fake base;          // 2030: the queue's cIExtension (counted)
    uint32_t mode;      // the QueryInterface answer: 0 none, 1 counted, 2 written and counted yet false, 3 null written
};
CustomQueueWorld qw;

uint32_t QueuePushKey(Fake &, const uint32_t *a)
{
    drawfx::Note("push key", drawfx::Ptr(reinterpret_cast<void *>(uintptr_t(a[0]))));
    return 0;
}

// cChoreoQueue's QueryInterface (slot 0) for the custom queue's iid; modes 2 and 3 go beyond a real QueryInterface
// (what is released then shows).
uint32_t CustomQueueQuery(Fake &, const uint32_t *a)
{
    void **const out = reinterpret_cast<void **>(uintptr_t(a[1]));
    drawfx::Note("queue query", {a[0], uint32_t(out != nullptr), qw.mode});
    if (a[0] != nTSSG::cICustomChoreoQueue::kIid || qw.mode == 0) return 0;
    if (qw.mode == 3) {
        if (out) *out = nullptr;
        return 0;
    }
    ++qw.base.refs;
    if (out) *out = &qw.face;
    return qw.mode == 1;
}

void BuildCustomQueueWorld(uint32_t seed, drawfx::Cells &cells)
{
    BuildHandlerWorld(seed, cells);
    qw.mode = 0;
    qw.base.Reset<sgfx::kUnknown>(2030);
    qw.faceFake.Reset<kCustomQueue>(2031);
    Embed(qw.face, qw.faceFake, qw.base, 2031);
    qw.faceFake.On(0, &QueuePushKey);
    hw.ext.On(0, &CustomQueueQuery);
}

// Key values on and around every case: -2, -1, 0-9, 0x3e8-0x3f8.
uint32_t DrawCustomKeyValue(std::mt19937 &rng)
{
    const unsigned r = rng() % 31;
    if (r == 0) return 0xfffffffeu;
    if (r == 1) return 0xffffffffu;
    if (r < 12) return r - 2;
    if (r < 14) return 0x3ed; // the custom event key, weighted
    return 0x3e8 + (r - 14);
}

} // namespace

// Random calls through each handler class's faces and bodies, then a drawn destroy route.
DIFF_TEST(SG_EventHandler_Slots, 0x9d1340)
{
    gCtx = &ctx;
    shape::StandIn effectStand{0xb3c350, &nTSSG::HandleEffectKey, &StandEffect};
    const SoundStands sounds;
    sgfx::CheckSides(ctx, "event handler slots", 96, BuildHandlerWorld, [&](bool original, std::mt19937 &rng) {
        const Refs refs = MakeRefs(original);
        for (unsigned c = 0; c < kClassCount; ++c) {
            const HandlerClass &k = kClasses[c];
            char step[64];
            std::snprintf(step, sizeof(step), "%s made", k.name);
            sgfx::MarkStep(ctx, step);
            const Made m = MakeHandler(k, original);
            drawfx::Note("class", {c, original ? gCtx->Original<ClassIdBodyFn>(k.classIdBody)() : k.classId(), CountOf(m)});
            DumpLabelled(refs, "made", m.object, k.size);
            drawfx::Note("first count", m.unknown->AddRef());
            void *faceOut = nullptr;
            drawfx::Note("handler face", {uint8_t(m.unknown->QueryInterface(cIEventHandler::kIid, &faceOut)),
                                          drawfx::Ptr(faceOut), CountOf(m)});
            cIEventHandler *const face = static_cast<cIEventHandler *>(faceOut);
            for (int i = 0; i < 40; ++i) {
                const unsigned op = rng() % 6;
                std::snprintf(step, sizeof(step), "%s step %d op %u", k.name, i, op);
                sgfx::MarkStep(ctx, step);
                drawfx::Note("op", op);
                if (op < 3 || (op == 5 && !k.handle)) {
                    Query(k, m, face, original, rng);
                } else if (op == 3) {
                    const bool viaFace = rng() % 2 != 0;
                    const uint32_t a = viaFace ? face->AddRef() : m.unknown->AddRef();
                    const uint32_t r = viaFace ? m.unknown->Release() : face->Release();
                    drawfx::Note("add and release", {uint32_t(viaFace), a, r, CountOf(m)});
                } else if (op == 4) {
                    drawfx::Note("count", CountOf(m));
                } else {
                    const bool direct = rng() % 3 == 0;
                    drawfx::Note("handle", uint32_t(direct));
                    const Call call = DrawCall(rng);
                    Handle(k, original, face, direct, call);
                    drawfx::Note("count", CountOf(m));
                }
            }
            drawfx::Note("face release", face->Release());
            Destroy(k, m, refs, original, rng);
        }
        DropRefs(refs);
        NoteCounts();
    });
}

// Many HandleEvents calls on one cinematics handler, each in a drawn world (the header's list).
DIFF_TEST(SG_EventHandlerCinematics_HandleEvents, 0x2bb050)
{
    gCtx = &ctx;
    shape::StandIn effectStand{0xb3c350, &nTSSG::HandleEffectKey, &StandEffect};
    const SoundStands sounds;
    const HandlerClass &k = kClasses[2];
    sgfx::CheckSides(ctx, "cinematics handle events", 256, BuildHandlerWorld, [&](bool original, std::mt19937 &rng) {
        const Made m = MakeHandler(k, original);
        m.unknown->AddRef();
        void *faceOut = nullptr;
        m.unknown->QueryInterface(cIEventHandler::kIid, &faceOut);
        drawfx::Note("handler face", drawfx::Ptr(faceOut));
        for (int i = 0; i < 16; ++i) {
            char step[48];
            std::snprintf(step, sizeof(step), "call %d", i);
            sgfx::MarkStep(ctx, step);
            const bool direct = rng() % 3 == 0;
            drawfx::Note("handle", uint32_t(direct));
            const Call call = DrawCall(rng);
            Handle(k, original, faceOut, direct, call);
            drawfx::Note("count", CountOf(m));
        }
        drawfx::Note("face release", static_cast<cIEventHandler *>(faceOut)->Release());
        drawfx::Note("last release", m.unknown->Release());
        NoteCounts();
    });
}

// Many HandleEvents calls on one cCustomEventHandler (the header's list).
DIFF_TEST(SG_CustomEventHandler_HandleEvents, 0x2b7af0)
{
    gCtx = &ctx;
    shape::StandIn effectStand{0xb3c350, &nTSSG::HandleEffectKey, &StandEffect};
    const SoundStands sounds;
    const HandlerClass &k = kClasses[4];
    sgfx::CheckSides(ctx, "custom handle events", 256, BuildCustomQueueWorld, [&](bool original, std::mt19937 &rng) {
        const Made m = MakeHandler(k, original);
        m.unknown->AddRef();
        void *faceOut = nullptr;
        m.unknown->QueryInterface(cIEventHandler::kIid, &faceOut);
        drawfx::Note("handler face", drawfx::Ptr(faceOut));
        for (int i = 0; i < 16; ++i) {
            char step[48];
            std::snprintf(step, sizeof(step), "call %d", i);
            sgfx::MarkStep(ctx, step);
            const bool direct = rng() % 3 == 0;
            drawfx::Note("handle", uint32_t(direct));
            const Call call = DrawCall(rng);
            for (Fake &key : hw.key) key.value[0] = DrawCustomKeyValue(rng);
            qw.mode = rng() % 6 < 3 ? 1 : rng() % 3;
            if (qw.mode == 2 && rng() % 2) qw.mode = 3;
            drawfx::Note("keys", {hw.key[0].value[0], hw.key[1].value[0], hw.key[2].value[0], hw.key[3].value[0],
                                  hw.key[4].value[0], hw.key[5].value[0], qw.mode});
            Handle(k, original, faceOut, direct, call);
            drawfx::Note("queue counts", {uint32_t(qw.base.refs), CountOf(m)});
        }
        drawfx::Note("face release", static_cast<cIEventHandler *>(faceOut)->Release());
        drawfx::Note("last release", m.unknown->Release());
        NoteCounts();
    });
}

// Each class's constructor body on a patterned block, most-derived or not.
DIFF_TEST(SG_EventHandler_Construct, 0x9d1260)
{
    gCtx = &ctx;
    sgfx::CheckSides(ctx, "event handler construct", 32, BuildHandlerWorld, [&](bool original, std::mt19937 &rng) {
        const Refs refs = MakeRefs(original);
        const uint32_t fills[] = {0xcdcdcdcdu, 0x5a5a5a5au, 0};
        for (int i = 0; i < 12; ++i) {
            const unsigned c = rng() % kClassCount;
            const HandlerClass &k = kClasses[c];
            const uint32_t fill = fills[rng() % 3];
            const uint32_t flag = rng() % 2;
            drawfx::Note("construct", {c, fill, flag});
            uint32_t *const block = static_cast<uint32_t *>(::operator new(k.size));
            for (uint32_t o = 0; o < k.size; o += 4) block[o / 4] = fill;
            if (!flag) // the vbptrs a subclass's constructor sets before it runs its bases'
                for (const uint32_t o : {4u, 0x1cu, 0x20u, 0x24u})
                    if (o < k.size) block[o / 4] = reinterpret_cast<const uint32_t *>(refs.made[c].object)[o / 4];
            void *const r = Body<CtorFn>(original, k.ctor, Code<CtorFn>(k.ctorOurs))(block, nullptr, flag);
            drawfx::Note("returned", drawfx::Ptr(r));
            DumpLabelled(refs, "constructed", block, k.size);
            drawfx::Note("count word", block[2]);
            ::operator delete(block);
        }
        DropRefs(refs);
    });
}

// PlayKeySound on its own: a drawn sim object and world per call, a drawn name (the "vox" prefix's boundaries).
DIFF_TEST(SG_CustomEventHandler2_PlayKeySound, 0x2b97b0)
{
    gCtx = &ctx;
    const SoundStands sounds;
    using PlayFn = void(__fastcall *)(void *, void *, cIGZUnknown *, cRZString *);
    static const char *const kNames[] = {"vox", "vox_hi", "Vox_hi", "VOX", "vo", "", "xvox", "voxx", "sound_door", "v"};
    sgfx::CheckSides(ctx, "play key sound", 256, BuildHandlerWorld, [&](bool original, std::mt19937 &rng) {
        const PlayFn play = Body<PlayFn>(original, 0x2b97b0,
                                         reinterpret_cast<PlayFn>(&cCustomEventHandler2Adapters::PlayKeySound));
        for (int i = 0; i < 24; ++i) {
            char step[32];
            std::snprintf(step, sizeof(step), "call %d", i);
            sgfx::MarkStep(ctx, step);
            DrawSound(rng);
            const bool object = rng() % 10 != 0;
            const char *const text = kNames[rng() % 10];
            drawfx::Note("play", uint32_t(object));
            sgfx::NoteText("name", text);
            cRZString name;
            name.Construct(text);
            play(&hw.owner, nullptr, object ? reinterpret_cast<cIGZUnknown *>(&hw.sound) : nullptr, &name);
            name.Destruct();
            NoteSoundCounts();
        }
    });
}

// Many HandleEvents calls on one reach handler, each in a drawn reach world (the header's list).
DIFF_TEST(SG_EventHandlerReach_HandleEvents, 0x2ba2a0)
{
    gCtx = &ctx;
    const SoundStands sounds;
    const HandlerClass &k = kClasses[3];
    const HandleFn body = reinterpret_cast<HandleFn>(&cEventHandlerReachAdapters::HandleEvents);
    sgfx::CheckSides(ctx, "reach handle events", 256, BuildReachWorld, [&](bool original, std::mt19937 &rng) {
        const Made m = MakeHandler(k, original);
        m.unknown->AddRef();
        void *faceOut = nullptr;
        m.unknown->QueryInterface(cIEventHandler::kIid, &faceOut);
        drawfx::Note("handler face", drawfx::Ptr(faceOut));
        for (int i = 0; i < 16; ++i) {
            char step[48];
            std::snprintf(step, sizeof(step), "call %d", i);
            sgfx::MarkStep(ctx, step);
            const bool direct = rng() % 3 == 0;
            drawfx::Note("handle", uint32_t(direct));
            const Call c = DrawReach(rng);
            cIEventKeyList *const keys = reinterpret_cast<cIEventKeyList *>(&hw.list);
            cIChoreoRequest *const request = FaceOf(hw.request);
            if (direct)
                Body<HandleFn>(original, 0x2ba2a0, body)(faceOut, nullptr, c.now, c.elapsed, c.clipTime, c.delta,
                                                         c.clipEnd, c.reverse, keys, c.firstKey, request);
            else
                static_cast<cIEventHandler *>(faceOut)->HandleEvents(c.now, c.elapsed, c.clipTime, c.delta, c.clipEnd,
                                                                     c.reverse, keys, c.firstKey, request);
            NoteCounts();
            NoteReachCounts();
            drawfx::Note("target after", {rw.targetWords[0], rw.targetWords[1]});
            drawfx::Note("count", CountOf(m));
        }
        drawfx::Note("face release", static_cast<cIEventHandler *>(faceOut)->Release());
        drawfx::Note("last release", m.unknown->Release());
    });
}

// Many HandleEvents calls on one cCustomEventHandler2, each in a drawn custom world (the header's list).
DIFF_TEST(SG_CustomEventHandler2_HandleEvents, 0x2b83c0)
{
    gCtx = &ctx;
    const SoundStands sounds;
    shape::StandIn effectStand{0xb3c350, &nTSSG::HandleEffectKey, &StandEffect};
    shape::StandIn managerStand{0xb3c1d0, &nTSSG::EffectManagerOf, &StandEffectManager};
    shape::StandIn followUpStand{0x2b9d90, &cCustomEventHandler2::SoundKeyFollowUp, &StandSoundFollowUp};
    const HandlerClass &k = kClasses[1];
    const HandleFn body = reinterpret_cast<HandleFn>(&cCustomEventHandler2Adapters::HandleEvents);
    sgfx::CheckSides(ctx, "custom handle events", 256, BuildCustomWorld, [&](bool original, std::mt19937 &rng) {
        const Made m = MakeHandler(k, original);
        gHandlerObject = m.object;
        m.unknown->AddRef();
        void *faceOut = nullptr;
        m.unknown->QueryInterface(cIEventHandler::kIid, &faceOut);
        drawfx::Note("handler face", drawfx::Ptr(faceOut));
        for (int i = 0; i < 16; ++i) {
            char step[48];
            std::snprintf(step, sizeof(step), "call %d", i);
            sgfx::MarkStep(ctx, step);
            const bool direct = rng() % 3 == 0;
            drawfx::Note("handle", uint32_t(direct));
            const Call c = DrawCustom(rng);
            cIEventKeyList *const keys = reinterpret_cast<cIEventKeyList *>(&hw.list);
            cIChoreoRequest *const request = FaceOf(hw.request);
            if (direct)
                Body<HandleFn>(original, 0x2b83c0, body)(faceOut, nullptr, c.now, c.elapsed, c.clipTime, c.delta,
                                                         c.clipEnd, c.reverse, keys, c.firstKey, request);
            else
                static_cast<cIEventHandler *>(faceOut)->HandleEvents(c.now, c.elapsed, c.clipTime, c.delta, c.clipEnd,
                                                                     c.reverse, keys, c.firstKey, request);
            NoteCounts();
            NoteReachCounts();
            NoteCustomCounts();
            drawfx::Note("target after", {rw.targetWords[0], rw.targetWords[1]});
            drawfx::Note("count", CountOf(m));
        }
        drawfx::Note("face release", static_cast<cIEventHandler *>(faceOut)->Release());
        drawfx::Note("last release", m.unknown->Release());
    });
}

// KeyOffset on its own: the ticks from a key to the clip's time, scaled by the elapsed ticks (drawn edges).
DIFF_TEST(SG_CustomEventHandler2_KeyOffset, 0x2b7ed0)
{
    gCtx = &ctx;
    using OffsetFn = int32_t(__fastcall *)(const void *, void *, int32_t, float, float, float, uint32_t, float);
    constexpr float kNaN = std::numeric_limits<float>::quiet_NaN(), kInf = std::numeric_limits<float>::infinity();
    static const int32_t kElapsed[] = {0, 1, -1, 33, 1000, -250, INT_MAX, INT_MIN};
    static const float kTimes[] = {0.0f, -0.0f, 1.0f, 2.5f, 10.0f, -3.0f, 99.0f, 1e-40f, 1e30f, kNaN, kInf, -kInf};
    static const float kDeltas[] = {0.0f, -0.0f, 0.25f, 1.0f, 3.0f, -2.0f, 1e-30f, kNaN, kInf, -kInf};
    sgfx::CheckSides(ctx, "key offset", 64, BuildHandlerWorld, [&](bool original, std::mt19937 &rng) {
        const OffsetFn offset =
            Body<OffsetFn>(original, 0x2b7ed0, reinterpret_cast<OffsetFn>(&cCustomEventHandler2Adapters::KeyOffset));
        for (int i = 0; i < 64; ++i) {
            const int32_t elapsed = kElapsed[rng() % 8];
            const float clipTime = kTimes[rng() % 12], delta = kDeltas[rng() % 10], clipEnd = kTimes[rng() % 12],
                        keyTime = kTimes[rng() % 12];
            const uint32_t reverse = rng() % 2;
            const int32_t r = offset(&hw.owner, nullptr, elapsed, clipTime, delta, clipEnd, reverse, keyTime);
            drawfx::Note("offset", {uint32_t(elapsed), std::bit_cast<uint32_t>(clipTime), std::bit_cast<uint32_t>(delta),
                                    std::bit_cast<uint32_t>(clipEnd), reverse, std::bit_cast<uint32_t>(keyTime),
                                    uint32_t(r)});
        }
    });
}

// ---- the sound key's footstep effects (lane 261126d): 0x2b7d50, 0x2b8210, 0x2b7fb0, 0x2b9ba0 and 0x2b9d90 ----

// cITSWeatherInfo (the globals' slot 33): slot 29 the precipitation's intensity, 31 its kind (both ret 0).
constexpr Slots<32> WeatherSlots()
{
    auto r = Unsettled<32>();
    r[29] = {0, Ret::Int, true, "GetPrecipitationIntensity", ""};
    r[31] = {0, Ret::Int, true, "GetPrecipitationKind", ""};
    return r;
}
constexpr auto kWeatherSlots = WeatherSlots();
inline constexpr drawfx::Iface kWeather{"WeatherInfo", 32, kWeatherSlots.data(), false, drawfx::kTestTable};

// cIWorldDB (the cell 0x10cc45c): slot 100 GetOutsideSupport (cWorldDB 0x251bf0, ret 0).
constexpr Slots<101> FootWorldDBSlots()
{
    auto r = Unsettled<101>();
    r[100] = {0, Ret::Int, true, "GetOutsideSupport", ""};
    return r;
}
constexpr auto kFootWorldDBSlots = FootWorldDBSlots();
inline constexpr drawfx::Iface kFootWorldDB{"WorldDB", 101, kFootWorldDBSlots.data(), false, drawfx::kTestTable};

// cIWorldOutsideSupport: slot 9 IsOutsideAt(position), 15 GetWeatherStateAt(position) (both ret 4; the position's
// three floats logged).
constexpr Slots<16> OutsideSlots()
{
    auto r = Unsettled<16>();
    r[9] = {1, Ret::Int, true, "IsOutsideAt", "F3"};
    r[15] = {1, Ret::Int, true, "GetWeatherStateAt", "F3"};
    return r;
}
constexpr auto kOutsideSlots = OutsideSlots();
inline constexpr drawfx::Iface kOutside{"OutsideSupport", 16, kOutsideSlots.data(), false, drawfx::kTestTable};

struct FootWorld {
    Fake root, right, left; // 2080-2082: the skeleton's "root_rot", "r_foot" and "l_foot" (value[0..6] the transform)
    Fake framework;         // 2083: the director's COM; value[0] the event key answer (1 written and true, 2 false)
    Fake key;               // 2084 (counted): the effect key
    Fake globals;           // 2085: slot 33 the weather
    Fake weather;           // 2086
    Fake worldDB;           // 2087: slot 100 the outside support
    Fake outside;           // 2088
    Fake queried;           // 2089: QueryCounted's object; value[0] the mode, [1] what *out held at its entry
    Fake answer;            // 2090 (counted)
    float position[3];      // tag 2091: the sim's position when slot 42 answers its own buffer
    bool hasRoot, hasRight, hasLeft, ownPosition;
};
FootWorld fw;

// QueryCounted's object: mode 0 answers false (nothing written), 1 the answer and true, 2 the answer and false, 3 null
// written and true.
uint32_t QueriedQuery(Fake &self, const uint32_t *a)
{
    void **const out = reinterpret_cast<void **>(uintptr_t(a[1]));
    self.value[1] = P(*out);
    switch (self.value[0] % 4) {
    case 1: ++fw.answer.refs; *out = &fw.answer; return 1;
    case 2: ++fw.answer.refs; *out = &fw.answer; return 0;
    case 3: *out = nullptr; return 1;
    default: return 0;
    }
}
uint32_t FootClassObject(Fake &self, const uint32_t *a)
{
    void **const out = reinterpret_cast<void **>(uintptr_t(a[2]));
    ++fw.key.refs;
    *out = &fw.key;
    return self.value[0] == 1;
}
// GetPersonData: field 0xba the species (value[2]), the others as PersonData.
uint32_t FootPersonData(Fake &self, const uint32_t *a)
{
    if (a[0] == 0xba) return self.value[2];
    return PersonData(self, a);
}
// cTSObject slot 42: the position into the buffer, or into the world's own (both answered).
uint32_t SimPosition(Fake &, const uint32_t *a)
{
    float *const to = fw.ownPosition ? fw.position : reinterpret_cast<float *>(uintptr_t(a[0]));
    const float from[3] = {std::bit_cast<float>(hw.sound.value[2]), std::bit_cast<float>(hw.sound.value[3]),
                           std::bit_cast<float>(hw.sound.value[4])};
    for (int i = 0; i < 3; ++i) to[i] = from[i];
    return P(to);
}
nGZSceneGraph::cITransformNode *__cdecl StandFootNode(const char *name, nGZSceneGraph::cICompositionTreeNode *node,
                                                     int32_t skip)
{
    sgfx::NoteText("find node", name);
    drawfx::Note("find in", {drawfx::Ptr(node), uint32_t(skip)});
    Fake *found = nullptr;
    if (std::strcmp(name, "root_rot") == 0 && fw.hasRoot) found = &fw.root;
    else if (std::strcmp(name, "r_foot") == 0 && fw.hasRight) found = &fw.right;
    else if (std::strcmp(name, "l_foot") == 0 && fw.hasLeft) found = &fw.left;
    return reinterpret_cast<nGZSceneGraph::cITransformNode *>(found);
}
void *__cdecl StandFootFramework() { return &fw.framework; }

void BuildFootWorld(uint32_t seed, drawfx::Cells &cells)
{
    BuildHandlerWorld(seed, cells);
    sw.person.On(10, &FootPersonData);
    sw.person.Returns(8, &hw.sound);
    hw.sound.On(42, &SimPosition);
    Fake *const nodes[3] = {&fw.root, &fw.right, &fw.left};
    for (unsigned i = 0; i < 3; ++i) {
        nodes[i]->Reset<kSceneNode>(2080 + i);
        nodes[i]->On(54, &NodeTransform);
    }
    fw.framework.Reset<kSoundFramework>(2083);
    fw.framework.On(3, &FootClassObject);
    fw.key.Reset<kKey>(2084);
    fw.globals.Reset<kGlobals>(2085);
    fw.weather.Reset<kWeather>(2086);
    fw.worldDB.Reset<kFootWorldDB>(2087);
    fw.outside.Reset<kOutside>(2088);
    fw.queried.Reset<kOwnerNode>(2089);
    fw.queried.On(0, &QueriedQuery);
    fw.answer.Reset<sgfx::kUnknown>(2090);
    drawfx::AddRange(fw.position, sizeof(fw.position), 0x7d000000 | (2091u << 8));
    cells.Set(0x10cc288, &fw.globals);
    cells.Set(0x10cc45c, &fw.worldDB);
}

// Finite transforms only (RotateByQuaternion's narrowing: its NaN inputs are not compared). Coordinates on a 1/16 grid
// with signed zeros; the feet sometimes level (the same translation: the boundary z == 0) or apart in z only.
const float kFootTurns[][4] = {{0, 0, 0, 1},
                               {0, 0, 0.70710677f, 0.70710677f},
                               {0.5f, 0.5f, 0.5f, 0.5f},
                               {1, 0, 0, 0},
                               {0, 0.70710677f, 0, 0.70710677f},
                               {0.70710677f, 0, 0, 0.70710677f},
                               {-0.5f, 0.5f, -0.5f, 0.5f},
                               {0.25f, -0.75f, 0.5f, 0.3535534f}};
float FootCoordinate(std::mt19937 &rng)
{
    switch (rng() % 8) {
    case 0: return 0.0f;
    case 1: return -0.0f;
    default: return float(int32_t(rng() % 400) - 200) / 16.0f;
    }
}
void DrawFeet(std::mt19937 &rng)
{
    for (Fake *node : {&fw.root, &fw.right, &fw.left}) {
        for (int i = 0; i < 3; ++i) node->value[i] = std::bit_cast<uint32_t>(FootCoordinate(rng));
        const float *const q = kFootTurns[rng() % 8];
        for (int i = 0; i < 4; ++i) node->value[3 + i] = std::bit_cast<uint32_t>(q[i]);
    }
    if (rng() % 6 == 0)
        for (int i = 0; i < 3; ++i) fw.right.value[i] = fw.left.value[i];
    else if (rng() % 6 == 0) // apart in z only
        for (int i = 0; i < 2; ++i) fw.right.value[i] = fw.left.value[i];
    fw.hasRoot = rng() % 8 != 0;
    fw.hasRight = rng() % 8 != 0;
    fw.hasLeft = rng() % 8 != 0;
    hw.sound.value[1] = rng() % 6 ? 1 : rng() % 2 ? 0 : 2;
    drawfx::Note("feet", {hw.sound.value[1], uint32_t(fw.hasRoot), uint32_t(fw.hasRight), uint32_t(fw.hasLeft)});
}

// The image's magic static of SoundKeyFollowUp's key (the key 0x10d91b8, guard 0x10d91bc), set to a done state. The
// image compares the guard with the epoch in its own TLS block (tls[1], through the index at 0x10df814): that epoch is
// set to INT_MAX and the guard to 5, so the image never initialises (its init branch, which registers the release at
// exit, is not exercised: the header's narrowing). Ours is our own function-local static (nTSSG::FootstepEffectKey),
// its storage apart from the image's. Each case clears both keys (without a release) before and after its calls.
struct FootStatics {
    int *tls = nullptr;
    int savedEpoch = 0, savedGuard = 0;
    void *savedKey = nullptr;
    explicit FootStatics(difftest::Context &ctx)
    {
        const uint32_t index = *ctx.image.At<uint32_t>(0x10df814);
        auto **array = reinterpret_cast<int **>(__readfsdword(0x2c));
        tls = array[index];
        savedEpoch = tls[1];
        tls[1] = INT_MAX;
        int *const guard = GameAddress<int>(0x10d91bc);
        savedGuard = *guard;
        *guard = 5;
        savedKey = *GameAddress<void *>(0x10d91b8);
    }
    ~FootStatics()
    {
        tls[1] = savedEpoch;
        *GameAddress<int>(0x10d91bc) = savedGuard;
        *GameAddress<void *>(0x10d91b8) = savedKey;
    }
};

// QueryCounted on its own: each answer mode, iids, the unused word drawn, the result slot prefilled.
DIFF_TEST(SG_QueryCounted, 0x2b7d50)
{
    gCtx = &ctx;
    using QueryCountedFn = void *(__cdecl *)(void *, void *, uint32_t, int32_t);
    static const uint32_t kIids[] = {kPersonIid, 0, 0xffffffffu, kSkeletonIid};
    sgfx::CheckSides(ctx, "query counted", 64, BuildFootWorld, [&](bool original, std::mt19937 &rng) {
        const QueryCountedFn query =
            Body<QueryCountedFn>(original, 0x2b7d50, reinterpret_cast<QueryCountedFn>(&nTSSG::QueryCounted));
        for (int i = 0; i < 32; ++i) {
            fw.queried.value[0] = rng() % 4;
            const uint32_t iid = rng() % 5 ? kIids[rng() % 4] : uint32_t(rng());
            const int32_t unused = rng() % 2 ? 0 : int32_t(rng());
            void *out = reinterpret_cast<void *>(uintptr_t(0x5e5e0000u | (rng() % 0x100) * 4));
            void *const ret = query(&out, &fw.queried, iid, unused);
            drawfx::Note("query counted", {fw.queried.value[0], iid, uint32_t(ret == &out), drawfx::Ptr(out),
                                           fw.queried.value[1], uint32_t(fw.answer.refs), uint32_t(fw.queried.refs)});
        }
    });
}

// FootstepKindOf on its own: the nine names and their near misses (case, one letter short or long, a trailing NUL).
DIFF_TEST(SG_FootstepKindOf, 0x2b8210)
{
    gCtx = &ctx;
    using KindFn = int32_t(__cdecl *)(const cRZString *);
    static const char *const kNames[] = {"foot_step", "foot_shuffle", "foot_stomp", "foot_slide", "foot_drag",
                                         "foot_creak", "foot_crawl", "foot_turn", "foot_run", "Foot_run", "FOOT_STEP",
                                         "foot_ru", "foot_runs", "foot_ste", "foot_stepx", "foot_run ", "", "foot",
                                         "foot_", "vox_hi", "foot_jump"};
    constexpr unsigned kCount = sizeof(kNames) / sizeof(kNames[0]);
    sgfx::CheckSides(ctx, "footstep kind", 16, BuildFootWorld, [&](bool original, std::mt19937 &rng) {
        const KindFn kind = Body<KindFn>(original, 0x2b8210, reinterpret_cast<KindFn>(&nTSSG::FootstepKindOf));
        for (unsigned i = 0; i < kCount + 16; ++i) {
            const char *const text = kNames[i < kCount ? i : rng() % kCount];
            const bool nul = i >= kCount && rng() % 2;
            cRZString name;
            name.Construct(text);
            if (nul) name.mString.push_back('\0'); // the name and a NUL: a longer string
            sgfx::NoteText("name", text);
            drawfx::Note("kind", {uint32_t(nul), uint32_t(kind(&name))});
            name.Destruct();
        }
    });
}

// FootstepEffectName on its own: drawn human answers, footsteps, precipitations and ages (every category and
// neighbours), the foot word with high garbage; the string built in place over a garbage-filled slot.
DIFF_TEST(SG_FootstepEffectName, 0x2b7fb0)
{
    gCtx = &ctx;
    using NameFn = void *(__cdecl *)(void *, void *, int32_t, int32_t, uint32_t);
    static const uint32_t kHuman[] = {0, 1, 0x100, 0xff01};
    static const int32_t kFootsteps[] = {-1, 0, 1, 2, 3, 0x101};
    static const int32_t kPrecipitations[] = {-1, 0, 1, 2, 3, 0x102};
    sgfx::CheckSides(ctx, "footstep effect name", 128, BuildFootWorld, [&](bool original, std::mt19937 &rng) {
        const NameFn make = Body<NameFn>(original, 0x2b7fb0, reinterpret_cast<NameFn>(&nTSSG::FootstepEffectName));
        for (int i = 0; i < 48; ++i) {
            sw.person.Returns(38, kHuman[rng() % 4]);
            const uint32_t age = rng() % 6 ? rng() % 16 : rng() % 2 ? 0xffffffffu : 0x8000000eu;
            sw.person.Returns(19, age);
            const int32_t footstep = rng() % 4 ? 1 + int32_t(rng() % 2) : kFootsteps[rng() % 6];
            const int32_t precipitation = rng() % 4 ? 1 + int32_t(rng() % 2) : kPrecipitations[rng() % 6];
            const uint32_t right = (rng() % 2) | (rng() % 2 ? uint32_t(rng()) & 0xffffff00u : 0);
            alignas(cRZString) uint8_t storage[sizeof(cRZString)];
            std::memset(storage, 0x5e, sizeof(storage));
            void *const ret = make(storage, &sw.person, precipitation, footstep, right);
            cRZString &name = *reinterpret_cast<cRZString *>(storage);
            drawfx::Note("effect name", {age, uint32_t(footstep), uint32_t(precipitation), right, uint32_t(ret == storage),
                                         uint32_t(vtpair::IsTable(P(name.mVTable), 0xd9b470)),
                                         uint32_t(name.mRefCount), uint32_t(name.mString.size())});
            sgfx::NoteText("text", name.ToChar());
            name.Destruct();
        }
    });
}

// RightFootAhead on its own: the skeleton's answer modes, the three nodes each found or not, finite transforms.
DIFF_TEST(SG_RightFootAhead, 0x2b9ba0)
{
    gCtx = &ctx;
    shape::StandIn find{0xae7490, &nGZSceneGraph::FindNodeByName, &StandFootNode};
    using AheadFn = uint32_t(__cdecl *)(void *);
    sgfx::CheckSides(ctx, "right foot ahead", 128, BuildFootWorld, [&](bool original, std::mt19937 &rng) {
        const AheadFn ahead = Body<AheadFn>(original, 0x2b9ba0, reinterpret_cast<AheadFn>(&nTSSG::RightFootAhead));
        for (int i = 0; i < 32; ++i) {
            DrawFeet(rng);
            const uint32_t r = ahead(&hw.sound) & 0xff; // a bool in al
            drawfx::Note("ahead", {r, uint32_t(sw.skeletonBase.refs)});
        }
    });
}

// SoundKeyFollowUp on its own: a drawn sim, person, weather and ground per call (every early return and both effect
// kinds), the key made on the first effect and reused after (each case starts without one on both sides: the image's
// cell 0x10d91b8 and our static are cleared). The callees are the image's on its side and ours on ours (each verified
// above or in its own test); the node search, the director's COM and the effect key handler are stood in on both sides.
// Narrowings (the header's): the director always has the event key class (a null key faults in the original:
// ORIGINAL-BUG in src), the image's magic static is done (FootStatics), the globals and world cells are set, the
// transforms are finite.
DIFF_TEST(SG_CustomEventHandler2_SoundKeyFollowUp, 0x2b9d90)
{
    gCtx = &ctx;
    const FootStatics statics(ctx);
    shape::StandIn find{0xae7490, &nGZSceneGraph::FindNodeByName, &StandFootNode};
    shape::StandIn framework{0x1ae18d, &::GZCOM, &StandFootFramework};
    shape::StandIn effect{0xb3c350, &nTSSG::HandleEffectKey, &StandEffect};
    using FollowFn = void(__fastcall *)(void *, void *, void *, cRZString *, void *, int32_t);
    static const char *const kSounds[] = {"foot_step", "foot_run", "foot_crawl", "foot_turn", "vox_hi", "foot_runs"};
    static const uint32_t kSpecies[] = {0, 0, 1, 2, 3, 4, 0xffff, 0x10000, 0x8001, 5};
    static const uint32_t kAttributes[] = {0, 0, 0, 1, 2, 4, 5, 8, 0x100, 0xfffa};
    static const uint32_t kBools[] = {0, 0, 1, 0x100};
    static const uint32_t kIntensities[] = {2, 3, 2, 0, 1, 0xffffffffu, 0x80000000u};
    static const uint32_t kKinds[] = {1, 2, 1, 2, 0, 3, 0xffffffffu};
    static const uint32_t kOutsideAnswers[] = {1, 1, 0, 0x100};
    static const uint32_t kGround[] = {2, 2, 0, 1, 3, 0x102};
    sgfx::CheckSides(ctx, "sound key follow-up", 256, BuildFootWorld, [&](bool original, std::mt19937 &rng) {
        const FollowFn follow = Body<FollowFn>(
            original, 0x2b9d90, reinterpret_cast<FollowFn>(&cCustomEventHandler2Adapters::SoundKeyFollowUp));
        void **const cell = original ? GameAddress<void *>(0x10d91b8)
                                     : reinterpret_cast<void **>(nTSSG::FootstepEffectKey().Address());
        *cell = nullptr; // the previous case's key (a fake since rebuilt) dropped, not released
        // Each side's key cell (the image's, ours) logs as one record: the director's GetClassObject gets its address.
        drawfx::AddRange(cell, sizeof(*cell), 0x7d000000 | (2092u << 8));
        for (int i = 0; i < 24; ++i) {
            char step[32];
            std::snprintf(step, sizeof(step), "call %d", i);
            sgfx::MarkStep(ctx, step);
            const bool sim = rng() % 10 != 0;
            const char *const sound = kSounds[rng() % 4 ? rng() % 4 : rng() % 6];
            hw.sound.value[0] = rng() % 8 == 0 ? 0 : rng() % 8 ? 1 : 2;
            hw.sound.Returns(13, kAttributes[rng() % 10]);
            for (int k = 2; k < 5; ++k) hw.sound.value[k] = std::bit_cast<uint32_t>(FootCoordinate(rng));
            fw.ownPosition = rng() % 2 != 0;
            sw.person.value[1] = uint32_t(rng());
            sw.person.value[2] = kSpecies[rng() % 10];
            sw.person.Returns(47, kBools[rng() % 4]);
            sw.person.Returns(40, kBools[rng() % 4]);
            sw.person.Returns(38, kBools[rng() % 4] ^ 1);
            sw.person.Returns(19, rng() % 4 ? rng() % 9 : rng() % 16);
            fw.globals.Returns(33, rng() % 10 ? static_cast<const void *>(&fw.weather) : nullptr);
            fw.weather.Returns(29, kIntensities[rng() % 7]);
            fw.weather.Returns(31, kKinds[rng() % 7]);
            fw.worldDB.Returns(100, rng() % 10 ? static_cast<const void *>(&fw.outside) : nullptr);
            fw.outside.Returns(9, kOutsideAnswers[rng() % 4]);
            fw.outside.Returns(15, kGround[rng() % 6]);
            fw.framework.value[0] = rng() % 4 ? 1 : 2;
            DrawFeet(rng);
            const int32_t now = int32_t(rng() % 5000) - 10;
            sgfx::NoteText("sound", sound);
            drawfx::Note("follow-up", {uint32_t(sim), hw.sound.value[0], sw.person.value[2], uint32_t(fw.ownPosition),
                                       uint32_t(now), drawfx::Ptr(*cell)});
            cRZString name;
            name.Construct(sound);
            follow(&hw.owner, nullptr, sim ? &hw.sound : nullptr, &name, FaceOf(hw.request), now);
            name.Destruct();
            drawfx::Note("follow-up counts", {uint32_t(sw.person.refs), uint32_t(sw.skeletonBase.refs),
                                              uint32_t(fw.key.refs), uint32_t(fw.framework.refs), drawfx::Ptr(*cell)});
        }
        *cell = nullptr;
    });
}
