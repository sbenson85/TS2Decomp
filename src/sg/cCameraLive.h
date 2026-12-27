#pragma once
// nTSSG::cCameraLive (lane 261124o): the live-mode camera of a lot (the class factory 0x358b00, in cTSCommonCOMDirector's
// list). A Sims 1 style camera (sg/cTSCameraSmoothSims1Controller.h) that keeps its point inside the lot's bounds and,
// with the settings' liveCameraConstraints on, lifts the point to the floors around it (SampleFloorHeight: a ray down,
// four corner samples in turn, and the highest floor of the tiles within a radius); it follows the active lot's level,
// hands over to the neighbourhood / camera-man controllers on 0x0ca8d3f3, and maps the build-mode level keys onto the
// Sims 1 rotation events while the lot's level view is off.
//
// The image's class (RTTI) and ours:
//
//   class nTSSG::cCameraLive : public cTSCameraSmoothSims1Controller   (0x4d0 bytes)
//
//   +0x000 the class's own vtable 0xdba6fc (the Sims 1 controller's 14 own slots: 3, 6, 7 and 12 overridden), +0x004 the
//          vbptr (vbtable 0xdba874)
//   +0x058 the message target face (vtable 0xdba738: QueryInterface 0x359490, then the Sims 1 controller's AddRef,
//          Release and DoMessage)
//   +0x448..0x49c the members below
//   +0x49c vtordisp, +0x4a0 the behaviour face (vtable 0xdba74c)
//   +0x4a4 vtordisp, +0x4a8 the generic face (vtable 0xdba78c), its vbptr +0x4ac (0xdba88c)
//   +0x4b0 vtordisp, +0x4b4 the message face (vtable 0xdba7dc: DoMessage(void *) 0x358870)
//   +0x4b8 the template's vtable 0xdba7f0 (the deleting destructor 0x358520, delete 0x4d0), its vbptr +0x4bc
//          (0xdba894), the count +0x4c0
//   +0x4c4 vtordisp, +0x4c8 the settings face (vtable 0xdba7f8), its vbptr +0x4cc (0xdba8a4)
//
// Bodies and their `this` (MSVC's rule, the image's too): own slots object + 0; QueryInterface the message target face
// (+0x58); OnQuery the behaviour face (+0x4a0); the generic overrides +0x4a8; DoMessage(void *) +0x4b4; the deleting
// destructor +0x4b8. The hooks' adapters subtract these offsets.
//
// The vtordisp thunks of the image (each steps from a face to its body; the compiler emits ours, not hook points):
//   QueryInterface 0x359466 / 0x359474; the behaviour face's template slots 0x358b8f (3), 0x35963d (5), 0x358ae8 (6),
//   0x3594d3 (7 and 10), 0x3585a6 (8), 0x358850 (9), 0x358c3f (11); OnQuery 0x358ba6; the generic face's Init 0x3592bc,
//   Shutdown 0x359f99, CopyParams 0x359ca6, EnableMessages 0x359654, Reset 0x359515, PlaceOnScene 0x359366, Update
//   0x35a026, RegisterBindings 0x358a46 (shared_vf_358a46: the build and neighbourhood cameras' tables hold it too);
//   DoMessage(void *) 0x358867.
#include "sg/cTSCameraSmoothSims1Controller.h"

#include <cstddef>
#include <cstdint>
#include <set>
#include "rz/MessageIdSet.h"

namespace nTSSG {

// 0x358a50, the body the live, neighbourhood and build cameras' RegisterBindings share (shared_vf_358a46 steps to it
// from each class's generic face): the wheel's two phases under each of the eight modifier sets mapped to the zoom
// events. Each class's RegisterBindings calls it.
void MapWheelToZoomEvents(cITSCameraBindingTable *table);

// 0x359490, the body the live and neighbourhood cameras' QueryInterface share (both message target tables, 0xdba738 and
// 0xdbaafc, hold it; it reads the faces through the object's vbtable, so it serves either layout): 0x452294aa answers
// the message face (null for a null object; `out` written unchecked) counted on the template, else the Sims 1
// controller's answer. Each class's QueryInterface calls it.
bool QueryMessageFace(cTSCameraSmoothSims1Controller *self, uint32_t iid, void **out);

class cCameraLive : public cTSCameraSmoothSims1Controller {
    using Sims1 = cTSCameraSmoothSims1Controller;

public:
    static constexpr size_t kSize = 0x4d0;
    static constexpr int kMessageTargetOffset = 0x58;
    static constexpr int kBehaviorOffset = 0x4a0;
    static constexpr int kGenericOffset = 0x4a8;
    static constexpr int kMessage2Offset = 0x4b4;
    static constexpr int kTemplateOffset = 0x4b8;
    static constexpr int kSettingsOffset = 0x4c8;
    static constexpr int kCacheSize = 4; // the corner samples (SampleFloorHeight takes one in turn)

