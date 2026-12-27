#pragma once
// nTSSG::cCameraCameraManController (lane 261125b): the "camera man" (the class factory 0x35cf10, in cTSCommonCOMDirector's
// list; reached only through a cheat). A first-person camera (sg/cTSCameraSmoothFirstPersonController.h) flown over the lot
// or the neighbourhood: each update its eye is kept between a minimum and a maximum height over the ground under it (and
// under it a moment ago: four corner samples it cycles through), the velocity scaled by how high it flies. While it is
// tracking (a pick message hit the scene under the eye) it orbits that point instead of moving freely. When enabled it takes
// the pose of the camera that was active (when that is a Sims 1 controller) and remembers its name, which a hand-back
// message (0x0ca8d3f3, 0x8ca297e2) activates again; it also takes the UI's accelerator table 0x6a9362f7 while enabled.
//
// The image's class (RTTI) and ours:
//
//   class nTSSG::cCameraCameraManController : public cTSCameraSmoothFirstPersonController   (0x35c bytes)
//
//   +0x000 the own vtable 0xdbae58 (the first-person controller's 34 slots; 15 the deleting destructor 0x35c9c0; 16
//          SaveBookmark 0x35dad0, 17 RestoreBookmark 0x35da70 and 32 AdjustPoint 0x35cae0 overridden)
//   +0x008 the generic controller, +0x060 the message target face (the first-person controller's)
//   +0x2c8 the members (below) to +0x334
//   +0x334 vtordisp, +0x338 the behaviour face
//   +0x33c vtordisp, +0x340 the generic face
//   +0x348 vtordisp, +0x34c the message face (DoMessage(void *) 0x35cde0 through its thunk 0x35cdd3)
//   +0x350 the generic controller's template (the deleting destructor through 0x35c9ab)
//
// Bodies and their `this` (MSVC's rule, the image's too): own slots and the private members object + 0; the generic
// overrides +0x340; DoMessage(void *) +0x34c. The hooks' adapters subtract these offsets.
//
// The vtordisp thunks of the image (each steps from a face to its body; the compiler emits ours, not hook points): the
// generic face's Init 0x35d6fc, CopyParams 0x35dda3, EnableMessages 0x35db4e, Reset 0x35d9cf and Update 0x35e136;
// DoMessage(void *) 0x35cdd3 (falls into its body); the template's deleting destructor 0x35c9ab. Own slot 3 0x35d220 is a
// 5-byte jump into the first-person controller (not a hook point); slots 7 and 10 are shared_vf_377e0 (folded across
// classes, not hooked). The class id 0x35cf70 (6 bytes: 0x2ca27124) is not hooked by this lane.
#include "game/owned.h"
#include "sg/cTSCameraGenericController.h"
#include "sg/cTSCameraSmoothFirstPersonController.h"
#include "ts/CountedRef.h"

#include <cstddef>
#include <cstdint>

struct cCameraCameraManControllerAdapters;

TS2_OWNED_STATIC(nGZCompGeom::Vec3, 10d9c00); // the zero centre Reset starts from (.bss)

