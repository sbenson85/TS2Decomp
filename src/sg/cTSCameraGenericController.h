#pragma once
// cTSCameraGenericController (lane 261123h): the base of every camera controller (the Sims 1 style controller and the
// others the camera controller manager keeps). A camera controller is an event behaviour (it announces ViewerUpdated and
// the camera events below to its listeners), a message target, and the generic controller interface the manager drives:
// a name, a position and an orientation, named parameters, the message ids it listens for, input bindings.
//
// The image's classes (RTTI) and ours:
//
//   class cITSCameraGenericController : public virtual nGZEvent::cIAbstractBehavior   (19 slots of its own; a vbptr)
//   class cGenericControllerV : public virtual cITSCameraGenericController,
//                               public virtual cIGZMessageTarget2                         (only a vbptr)
//   nGZEvent::cAbstractBehaviorTypeT<cGenericControllerV, cRefSingleThreaded>            (gz/cAbstractBehaviorTypeST.h)
//   class cTSCameraGenericController : public virtual that template                    (0x80 bytes)
//
//   +0x00 the class's own vtable 0xe85bfc (3 slots: SetPosition 0x411b70, SetOrientation 0xb4dad0, AddMessageId 0xb4d570)
//   +0x04 the vbptr (vbtable {-4, 0x58, 0x60, 0x6c, 0x70}: behaviour, generic, message target, template)
//   +0x08 mName         the controller's name (a cRZString, inline)
//   +0x28 mManager      the camera controller manager (counted)
//   +0x2c mPosition     the camera position (initially the static 0x10fb3d8)
//   +0x38 mOrientation  a quaternion {x, y, z, w} (initially the identity)
//   +0x48 mParams       crc32(name) -> value (std::map, the allocator service's heap)
//   +0x50 mMessageIds   the message ids the controller registers for (std::set)
//   +0x58 vtordisp, +0x5c the behaviour face (vtable 0xe85c0c, 15 slots)
//   +0x60 vtordisp, +0x64 the generic face (vtable 0xe85c4c, 19 slots) with its own vbptr +0x68
//   +0x6c vtordisp, +0x70 the message target face (vtable 0xe85c9c, 4 slots)
//   +0x74 the template's vtable 0xe85cb0 (1 slot: the deleting destructor 0xb4d480, delete 0x80), its vbptr +0x78, the
//         count (low 31 bits) and the active bit +0x7c
//
// Bodies and their `this` (the static positions every vtordisp thunk delivers): the primary slots object + 0; the behaviour
// face's QueryInterface 0xb4d880 and GetEventAttribute 0xb4d5a0 object + 0x5c; the generic slots object + 0x64; the
// deleting destructor object + 0x74; the template's own bodies (Release 0xb49f70, OnEvent 0xb480c0, Notify 0xb4ab50, Ask
// 0xb47ec0, Connect / Disconnect 0xb46dd0 / 0xb46f60, GetEventCount 0xb49a40, GetEventIds 0xb46720) the template + 0x10
// (where the template alone has the behaviour face). Hooked at their RVAs through cTSCameraGenericControllerAdapters;
// the folded ones (AddRef 0x258280, OnQuery shared_vf_1474a0, SetAttribute / GetAttribute 0x377e0, IsActive 0xa3bdb0, the
// template's QueryInterface 0xa3bde0, generic slots 0 / 6 / 8 / 10 / 11 / 18 and the message face's DoMessage) are
// plain overrides only our vtables reach, GetName 0x9e9520 among them; the 8- and 9-byte bodies AddMessageId 0xb4d570
// and SetName 0xb4dac0 are the class's own and hooked.
//
// The constructor 0xb4d290 takes the most-derived flag (ret 4); the game's four callers (the derived controllers) pass 0
// and build the virtual bases themselves (the template's constructor 0xb458e0 stays theirs).
#include "compgeom/CompGeom.h"
#include "game/owned.h"
#include "gz/cAbstractBehaviorTypeST.h"
#include "gz/cGZEventReflector.h"
#include "gz/cIGZMessageTarget2.h"
#include "misc/Quaternion.h"
#include "rz/GameAllocator.h"
#include "rz/cRZString.h"

