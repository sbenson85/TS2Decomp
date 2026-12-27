#pragma once
// nTSSG::cCameraFirstPersonController (lane 261125b): the first-person camera the game registers (the class factory
// 0x35c0c0, in cTSCommonCOMDirector's list). The walk-through camera (sg/cTSCameraSmoothFirstPersonController.h) that,
// while there is an active object (the object table's slot 39: the selected sim), looks out of its head: each update the
// eye is aimed at the head joint's world transform (the joint tagged "head", name CRC 0x42cd1793), the mouse look on top.
// The camera man's hand-over messages (0x0ca8d3f3, 0x8ca297e2) give the camera back to the lot ("Live") or neighbourhood
// camera, by the game's mode.
//
// The image's class (RTTI) and ours:
//
//   class nTSSG::cCameraFirstPersonController : public cTSCameraSmoothFirstPersonController   (0x2f8 bytes)
//
//   +0x000 the own vtable 0xdbac8c (the first-person controller's 34 slots; 15 the deleting destructor 0x35bf20, 21
//          ApplyToViewer 0x35c7d0 overridden)
//   +0x008 the generic controller (vtable 0xdbad18), +0x060 the message target face (vtable 0xdbad28: the first-person
//          controller's)
//   +0x2c8 mScene, +0x2cc mNode (below)
//   +0x2d0 vtordisp, +0x2d4 the behaviour face (vtable 0xdbad3c)
//   +0x2d8 vtordisp, +0x2dc the generic face (vtable 0xdbad7c)
//   +0x2e4 vtordisp, +0x2e8 the message face (vtable 0xdbadcc: DoMessage(void *) 0x35c020 through its thunk 0x35c013)
//   +0x2ec the generic controller's template (vtable 0xdbade0: the deleting destructor through 0x35bf12)
//
// Bodies and their `this` (MSVC's rule, the image's too): own slots object + 0; the generic overrides +0x2dc;
// DoMessage(void *) +0x2e8. The hooks' adapters subtract these offsets. FindHead 0x35c140 is a member of its own (thiscall,
// object + 0), called by EnableMessages and Update only.
//
// The vtordisp thunks of the image (each steps from a face to its body; the compiler emits ours, not hook points): the
// generic face's Init 0x35c475, EnableMessages 0x35c5c4, Reset 0x35c55f and Update 0x35c6d6; DoMessage(void *) 0x35c013
// (falls into its body); the template's deleting destructor 0x35bf12. The other thunks of the class's tables step to the
// first-person controller's bodies.
#include "game/owned.h"
#include "sg/SGNodeInterfaces.h" // cITransformNode
#include "sg/cTSCameraSmoothFirstPersonController.h"
#include "ts/CountedRef.h"

#include <cstddef>
#include <cstdint>

TS2_OWNED_STATIC(math::Quaternion, 10d9bbc); // head-to-camera rotation (src/app/StaticInitH5.cpp slot 193)

struct cCameraFirstPersonControllerAdapters;

namespace nTSSG {

class cCameraFirstPersonController : public cTSCameraSmoothFirstPersonController {
    using FP = cTSCameraSmoothFirstPersonController;
    friend struct ::cCameraFirstPersonControllerAdapters;

public:
    static constexpr size_t kSize = 0x2f8;
    static constexpr int kBehaviorOffset = 0x2d4;
    static constexpr int kGenericOffset = 0x2dc;
    static constexpr int kMessage2Offset = 0x2e8;
    static constexpr int kTemplateOffset = 0x2ec;
    // Init's message ids: the camera man hands the camera back (DoMessage).
    static constexpr uint32_t kMessageHandBack = 0x0ca8d3f3, kMessageHandBack2 = 0x8ca297e2;
    // The game's mode (GetGameStateController's slot 5) DoMessage reads: the lot and the neighbourhood.
    static constexpr uint32_t kModeLot = 0x0bea28c2, kModeNeighborhood = 0xabea28c7;
    // FindHead: the kind and interface the active object keeps its scene node under, the joint's interface and its
    // name's CRC ("head").
    static constexpr uint32_t kObjectNodeKind = 0xfa1c39f7, kHeadJointNameCrc = 0x42cd1793;
    // FindHead: the rotation from the head joint's axes to the camera's (built at startup by the static initialiser
    // 0x1395b0, src/app/StaticInitH5.cpp; tentative name).
    static constexpr uint32_t kHeadToCameraRotation = 0x10d9bbc;
    static const math::Quaternion &HeadToCameraRotation() { return ts2_rva_10d9bbc; }

