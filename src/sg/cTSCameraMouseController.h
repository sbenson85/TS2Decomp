#pragma once
// cTSCameraMouseController (lane 261127d): the mouse-driven orbit camera (the class factory 0xcc02a0, class id
// 0x8af06940, in cTSCommonCOMDirector's list). A camera controller (sg/cTSCameraGenericController.h) that orbits a
// smoothed look point: dragging with the mouse turns it (heading and pitch), pans the eye offset or zooms it, and the
// wheel zooms. The Maya-style camera (cTSCameraMayaController, its constructor 0xcc12b0 and destructor 0xcc13d0) is
// built on it.
//
// The image's classes (RTTI) and ours:
//
//   class cTSCameraMouseController : public cTSCameraGenericController   (0x104 bytes; no interface of its own)
//
//   +0x000 the class's own vtable 0xeb8414 (generic's three slots, then seven of its own), +0x004 the vbptr,
//          +0x008..0x058 the generic controller's members
//   +0x058..0x0dc the members below
//   +0x0dc vtordisp, +0x0e0 the behaviour face (vtable 0xeb8440, 15 slots)
//   +0x0e4 vtordisp, +0x0e8 the generic face (vtable 0xeb8480, 19 slots), its vbptr +0x0ec
//   +0x0f0 vtordisp, +0x0f4 the message face (vtable 0xeb84d0)
//   +0x0f8 the template's vtable 0xeb84e4 (the deleting destructor 0xcbfb80, delete 0x104), its vbptr +0x0fc, the count
//          +0x100
//
// Bodies and their `this` (MSVC's rule, the image's too): own slots object + 0; OnQuery 0xcc0360 and the event registry
// slots 12-14 the behaviour face (+0xe0); the generic overrides +0xe8; the destructor 0xcbfad0 and the deleting destructor
// 0xcbfb80 the template (+0xf8). The hooks' adapters subtract these offsets.
//
// Angles are kept in half turns (a heading or pitch of 1 is pi radians): Update multiplies by pi for the rotation, and
// OnQuery's drags add the pointer's movement over 400 pixels.
#include "compgeom/CompGeom.h"
#include "game/owned.h"
#include "sg/cTSCameraGenericController.h"
#include "sg/cTSCameraSmoothValue.h"

#include <cstddef>
#include <cstdint>

namespace nGZSceneGraph {
class cICompositionTreeNode; // sg/SGNodeInterfaces.h
class cIViewerRefNode;       // sg/cIViewerRefNode.h
} // namespace nGZSceneGraph

// The record GetEventAttribute answers for an unknown event (an owned static: the image's cell).
TS2_OWNED_STATIC(nGZEvent::cEventAttribute, 1087bc0);

// The class's registry (0xcc0660, its map the game global 0x11077c8 behind the guard 0x11077d0; the events registered
// once by 0xcbf730, its flag byte 0x11077d4): a copy of the generic controller's registry with the six drag events and
// MouseEvent added.
struct cTSCameraMouseControllerRegistry {
    // 0xcc0660 (cdecl): RegisterEvents first, the map (built on first use from the generic registry as it then stands), then a non-zero `id` stores
    // `*attribute`. Not inlined: hooked.
    __declspec(noinline) static nGZEvent::cEventAttributeMap *__cdecl RegistryFor(uint32_t id,
                                                                                const nGZEvent::cEventAttribute *attribute);
    // 0xcbf730 (cdecl, no arguments): once (its flag; the original also builds a leaked 0x15-byte holder object as a
    // function-local static, which nothing reads, so ours keeps only the flag): the generic controller's events
    // (0xb45960), then each mouse event stored through RegistryFor. Not inlined: hooked.
    __declspec(noinline) static void __cdecl RegisterEvents();
    static nGZEvent::cEventAttributeMap *Registry(); // the default record, id 0
    static void ResetRegistryForTest();              // tests only: the holder and the map run again (generic's too)
};

class cTSCameraMouseController : public cTSCameraGenericController {
    using Behavior = cTSCameraGenericControllerBehavior;

public:
    static constexpr size_t kSize = 0x104;
    static constexpr uint32_t kClassId = 0x8af06940; // the factory's class id
    static constexpr int kBehaviorOffset = 0xe0;
    static constexpr int kGenericOffset = 0xe8;
    static constexpr int kMessage2Offset = 0xf4;
    static constexpr int kTemplateOffset = 0xf8;

    // The drag events OnQuery answers (the Sims 1 controller's records, s1camevents in
    // sg/cTSCameraSmoothSims1Controller.h): each start saves the camera and the pointer, each continue applies the
    // pointer's movement since the start to the saved camera.
    static constexpr uint32_t kStartTransMovement = 0x5c17e3eb;
    static constexpr uint32_t kContinueTransMovement = 0x1c17e40e;
    static constexpr uint32_t kStartZoomMovement = 0xbc17e412;
    static constexpr uint32_t kContinueZoomMovement = 0x9c17e415;
    static constexpr uint32_t kStartRotMovement = 0x9c17e418;
    static constexpr uint32_t kContinueRotMovement = 0xbc17e41c;
    static constexpr double kPixelsPerHalfTurn = 400.0; // a drag's pixels per unit (angles in half turns)
    static constexpr double kDragDistanceScale = 4.0;   // a pan or zoom drag's distance per unit
    static constexpr float kPitchLimit = 0.5f;          // the pitch is kept within a quarter turn either way
    static constexpr float kPi = 3.14159274f;           // the float pi (bits 0x40490fdb)
    static constexpr float kDegreesToRadians = 0.017453292f;