#include <cstddef>
#include <cstdint>
#include <map>
#include <set>
#include "rz/MessageIdSet.h"

namespace ifaces {
class cIGZIStream; // ifaces/cIGZIStream.h (generated)
class cIGZOStream;
} // namespace ifaces
namespace nGZSceneGraph {
class cICompositionTreeNode; // sg/SGNodeInterfaces.h
class cIViewerRefNode;       // sg/cIViewerRefNode.h
} // namespace nGZSceneGraph

// One input binding the controllers register (slot 13): 20 bytes, passed by value. The words' meaning is not known; the
// generic controller registers {0, 1, 0, 1.0, 9} and {0, 2, 0, 1.0, 0x12}.
struct cTSCameraInputBinding {
    // UNKNOWN: only the two registered values above are known; no reader of these words has been decompiled.
    uint32_t mUnidentified00;
    uint32_t mUnidentified04;
    uint32_t mUnidentified08;
    float mScale;
    uint32_t mUnidentified10;
};
static_assert(sizeof(cTSCameraInputBinding) == 0x14, "cTSCameraInputBinding size");

// What slot 13 is given (tentative: its class is not known; only its slot 7 is called, thiscall with the binding by value
// and an id). The first seven slots are placeholders.
// UNKNOWN: slots 0-6: no call to them has been seen; they only put AddBinding at slot 7.
class cITSCameraBindingTable {
public:
    virtual void UnidentifiedSlot0() = 0;
    virtual void UnidentifiedSlot1() = 0;
    virtual void UnidentifiedSlot2() = 0;
    virtual void UnidentifiedSlot3() = 0;
    virtual void UnidentifiedSlot4() = 0;
    virtual void UnidentifiedSlot5() = 0;
    virtual void UnidentifiedSlot6() = 0;
    virtual void AddBinding(cTSCameraInputBinding binding, uint32_t id) = 0; // slot 7
};

// The generic controller interface (vtable 0xe85c4c's own slots; names tentative where the body says little).
class cITSCameraGenericController : public virtual nGZEvent::cIAbstractBehavior {
public:
    static constexpr uint32_t kIid = 0xcaf06982;

    virtual bool Init() = 0;                                              // 0
    virtual bool Shutdown() = 0;                                          // 1: unregisters the message ids
    virtual void SetManager(cIGZUnknown *manager) = 0;                    // 2
    virtual void SetName(const char *name) = 0;                           // 3
    virtual void CopyParams(const void *source) = 0;                      // 4: the parameters of `source`
    // 5: two stack arguments (ret 8 in every body); the Sims1 override 0xb4ac70 needs `context` non-null, the base
    // ignores it.
    virtual void EnableMessages(bool enable, void *context) = 0;
    virtual void UnidentifiedSlot6(uint32_t) = 0;                                     // 6
    virtual void Reset() = 0;                                             // 7: position and orientation
    virtual void PlaceOnScene(nGZSceneGraph::cICompositionTreeNode *node) = 0;    // 8: the scene the camera is put on
    virtual void Update(uint32_t ms, nGZSceneGraph::cIViewerRefNode *viewer) = 0; // 9: one frame; announces ViewerUpdated
    virtual bool SaveState(ifaces::cIGZOStream *stream) = 0;                      // 10
    virtual bool LoadState(ifaces::cIGZIStream *stream) = 0;                      // 11
    virtual const char *GetName() = 0;                                    // 12
    virtual void RegisterBindings(cITSCameraBindingTable *table) = 0;     // 13
    virtual nGZCompGeom::Vec3 GetPosition() = 0;                          // 14
    virtual math::Quaternion GetOrientation() = 0;                        // 15
    virtual bool HasParam(const char *name) = 0;                          // 16
    virtual bool GetParam(const char *name, uint32_t *value) = 0;         // 17
    virtual float FieldOfView() = 0;                                           // 18
};

// The behaviour template's interface argument.
class cGenericControllerV : public virtual cITSCameraGenericController, public virtual cIGZMessageTarget2 {};

