#pragma once
// nTSSG::cCameraNeighborhood (lane 261124o): the neighbourhood view's camera (the class factory 0x35b350, in
// cTSCommonCOMDirector's list). A Sims 1 style camera (sg/cTSCameraSmoothSims1Controller.h) that keeps its point inside
// the neighbourhood's terrain (less the zoom ramp's margins) at the water level, and keeps the eye a clearance above the
// terrain: the zoom stops at the nearest level whose view clears it, the velocity step backs off in fifths until it
// clears, and the heading stops turning when the view would not. It hands over to the camera-man controllers on
// 0x0ca8d3f3 and maps the rotation keys onto each other while the lot's level view is off, as the live camera does.
//
// The image's class (RTTI) and ours:
//
//   class nTSSG::cCameraNeighborhood : public cTSCameraSmoothSims1Controller   (0x498 bytes)
//
//   +0x000 the class's own vtable 0xdbaabc (the Sims 1 controller's 14 own slots: 3, 4, 10 and 11 overridden, then a
//          15th, IsBelowClearance), +0x004 the vbptr
//   +0x058 the message target face (vtable 0xdbaafc: QueryInterface 0x359490, the live camera's body, then the Sims 1
//          controller's AddRef, Release and DoMessage)
//   +0x448..0x464 the members below
//   +0x464 vtordisp, +0x468 the behaviour face (vtable 0xdbab10)
//   +0x46c vtordisp, +0x470 the generic face (vtable 0xdbab50), its vbptr +0x474
//   +0x478 vtordisp, +0x47c the message face (vtable 0xdbaba0: DoMessage(void *) 0x35b080)
//   +0x480 the template's vtable 0xdbabb4 (the deleting destructor 0x35ade0, delete 0x498), its vbptr +0x484, the count
//          +0x488
//   +0x48c vtordisp, +0x490 the settings face (vtable 0xdbabbc), its vbptr +0x494
//
// Bodies and their `this` (MSVC's rule, the image's too): own slots object + 0; QueryInterface the message target face
// (+0x58); OnQuery the behaviour face (+0x468); the generic overrides +0x470; DoMessage(void *) +0x47c; the destructors
// +0x480. The hooks' adapters subtract these offsets.
//
// The vtordisp thunks of the image (each steps from a face to its body; the compiler emits ours, not hook points):
// QueryInterface 0x35b7e5 / 0x35b7f3; OnQuery 0x35b3f6; the generic face's Init 0x35b4a6, Shutdown 0x35baf3,
// EnableMessages 0x35b861, RegisterBindings 0x358a46 (shared_vf_358a46, the live and build cameras' too); DoMessage
// (void *) 0x35b06f.
#include "sg/cTSCameraSmoothSims1Controller.h"

#include <cstddef>
#include <cstdint>
#include <set>
#include "rz/MessageIdSet.h"

class cITSNHoodTerrain;

namespace nTSSG {

class cCameraNeighborhood : public cTSCameraSmoothSims1Controller {
    using Sims1 = cTSCameraSmoothSims1Controller;

public:
    static constexpr size_t kSize = 0x498;
    static constexpr int kMessageTargetOffset = 0x58;
    static constexpr int kBehaviorOffset = 0x468;
    static constexpr int kGenericOffset = 0x470;
    static constexpr int kMessage2Offset = 0x47c;
    static constexpr int kTemplateOffset = 0x480;
    static constexpr int kSettingsOffset = 0x490;

    static constexpr uint32_t kMessageHoodLoaded = 0x000000b6; // the constructor's set: the neighbourhood is loaded
    static constexpr uint32_t kMessageHandOver = 0x0ca8d3f3;   // Init's own message id: the camera-man controllers
    // The Sims 1 controller's rotation keys, swapped while the lot's level view is off (as the live camera does).
    static constexpr uint32_t kMessageRotateLeft = 0x0ca29915, kMessageRotateRight = 0x4ca2991e;
    static constexpr uint32_t kEventRotateA = 0xfcf566cd, kEventRotateB = 0xbcf566d5;

    cCameraNeighborhood(); // 0x35ab10 (the most-derived flag on the stack, ret 4)
    cCameraNeighborhood(const cCameraNeighborhood &) = delete;
    cCameraNeighborhood &operator=(const cCameraNeighborhood &) = delete;
    ~cCameraNeighborhood() override; // 0x35acf0 (`this` the template face): the set, then the Sims 1 controller

    // 0x35b350 (cdecl): a new object, answered as its message face (+0x47c; null when the allocation fails).
    static cIGZMessageTarget2 *__cdecl Create();

    // ---- own slots (+0) ----
    // 3 0x35b8c0 (ret 4): unless the manager is held, the point kept inside the terrain (less the zoom ramp's four
    // margins, as fractions of the width and depth, when the ramp has four) at the water level, then the Sims 1
    // controller's SetTargetPoint.
    void SetTargetPoint(const nGZCompGeom::Vec3 *point) override;
    // 4 0x35bb80 (ret 8; both arguments unread): the point one smoothing span ahead along the velocity, backed off by
    // fifths (up to five) while the nearest level's view is below the clearance, then SetTargetPoint; about no velocity:
    // SetTargetPoint at the point's target.
    void StepPointByVelocity(uint32_t, nGZSceneGraph::cIViewerRefNode *) override;
    // 10 0x35ae70 (ret 4): the farthest level whose view is not below the clearance when that is farther than `zoom`,
    // else the Sims 1 controller's clamp.
    float ClampToZoomRange(float zoom) override;
    // 11 0x35af50: while the heading moves and the nearest level's view is below the clearance, the heading's target
    // set to where it is now.
    void UnidentifiedSlot11() override;
    // 14 0x35b510 (ret 8): whether the point `level`'s curve distance in front of the eye at zoom level `level` (the
    // targets' pose) is below the highest terrain height of the cells around it plus the clearance.
    virtual bool IsBelowClearance(int32_t level, cITSNHoodTerrain *terrain);

