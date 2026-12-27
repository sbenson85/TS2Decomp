#pragma once
// cTSCameraSmoothFirstPersonController (lane 261124i): the first-person camera (the walk-through camera: the mouse turns
// it, the keys move it, seven bookmarks, a list of fields of view). A camera controller (sg/cTSCameraGenericController.h)
// that is also an event behaviour of its own (its own registry: the mouse, key and canvas events and the Sims 1 camera
// events) and a message target (0x62ba7b42 / 0x62ba7b43 block and unblock it).
//
// The image's classes (RTTI) and ours:
//
//   class cITSCameraSmoothFirstPersonController : public nGZEvent::cIAbstractBehavior (non-virtual; 19 slots of its own,
//         the deleting destructor first)
//   class cTSCameraSmoothFirstPersonController
//       : public nGZEvent::cAbstractBehaviorTypeT<cITSCameraSmoothFirstPersonController, cRefSingleThreaded>,
//         public cTSCameraGenericController, public cIGZMessageTarget                     (0x2f0 bytes)
//   (cCameraFirstPersonController, the game's 0x2f8-byte subclass at 0x35bdd0, shares own slots 16-31.)
//
//   +0x000 the own vtable 0xe85e54 (cIAbstractBehavior's 15 slots, the deleting destructor, then slots 16-33), the
//          count +0x004
//   +0x008 the generic controller (its vtable, vbptr +0x00c, members +0x010..0x060)
//   +0x060 the message target face (vtable 0xe85ef0: QueryInterface 0x35c51c, AddRef 0x35bfc1, Release 0x35c557,
//          DoMessage 0xb4e8a0; the three thunks are shared with cCameraFirstPersonController)
//   +0x064..0x2c8 the members below
//   +0x2c8 vtordisp, +0x2cc the behaviour face (vtable 0xe85f04)
//   +0x2d0 vtordisp, +0x2d4 the generic face (vtable 0xe85f44), its vbptr +0x2d8
//   +0x2dc vtordisp, +0x2e0 the message face (vtable 0xe85f94: DoMessage(void *) 0xb4e910)
//   +0x2e4 the generic controller's template (vtable 0xe85fa8: the deleting destructor 0xb4e3a4 -> 0xb4e3d0), its vbptr
//          +0x2e8, its count +0x2ec
//
// Bodies and their `this`: every body of the own table and the behaviour slots object + 0 (the behaviour face's slots
// reach them through vtordisp thunks); DoMessage +0x60; the generic overrides +0x2d4; DoMessage(void *) +0x2e0. The
// hooks' adapters subtract these offsets.
#include "compgeom/CompGeom.h"
#include "game/owned.h"
#include "gz/cAbstractBehaviorTypeST.h"
#include "gz/cIGZMessageTarget.h"
#include "misc/Quaternion.h"
#include "rz/GameAllocator.h"
#include "sg/cTSCameraGenericController.h"
#include "sg/cTSCameraSmoothValue.h"
#include "ts/TSBehaviorCopies.h"

#include <cstddef>
#include <cstdint>
#include <vector>

// The float lists (cTSCameraSmoothSims1Controller.h declares the same alias).
using cTSCameraFloatVector = std::vector<float, GZServiceAllocator<float>>;

namespace nGZSceneGraph {
class cIViewerRefNode; // sg/cIViewerRefNode.h
} // namespace nGZSceneGraph

// The first-person interface (vtable 0xe85e54 from slot 15; names from what the bodies do, tentative).
class cITSCameraSmoothFirstPersonController : public nGZEvent::cIAbstractBehavior {
public:
    static constexpr uint32_t kIid = 0x0ca124fa;

    virtual ~cITSCameraSmoothFirstPersonController() = default; // 15: the deleting destructor 0xb4e3d0