// The template's instantiation: its own event-manager cell and its registry (the base events and twelve camera events).
// Its own GetEventAttribute 0xb46c10 (missing record 0x1079b20) is never reached from a camera controller: the class
// overrides slot 14 (0xb4d5a0, missing record 0x107a300), so the Traits name no missing record.
TS2_OWNED_STATIC(nGZEvent::cIConnectionManager *, 10fb3b8); // the cell below (game/owned.h)
TS2_OWNED_STATIC(nGZEvent::cEventAttribute, 107a300);       // the record slot 14 answers for an unknown event
TS2_OWNED_STATIC(nGZCompGeom::Vec3, 10fb3d8);               // the initial position (the image's .bss: zero)
struct cTSCameraGenericControllerBehaviorTraits {
    static constexpr uint32_t kEventManagerCell = 0x10fb3b8; // 0xb46e10's cache
    static nGZEvent::cIConnectionManager *&EventManagerCell() { return ts2_rva_10fb3b8; }

    // 0xb49da0 (cdecl): the map, built on first use (its holder 0xb45510 runs 0xb45960 once: the base events, then this
    // with each camera event; the map itself a copy of the plain behaviour registry); a non-zero `id` stores `attribute`
    // under it. Our own map (the original's is the game global 0x10fb3a0). Not inlined: hooked.
    __declspec(noinline) static nGZEvent::cEventAttributeMap *__cdecl RegistryFor(uint32_t id,
                                                                                const nGZEvent::cEventAttribute *attribute);
    static void ResetRegistryForTest(); // tests only: the next use builds the registry again
    static nGZEvent::cEventAttributeMap *Registry();
};

// The camera events (records at 0x1079bac.. in the image; {id, name, 1, kind, 1 or 2, 4 or 0xc}).
namespace camevents {
inline constexpr nGZEvent::cEventAttribute kZoomIn = {0x9b65fb1f, "ZoomIn", 1, 0x7b256782, 1, 4};
inline constexpr nGZEvent::cEventAttribute kZoomOut = {0x7b65fb6b, "ZoomOut", 1, 0x7b256782, 1, 4};
inline constexpr nGZEvent::cEventAttribute kRotateLeft = {0xfcf566cd, "RotateLeft", 1, 0x7b256782, 1, 4};
inline constexpr nGZEvent::cEventAttribute kRotateRight = {0xbcf566d5, "RotateRight", 1, 0x7b256782, 1, 4};
inline constexpr nGZEvent::cEventAttribute kMoveTo = {0xbb661105, "MoveTo", 1, 0x7b5b330c, 1, 4};
inline constexpr nGZEvent::cEventAttribute kMoveToImmediateAndStopMotion = {0xbb661106, "MoveToImmediateAndStopMotion", 1,
                                                                            0x7b5b330c, 1, 4};
inline constexpr nGZEvent::cEventAttribute kMoveToRelative = {0x9b66110a, "MoveToRelative", 1, 0x7b5b330c, 1, 4};
inline constexpr nGZEvent::cEventAttribute kOrient = {0xccb772e6, "Orient", 1, 0x5b5b331a, 1, 4};
inline constexpr nGZEvent::cEventAttribute kOrientRelative = {0x2c851df7, "OrientRelative", 1, 0x5b5b331a, 1, 4};
inline constexpr nGZEvent::cEventAttribute kStartHeadingRelative = {0x8c8ea211, "StartHeadingRelative", 1, 0xbb22dd17, 1, 4};
inline constexpr nGZEvent::cEventAttribute kContHeadingRelative = {0x6c8fffa9, "ContHeadingRelative", 1, 0xbb22dd17, 1, 4};
inline constexpr nGZEvent::cEventAttribute kViewerUpdated = {0xeb0ec49a, "ViewerUpdated", 1, 0x7b256782, 2, 0xc};
} // namespace camevents

using cTSCameraGenericControllerBehavior =
    nGZEvent::cAbstractBehaviorTypeST<cGenericControllerV, cTSCameraGenericControllerBehaviorTraits>;

