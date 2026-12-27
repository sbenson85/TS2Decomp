#pragma once
// nTSSG::cCameraBuild (lane 261124o): the build and buy modes' camera (the class factory 0x35a510, in
// cTSCommonCOMDirector's list). A Sims 1 style camera (sg/cTSCameraSmoothSims1Controller.h) that keeps its point a unit
// inside the lot's world bounds, hands over to the camera man on 0x0ca8d3f3, maps the rotation keys onto each other while
// the lot's level view is off (as the live camera does), and when enabled takes the live camera's state if that is the
// active controller.
//
// The image's class (RTTI) and ours:
//
//   class nTSSG::cCameraBuild : public cTSCameraSmoothSims1Controller   (0x47c bytes, no members of its own)
//
//   The Sims 1 controller's layout and faces (its header), with the class's own tables: own 0xdba8f4 (the Sims 1
//   controller's 14 own slots, 3 overridden), message target 0xdba930 (the Sims 1 controller's four bodies), behaviour
//   0xdba944, generic 0xdba984, message 0xdba9d4 (DoMessage(void *) 0x35a420 through its vtordisp thunk 0x35a40c),
//   template 0xdba9e8 (the Sims 1 controller's deleting destructor 0x35a340: no destructor of its own), settings
//   0xdba9f0.
//
// Bodies and their `this` (MSVC's rule, the image's too): own slots object + 0; the generic overrides +0x454;
// DoMessage(void *) +0x460. The hooks' adapters subtract these offsets.
//
// The vtordisp thunks of the image (each steps from a face to its body; the compiler emits ours, not hook points): the
// generic face's Init, EnableMessages and RegisterBindings 0x358a46 (shared_vf_358a46, the live and neighbourhood
// cameras' too); DoMessage(void *) 0x35a40c.
#include "sg/cTSCameraSmoothSims1Controller.h"

#include <cstddef>
#include <cstdint>

namespace nTSSG {

class cCameraBuild : public cTSCameraSmoothSims1Controller {
    using Sims1 = cTSCameraSmoothSims1Controller;

public:
    static constexpr uint32_t kMessageHandOver = 0x0ca8d3f3; // Init's own message id: the camera man
    // The Sims 1 controller's rotation keys, swapped while the lot's level view is off (as the live camera does).
    static constexpr uint32_t kMessageRotateLeft = 0x0ca29915, kMessageRotateRight = 0x4ca2991e;
    static constexpr float kWorldMargin = 1.0f; // SetTargetPoint: how far inside the world's bounds the point stays

    cCameraBuild(); // 0x35a1b0 (the most-derived flag on the stack, ret 4): the Sims 1 controller's, nothing more
    cCameraBuild(const cCameraBuild &) = delete;
    cCameraBuild &operator=(const cCameraBuild &) = delete;

    // 0x35a510 (cdecl): a new object, answered as its behaviour face (+0x44c; null when the allocation fails).
    static nGZEvent::cIAbstractBehavior *__cdecl Create();

    // ---- own slots (+0) ----
    // 3 0x35a850 (ret 4): x and y kept a unit inside the world database's bounds (a NaN stays), then the Sims 1
    // controller's SetTargetPoint.
    void SetTargetPoint(const nGZCompGeom::Vec3 *point) override;

    // ---- cIGZMessageTarget2 (+0x460) ----
    bool DoMessage(void *message) override; // 0x35a420 (ret 4)

    // ---- cITSCameraGenericController (+0x454) ----
    bool Init() override;                                     // 0x35a600
    void EnableMessages(bool enable, void *context) override; // 0x35a6f0
    // RegisterBindings 0x358a50 (shared_vf_358a46): the live camera's (sg/cCameraLive.h).
    void RegisterBindings(cITSCameraBindingTable *table) override;
};

} // namespace nTSSG

// The RVA hooks' entry points (src/hook/tables/cCameraBuild.cpp). Each takes the `this` the game's thunks deliver (the
// static positions above) and calls the body qualified (inlined).
struct cCameraBuildAdapters {
    using Self = nTSSG::cCameraBuild;
    static Self *At(void *face, int offset) { return reinterpret_cast<Self *>(static_cast<uint8_t *>(face) - offset); }

    // Own (+0).
    static void __fastcall SetTargetPoint(Self *self, void *, const nGZCompGeom::Vec3 *point); // 0x35a850
    // The message face (+0x460).
    static bool __fastcall DoMessage2(void *face, void *, void *message); // 0x35a420
    // The generic face (+0x454).
    static bool __fastcall Init(void *face, void *);                                       // 0x35a600
    static void __fastcall EnableMessages(void *face, void *, bool enable, void *context); // 0x35a6f0
};

// 0x35a1b0's hook: our constructor (`??0cCameraBuild@nTSSG@@QAE@XZ`, thiscall with the most-derived flag on the stack),
// named for the linker by /alternatename in cCameraBuild.cpp.
extern "C" const uint8_t L261124o_nTSSG_cCameraBuild_Constructor;
inline const void *CameraBuildConstructor() { return &L261124o_nTSSG_cCameraBuild_Constructor; }