    cCameraFirstPersonController(); // 0x35bdd0 (the most-derived flag on the stack, ret 4)
    cCameraFirstPersonController(const cCameraFirstPersonController &) = delete;
    cCameraFirstPersonController &operator=(const cCameraFirstPersonController &) = delete;
    // Inlined into 0x35bf20 (the deleting destructor: own slot 15, the template's through 0x35bf12): the members (the node
    // first), then the first-person controller's.
    // Not overrides: the behaviour face's slots 5-11 (0x35c5ad, 0x35c0a7, 0x35c524, 0x35bfe5, 0x35bffc, 0x35c45e) are
    // vtordisp-ex thunks the compiler emits for the moved face, onto the same bodies as the first-person controller's.
    ~cCameraFirstPersonController() override = default;

    // 0x35c0c0 (cdecl): a new object, answered as the object itself (its own face, +0; null when the allocation fails).
    static nGZEvent::cIAbstractBehavior *__cdecl Create();

    // ---- own slots (+0) ----
    // 21 0x35c7d0 (a 5-byte jump): the first-person controller's.
    void ApplyToViewer(nGZSceneGraph::cIViewerRefNode *viewer) override;

    // ---- cIGZMessageTarget2 (+0x2e8) ----
    bool DoMessage(void *message) override; // 0x35c020 (ret 4)

    // ---- cITSCameraGenericController (+0x2dc) ----
    bool Init() override;                                                      // 0x35c480
    void EnableMessages(bool enable, void *context) override;                  // 0x35c5d0
    void Reset() override;                                                     // 0x35c570
    void Update(uint32_t ms, nGZSceneGraph::cIViewerRefNode *viewer) override; // 0x35c6e0

private:
    // 0x35c140 (thiscall, ret 8): the head of the active object. The object table's active object is kept (mScene); when
    // it changed, the joint is looked up again in its scene node's tree (mNode). With a joint, its world translation and
    // its world rotation turned to the camera's axes (through Euler angles) are written and true answered; otherwise
    // nothing is written.
    bool FindHead(nGZCompGeom::Vec3 *point, math::Quaternion *rotation);

    fx::CountedRef<cIGZUnknown> mScene;                   // +0x2c8: the active object FindHead last saw
    fx::CountedRef<nGZSceneGraph::cITransformNode> mNode; // +0x2cc: its head joint (null: none found)
};

} // namespace nTSSG

// The RVA hooks' entry points (src/hook/tables/cCameraFirstPersonController.cpp). Each takes the `this` the game's thunks
// deliver (the static positions above) and calls the body qualified (inlined).
struct cCameraFirstPersonControllerAdapters {
    using Self = nTSSG::cCameraFirstPersonController;
    static Self *At(void *face, int offset) { return reinterpret_cast<Self *>(static_cast<uint8_t *>(face) - offset); }

    static void *__fastcall Delete(Self *self, void *, uint32_t flags); // 0x35bf20 (+0; flag 1 frees the 0x2f8 bytes)
    // Own (+0).
    static void __fastcall ApplyToViewer(Self *self, void *, nGZSceneGraph::cIViewerRefNode *viewer); // 0x35c7d0
    static bool __fastcall FindHead(Self *self, void *, nGZCompGeom::Vec3 *point, math::Quaternion *rotation); // 0x35c140
    // The message face (+0x2e8).
    static bool __fastcall DoMessage2(void *face, void *, void *message); // 0x35c020
    // The generic face (+0x2dc).
    static bool __fastcall Init(void *face, void *);                                       // 0x35c480
    static void __fastcall EnableMessages(void *face, void *, bool enable, void *context); // 0x35c5d0
    static void __fastcall Reset(void *face, void *);                                      // 0x35c570
    static void __fastcall Update(void *face, void *, uint32_t ms, nGZSceneGraph::cIViewerRefNode *viewer); // 0x35c6e0
};

// 0x35bdd0's hook: our constructor (`??0cCameraFirstPersonController@nTSSG@@QAE@XZ`, thiscall with the most-derived flag
// on the stack), named for the linker by /alternatename in cCameraFirstPersonController.cpp.
extern "C" const uint8_t L261125b_nTSSG_cCameraFirstPersonController_Constructor;
inline const void *CameraFirstPersonControllerConstructor()
{
    return &L261125b_nTSSG_cCameraFirstPersonController_Constructor;
}