class cTSCameraGenericController : public virtual cTSCameraGenericControllerBehavior {
    using Behavior = cTSCameraGenericControllerBehavior;

public:
    static constexpr size_t kSize = 0x80;
    static constexpr uint32_t kIidBehavior = 0x3b253dc7;          // the behaviour type: the behaviour face, counted
    static constexpr uint32_t kIidBehaviorUncounted = 0xfb859324; // the behaviour face, NOT counted (0xa3bde0)
    static constexpr int kBehaviorOffset = 0x5c;   // the behaviour face's own bodies' `this`
    static constexpr int kGenericOffset = 0x64;    // the generic face's bodies' `this`
    static constexpr int kMessageOffset = 0x70;    // the message target face
    static constexpr int kTemplateOffset = 0x74;   // the template (the deleting destructor's `this`)
    static constexpr int kTemplateBodyOffset = 0x10; // the template's bodies' `this`, from the template
    // The message the generic slot 9 sends its listeners (the ViewerUpdated event).
    static constexpr uint32_t kViewerUpdated = 0xeb0ec49a;
    // The bindings slot 13 registers.
    static constexpr uint32_t kBindingId1 = 0x9c17e418;
    static constexpr uint32_t kBindingId2 = 0xbc17e41c;

    cTSCameraGenericController(); // 0xb4d290 (the most-derived flag on the stack, ret 4)
    cTSCameraGenericController(const cTSCameraGenericController &) = delete;
    cTSCameraGenericController &operator=(const cTSCameraGenericController &) = delete;
    ~cTSCameraGenericController() override; // inlined into 0xb4d480 (the deleting destructor, template slot 0)

    // ---- own slots (+0) ----
    virtual void SetPosition(const nGZCompGeom::Vec3 *position);       // 0: 0x411b70
    virtual void SetOrientation(const math::Quaternion *orientation);  // 1: 0xb4dad0
    virtual bool AddMessageId(uint32_t id);                            // 2: 0xb4d570 (8 bytes: the set's insert)

    // ---- cIGZUnknown (the behaviour face's QueryInterface 0xb4d880; the message face's thunk 0xb4d866) ----
    bool QueryInterface(uint32_t iid, void **out) override;

    // ---- cIAbstractBehavior ----
    // Slot 14 is the class's own (the template's body without the override is 0xb46c10). The behaviour face's other
    // slots stay the template's (inherited): the image reaches them through vtordisp thunks that also step from the
    // face to the template (`sub ecx, [ecx-4]; mov eax, [ecx-0x58]; add ecx, [eax+0x10]; add ecx, -0x48; jmp`; the slot
    // audit does not follow that form), so the thunks and their bodies are listed around this override:
    nGZEvent::cEventAttribute GetEventAttribute(uint32_t event) override; // 0xb4d5a0
    // Slot 4 through 0x2bcf59 -> shared_vf_1474a0 (`xor al, al; ret 0xc`): this class answers no query and asks no
    // listener (the template's OnQuery would ask them).
    bool OnQuery(uint32_t, uint32_t, void *) override { return false; }
    //   slot 3 OnEvent 0xb4d7bd -> 0xb480c0, slot 5 Notify 0xb4d931 -> 0xb4ab50, slot 6 Ask 0xb4d73f -> 0xb47ec0,
    //   slot 8 Connect 0xb4d675 -> 0xb46dd0, slot 9 Disconnect 0xb4d686 -> 0xb46f60 (all hooked, adapters below);
    //   slots 7 / 10 0xb4d8d8 -> 0x377e0, slot 11 IsActive 0xb4d82a -> 0xa3bdb0 (folded bodies, not hooked: ours are
    //   the template's SetAttribute / GetAttribute, IsActive; OnQuery above is folded too, not hooked).

    // ---- cIGZMessageTarget2 ----
    bool DoMessage(void *message) override; // 0x148260 through 0x2899ac (folded): true

