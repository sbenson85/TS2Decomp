#pragma once
// nTSSG::cCameraCreateASimController (lane 261125b): Create-a-Sim's camera (the class factory 0x35ebc0, in
// cTSCommonCOMDirector's list). A first-person camera (sg/cTSCameraSmoothFirstPersonController.h) that looks at the Sim
// from a pose the game sets by query (0xbb661105 the position, 0xccb772e6 the orientation) and orbits it at a zoom
// distance, a heading and an elevation. The wheel and the keyboard zoom it between a minimum and a maximum (through a
// smoothed value). When it is enabled while another Create-a-Sim camera was active, it blends from that camera's pose to
// its own (a smoothstep of mBlend, advanced each update at a speed over the distance between the two poses); the other
// camera is put on its own pose at once.
//
// The image's class (RTTI) and ours:
//
//   class nTSSG::cCameraCreateASimController : public cTSCameraSmoothFirstPersonController   (0x394 bytes)
//
//   +0x000 the own vtable 0xdbaff4 (the first-person controller's 34 slots; 0 QueryInterface 0x35f580, 3 OnEvent, 4 OnQuery
//          0x35ec70, 15 the deleting destructor 0x35e900, 18 StepTranslation 0x360240, 19 StepOrientation 0x360270
//          overridden)
//   +0x008 the generic controller, +0x060 the message target face (the first-person controller's)
//   +0x2c8 the members (below) to +0x36c
//   +0x36c vtordisp, +0x370 the behaviour face
//   +0x374 vtordisp, +0x378 the generic face
//   +0x380 vtordisp, +0x384 the message face (DoMessage(void *) 0x35e9b0 through its thunk 0x35e9a7)
//   +0x388 the generic controller's template (the deleting destructor through 0x35e8ee)
//
// Bodies and their `this` (MSVC's rule, the image's too): own slots and the private members object + 0; the generic
// overrides +0x378; DoMessage(void *) +0x384. The hooks' adapters subtract these offsets.
//
// The vtordisp thunks of the image (each steps from a face to its body; the compiler emits ours, not hook points): the
// generic face's Init 0x35f163, CopyParams 0x35fa58 (falls into 0x35fa60), EnableMessages 0x35f73b, Reset 0x35f5fd,
// Update 0x35ff5f, RegisterBindings 0x35eaeb, GetPosition 0x35fcfb, GetOrientation 0x35f542 (falls into 0x35f550) and
// slot 18 0x35ead0 (onto the adjustor 0x35eae0 into BlendFov 0x35f1e0); DoMessage(void *) 0x35e9a7 (falls into its body);
// the template's deleting destructor 0x35e8ee. Own slots 1-3 (0x35e950, 0x35f5f0, 0x35ec50) are 5-byte jump stubs (not
// hook points): AddRef and Release into the first-person controller's, OnEvent into the template's (an override: the
// first-person controller's own OnEvent 0xb4eca0 is skipped); slots 7 and 10 are shared_vf_377e0 (folded across classes, not hooked);
// the generic face's slots 6 and 8 reach shared_vf_300a0. The class id 0x35ec20 (6 bytes) is not hooked by this lane.
#include "misc/Quaternion.h"
#include "sg/cTSCameraGenericController.h"
#include "sg/cTSCameraSmoothFirstPersonController.h"
#include "sg/cTSCameraSmoothValue.h"

#include <cstddef>
#include <cstdint>

struct cCameraCreateASimControllerAdapters;

namespace nTSSG {

class cCameraCreateASimController : public cTSCameraSmoothFirstPersonController {
    using FP = cTSCameraSmoothFirstPersonController;
    friend struct ::cCameraCreateASimControllerAdapters;

public:
    static constexpr size_t kSize = 0x394;
    static constexpr int kBehaviorOffset = 0x370;
    static constexpr int kGenericOffset = 0x378;
    static constexpr int kMessage2Offset = 0x384;
    static constexpr int kTemplateOffset = 0x388;
    static constexpr uint32_t kIid = 0xacb8f358; // QueryInterface answers the object itself (+0)
    // OnQuery: the wheel's position (taken), the wheel moved (zoom by the difference), the Sim's position and
    // orientation (the pose to look from).
    static constexpr uint32_t kQueryWheelStart = 0xbc17e412, kQueryWheelMove = 0x9c17e415;
    static constexpr uint32_t kQueryPosition = 0xbb661105, kQueryOrientation = 0xccb772e6;
    // Init's message ids (DoMessage): the keyboard zooms one step in or out, starts zooming in or out, stops.
    static constexpr uint32_t kMessageZoomInStep = 0xcca298c4, kMessageZoomOutStep = 0x2ca298e9;
    static constexpr uint32_t kMessageZoomIn = 0x6d41f7ab, kMessageZoomOut = 0xad41f8d8;
    static constexpr uint32_t kMessageZoomStop = 0xed409660, kMessageZoomStop2 = 0xed40965a;
    // OnQuery's window service (the framework's 0xa417445e, iid 0x5a4): its slot 3 the window, whose slots 49 and 50
    // are its width and height.
    static constexpr uint32_t kWindowServiceId = 0xa417445e, kWindowServiceIid = 0x5a4;
    static constexpr float kDefaultFov = 0.5235988f; // 30 degrees (0x3f060a92)