    virtual void SaveBookmark(uint32_t index) = 0;     // 16 0xb4f740
    virtual void RestoreBookmark(uint32_t index) = 0;  // 17 0xb4f630
    virtual void StepTranslation(uint32_t ms) = 0;     // 18 0xb504a0
    virtual void StepOrientation(uint32_t ms) = 0;     // 19 0xb50930
    virtual void StepSmoothers(uint32_t ms) = 0;       // 20 0xb503e0
    virtual void ApplyToViewer(nGZSceneGraph::cIViewerRefNode *viewer) = 0; // 21 0xb509c0
    virtual void SetMouseLook(bool enable) = 0;        // 22 0xb50190
    virtual void SetMouseCapture(bool a, bool capture) = 0; // 23 0xb50220
    virtual void UpdateMouseCapture() = 0;             // 24 0xb50880
    virtual void SetLookOrientation(const math::Quaternion *orientation) = 0; // 25 0xb501a0
    virtual math::Quaternion *GetLookOrientation(math::Quaternion *out) = 0;  // 26 0xb4f1b0
    virtual void SetHeading(float heading) = 0;        // 27 0xb50130
    virtual void SetPitch(float pitch) = 0;            // 28 0xb50250
    virtual void ApplyHeadingPitch() = 0;              // 29 0xb507f0
    virtual void SetPlaced(bool placed) = 0;           // 30 0xb4fb40
    virtual void SetVelocitySensitivity(float value) = 0; // 31 0xb502b0
    virtual void AdjustPoint(nGZCompGeom::Vec3 *point) = 0; // 32 0x300a0 (folded): nothing
    virtual bool IsMessageBlocked() = 0;               // 33 0xb4ef70 (7 bytes)
};

// A bookmark (0x2c bytes): SaveBookmark 0xb4f740 fills it, RestoreBookmark 0xb4f630 aims at it, SaveState / LoadState
// stream the seven.
struct cTSCameraFirstPersonBookmark {
    bool mValid;                   // +0x00
    nGZCompGeom::Vec3 mPoint;      // +0x04: the point's current value
    math::Quaternion mOrientation; // +0x10: the orientation's current value
    float mFovIndex;               // +0x20: the field-of-view index, as a float
    int32_t mLevel;               // +0x24: streamed only
    int32_t mView;               // +0x28
};
static_assert(sizeof(cTSCameraFirstPersonBookmark) == 0x2c, "cTSCameraFirstPersonBookmark size");

// CopyParams 0xb4fb60's source (the generic CopyParams 0xb4d9d0 reads the map at +0x9c).
struct cTSCameraFirstPersonParams {
    uint8_t mHead[0x30];               // +0x00: not read by this class
    cTSCameraFloatVector mNearClips;   // +0x30: the front is the near clip (with the far list, when non-empty)
    cTSCameraFloatVector mFarClips;    // +0x3c: the front is the far clip
    cTSCameraFloatVector mFovs;        // +0x48: the fields of view (radians), copied when non-empty
    uint8_t mGap[0x48];                // +0x54
    cTSCameraGenericController::ParamMap mParams; // +0x9c
};
static_assert(offsetof(cTSCameraFirstPersonParams, mFovs) == 0x48, "cTSCameraFirstPersonParams mFovs");
static_assert(offsetof(cTSCameraFirstPersonParams, mParams) == cTSCameraGenericController::kSourceParamsOffset,
              "cTSCameraFirstPersonParams mParams");

// The class's registry (0xb4f2a0; the original's map a game global): the holder 0xb4dc20 once (the base events
// 0x1464f0, then the fifteen records below through this function), the map a copy of the base registry 0x1480d0 on
// first use, then a non-zero `id` stores `*attribute`.
struct cTSCameraSmoothFirstPersonControllerRegistry {
    __declspec(noinline) static nGZEvent::cEventAttributeMap *__cdecl RegistryFor(uint32_t id,
                                                                                const nGZEvent::cEventAttribute *attribute);
    static nGZEvent::cEventAttributeMap *Registry(); // RegistryFor(0, the default record)
    static void ResetRegistryForTest(); // tests only
};

// The canvas events (records in the image; {id, name, 1, kind, 2, 4}).
namespace fpcamevents {
inline constexpr nGZEvent::cEventAttribute kMouseEvent = {0x1b637482, "MouseEvent", 1, 0xfb637610, 2, 4};
inline constexpr nGZEvent::cEventAttribute kKeyEvent = {0x5b63748b, "KeyEvent", 1, 0x1b6377b0, 2, 4};
inline constexpr nGZEvent::cEventAttribute kCanvasEvent = {0x1b637474, "CanvasEvent", 1, 0x7b637514, 2, 4};
} // namespace fpcamevents

// The record GetEventAttribute 0xb4e6c0 answers for an unknown event ({0, the empty text, 0, 0, 0, 0} in the image).
TS2_OWNED_STATIC(nGZEvent::cEventAttribute, 107a778);

using cTSCameraFirstPersonTraits =
    nTS::behavior_copies::CopyTraits<ts2_rva_10fb424, &nTS::behavior_copies::SmoothFirstPersonRegistryFor>;