    // ---- cITSCameraGenericController ----
    bool Init() override;                                          // 0x144910 (folded): true
    bool Shutdown() override;                                      // 0xb4db50
    void SetManager(cIGZUnknown *manager) override;                // 0xb4da80
    void SetName(const char *name) override;                       // 0xb4dac0 (9 bytes)
    void CopyParams(const void *source) override;                  // 0xb4d9d0
    void EnableMessages(bool enable, void *context) override;                  // 0xb4d950
    void UnidentifiedSlot6(uint32_t) override;                                 // 0x300a0 (folded): nothing
    void Reset() override;                                         // 0xb4d910
    void PlaceOnScene(nGZSceneGraph::cICompositionTreeNode *) override; // 0x300a0 (folded): nothing
    void Update(uint32_t ms, nGZSceneGraph::cIViewerRefNode *) override; // 0xb4dbb0
    bool SaveState(ifaces::cIGZOStream *) override;                // 0x148260 (folded): true
    bool LoadState(ifaces::cIGZIStream *) override;                // 0x148260 (folded): true
    const char *GetName() override;                                // 0x9e9520 (9 bytes)
    void RegisterBindings(cITSCameraBindingTable *table) override; // 0xb4d6b0
    nGZCompGeom::Vec3 GetPosition() override;                      // 0xb4db90
    math::Quaternion GetOrientation() override;                    // 0xb4d850
    bool HasParam(const char *name) override;                      // 0xb4d7e0
    bool GetParam(const char *name, uint32_t *value) override;     // 0xb4d760
    float FieldOfView() override;                                       // shared_vf_3b58e0 (folded): 0

    // 0xa3bde0's body (the template's QueryInterface, folded with other families' and left unhooked): 1 and the behaviour
    // type give the behaviour face counted, 0xfb859324 gives it uncounted.
    bool BehaviorQueryInterface(uint32_t iid, void **out);

    // The parameter map: crc32 of the lowercased name -> value, through the allocator service's heap.
    using ParamMap =
        std::map<uint32_t, uint32_t, std::less<uint32_t>, GZServiceAllocator<std::pair<const uint32_t, uint32_t>>>;
    // CopyParams' source: an object with a ParamMap at +0x9c (a derived controller; which one is not known).
    static constexpr size_t kSourceParamsOffset = 0x9c;

    // The name, a cRZString built and destroyed in place (its own constructor and destructor bodies).
    struct Name {
        union {
            cRZString s;
        };
        Name() { s.Construct(); }
        Name(const Name &) = delete;
        Name &operator=(const Name &) = delete;
        ~Name() { s.Destruct(); }
    };
    // The manager: counted, released at destruction.
    struct ManagerRef {
        cIGZUnknown *p = nullptr;
        ManagerRef() = default;
        ManagerRef(const ManagerRef &) = delete;
        ManagerRef &operator=(const ManagerRef &) = delete;
        ~ManagerRef()
        {
            if (p) p->Release();
        }
    };

    Name mName;                          // +0x08
    ManagerRef mManager;                 // +0x28
    nGZCompGeom::Vec3 mPosition;         // +0x2c
    math::Quaternion mOrientation;       // +0x38
    ParamMap mParams;                    // +0x48
    MessageIdSet mMessageIds;      // +0x50
};

// The RVA hooks' entry points (src/hook/tables/cTSCameraGenericController.cpp). Each takes the `this` the game's thunks
// deliver (the static positions above) and calls the body qualified (inlined).
struct cTSCameraGenericControllerAdapters {
    using Self = cTSCameraGenericController;
    using Behavior = cTSCameraGenericControllerBehavior;
    static Self *FromBehavior(void *face) { return reinterpret_cast<Self *>(static_cast<uint8_t *>(face) - Self::kBehaviorOffset); }
    static Self *FromGeneric(void *face) { return reinterpret_cast<Self *>(static_cast<uint8_t *>(face) - Self::kGenericOffset); }
    static Behavior *FromTemplateBody(void *face)
    {
        return reinterpret_cast<Behavior *>(static_cast<uint8_t *>(face) - Self::kTemplateBodyOffset);
    }