    cCameraCreateASimController(); // 0x35e670 (the most-derived flag on the stack, ret 4)
    cCameraCreateASimController(const cCameraCreateASimController &) = delete;
    cCameraCreateASimController &operator=(const cCameraCreateASimController &) = delete;
    // Inlined into 0x35e900 (the deleting destructor: own slot 15, the template's through 0x35e8ee): nothing of its own,
    // then the first-person controller's.
    // Not overrides: the behaviour face's slots 5-11 (0x35f724, 0x35eba8, 0x35f5b5 (7 and 10), 0x35e979, 0x35e990,
    // 0x35f14c) are vtordisp-ex thunks the compiler emits for the moved face, onto the first-person controller's bodies.
    ~cCameraCreateASimController() override = default;

    // 0x35ebc0 (cdecl): a new object, answered as the object itself (its own face, +0; null when the allocation fails).
    static nGZEvent::cIAbstractBehavior *__cdecl Create();

    // ---- own slots (+0) ----
    bool QueryInterface(uint32_t iid, void **out) override;          // 0 0x35f580
    // 3 0x35ec50 (a jump stub into the template's 0xb4ec50): the template's connection sync only, so Create-a-Sim's
    // camera skips the first-person controller's canvas and mouse-look handling.
    void OnEvent(uint32_t type, uint32_t arg1, void *data, cIGZUnknown *arg3) override;
    bool OnQuery(uint32_t type, uint32_t arg1, void *data) override; // 4 0x35ec70
    void StepTranslation(uint32_t ms) override;                      // 18 0x360240 (the time is not used)
    void StepOrientation(uint32_t ms) override;                      // 19 0x360270 (the time is not used)

    // ---- cIGZMessageTarget2 (+0x384) ----
    bool DoMessage(void *message) override; // 0x35e9b0 (ret 4)

    // ---- cITSCameraGenericController (+0x378) ----
    bool Init() override;                                                      // 0x35f170
    void CopyParams(const void *source) override;                              // 0x35fa60
    void EnableMessages(bool enable, void *context) override;                  // 0x35f750
    void Reset() override;                                                     // 0x35f610
    void Update(uint32_t ms, nGZSceneGraph::cIViewerRefNode *viewer) override; // 0x35ff70
    void RegisterBindings(cITSCameraBindingTable *table) override;             // 0x35eb00
    nGZCompGeom::Vec3 GetPosition() override;                                  // 0x35fd10
    math::Quaternion GetOrientation() override;                                // 0x35f550
    float FieldOfView() override { return BlendFov(); }                             // 0x35ead0 -> 0x35eae0 -> 0x35f1e0

private:
    // The blend (object + 0, thiscall; the floats returned on the x87 stack). Each value from its "from" to its own by
    // the smoothstep of mBlend.
    float Smoothstep() const;               // (3 - 2b) b^2, inlined into each
    float BlendFov();                       // 0x35f1e0
    float BlendZoom();                      // 0x35f410: the smoothed zoom itself once the blend is done
    float BlendElevation();                 // 0x35f470
    float BlendHeading();                   // 0x35f4c0
    nGZCompGeom::Vec3 BlendPosition();      // 0x35f350 (ret 4, the result through a hidden pointer)
    math::Quaternion BlendOrientation();    // 0x35f230: the shorter way round, normalised
    // The zoom target set to `value` kept between the minimum and the maximum zoom (the minimum first).
    void ZoomTo(float value);

public:
    bool mPositionGiven = false;        // +0x2c8: a position query arrived since the last blend start
    bool mOrientationGiven = false;     // +0x2c9: an orientation query likewise
    float mMinZoom;                     // +0x2cc (0 after Reset; "minzoom")
    float mMaxZoom;                     // +0x2d0 ("maxzoom")
    float mZoomRate;                    // +0x2d4: the keyboard's continuous zoom (per 50 ms), 0 when still
    float mKeyboardZoomSpeed;           // +0x2d8 (0.05; "keyboardzoomspeed")
    int32_t mLastWheel;                 // +0x2dc: the wheel's last position
    float mWheelSensitivity;            // +0x2e0 (1; "mousewheelsensitivity")
    float mSpeedTo = 0.1f;              // +0x2e4: the blend's speed at its end ("interpolatespeedto")
    float mSpeedFrom = 0.1f;            // +0x2e8: what a camera blending from this one starts at ("interpolatespeedfrom")
    float mBlend = 1.0f;                // +0x2ec: 0 the "from" pose, 1 its own
    float mBlendDistance = 0.0f;        // +0x2f0: between the two poses' eyes; negative until measured
    float mFromSpeed = 0.0f;            // +0x2f4: the blend's speed at its start
    // The blend's two poses ("from": where the blend starts; "to": this camera's own). The "to" names keep them apart
    // from the first-person controller's own mFov and mHeading and the generic controller's mPosition and mOrientation.
    nGZCompGeom::Vec3 mPositionFrom{};  // +0x2f8
    nGZCompGeom::Vec3 mPositionTo{};    // +0x304: the Sim's (OnQuery's)
    math::Quaternion mOrientationFrom{0.0f, 0.0f, 0.0f, 1.0f}; // +0x310
    math::Quaternion mOrientationTo{0.0f, 0.0f, 0.0f, 1.0f};   // +0x320: OnQuery's
    float mFovFrom = kDefaultFov;       // +0x330
    float mFovTo = kDefaultFov;         // +0x334: the field of view list's current (EnableMessages)
    float mZoomFrom = 0.0f;             // +0x338
    float mZoomTo = 0.0f;               // +0x33c
    float mHeadingFrom = 0.0f;          // +0x340 ("zoomheading" sets both headings)
    float mHeadingTo = 0.0f;            // +0x344
    float mElevationFrom = 0.0f;        // +0x348 ("zoomelevation" sets both elevations)
    float mElevationTo = 0.0f;          // +0x34c
    cTSCameraSmoothFloat mZoomSmooth;   // +0x350: the zoom distance, smoothed
};

} // namespace nTSSG