namespace nTSSG {

class cCameraCameraManController : public cTSCameraSmoothFirstPersonController {
    using FP = cTSCameraSmoothFirstPersonController;
    friend struct ::cCameraCameraManControllerAdapters;

public:
    static constexpr size_t kSize = 0x35c;
    static constexpr int kBehaviorOffset = 0x338;
    static constexpr int kGenericOffset = 0x340;
    static constexpr int kMessage2Offset = 0x34c;
    static constexpr int kTemplateOffset = 0x350;
    static constexpr uint32_t kClassId = 0x2ca27124; // 0x35cf70
    static constexpr int kCorners = 4;               // the ground samples around the eye
    // Init's message ids: hand the camera back to the one active before (DoMessage).
    static constexpr uint32_t kMessageHandBack = 0x0ca8d3f3, kMessageHandBack2 = 0x8ca297e2;
    // DoMessage: the picks (track the scene point under the eye) and the messages that stop the tracking.
    static constexpr uint32_t kMessagePick[4] = {0x2cebecbd, 0x2cebecc1, 0x2cebecc5, 0x2cebecc8};
    static constexpr uint32_t kMessageStopTracking[6] = {0x2ca299be, 0x4ca29940, 0x8ca29986,
                                                         0xaca299bc, 0xccc365bf, 0xecc365d1};
    // EnableMessages: the message it posts (data 1: 1 when disabled, 0 when enabled; data 2: 8).
    static constexpr uint32_t kMessageCameraMan = 0x6cc07514;
    // EnableMessages: the UI's accelerator table the camera man holds while enabled.
    static constexpr uint32_t kAcceleratorTable = 0x6a9362f7;
    // The game's mode (GetGameStateController's slot 5): the lot and the neighbourhood.
    static constexpr uint32_t kModeLot = 0x0bea28c2, kModeNeighborhood = 0xabea28c7;
    // Reset: the point the tracking starts from (a static Vec3 of the image, zero).
    static constexpr uint32_t kDefaultCentre = 0x10d9c00;

    cCameraCameraManController(); // 0x35c7e0 (the most-derived flag on the stack, ret 4)
    cCameraCameraManController(const cCameraCameraManController &) = delete;
    cCameraCameraManController &operator=(const cCameraCameraManController &) = delete;
    // Inlined into 0x35c9c0 (the deleting destructor: own slot 15, the template's through 0x35c9ab): the name, the
    // accelerator table, then the first-person controller's.
    // Not overrides: the behaviour face's slots 5-11 (0x35db37, 0x35ceed, 0x35d99c (7 and 10), 0x35cac8, 0x35cdbc,
    // 0x35d241) are vtordisp-ex thunks the compiler emits for the moved face, onto the same bodies as the first-person
    // controller's.
    ~cCameraCameraManController() override = default;

    // 0x35cf10 (cdecl): a new object, answered as the object itself (its own face, +0; null when the allocation fails).
    static nGZEvent::cIAbstractBehavior *__cdecl Create();

    // ---- own slots (+0) ----
    void SaveBookmark(uint32_t index) override;         // 16 0x35dad0
    void RestoreBookmark(uint32_t index) override;      // 17 0x35da70
    void AdjustPoint(nGZCompGeom::Vec3 *point) override; // 32 0x35cae0

    // ---- cIGZMessageTarget2 (+0x34c) ----
    bool DoMessage(void *message) override; // 0x35cde0 (ret 4)

    // ---- cITSCameraGenericController (+0x340) ----
    bool Init() override;                                                      // 0x35d710
    void CopyParams(const void *source) override;                              // 0x35ddb0
    void EnableMessages(bool enable, void *context) override;                  // 0x35db60
    void Reset() override;                                                     // 0x35d9e0
    void Update(uint32_t ms, nGZSceneGraph::cIViewerRefNode *viewer) override; // 0x35e140

private:
    // 0x35cf80 (thiscall, ret 8): the floor under a point. In the lot view it walks the world's floored levels at the
    // point's tile down from the lot view's level, keeping the lowest elevation in *height, and answers false anyway; in
    // the neighbourhood view, inside the terrain, *height is the terrain's height there or the water level, whichever is
    // higher, and true answered. False otherwise.
    bool GroundHeightAt(const nGZCompGeom::Vec3 *point, float *height);
    // 0x35d260 (thiscall, ret 0xc): the ground under (x, y): the floor or the scene straight down from 200 (-200 when
    // nothing), raised to half of each of the four corner samples in `cache`, of which one (cycled, mProbeCounter) is
    // measured again half a unit off (x, y). Clamped to [-200, 10000] in the neighbourhood view, [-200, 200] otherwise; 0
    // without a scene.
    float GroundHeightAround(float x, float y, float *cache);
    // 0x35d790 (thiscall, ret 4): the scene point straight ahead of the eye (along the orientation's y axis); false when
    // nothing is hit (or there is no scene).
    bool PickUnderEye(nGZCompGeom::Vec3 *point);
    // 0x35df00 (thiscall): when the manager's active controller is a Sims 1 controller, its eye, field of view and
    // orientation (pitch and heading) taken at once (current and target).
    void TakePoseFrom();
    // 0x35e330 (thiscall, ret 4; the time is not used): the tracking's step. The input scaled by the speed and the height
    // sets the velocity's target; the eye turned about mCentre by the velocity's current x and z (degrees) and looking
    // at it.
    void Drive(uint32_t ms);

public:
    fx::CountedRef<cIGZUnknown> mAccelerator;     // +0x2c8: the UI's accelerator table, held while enabled
    float mMinHeight;                             // +0x2cc: the eye's height over the ground (1 after Reset)
    float mMaxHeight;                             // +0x2d0 (100)
    nGZCompGeom::Vec3 mCentre;                    // +0x2d4: the tracked point
    bool mTracking;                               // +0x2e0
    float mSpeed;                                 // +0x2e4: the tracking's speed (10)
    uint32_t mTickLimit;                          // +0x2e8: the longest update step, in ms (50)
    float mConstraintWidth;                       // +0x2ec: AdjustPoint's margin inside the lot or terrain (0)
    uint32_t mProbeCounter = 0;                   // +0x2f0: the next corner sample (low two bits)
    float mCacheA[kCorners];                      // +0x2f4: the eye's corner samples
    float mCacheB[kCorners];                      // +0x304: the target's
    cTSCameraGenericController::Name mControllerName; // +0x314: the controller to hand back to
};

} // namespace nTSSG