class cTSCameraSmoothFirstPersonController
    : public nGZEvent::cAbstractBehaviorTypeST<cITSCameraSmoothFirstPersonController, cTSCameraFirstPersonTraits>,
      public cTSCameraGenericController,
      public cIGZMessageTarget {
    using Own = nGZEvent::cAbstractBehaviorTypeST<cITSCameraSmoothFirstPersonController, cTSCameraFirstPersonTraits>;

public:
    static constexpr size_t kSize = 0x2f0;
    static constexpr int kMessageTargetOffset = 0x60;
    static constexpr int kBehaviorOffset = 0x2cc;
    static constexpr int kGenericOffset = 0x2d4;
    static constexpr int kMessage2Offset = 0x2e0;
    static constexpr int kTemplateOffset = 0x2e4;
    static constexpr uint32_t kMessageOn = 0x62ba7b42;  // DoMessage: blocked
    static constexpr uint32_t kMessageOff = 0x62ba7b43; // DoMessage: unblocked (the fourth word 0)
    static constexpr float kDegreesToRadians = 0.017453292f;
    static constexpr unsigned kBookmarks = 7;

    cTSCameraSmoothFirstPersonController(); // 0xb4df80 (the most-derived flag on the stack, ret 4)
    cTSCameraSmoothFirstPersonController(const cTSCameraSmoothFirstPersonController &) = delete;
    cTSCameraSmoothFirstPersonController &operator=(const cTSCameraSmoothFirstPersonController &) = delete;
    ~cTSCameraSmoothFirstPersonController() override; // 0xb4e2b0, inlined into 0xb4e3d0 (the deleting destructor)

    // ---- own slots 16-33 (+0) ----
    void SaveBookmark(uint32_t index) override;
    void RestoreBookmark(uint32_t index) override;
    void StepTranslation(uint32_t ms) override;
    void StepOrientation(uint32_t ms) override;
    void StepSmoothers(uint32_t ms) override;
    void ApplyToViewer(nGZSceneGraph::cIViewerRefNode *viewer) override;
    void SetMouseLook(bool enable) override;
    void SetMouseCapture(bool a, bool capture) override;
    void UpdateMouseCapture() override;
    void SetLookOrientation(const math::Quaternion *orientation) override;
    math::Quaternion *GetLookOrientation(math::Quaternion *out) override;
    void SetHeading(float heading) override;
    void SetPitch(float pitch) override;
    void ApplyHeadingPitch() override;
    void SetPlaced(bool placed) override;
    void SetVelocitySensitivity(float value) override;
    void AdjustPoint(nGZCompGeom::Vec3 *) override {}
    bool IsMessageBlocked() override { return mMessageBlocked; }

    // ---- cIAbstractBehavior (both lineages: +0 and, through vtordisp thunks, the behaviour face +0x2cc) ----
    // Face thunks (0x2cc): QueryInterface 0xb4f23e, AddRef 0xb4e3fe, Release 0xb4f3c9, OnEvent 0xb4ec85, OnQuery 0xb4ee24,
    // GetEventCount 0xb4f214, GetEventIds 0xb4e6a9, GetEventAttribute 0xb4e795. The face's other slots stay the generic
    // controller's template's: Notify 0xb4f84b -> 0xb4ab50, Ask 0xb4eb06 -> 0xb47ec0, Connect 0xb4e7a3 -> 0xb46dd0,
    // Disconnect 0xb4e856 -> 0xb46f60, slots 7 / 10 0xb4f287 -> 0x377e0, IsActive 0xb4ef51 -> 0xa3bdb0.
    bool QueryInterface(uint32_t iid, void **out) override; // 0xb4f260
    uint32_t AddRef() override;                             // 0xb4e420: the generic template's count
    uint32_t Release() override;                            // 0xb4f3f0: the generic template's Release
    void OnEvent(uint32_t type, uint32_t arg1, void *data, cIGZUnknown *arg3) override; // 0xb4eca0
    bool OnQuery(uint32_t type, uint32_t arg1, void *data) override;                // 0xb4ee40
    uint32_t GetEventCount() override;                                              // 0xb4f1d0
    nGZEvent::cAttributeIDRange GetEventIds() override;                             // 0xb4e440
    nGZEvent::cEventAttribute GetEventAttribute(uint32_t event) override;           // 0xb4e6c0

    // ---- cIGZMessageTarget (+0x60) ----
    bool DoMessage(cGZMessage *message) override; // 0xb4e8a0

    // ---- cIGZMessageTarget2 (+0x2e0; thunks 0xb4f24c, 0xb4e40c, 0xb4f3d7, 0xb4e890) ----
    bool DoMessage(void *message) override; // 0xb4e910

    // ---- cITSCameraGenericController (+0x2d4; each through its thunk, listed in the hook table) ----
    bool Init() override;                                          // 0xb4ef80
    bool Shutdown() override;                                      // 0xb502e0
    void CopyParams(const void *source) override;                  // 0xb4fb60: `source` a cTSCameraFirstPersonParams
    void EnableMessages(bool enable, void *context) override;      // 0xb4f970
    void Reset() override;                                         // 0xb4f410
    void Update(uint32_t ms, nGZSceneGraph::cIViewerRefNode *viewer) override; // 0xb50350
    bool SaveState(ifaces::cIGZOStream *stream) override;          // 0xb4f7a0
    bool LoadState(ifaces::cIGZIStream *stream) override;          // 0xb4f0c0
    // Slot 13 is shared_vf_300a0 (an empty body, ret 4; not hooked): this camera registers no bindings.
    void RegisterBindings(cITSCameraBindingTable *) override {}
    float FieldOfView() override;                                       // shared_vf_a2264d -> 0xa22660: the fov's current value

    // ---- members ----
    cTSCameraFirstPersonBookmark mBookmarks[kBookmarks]; // +0x064
    bool mStateLoaded;                    // +0x198: set by LoadState
    // UNKNOWN: Reset (0xb4f410) clears it in one word store with mStateLoaded; no read seen
    bool mUnidentified199;                // +0x199
    cTSCameraSmoothVec3 mPoint;           // +0x19c: the eye
    cTSCameraSmoothQuat mRotation;        // +0x1c8: the orientation (the generic's mOrientation is what it reports)
    cTSCameraSmoothVec3 mVelocity;        // +0x1fc: x sideways, y forward, z up (camera space)
    cTSCameraSmoothFloat mFov;            // +0x228
    math::Quaternion mLook;               // +0x244: the mouse look's orientation
    // UNKNOWN: mUnidentified254 is cleared by Reset and EnableMessages; mUnidentified258 is zeroed by Reset; no reads.
    uint8_t mUnidentified254;                     // +0x254
    nGZCompGeom::Vec3 mUnidentified258;            // +0x258 (Reset: the image's .bss vector 0x10fb3f0, zero; never read here)
    float mMaxVelocity;                   // +0x264
    bool mTranslationActive;              // +0x268: OnQuery's point (or a bookmark) set
    bool mOrientationActive;              // +0x269: OnQuery's orientation (or a bookmark) set
    cTSCameraFloatVector mFovs;           // +0x26c
    int32_t mFovIndex;                    // +0x278
    float mNearClip;                      // +0x27c
    float mFarClip;                       // +0x280
    float mHeadingSensitivity;            // +0x284
    float mPitchSensitivity;              // +0x288
    int32_t mCentreX;                     // +0x28c: the canvas's centre (the mouse is held there)
    int32_t mCentreY;                     // +0x290
    bool mCaptureWanted;                  // +0x294
    bool mCaptured;                       // +0x295
    bool mMouseLook;                      // +0x296
    bool mPointPlaced;                    // +0x297
    bool mOrientationPlaced;              // +0x298
    float mInputX, mInputY, mInputZ;      // +0x29c: the keys' -1 / 0 / +1
    float mHeading;                       // +0x2a8
    float mHeadingLimit;                  // +0x2ac (0: none)
    float mPitch;                         // +0x2b0
    float mUpperPitchLimit;               // +0x2b4 (0: none)
    float mLowerPitchLimit;               // +0x2b8 (0: none)
    float mVelocitySensitivity;           // +0x2bc: 0..1
    float mVelocitySensitivityMin;        // +0x2c0
    // UNKNOWN: SetMouseCapture's (0xb50220) first argument is stored here; no read seen.
    uint8_t mUnidentified2c4;                     // +0x2c4 (SetMouseCapture's first argument)
    bool mMessageBlocked;                 // +0x2c5 (DoMessage)
    bool mCanvasActive;                   // +0x2c6 (the canvas event)
};