    // The messages the camera registers for besides the Sims 1 controller's (the constructor's set, in its order; the
    // message face's DoMessage answers them).
    static constexpr uint32_t kMessageZoomOnEntry = 0xedd1b554; // data 1 (when given): zoom in on entering a lot
    static constexpr uint32_t kMessageEnteringLot = 0x000000b3; // a lot is being entered
    static constexpr uint32_t kMessageEnteredLot = 0x4c8e7905;  // done entering
    static constexpr uint32_t kMessageUnused = 0xece20be8;      // data 1 read, nothing kept
    static constexpr uint32_t kMessageHandOver = 0x0ca8d3f3;    // Init's own message id: the camera-man controllers
    // The Sims 1 controller's rotation keys, which the live camera swaps while the lot's level view is off.
    static constexpr uint32_t kMessageRotateLeft = 0x0ca29915, kMessageRotateRight = 0x4ca2991e;
    static constexpr uint32_t kEventRotateA = 0xfcf566cd, kEventRotateB = 0xbcf566d5;

    cCameraLive(); // 0x3582a0 (the most-derived flag on the stack, ret 4)
    cCameraLive(const cCameraLive &) = delete;
    cCameraLive &operator=(const cCameraLive &) = delete;
    ~cCameraLive() override; // inlined into 0x358520 (the deleting destructor): the set, then the Sims 1 controller

    // 0x358b00 (cdecl): a new object, answered as its message face (+0x4b4; null when the allocation fails).
    static cIGZMessageTarget2 *__cdecl Create();

    // ---- own slots (+0) ----
    // 3 0x359ac0 (ret 4): the point kept `constraint width` inside the lot's bounds (x, then y), then the Sims 1
    // controller's SetTargetPoint.
    void SetTargetPoint(const nGZCompGeom::Vec3 *point) override;
    // 6 0x3595e0: the Sims 1 controller's CaptureBookmark (index 0-6), then the build-mode level and its view (the lot
    // view's slots 26 / 28) saved into the bookmark's two words when it is valid (-1 without a lot view).
    void CaptureBookmark(uint32_t index) override;
    // 7 0x359590: the Sims 1 controller's RestoreBookmark (index 0-6), then the two words put back (slots 27 / 29) when
    // the bookmark is valid, there is a lot view and both are not negative.
    void RestoreBookmark(uint32_t index) override;
    // 12 0x3585c0: with the constraints on, the point's height set from the floors under it (scaled by how far the zoom
    // is out), then raised so the near-clip point in front of the eye stays above the floors there.
    void UnidentifiedSlot12() override;

    // ---- cIGZUnknown (+0x58) ----
    // 0x359490 (shared, QueryMessageFace above): 0x452294aa answers the message face, else the Sims 1 controller's.
    bool QueryInterface(uint32_t iid, void **out) override;

    // ---- cIAbstractBehavior (+0x4a0) ----
    // 0x358bb0 (ret 0xc): the two rotation events swapped while the lot view's slot 35 is off, then the Sims 1
    // controller's OnQuery.
    bool OnQuery(uint32_t type, uint32_t arg1, void *data) override;
    // The face's other slots stay the template's (inherited): this class's vtordisp thunks (`sub ecx, [ecx-4]; mov eax,
    // [ecx-0x49c]; add ecx, [eax+0x10]; add ecx, -0x48c`) reach the Sims 1 face's bodies: slot 3 0x358b8f -> 0xb480c0,
    // 5 0x35963d -> 0xb4ab50, 6 0x358ae8 -> 0xb47ec0, 7 / 10 0x3594d3 -> 0x377e0, 8 0x3585a6 -> 0xb46dd0, 9 0x358850 ->
    // 0xb46f60, 11 0x358c3f -> 0xa3bdb0.

    // ---- cIGZMessageTarget2 (+0x4b4) ----
    bool DoMessage(void *message) override; // 0x358870 (ret 4)

    // ---- cITSCameraGenericController (+0x4a8) ----
    bool Init() override;                                     // 0x3592d0
    bool Shutdown() override;                                 // 0x359fb0
    void CopyParams(const void *source) override;             // 0x359cb0
    void EnableMessages(bool enable, void *context) override; // 0x359660
    void Reset() override;                                    // 0x359520
    void PlaceOnScene(nGZSceneGraph::cICompositionTreeNode *node) override;       // 0x359370
    void Update(uint32_t ms, nGZSceneGraph::cIViewerRefNode *viewer) override;    // 0x35a030
    // 0x358a50 (reached through shared_vf_358a46, the build and neighbourhood cameras' too; `this` unread; the Sims 1
    // controller's own RegisterBindings is not called): the mouse wheel's two phases under each of the eight modifier
    // sets mapped to the zoom events StartZoomMovement 0xbc17e412 (phase 1) and ContinueZoomMovement 0x9c17e415
    // (phase 2), a notch's scale.
    void RegisterBindings(cITSCameraBindingTable *table) override;