// The RVA hooks' entry points (src/hook/tables/cCameraCameraManController.cpp). Each takes the `this` the game's thunks
// deliver (the static positions above) and calls the body qualified (inlined).
struct cCameraCameraManControllerAdapters {
    using Self = nTSSG::cCameraCameraManController;
    static Self *At(void *face, int offset) { return reinterpret_cast<Self *>(static_cast<uint8_t *>(face) - offset); }

    static void *__fastcall Delete(Self *self, void *, uint32_t flags); // 0x35c9c0 (+0; flag 1 frees the 0x35c bytes)
    // Own (+0).
    static void __fastcall SaveBookmark(Self *self, void *, uint32_t index);                      // 0x35dad0
    static void __fastcall RestoreBookmark(Self *self, void *, uint32_t index);                   // 0x35da70
    static void __fastcall AdjustPoint(Self *self, void *, nGZCompGeom::Vec3 *point);             // 0x35cae0
    static bool __fastcall GroundHeightAt(Self *self, void *, const nGZCompGeom::Vec3 *point, float *height); // 0x35cf80
    static float __fastcall GroundHeightAround(Self *self, void *, float x, float y, float *cache); // 0x35d260
    static bool __fastcall PickUnderEye(Self *self, void *, nGZCompGeom::Vec3 *point);            // 0x35d790
    static void __fastcall TakePoseFrom(Self *self, void *);                                      // 0x35df00
    static void __fastcall Drive(Self *self, void *, uint32_t ms);                                // 0x35e330
    // The message face (+0x34c).
    static bool __fastcall DoMessage2(void *face, void *, void *message); // 0x35cde0
    // The generic face (+0x340).
    static bool __fastcall Init(void *face, void *);                                       // 0x35d710
    static void __fastcall CopyParams(void *face, void *, const void *source);             // 0x35ddb0
    static void __fastcall EnableMessages(void *face, void *, bool enable, void *context); // 0x35db60
    static void __fastcall Reset(void *face, void *);                                      // 0x35d9e0
    static void __fastcall Update(void *face, void *, uint32_t ms, nGZSceneGraph::cIViewerRefNode *viewer); // 0x35e140
};

// 0x35c7e0's hook: our constructor (`??0cCameraCameraManController@nTSSG@@QAE@XZ`, thiscall with the most-derived flag
// on the stack), named for the linker by /alternatename in cCameraCameraManController.cpp.
extern "C" const uint8_t L261125b_nTSSG_cCameraCameraManController_Constructor;
inline const void *CameraCameraManControllerConstructor()
{
    return &L261125b_nTSSG_cCameraCameraManController_Constructor;
}