    cTSCameraMouseController(); // 0xcbf920 (the most-derived flag on the stack, ret 4)
    cTSCameraMouseController(const cTSCameraMouseController &) = delete;
    cTSCameraMouseController &operator=(const cTSCameraMouseController &) = delete;
    ~cTSCameraMouseController() override; // 0xcbfad0 (`this` the template; also called by the Maya camera's destructor)

    // 0xcc02a0 (cdecl): a new object, answered as its behaviour face (null when the allocation fails).
    static nGZEvent::cIAbstractBehavior *__cdecl Create();

    // ---- own slots (+0; generic's 0-2, then these) ----
    virtual void SetTargetPoint(const nGZCompGeom::Vec3 *point);  // 3 0xcc0a20: the look point's target
    virtual void SetCurrentPoint(const nGZCompGeom::Vec3 *point); // 4 0xcc0a90: the look point's current value and target
    // 5 0xcc0ae0 (ret 8): the heading and pitch looking along `direction` (straight along y when it is about zero), the
    // eye offset `offset` with the direction's length added to its y, and the result saved as a drag's start.
    virtual void AimFromDirection(const nGZCompGeom::Vec3 *direction, const nGZCompGeom::Vec3 *offset);
    virtual nGZCompGeom::Vec3 GetCurrentPoint();                  // 6 0xcc05c0: the look point's current value
    virtual void SetLookPoint(const nGZCompGeom::Vec3 *point);    // 7 0xcc09a0 (+0x58)
    virtual void SetEyeOffset(const nGZCompGeom::Vec3 *offset);   // 8 0xcc09c0 (+0x64)
    // 9 0xcc0770 (ret 4): the look point snapped to the centre of the bounds of the scene `node` belongs to (its root),
    // the eye offset straight back along y by 1.1 times the bounds' diagonal; a unit box at the origin when the bounds
    // are empty. Nothing for a null node.
    virtual void FrameNode(nGZSceneGraph::cICompositionTreeNode *node);

    // ---- cIAbstractBehavior (+0xe0) ----
    bool OnQuery(uint32_t type, uint32_t arg1, void *data) override;     // 0xcc0360: the drags (the body's comment)
    uint32_t GetEventCount() override;                                    // 0xcc0570
    nGZEvent::cAttributeIDRange GetEventIds() override;                   // 0xcbfbc0
    // The face's other slots stay the template's (inherited, as in cTSCameraGenericController): vtordisp thunks step
    // from the face to the template (`sub ecx, [ecx-4]; mov eax, [ecx-0xdc]; add ecx, [eax+0x10]; add ecx, -0xcc`):
    //   slot 3 OnEvent 0xcc0334 -> 0xb480c0, slot 5 Notify 0xcc0975 -> 0xb4ab50, slot 6 Ask 0xcc027f -> 0xb47ec0,
    //   slot 8 Connect 0xcbff15 -> 0xb46dd0, slot 9 Disconnect 0xcbff2c -> 0xb46f60 (the generic class's hooks),
    //   slots 7 / 10 0xcc0649 -> 0x377e0, slot 11 IsActive 0xcc0528 -> 0xa3bdb0 (folded, not hooked).
    nGZEvent::cEventAttribute GetEventAttribute(uint32_t event) override; // 0xcbfe40

    // ---- cITSCameraGenericController (+0xe8) ----
    void CopyParams(const void *source) override; // 0xcc09e0: `source` a cTSCameraFirstPersonParams
    // 0xcc0740: the defaults (the generic Reset is not called): heading 1.275, pitch 0.145, +0xb4 1, and the look point's
    // smoothing (5 steps, the smallest change 0.01).
    void Reset() override;
    // 0xcc05f0: FrameNode (own slot 9, virtual), then for a node the starting heading and pitch.
    void PlaceOnScene(nGZSceneGraph::cICompositionTreeNode *node) override;
    void Update(uint32_t ms, nGZSceneGraph::cIViewerRefNode *viewer) override; // 0xcc0ce0: one frame (the body's comment)
    void RegisterBindings(cITSCameraBindingTable *table) override;             // 0xcbff70: the mouse drags and the wheel