    // The template's slot 0 (+0x74): the deleting destructor (flag 1: free the 0x80 bytes).
    static void *__fastcall Delete(void *face, void *, uint32_t flags);                           // 0xb4d480
    // Own (+0).
    static void __fastcall SetOrientation(Self *self, void *, const math::Quaternion *orientation); // 0xb4dad0
    static bool __fastcall AddMessageId(Self *self, void *, uint32_t id);                           // 0xb4d570
    // The behaviour face's own bodies (+0x5c).
    static bool __fastcall QueryInterface(void *face, void *, uint32_t iid, void **out);            // 0xb4d880
    static nGZEvent::cEventAttribute *__fastcall GetEventAttribute(void *face, void *, nGZEvent::cEventAttribute *out,
                                                                   uint32_t event);                 // 0xb4d5a0
    // The template's bodies (template + 0x10).
    static uint32_t __fastcall Release(void *face, void *);                                         // 0xb49f70
    static void __fastcall OnEvent(void *face, void *, uint32_t type, uint32_t arg1, void *data, cIGZUnknown *arg3); // 0xb480c0
    static void __fastcall NotifyListeners(void *face, void *, uint32_t type, uint32_t arg1, void *data);       // 0xb4ab50
    static bool __fastcall AskListeners(void *face, void *, uint32_t type, uint32_t arg1, void *data);          // 0xb47ec0
    static void __fastcall Connect(void *face, void *, uint32_t event, cIGZUnknown *target, uint32_t targetEvent);    // 0xb46dd0
    static void __fastcall Disconnect(void *face, void *, uint32_t event, cIGZUnknown *target, uint32_t targetEvent); // 0xb46f60
    static uint32_t __fastcall GetEventCount(void *face, void *);                                   // 0xb49a40
    static nGZEvent::cAttributeIDRange *__fastcall GetEventIds(void *face, void *, nGZEvent::cAttributeIDRange *out); // 0xb46720
    static nGZEvent::cIConnectionManager *__cdecl GetEventManager();                                // 0xb46e10
    // 0xb45960 (thiscall, returns `self`): the base events, then the twelve camera events stored in the registry (the
    // holder 0xb45510 and the derived controllers' registry holders run it; `self` is their 0xe-byte holder, untouched).
    static void *__fastcall RegisterEvents(void *self, void *);
    // The generic face (+0x64).
    static bool __fastcall Shutdown(void *face, void *);                                            // 0xb4db50
    static void __fastcall SetManager(void *face, void *, cIGZUnknown *manager);                    // 0xb4da80
    static void __fastcall SetName(void *face, void *, const char *name);                           // 0xb4dac0
    static void __fastcall CopyParams(void *face, void *, const void *source);                      // 0xb4d9d0
    static void __fastcall EnableMessages(void *face, void *, bool enable, void *context);                         // 0xb4d950
    static void __fastcall Reset(void *face, void *);                                               // 0xb4d910
    static void __fastcall Update(void *face, void *, uint32_t ms, nGZSceneGraph::cIViewerRefNode *viewer); // 0xb4dbb0
    static void __fastcall RegisterBindings(void *face, void *, cITSCameraBindingTable *table);     // 0xb4d6b0
    static nGZCompGeom::Vec3 *__fastcall GetPosition(void *face, void *, nGZCompGeom::Vec3 *out);   // 0xb4db90
    static math::Quaternion *__fastcall GetOrientation(void *face, void *, math::Quaternion *out);  // 0xb4d850
    static bool __fastcall HasParam(void *face, void *, const char *name);                          // 0xb4d7e0
    static bool __fastcall GetParam(void *face, void *, const char *name, uint32_t *value);         // 0xb4d760
};

// 0xb4d290's hook: our constructor (`??0cTSCameraGenericController@@QAE@XZ`, thiscall with the most-derived flag on the
// stack), named for the linker by /alternatename in cTSCameraGenericController.cpp (a wrong decoration fails the link).
extern "C" const uint8_t L261123h_cTSCameraGenericController_Constructor;
inline const void *CameraGenericControllerConstructor() { return &L261123h_cTSCameraGenericController_Constructor; }