    // 0x358c60 (thiscall, ret 0xc): the floor height at (x, y): the scene's ray down from 200, raised to the corner
    // sample taken this time (in `cache`, one of four in turn) and the others (each times the ratio), clamped, then
    // raised to the highest floor of the world's tiles within the sample range (faded beyond the inner range).
    __declspec(noinline) float SampleFloorHeight(float x, float y, float *cache);

    uint32_t mSampleCounter;       // +0x448: the corner SampleFloorHeight takes next (the low two bits)
    float mCornerOffset;           // +0x44c: cornersampleoffset (0.5)
    float mCornerRatio;            // +0x450: cornersampleratio (0.5)
    float mFloorRange;             // +0x454: floorheightsamplerange (6), in tiles
    float mFloorInnerRange;        // +0x458: floorheightsampleinnerrange (2)
    float mCacheA[kCacheSize];     // +0x45c: the corner samples at the point (-200: none)
    float mCacheB[kCacheSize];     // +0x46c: the corner samples in front of the eye
    uint32_t mUnused47c;           // +0x47c: not read or written by the class
    MessageIdSet mLiveMessageIds; // +0x480: registered with the message face at Init, removed at Shutdown
    bool mEnteringLot;             // +0x488: between messages 0xb3 and 0x4c8e7905
    bool mConstraints;             // +0x489: the settings' liveCameraConstraints (EnableMessages)
    float mPivotHeight;            // +0x48c: pivotheightabovefloor (Reset: 1.2; the constructor leaves it)
    float mConstraintWidth;        // +0x490: constraintwidth (0)
    float mDefaultPitch;           // +0x494: defaultcamerapitch (0.15)
    bool mZoomOnEntry;             // +0x498: message 0xedd1b554's data
};

} // namespace nTSSG

// The RVA hooks' entry points (src/hook/tables/cCameraLive.cpp). Each takes the `this` the game's thunks deliver (the
// static positions above) and calls the body qualified (inlined).
struct cCameraLiveAdapters {
    using Self = nTSSG::cCameraLive;
    static Self *At(void *face, int offset) { return reinterpret_cast<Self *>(static_cast<uint8_t *>(face) - offset); }

    // The template's slot 0 (+0x4b8): the deleting destructor (flag 1: free the 0x4d0 bytes).
    static void *__fastcall Delete(void *face, void *, uint32_t flags); // 0x358520
    // Own (+0).
    static void __fastcall SetTargetPoint(Self *self, void *, const nGZCompGeom::Vec3 *point); // 0x359ac0
    static void __fastcall CaptureBookmark(Self *self, void *, uint32_t index);                 // 0x3595e0
    static void __fastcall RestoreBookmark(Self *self, void *, uint32_t index);                 // 0x359590
    static void __fastcall UnidentifiedSlot12(Self *self, void *);                                       // 0x3585c0
    static float __fastcall SampleFloorHeight(Self *self, void *, float x, float y, float *cache); // 0x358c60
    // The message target face (+0x58 in the live and neighbourhood cameras alike: the Sims 1 controller's
    // cIGZMessageTarget base): the shared body, for either class.
    static bool __fastcall QueryInterface(void *face, void *, uint32_t iid, void **out); // 0x359490
    // The behaviour face (+0x4a0).
    static bool __fastcall OnQuery(void *face, void *, uint32_t type, uint32_t arg1, void *data); // 0x358bb0
    // The message face (+0x4b4).
    static bool __fastcall DoMessage2(void *face, void *, void *message); // 0x358870
    // The generic face (+0x4a8).
    static bool __fastcall Init(void *face, void *);                                       // 0x3592d0
    static bool __fastcall Shutdown(void *face, void *);                                   // 0x359fb0
    static void __fastcall CopyParams(void *face, void *, const void *source);             // 0x359cb0
    static void __fastcall EnableMessages(void *face, void *, bool enable, void *context); // 0x359660
    static void __fastcall Reset(void *face, void *);                                      // 0x359520
    static void __fastcall PlaceOnScene(void *face, void *, nGZSceneGraph::cICompositionTreeNode *node); // 0x359370
    static void __fastcall Update(void *face, void *, uint32_t ms, nGZSceneGraph::cIViewerRefNode *viewer); // 0x35a030
    // The generic face of the live, build or neighbourhood camera (shared_vf_358a46 steps there; `this` unread).
    static void __fastcall RegisterBindings(void *face, void *, cITSCameraBindingTable *table); // 0x358a50
};

// 0x3582a0's hook: our constructor (`??0cCameraLive@nTSSG@@QAE@XZ`, thiscall with the most-derived flag on the stack),
// named for the linker by /alternatename in cCameraLive.cpp.
extern "C" const uint8_t L261124o_nTSSG_cCameraLive_Constructor;
inline const void *CameraLiveConstructor() { return &L261124o_nTSSG_cCameraLive_Constructor; }