    // ---- cIGZUnknown (+0x58) ----
    // 0x359490 (the live camera's body, shared): 0x452294aa answers the message face, else the Sims 1 controller's.
    bool QueryInterface(uint32_t iid, void **out) override;

    // ---- cIAbstractBehavior (+0x468) ----
    // 0x35b400 (ret 0xc): the two rotation events swapped while the lot view's slot 35 is off, then the Sims 1
    // controller's OnQuery.
    bool OnQuery(uint32_t type, uint32_t arg1, void *data) override;
    // The face's other slots stay the template's (inherited): this class's vtordisp thunks (`sub ecx, [ecx-4]; mov eax,
    // [ecx-0x464]; add ecx, [eax+0x10]; add ecx, -0x454`) reach the Sims 1 face's bodies: slot 3 0x35b3df -> 0xb480c0,
    // 5 0x35b84a -> 0xb4ab50, 6 0x35b338 -> 0xb47ec0, 7 / 10 0x35b801 -> 0x377e0, 8 0x35ae4f -> 0xb46dd0, 9 0x35b058 ->
    // 0xb46f60, 11 0x35b48f -> 0xa3bdb0.

    // ---- cIGZMessageTarget2 (+0x47c) ----
    bool DoMessage(void *message) override; // 0x35b080 (ret 4)

    // ---- cITSCameraGenericController (+0x470) ----
    bool Init() override;                                     // 0x35b4b0
    bool Shutdown() override;                                 // 0x35bb00
    void EnableMessages(bool enable, void *context) override; // 0x35b870
    // RegisterBindings 0x358a50 (shared_vf_358a46): the live camera's (sg/cCameraLive.h).
    void RegisterBindings(cITSCameraBindingTable *table) override;

    float mWidth;                         // +0x448: the terrain's width (message 0xb6)
    float mDepth;                         // +0x44c: the terrain's depth (message 0xb6)
    float mWaterLevel;                    // +0x450: the terrain's water level, the point's height (message 0xb6)
    float mClearance;                     // +0x454: how far above the terrain the view stays (50)
    bool mRestoreOnEnable;                // +0x458: message 0xb6 came while placed: bookmark 0 restored when enabled
    MessageIdSet mHoodMessageIds;   // +0x45c: registered with the message face at Init, removed at Shutdown
};

} // namespace nTSSG

// The RVA hooks' entry points (src/hook/tables/cCameraNeighborhood.cpp). Each takes the `this` the game's thunks
// deliver (the static positions above) and calls the body qualified (inlined).
struct cCameraNeighborhoodAdapters {
    using Self = nTSSG::cCameraNeighborhood;
    static Self *At(void *face, int offset) { return reinterpret_cast<Self *>(static_cast<uint8_t *>(face) - offset); }

    // The template's slot 0 (+0x480): the deleting destructor (flag 1: free the 0x498 bytes).
    static void *__fastcall Delete(void *face, void *, uint32_t flags); // 0x35ade0
    // Own (+0).
    static void __fastcall SetTargetPoint(Self *self, void *, const nGZCompGeom::Vec3 *point); // 0x35b8c0
    static void __fastcall StepPointByVelocity(Self *self, void *, uint32_t ms, nGZSceneGraph::cIViewerRefNode *viewer);     // 0x35bb80
    static float __fastcall ClampToZoomRange(Self *self, void *, float zoom);                   // 0x35ae70
    static void __fastcall UnidentifiedSlot11(Self *self, void *);                                       // 0x35af50
    static bool __fastcall IsBelowClearance(Self *self, void *, int32_t level, cITSNHoodTerrain *terrain); // 0x35b510
    // The behaviour face (+0x468).
    static bool __fastcall OnQuery(void *face, void *, uint32_t type, uint32_t arg1, void *data); // 0x35b400
    // The message face (+0x47c).
    static bool __fastcall DoMessage2(void *face, void *, void *message); // 0x35b080
    // The generic face (+0x470).
    static bool __fastcall Init(void *face, void *);                                       // 0x35b4b0
    static bool __fastcall Shutdown(void *face, void *);                                   // 0x35bb00
    static void __fastcall EnableMessages(void *face, void *, bool enable, void *context); // 0x35b870
};

// 0x35ab10's hook: our constructor (`??0cCameraNeighborhood@nTSSG@@QAE@XZ`, thiscall with the most-derived flag on the
// stack), named for the linker by /alternatename in cCameraNeighborhood.cpp.
extern "C" const uint8_t L261124o_nTSSG_cCameraNeighborhood_Constructor;
inline const void *CameraNeighborhoodConstructor() { return &L261124o_nTSSG_cCameraNeighborhood_Constructor; }