// The RVA hooks' entry points (src/hook/tables/cTSCameraSmoothFirstPersonController.cpp).
struct cTSCameraSmoothFirstPersonControllerAdapters {
    using Self = cTSCameraSmoothFirstPersonController;
    static Self *At(void *face, int offset) { return reinterpret_cast<Self *>(static_cast<uint8_t *>(face) - offset); }

    static void *__fastcall Delete(Self *self, void *, uint32_t flags); // 0xb4e3d0 (+0; flag 1 frees the 0x2f0 bytes)
    // Own (+0).
    static bool __fastcall QueryInterface(Self *self, void *, uint32_t iid, void **out); // 0xb4f260
    static void __fastcall OnEvent(Self *self, void *, uint32_t type, uint32_t arg1, void *data, cIGZUnknown *arg3); // 0xb4eca0
    static bool __fastcall OnQuery(Self *self, void *, uint32_t type, uint32_t arg1, void *data); // 0xb4ee40
    static uint32_t __fastcall GetEventCount(Self *self, void *);                                 // 0xb4f1d0
    static nGZEvent::cAttributeIDRange *__fastcall GetEventIds(Self *self, void *, nGZEvent::cAttributeIDRange *out); // 0xb4e440
    static nGZEvent::cEventAttribute *__fastcall GetEventAttribute(Self *self, void *, nGZEvent::cEventAttribute *out,
                                                                   uint32_t event);              // 0xb4e6c0
    static void __fastcall SaveBookmark(Self *self, void *, uint32_t index);     // 0xb4f740
    static void __fastcall RestoreBookmark(Self *self, void *, uint32_t index);  // 0xb4f630
    static void __fastcall StepTranslation(Self *self, void *, uint32_t ms);     // 0xb504a0
    static void __fastcall StepOrientation(Self *self, void *, uint32_t ms);     // 0xb50930
    static void __fastcall StepSmoothers(Self *self, void *, uint32_t ms);       // 0xb503e0
    static void __fastcall ApplyToViewer(Self *self, void *, nGZSceneGraph::cIViewerRefNode *viewer); // 0xb509c0
    static void __fastcall SetMouseLook(Self *self, void *, bool enable);        // 0xb50190
    static void __fastcall SetMouseCapture(Self *self, void *, bool a, bool capture); // 0xb50220
    static void __fastcall UpdateMouseCapture(Self *self, void *);               // 0xb50880
    static void __fastcall SetLookOrientation(Self *self, void *, const math::Quaternion *q); // 0xb501a0
    static math::Quaternion *__fastcall GetLookOrientation(Self *self, void *, math::Quaternion *out); // 0xb4f1b0
    static void __fastcall SetHeading(Self *self, void *, float heading);        // 0xb50130
    static void __fastcall SetPitch(Self *self, void *, float pitch);            // 0xb50250
    static void __fastcall ApplyHeadingPitch(Self *self, void *);                // 0xb507f0
    static void __fastcall SetPlaced(Self *self, void *, bool placed);           // 0xb4fb40
    static void __fastcall SetVelocitySensitivity(Self *self, void *, float value); // 0xb502b0
    // The message target face (+0x60).
    static bool __fastcall DoMessage(void *face, void *, cGZMessage *message);   // 0xb4e8a0
    // The message face (+0x2e0).
    static bool __fastcall DoMessage2(void *face, void *, void *message);        // 0xb4e910
    // The generic face (+0x2d4).
    static bool __fastcall Init(void *face, void *);                             // 0xb4ef80
    static bool __fastcall Shutdown(void *face, void *);                         // 0xb502e0
    static void __fastcall CopyParams(void *face, void *, const void *source);   // 0xb4fb60
    static void __fastcall EnableMessages(void *face, void *, bool enable, void *context); // 0xb4f970
    static void __fastcall Reset(void *face, void *);                            // 0xb4f410
    static void __fastcall Update(void *face, void *, uint32_t ms, nGZSceneGraph::cIViewerRefNode *viewer); // 0xb50350
    static bool __fastcall SaveState(void *face, void *, ifaces::cIGZOStream *stream); // 0xb4f7a0
    static bool __fastcall LoadState(void *face, void *, ifaces::cIGZIStream *stream); // 0xb4f0c0
};

// 0xb4df80's hook: our constructor, named for the linker by /alternatename in cTSCameraSmoothFirstPersonController.cpp.
extern "C" const uint8_t L261124i_cTSCameraSmoothFirstPersonController_Constructor;
inline const void *CameraSmoothFirstPersonControllerConstructor()
{
    return &L261124i_cTSCameraSmoothFirstPersonController_Constructor;
}