// The RVA hooks' entry points (src/hook/tables/cCameraCreateASimController.cpp). Each takes the `this` the game's thunks
// deliver (the static positions above) and calls the body qualified (inlined).
struct cCameraCreateASimControllerAdapters {
    using Self = nTSSG::cCameraCreateASimController;
    static Self *At(void *face, int offset) { return reinterpret_cast<Self *>(static_cast<uint8_t *>(face) - offset); }

    static void *__fastcall Delete(Self *self, void *, uint32_t flags); // 0x35e900 (+0; flag 1 frees the 0x394 bytes)
    // Own (+0).
    static bool __fastcall QueryInterface(Self *self, void *, uint32_t iid, void **out);          // 0x35f580
    static bool __fastcall OnQuery(Self *self, void *, uint32_t type, uint32_t arg1, void *data); // 0x35ec70
    static void __fastcall StepTranslation(Self *self, void *, uint32_t ms);                     // 0x360240
    static void __fastcall StepOrientation(Self *self, void *, uint32_t ms);                     // 0x360270
    static float __fastcall BlendFov(Self *self, void *);                                        // 0x35f1e0
    static float __fastcall BlendZoom(Self *self, void *);                                       // 0x35f410
    static float __fastcall BlendElevation(Self *self, void *);                                  // 0x35f470
    static float __fastcall BlendHeading(Self *self, void *);                                    // 0x35f4c0
    static nGZCompGeom::Vec3 *__fastcall BlendPosition(Self *self, void *, nGZCompGeom::Vec3 *out); // 0x35f350
    static math::Quaternion *__fastcall BlendOrientation(Self *self, void *, math::Quaternion *out); // 0x35f230
    // The message face (+0x384).
    static bool __fastcall DoMessage2(void *face, void *, void *message); // 0x35e9b0
    // The generic face (+0x378).
    static bool __fastcall Init(void *face, void *);                                       // 0x35f170
    static void __fastcall CopyParams(void *face, void *, const void *source);             // 0x35fa60
    static void __fastcall EnableMessages(void *face, void *, bool enable, void *context); // 0x35f750
    static void __fastcall Reset(void *face, void *);                                      // 0x35f610
    static void __fastcall Update(void *face, void *, uint32_t ms, nGZSceneGraph::cIViewerRefNode *viewer); // 0x35ff70
    static void __fastcall RegisterBindings(void *face, void *, cITSCameraBindingTable *table);             // 0x35eb00
    static nGZCompGeom::Vec3 *__fastcall GetPosition(void *face, void *, nGZCompGeom::Vec3 *out);         // 0x35fd10
    static math::Quaternion *__fastcall GetOrientation(void *face, void *, math::Quaternion *out);        // 0x35f550
};

// 0x35e670's hook: our constructor (`??0cCameraCreateASimController@nTSSG@@QAE@XZ`, thiscall with the most-derived flag
// on the stack), named for the linker by /alternatename in cCameraCreateASimController.cpp.
extern "C" const uint8_t L261125b_nTSSG_cCameraCreateASimController_Constructor;
inline const void *CameraCreateASimControllerConstructor()
{
    return &L261125b_nTSSG_cCameraCreateASimController_Constructor;
}