    nGZCompGeom::Vec3 mLookPoint;      // +0x58: the look point as last stepped (SetLookPoint)
    nGZCompGeom::Vec3 mEyeOffset;      // +0x64: the eye from the look point before the rotation (y is the distance)
    int32_t mDragStartX;               // +0x70: the pointer at a drag's start
    int32_t mDragStartY;               // +0x74
    // UNKNOWN: 78 and 7c are zeroed at each drag's start; B4 (Reset: 1) is copied to its saved field there; no reads.
    uint32_t mUnidentified78;                  // +0x78: zeroed at each drag's start, otherwise unread
    uint32_t mUnidentified7c;                  // +0x7c: zeroed at each drag's start, otherwise unread
    cTSCameraSmoothVec3 mPoint;        // +0x80: the look point
    float mHeading;                    // +0xac (half turns)
    float mPitch;                      // +0xb0 (half turns, within +-kPitchLimit after a turn drag)
    float mUnidentifiedB4;                     // +0xb4 (Reset: 1; saved at a drag's start, otherwise unread)
    float mSavedHeading;               // +0xb8: the camera at a drag's start
    float mSavedPitch;                 // +0xbc
    nGZCompGeom::Vec3 mSavedEyeOffset; // +0xc0
    float mSavedUnidentifiedB4;                    // +0xcc
    float mFieldOfView;                // +0xd0: degrees (60)
    float mNearClip;                   // +0xd4 (1)
    float mFarClip;                    // +0xd8 (100)
};

// The RVA hooks' entry points (src/hook/tables/cTSCameraMouseController.cpp). Each takes the `this` the game's thunks
// deliver (the static positions above) and calls the body qualified (inlined).
struct cTSCameraMouseControllerAdapters {
    using Self = cTSCameraMouseController;
    static Self *At(void *face, int offset) { return reinterpret_cast<Self *>(static_cast<uint8_t *>(face) - offset); }
    static Self *FromBehavior(void *face) { return At(face, Self::kBehaviorOffset); }
    static Self *FromGeneric(void *face) { return At(face, Self::kGenericOffset); }

    // The template's slot 0 (+0xf8): the deleting destructor (flag 1: free the 0x104 bytes).
    static void *__fastcall Delete(void *face, void *, uint32_t flags); // 0xcbfb80
    // Own (+0).
    static void __fastcall SetTargetPoint(Self *self, void *, const nGZCompGeom::Vec3 *point);  // 0xcc0a20
    static void __fastcall SetCurrentPoint(Self *self, void *, const nGZCompGeom::Vec3 *point); // 0xcc0a90
    static void __fastcall AimFromDirection(Self *self, void *, const nGZCompGeom::Vec3 *direction,
                                            const nGZCompGeom::Vec3 *offset);                   // 0xcc0ae0
    static nGZCompGeom::Vec3 *__fastcall GetCurrentPoint(Self *self, void *, nGZCompGeom::Vec3 *out); // 0xcc05c0
    static void __fastcall SetLookPoint(Self *self, void *, const nGZCompGeom::Vec3 *point);    // 0xcc09a0
    static void __fastcall SetEyeOffset(Self *self, void *, const nGZCompGeom::Vec3 *offset);   // 0xcc09c0
    static void __fastcall FrameNode(Self *self, void *, nGZSceneGraph::cICompositionTreeNode *node); // 0xcc0770
    // The behaviour face (+0xe0).
    static bool __fastcall OnQuery(void *face, void *, uint32_t type, uint32_t arg1, void *data); // 0xcc0360
    static uint32_t __fastcall GetEventCount(void *face, void *);                               // 0xcc0570
    static nGZEvent::cAttributeIDRange *__fastcall GetEventIds(void *face, void *, nGZEvent::cAttributeIDRange *out); // 0xcbfbc0
    static nGZEvent::cEventAttribute *__fastcall GetEventAttribute(void *face, void *, nGZEvent::cEventAttribute *out,
                                                                   uint32_t event);             // 0xcbfe40
    // The generic face (+0xe8).
    static void __fastcall CopyParams(void *face, void *, const void *source);                  // 0xcc09e0
    static void __fastcall Reset(void *face, void *);                                           // 0xcc0740
    static void __fastcall PlaceOnScene(void *face, void *, nGZSceneGraph::cICompositionTreeNode *node); // 0xcc05f0
    static void __fastcall Update(void *face, void *, uint32_t ms, nGZSceneGraph::cIViewerRefNode *viewer); // 0xcc0ce0
    static void __fastcall RegisterBindings(void *face, void *, cITSCameraBindingTable *table); // 0xcbff70
};

// 0xcbf920's and 0xcbfad0's hooks: our constructor (`??0cTSCameraMouseController@@QAE@XZ`, thiscall with the
// most-derived flag on the stack) and destructor (`??1cTSCameraMouseController@@UAE@XZ`, thiscall, `this` the template),
// named for the linker by /alternatename in cTSCameraMouseController.cpp (a wrong decoration fails the link).
extern "C" const uint8_t L261127d_cTSCameraMouseController_Constructor;
extern "C" const uint8_t L261127d_cTSCameraMouseController_Destructor;
inline const void *CameraMouseControllerConstructor() { return &L261127d_cTSCameraMouseController_Constructor; }
inline const void *CameraMouseControllerDestructor() { return &L261127d_cTSCameraMouseController_Destructor; }
