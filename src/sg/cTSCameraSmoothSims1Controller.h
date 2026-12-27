#pragma once
// cTSCameraSmoothSims1Controller (lane 261123q): the Sims 1 style camera of a lot (the class factory 0xb48000, class id
// 0x0af75334, in cTSCommonCOMDirector's list). A camera controller (sg/cTSCameraGenericController.h) that is also a
// message target (it hears 0x62ba7b42 / 0x62ba7b43 and sets a flag), with a settings interface of its own: zoom levels
// with a pitch and a distance each, headings, smoothed movement (counted steps toward a target), a followed object, and
// seven saved camera matrices (bookmarks).
//
// The image's classes (RTTI) and ours:
//
//   class cITSCameraSmoothSims1Controller : public virtual cITSCameraGenericController   (31 slots; a vbptr)
//   class cTSCameraSmoothSims1Controller : public cTSCameraGenericController, public cIGZMessageTarget,
//                                          public virtual cITSCameraSmoothSims1Controller   (0x47c bytes)
//
//   +0x000 the class's own vtable 0xe859dc (generic's three slots, then eleven of its own), +0x004 the vbptr (vbtable
//          0xe85b54), +0x008..0x058 the generic controller's members
//   +0x058 the message target face (vtable 0xe85a18: QueryInterface, AddRef, Release, DoMessage 0xb46fa0)
//   +0x05c..0x448 the members below
//   +0x448 vtordisp, +0x44c the behaviour face (vtable 0xe85a2c, 15 slots)
//   +0x450 vtordisp, +0x454 the generic face (vtable 0xe85a6c, 19 slots), its vbptr +0x458 (0xe85b6c)
//   +0x45c vtordisp, +0x460 the message face (vtable 0xe85abc: DoMessage(void *) 0xb46fd0)
//   +0x464 the template's vtable 0xe85ad0 (the deleting destructor 0x35a340, delete 0x47c), its vbptr +0x468 (0xe85b74),
//          the count +0x46c
//   +0x470 vtordisp, +0x474 the settings face (vtable 0xe85ad8, 31 slots), its vbptr +0x478 (0xe85b84)
//
// Bodies and their `this` (MSVC's rule, the image's too): own slots object + 0; QueryInterface 0xb49d00, AddRef 0xb466f0,
// Release 0xb49fe0 and DoMessage 0xb46fa0 the message target face (+0x58, the first base that declares them); OnQuery
// 0xb48110 and the event registry slots 12-14 the behaviour face (+0x44c); the generic overrides +0x454; DoMessage(void *)
// +0x460; the deleting destructor +0x464; the settings slots +0x474. The hooks' adapters subtract these offsets.
#include "compgeom/CompGeom.h"
#include "game/owned.h"
#include "gz/cIGZMessageTarget.h"
#include "misc/Quaternion.h"
#include "rz/GameAllocator.h"
#include "sg/cTSCameraGenericController.h"
#include "sg/cTSCameraSmoothValue.h"

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

// The float lists the settings interface takes and the class keeps (vector operator= 0xb465a0, the library's).
using cTSCameraFloatVector = std::vector<float, GZServiceAllocator<float>>;

struct cTSCameraSims1Bookmark; // below
namespace nGZSceneGraph {
class cITransformNode; // sg/SGNodeInterfaces.h
class cIViewerRefNode; // sg/cIViewerRefNode.h
} // namespace nGZSceneGraph

// The settings interface (vtable 0xe85ad8; names tentative where the body says little: the members are named for what
// the class does with them, see the header's members).
class cITSCameraSmoothSims1Controller : public virtual cITSCameraGenericController {
public:
    static constexpr uint32_t kIid = 0xeaf75329;

    virtual void SetFollowEnabled(bool enable) = 0;                                          // 0 0xb4bb20
    virtual void SetInterpolationEnabled(bool enable) = 0;                                   // 1 0xb4aea0
    virtual void SetFollowTarget(cIGZUnknown *object, const char *part, uint32_t id) = 0;    // 2 0xb4b960
    virtual void SetFollowOffset(const nGZCompGeom::Vec3 *offset) = 0;                       // 3 0xb4bb00
    virtual void SetZoomLevels(const cTSCameraFloatVector *levels, const cTSCameraFloatVector *second) = 0; // 4 0xb4bbb0
    virtual void SetZoomLevel(int32_t index) = 0;                                            // 5 0xb4b600
    virtual void SetZoomCurves(const cTSCameraFloatVector *first, const cTSCameraFloatVector *second) = 0; // 6 0xb4b580
    virtual void SetZoomPitches(const cTSCameraFloatVector *degrees, const cTSCameraFloatVector *second) = 0; // 7 0xb4b810
    virtual void SetPitchSlope(float value) = 0;                                             // 8 0xb4bb50
    virtual void SetZoomScale(float value) = 0;                                              // 9 0xb4bb70
    virtual void SetHeadings(const cTSCameraFloatVector *headings) = 0;                      // 10 0xb4b800 (eax-ignored: none of the 3 direct callers reads it)
    virtual void SetHeadingIndex(int32_t index) = 0;                                         // 11 0xb4b5b0
    virtual void SetSmoothing(int32_t steps) = 0;                                            // 12 0xb4bb90
    virtual void SetMoveSmoothing(int32_t steps) = 0;                                        // 13 0xb4b950
    virtual void SetZoomRamp(float a, float b, float c, float d) = 0;                        // 14 0xb4b640
    virtual void PlaceFromViewer(nGZSceneGraph::cIViewerRefNode *viewer) = 0;                // 15 0xb495b0
    virtual bool GetFollowEnabled() = 0;                                                     // 16 0xb4bcd0
    virtual bool GetInterpolationEnabled() = 0;                                              // 17 0xb46710
    virtual float GetZoomFraction() = 0;                                                     // 18 0xb4d140
    virtual bool GetZoomRange(float *nearest, float *farthest) = 0;                          // 19 0xb4d250
    virtual uint32_t GetZoomLevelCount() = 0;                                                // 20 0xb49ae0
    virtual nGZCompGeom::Vec3 GetTargetPoint() = 0;                                          // 21 0xb46f30
    virtual nGZCompGeom::Vec3 GetCurrentPoint() = 0;                                         // 22 0xb46f00
    virtual float GetMoveTarget() = 0;                                                       // 23 0xb46f20
    virtual float GetMoveCurrent() = 0;                                                      // 24 0xb46ee0
    virtual float GetZoomCurrent() = 0;                                                      // 25 0xb46ec0
    virtual float GetNearClip() = 0;                                                         // 26 0xb46ef0
    virtual float GetFarClip() = 0;                                                          // 27 0xb46ed0
    // 28 0xb4bce0: the camera's position and orientation set, then put on the viewer node (when one is given).
    virtual void SetPose(nGZSceneGraph::cITransformNode *viewer, const nGZCompGeom::Vec3 *position,
                         const math::Quaternion *orientation) = 0;
    virtual const cTSCameraSims1Bookmark *CaptureCurrentBookmark() = 0;                      // 29 0xb48090
    virtual void RestoreBookmarkFrom(const cTSCameraSims1Bookmark *bookmark) = 0;            // 30 0xb4b900
};

// The smoothed values (cTSCameraSmoothFloat, cTSCameraSmoothVec3): sg/cTSCameraSmoothValue.h.

// A saved camera (a bookmark, 0x40 bytes): what CaptureBookmark 0xb4a920 takes from the controller and RestoreBookmark
// 0xb4a760 gives back; SaveState 0xb4aa40 / LoadState 0xb48f30 stream the seven of them.
struct cTSCameraSims1Bookmark {
    bool mValid;              // +0x00
    int32_t mZoomLevel;       // +0x04
    bool mZoomLevelValid;     // +0x08
    float mZoom;              // +0x0c: the zoom's current value
    int32_t mHeadingIndex;    // +0x10
    bool mHeadingValid;       // +0x14
    float mHeading;           // +0x18: the move's current value
    float mNearClip;          // +0x1c: the four smoothed values' current values
    float mFarClip;           // +0x20
    float mFieldOfView;       // +0x24
    float mPitchBlend;        // +0x28
    nGZCompGeom::Vec3 mPoint; // +0x2c: the point's current value
    int32_t mLevel;          // +0x38: streamed only (-1 when an old stream has none)
    int32_t mView;          // +0x3c
};
static_assert(sizeof(cTSCameraSims1Bookmark) == 0x40, "cTSCameraSims1Bookmark size");

// CopyParams 0xb4aef0's source: the camera's parameter block (its producer is not traced; the generic CopyParams 0xb4d9d0
// reads its parameter map at +0x9c, this class the lists and values before it). Empty lists and zero values mean "keep".
struct cTSCameraSims1Params {
    uint8_t mHead[0x24];                 // +0x00: not read by this class
    cTSCameraFloatVector mZoomLevels;    // +0x24: SetZoomLevels' first list (the zoom block is read only when non-empty)
    cTSCameraFloatVector mZoomCurveA;    // +0x30: SetZoomCurves (when non-empty)
    cTSCameraFloatVector mZoomCurveB;    // +0x3c
    cTSCameraFloatVector mZoomLevels2;   // +0x48: SetZoomLevels' second list
    cTSCameraFloatVector mZoomPitchesA;  // +0x54: SetZoomPitches (when non-empty), degrees
    cTSCameraFloatVector mZoomPitchesB;  // +0x60
    int32_t mZoomLevel;                  // +0x6c
    cTSCameraFloatVector mHeadings;      // +0x70: SetHeadings, then SetHeadingIndex (when non-empty)
    int32_t mHeadingIndex;               // +0x7c
    int32_t mSmoothing;                  // +0x80 (when non-zero)
    int32_t mMoveSmoothing;              // +0x84 (when non-zero)
    float mPitchSlope;                   // +0x88 (when above zero)
    float mZoomScale;                    // +0x8c (when above zero)
    cTSCameraFloatVector mZoomRamp;      // +0x90 (when exactly four)
    cTSCameraGenericController::ParamMap mParams; // +0x9c: the generic CopyParams' map (crc32 of the name -> value)
};
static_assert(offsetof(cTSCameraSims1Params, mZoomLevel) == 0x6c, "cTSCameraSims1Params mZoomLevel");
static_assert(offsetof(cTSCameraSims1Params, mZoomRamp) == 0x90, "cTSCameraSims1Params mZoomRamp");
static_assert(offsetof(cTSCameraSims1Params, mParams) == cTSCameraGenericController::kSourceParamsOffset,
              "cTSCameraSims1Params mParams");

// The settings face's missing record and the static the generic slot 6 resets to (owned statics: the image's cells).
TS2_OWNED_STATIC(nGZEvent::cEventAttribute, 1079b20); // the template's record for an unknown event (0xb46c10, 0xb46cf0)
TS2_OWNED_STATIC(nGZCompGeom::Vec3, 10fb378);         // the image's .bss: zero
TS2_OWNED_STATIC(nGZCompGeom::Vec3, 10fb36c);         // up, (0, 0, 1) (XC entry 677 copies 0x1079b60): ComputePose

// The class's registry (0xb49e80; the original's map is the game global 0x10fb3ac): a copy of the generic controller's
// registry with the fifteen Sims 1 events added.
struct cTSCameraSmoothSims1ControllerRegistry {
    // 0xb49e80 (cdecl): the holder 0xb455d0 first (once: the generic controller's events 0xb45960, then this with each
    // Sims 1 event), the map (built on first use from the generic registry 0xb49310 as it then stands), then a non-zero
    // `id` stores `*attribute`. Not inlined: hooked.
    __declspec(noinline) static nGZEvent::cEventAttributeMap *__cdecl RegistryFor(uint32_t id,
                                                                                const nGZEvent::cEventAttribute *attribute);
    static nGZEvent::cEventAttributeMap *Registry(); // the default record, id 0
    static void ResetRegistryForTest();              // tests only: the holder and the map run again (generic's too)
};

// The Sims 1 events (records at 0x1079cfc.. in the image; {id, name, 1, kind, 1, 4}).
namespace s1camevents {
inline constexpr nGZEvent::cEventAttribute kAxis1 = {0xbb6c7808, "Axis1", 1, 0xbb22dd17, 1, 4};
inline constexpr nGZEvent::cEventAttribute kAxis2 = {0x3b6c780f, "Axis2", 1, 0xbb22dd17, 1, 4};
inline constexpr nGZEvent::cEventAttribute kAxis7 = {0xdb6600d0, "Axis7", 1, 0xbb22dd17, 1, 4};
inline constexpr nGZEvent::cEventAttribute kStartTransMovement = {0x5c17e3eb, "StartTransMovement", 1, 0x5b661bfd, 1, 4};
inline constexpr nGZEvent::cEventAttribute kContinueTransMovement = {0x1c17e40e, "ContinueTransMovement", 1, 0x5b661bfd, 1, 4};
inline constexpr nGZEvent::cEventAttribute kStartZoomMovement = {0xbc17e412, "StartZoomMovement", 1, 0x5b661bfd, 1, 4};
inline constexpr nGZEvent::cEventAttribute kContinueZoomMovement = {0x9c17e415, "ContinueZoomMovement", 1, 0x5b661bfd, 1, 4};
inline constexpr nGZEvent::cEventAttribute kStartRotMovement = {0x9c17e418, "StartRotMovement", 1, 0x5b661bfd, 1, 4};
inline constexpr nGZEvent::cEventAttribute kContinueRotMovement = {0xbc17e41c, "ContinueRotMovement", 1, 0x5b661bfd, 1, 4};
inline constexpr nGZEvent::cEventAttribute kEndRotMovement = {0xcbc63aab, "EndRotMovement", 1, 0x7b256782, 1, 4};
inline constexpr nGZEvent::cEventAttribute kZoomInMax = {0xcbbd0c23, "ZoomInMax", 1, 0x7b256782, 1, 4};
inline constexpr nGZEvent::cEventAttribute kZoomOutMax = {0xcbbd0c3a, "ZoomOutMax", 1, 0x7b256782, 1, 4};
inline constexpr nGZEvent::cEventAttribute kSavePosition = {0xebbd1a55, "SavePosition", 1, 0x7b22dd0f, 1, 4};
inline constexpr nGZEvent::cEventAttribute kRestorePosition = {0x4bbd1a98, "RestorePosition", 1, 0x7b22dd0f, 1, 4};
inline constexpr nGZEvent::cEventAttribute kRestorePositionWithoutInterpolation = {
    0xedd2f89e, "RestorePositionWithoutInterpolation", 1, 0x7b22dd0f, 1, 4};
} // namespace s1camevents

class cTSCameraSmoothSims1Controller : public cTSCameraGenericController,
                                       public cIGZMessageTarget,
                                       public virtual cITSCameraSmoothSims1Controller {
    using Behavior = cTSCameraGenericControllerBehavior;

public:
    static constexpr size_t kSize = 0x47c;
    static constexpr uint32_t kClassId = 0x0af75334;  // the factory's class id (0xb48080)
    static constexpr uint32_t kIidSelf = 0x4ddffa06;  // QueryInterface: the object itself
    static constexpr uint32_t kIidMessage2 = 0x452294aa; // QueryInterface: the message face (+0x460)
    static constexpr int kMessageTargetOffset = 0x58; // cIGZMessageTarget (QueryInterface / AddRef / Release / DoMessage)
    static constexpr int kBehaviorOffset = 0x44c;
    static constexpr int kGenericOffset = 0x454;
    static constexpr int kMessage2Offset = 0x460;
    static constexpr int kTemplateOffset = 0x464;
    static constexpr int kSettingsOffset = 0x474;
    // DoMessage's messages: 0x62ba7b42 sets the flag +0x206, 0x62ba7b43 clears it (Shutdown unregisters both).
    static constexpr uint32_t kMessageOn = 0x62ba7b42;
    static constexpr uint32_t kMessageOff = 0x62ba7b43;
    static constexpr float kDegreesToRadians = 0.017453292f;

    cTSCameraSmoothSims1Controller(); // 0xb45b70 (the most-derived flag on the stack, ret 4)
    cTSCameraSmoothSims1Controller(const cTSCameraSmoothSims1Controller &) = delete;
    cTSCameraSmoothSims1Controller &operator=(const cTSCameraSmoothSims1Controller &) = delete;
    ~cTSCameraSmoothSims1Controller() override; // 0xb46210, inlined into 0x35a340 (the deleting destructor)

    // 0xb48000 (cdecl): a new object, answered as its behaviour face (null when the allocation fails).
    static nGZEvent::cIAbstractBehavior *__cdecl Create();
    static uint32_t __cdecl ClassId(); // 0xb48080

    // ---- own slots (+0; generic's 0-2, then these) ----
    virtual void SetTargetPoint(const nGZCompGeom::Vec3 *point);   // 3 0xb4aeb0: the point's target
    // 4 0xb4cd90 (ret 8; both arguments unread): the point's target one smoothing span ahead along the velocity
    // (+0x1a8), or kept where it is when the velocity is about zero. (eax-ignored: the callers, Update 0xb4c1b0 and
    // OnQuery 0xb48110, read nothing after it.)
    virtual void StepPointByVelocity(uint32_t ms, nGZSceneGraph::cIViewerRefNode *viewer);
    virtual void SnapToTargets();                                  // 5 0xb4bc60: every smoothed value at its target
    // 6 0xb4a920: the camera saved into bookmark `index` (0-6), then message 0xed5059d3 sent. (eax-ignored: the callers
    // 0xb48090, SaveState 0xb4aa40 and OnQuery 0xb48110 read nothing after it.)
    virtual void CaptureBookmark(uint32_t index);
    // 7 0xb4a760: bookmark `index` (0-6, when saved) set as the targets, following off. (eax-ignored: the callers
    // 0xb4b900, LoadState 0xb48f30 and OnQuery 0xb48110 read nothing after it.)
    virtual void RestoreBookmark(uint32_t index);
    // 8 0xb49360 (ret 4): when `other` is a Sims 1 controller (QueryInterface 0x4ddffa06), its orientation, heading
    // offset and smoothed values copied (each current value, then its target set). Answers the Release's count, or 0
    // when `other` is not one (the original's eax; declared as such).
    virtual uint32_t CopyStateFrom(cTSCameraGenericController *other);
    virtual void ZoomSegment(int32_t *lower, uint32_t *upper, float *t, float zoom); // 9 0xb4d1c0 (eax-ignored: the slot-9 calls in Update, the bookmarks and 0xb48f30 overwrite eax next)
    virtual float ClampToZoomRange(float zoom);                    // 10 0xb46e90
    // UNKNOWN: slots 11 and 12 are the image's folded empty body; their purpose is not established.
    virtual void UnidentifiedSlot11();                                      // 11 shared_vf_140fe0 (folded): nothing
    virtual void UnidentifiedSlot12();                                      // 12 shared_vf_140fe0 (folded): nothing
    // 13 0xb4cec0 (ret 0x10): the camera's eye and orientation for a viewing `distance`, from the current values
    // (`current`) or the targets: the pitch's tangent (+0xac, or with interpolation the two pitch lists at the zoom
    // segment of `distance`, blended by the fourth smoothed value), the eye on the heading (plus +0x1fc) around the
    // point plus the follow offset, the orientation looking at that point turned by +0x1ec. Returns `orientation`.
    virtual math::Quaternion *ComputePose(nGZCompGeom::Vec3 *eye, math::Quaternion *orientation, float distance,
                                          bool current);

    // ---- cIGZUnknown (+0x58, and every face's slots 0-2 through thunks) ----
    bool QueryInterface(uint32_t iid, void **out) override; // 0xb49d00
    uint32_t AddRef() override;                             // 0xb466f0: the template's count
    uint32_t Release() override;                            // 0xb49fe0: the template's Release

    // ---- cIGZMessageTarget ----
    bool DoMessage(cGZMessage *message) override; // 0xb46fa0

    // ---- cIAbstractBehavior (+0x44c) ----
    bool OnQuery(uint32_t type, uint32_t arg1, void *data) override;     // 0xb48110: the camera events (the body's comment)
    uint32_t GetEventCount() override;                                    // 0xb49a90
    nGZEvent::cAttributeIDRange GetEventIds() override;                   // 0xb46990
    // The face's other slots stay the template's (inherited, as in cTSCameraGenericController): vtordisp thunks step
    // from the face to the template (`sub ecx, [ecx-4]; mov eax, [ecx-0x448]; add ecx, [eax+0x10]; add ecx, -0x438`):
    //   slot 3 OnEvent 0x35a5ac -> 0xb480c0, slot 5 Notify 0x35a6c9 -> 0xb4ab50, slot 6 Ask 0x35a4f1 -> 0xb47ec0,
    //   slot 8 Connect 0x35a3a6 -> 0xb46dd0, slot 9 Disconnect 0x35a3f5 -> 0xb46f60 (the generic class's hooks),
    //   slots 7 / 10 0x35a686 -> 0x377e0, slot 11 IsActive 0x35a5d9 -> 0xa3bdb0 (folded, not hooked).
    nGZEvent::cEventAttribute GetEventAttribute(uint32_t event) override; // 0xb46cf0

    // ---- cIGZMessageTarget2 (+0x460) ----
    bool DoMessage(void *message) override; // 0xb46fd0: the follow motion's key messages, five passed to OnQuery

    // ---- cITSCameraGenericController (+0x454) ----
    bool Init() override;                                          // 0xb48cc0
    bool Shutdown() override;                                      // 0xb4bbe0
    void CopyParams(const void *source) override;                  // 0xb4aef0: `source` a cTSCameraSims1Params
    void EnableMessages(bool enable, void *context) override;      // 0xb4ac70: the centre-of-interest marker
    void UnidentifiedSlot6(uint32_t) override;                                 // 0xb4b730: the follow motion stopped
    // 0xb4a000: the defaults: the follow motion snapped to zero (tolerances 0.0025 / 0.05, 20 steps) and stopped through
    // the settings slots, the pitch, the smoothed values' steps, tolerances and first targets, the five default zoom
    // levels with their second list and the eight headings (both through the settings slots, level and heading 0), the
    // curves and pitch lists emptied, the bookmarks invalid, then every smoothed value snapped (own slot 5).
    void Reset() override;
    // 0xb49af0: the camera put on the scene `node` (a cICompositionTreeNode *) belongs to: unless a saved state was
    // loaded, the point centred on the root's bounds and the zoom at the middle level; then the heading and zoom
    // level applied again.
    void PlaceOnScene(nGZSceneGraph::cICompositionTreeNode *node) override;
    void Update(uint32_t ms, nGZSceneGraph::cIViewerRefNode *viewer) override; // 0xb4c1b0: one frame (the body's comment)
    // 0xb4aa40: the camera written to `stream` as the seven bookmarks, the first being the
    // camera now (LoadState 0xb48f30 reads it).
    bool SaveState(ifaces::cIGZOStream *stream) override;
    // 0xb48f30: the camera read back from `stream`: the old single state before version 3,
    // else the bookmarks, bookmark 0 then restored and snapped to.
    bool LoadState(ifaces::cIGZIStream *stream) override;
    void RegisterBindings(cITSCameraBindingTable *table) override; // 0xb475b0
    float FieldOfView() override;                                       // 0xb475a0 (7 bytes): the smoothed value +0x128

    // ---- cITSCameraSmoothSims1Controller (+0x474) ----
    void SetFollowEnabled(bool enable) override;
    void SetInterpolationEnabled(bool enable) override;
    void SetFollowTarget(cIGZUnknown *object, const char *part, uint32_t id) override;
    void SetFollowOffset(const nGZCompGeom::Vec3 *offset) override;
    void SetZoomLevels(const cTSCameraFloatVector *levels, const cTSCameraFloatVector *second) override;
    void SetZoomLevel(int32_t index) override;
    void SetZoomCurves(const cTSCameraFloatVector *first, const cTSCameraFloatVector *second) override;
    void SetZoomPitches(const cTSCameraFloatVector *degrees, const cTSCameraFloatVector *second) override;
    void SetPitchSlope(float value) override;
    void SetZoomScale(float value) override;
    void SetHeadings(const cTSCameraFloatVector *headings) override;
    void SetHeadingIndex(int32_t index) override;
    void SetSmoothing(int32_t steps) override;
    void SetMoveSmoothing(int32_t steps) override;
    void SetZoomRamp(float a, float b, float c, float d) override;
    // 0xb495b0: the camera placed where `viewer`'s first view looks from (used unchecked).
    void PlaceFromViewer(nGZSceneGraph::cIViewerRefNode *viewer) override;
    bool GetFollowEnabled() override;
    bool GetInterpolationEnabled() override;
    float GetZoomFraction() override;
    bool GetZoomRange(float *nearest, float *farthest) override;
    uint32_t GetZoomLevelCount() override;
    nGZCompGeom::Vec3 GetTargetPoint() override;
    nGZCompGeom::Vec3 GetCurrentPoint() override;
    float GetMoveTarget() override;
    float GetMoveCurrent() override;
    float GetZoomCurrent() override;
    float GetNearClip() override;
    float GetFarClip() override;
    // 0xb4bce0 (ret 0xc): own slots 0 / 1 take the position and orientation; with a viewer, the camera's transform (the
    // generic face's GetPosition / GetOrientation) is put on it through SetTransform when it differs from the node's
    // local transform (any coordinate beyond 32 ulps; the rotation may match as is or negated), and message 0xad07f2ce
    // is then posted (not urgent) through the cached message server, when there is one.
    void SetPose(nGZSceneGraph::cITransformNode *viewer, const nGZCompGeom::Vec3 *position,
                 const math::Quaternion *orientation) override;
    const cTSCameraSims1Bookmark *CaptureCurrentBookmark() override;
    void RestoreBookmarkFrom(const cTSCameraSims1Bookmark *bookmark) override;

    static constexpr unsigned kBookmarks = 7;

    cTSCameraFloatVector mZoomRamp;       // +0x05c: four floats (SetZoomRamp)
    int32_t mZoomLevel;                   // +0x068 (SetZoomLevel)
    float mRestoredZoom;                  // +0x06c: a restored bookmark's zoom, clamped to the levels (RestoreBookmark)
    cTSCameraFloatVector mZoomLevels;     // +0x070: descending (GetZoomRange: back nearest, front farthest)
    cTSCameraFloatVector mZoomCurveA;     // +0x07c
    cTSCameraFloatVector mZoomCurveB;     // +0x088
    cTSCameraFloatVector mZoomPitchesA;   // +0x094: radians
    cTSCameraFloatVector mZoomPitchesB;   // +0x0a0: radians
    float mPitchSlope;                    // +0x0ac
    float mZoomScale;                     // +0x0b0
    cTSCameraSmoothFloat mMove;           // +0x0b4 (SetMoveSmoothing)
    cTSCameraSmoothFloat mZoom;           // +0x0d0 (GetZoomFraction compares its current value with the levels)
    cTSCameraSmoothFloat mNearClip;       // +0x0ec
    cTSCameraSmoothFloat mFarClip;        // +0x108
    cTSCameraSmoothFloat mFieldOfView;    // +0x124 (generic slot 18 answers its current value)
    cTSCameraSmoothFloat mPitchBlend;     // +0x140
    cTSCameraSmoothVec3 mPoint;           // +0x15c (own slot 3)
    ManagerRef mMarker;                   // +0x188: counted, released at destruction
    cTSCameraFloatVector mZoomLevels2;    // +0x18c (SetZoomLevels' second list)
    cTSCameraFloatVector mHeadings;       // +0x198
    int32_t mHeadingIndex;                // +0x1a4
    float mVelocityX, mVelocityY, mVelocityZ; // +0x1a8 (generic slot 6 clears them)
    int32_t mSmoothing;                   // +0x1b4 (SetSmoothing)
    float mPanRepeat;                     // +0x1b8 (Reset: 1)
    ManagerRef mFollowObject;             // +0x1bc (SetFollowTarget)
    ManagerRef mFollowResolved;           // +0x1c0: released when the follow target changes or following stops
    std::string mFollowPart;              // +0x1c4
    uint32_t mFollowId;                   // +0x1dc
    nGZCompGeom::Vec3 mFollowOffset;      // +0x1e0
    math::Quaternion mOrientationTurn;    // +0x1ec (the identity): turns the looking orientation (ComputePose)
    float mHeadingOffset;                 // +0x1fc: added to the heading (ComputePose)
    bool mZoomLevelValid;                 // +0x200: cleared by SetZoomLevel
    bool mHeadingValid;                   // +0x201: cleared by SetHeadingIndex
    bool mFollowEnabled;                  // +0x202
    uint8_t mPadding203;                     // +0x203
    bool mPlaced;                         // +0x204: set by LoadState; PlaceOnScene places the camera on the scene while clear
    bool mInterpolationEnabled;           // +0x205 (true)
    bool mMessageFlag;                    // +0x206 (DoMessage)
    uint8_t mPadding207;                     // +0x207
    uint32_t mZoomMouseY;                 // +0x208 (Reset: 0)
    cTSCameraSmoothFloat mKeyTurn;        // +0x20c (generic slot 6)
    cTSCameraSmoothFloat mKeyZoom;        // +0x228 (generic slot 6)
    cTSCameraSmoothVec3 mKeyPan;          // +0x244 (generic slot 6)
    float mKeyRotationSpeed, mKeyZoomSpeed, mKeyZoomScale, mKeyTranslationSpeed; // +0x270 (Reset: 5, 5, 1, 0)
    cTSCameraSims1Bookmark mBookmarks[kBookmarks]; // +0x280 (slots 29 / 30 use the first)
    ManagerRef mEffectsManager;                    // +0x440
    float mDeadZone;                               // +0x444 (Reset: 1)
};

// The RVA hooks' entry points (src/hook/tables/cTSCameraSmoothSims1Controller.cpp). Each takes the `this` the game's
// thunks deliver (the static positions above) and calls the body qualified (inlined).
struct cTSCameraSmoothSims1ControllerAdapters {
    using Self = cTSCameraSmoothSims1Controller;
    static Self *At(void *face, int offset) { return reinterpret_cast<Self *>(static_cast<uint8_t *>(face) - offset); }
    static Self *FromMessage(void *face) { return At(face, Self::kMessageTargetOffset); }
    static Self *FromBehavior(void *face) { return At(face, Self::kBehaviorOffset); }
    static Self *FromGeneric(void *face) { return At(face, Self::kGenericOffset); }
    static Self *FromSettings(void *face) { return At(face, Self::kSettingsOffset); }

    // The template's slot 0 (+0x464): the deleting destructor (flag 1: free the 0x47c bytes).
    static void *__fastcall Delete(void *face, void *, uint32_t flags);                          // 0x35a340
    // The template's own GetEventAttribute (template + 0x10; reached through the template's own tables while a camera
    // controller is part-built or part-destroyed): the generic registry's record, else 0x1079b20.
    static nGZEvent::cEventAttribute *__fastcall TemplateGetEventAttribute(void *face, void *, nGZEvent::cEventAttribute *out,
                                                                           uint32_t event);    // 0xb46c10
    static nGZEvent::cEventAttributeMap *__cdecl GenericRegistry();                             // 0xb49310
    // Own (+0).
    static void __fastcall SetTargetPoint(Self *self, void *, const nGZCompGeom::Vec3 *point); // 0xb4aeb0
    static void __fastcall StepPointByVelocity(Self *self, void *, uint32_t ms, nGZSceneGraph::cIViewerRefNode *viewer);     // 0xb4cd90
    static void __fastcall SnapToTargets(Self *self, void *);                                   // 0xb4bc60
    static void __fastcall CaptureBookmark(Self *self, void *, uint32_t index);                 // 0xb4a920
    static void __fastcall RestoreBookmark(Self *self, void *, uint32_t index);                 // 0xb4a760
    static uint32_t __fastcall CopyStateFrom(Self *self, void *, cTSCameraGenericController *other); // 0xb49360
    static math::Quaternion *__fastcall ComputePose(Self *self, void *, nGZCompGeom::Vec3 *eye,
                                                    math::Quaternion *orientation, float distance, bool current); // 0xb4cec0
    static void __fastcall ZoomSegment(Self *self, void *, int32_t *lower, uint32_t *upper, float *t, float zoom); // 0xb4d1c0 (eax-ignored: see the method)
    static float __fastcall ClampToZoomRange(Self *self, void *, float zoom);                   // 0xb46e90
    // The message target face (+0x58).
    static bool __fastcall QueryInterface(void *face, void *, uint32_t iid, void **out);        // 0xb49d00
    static uint32_t __fastcall AddRef(void *face, void *);                                      // 0xb466f0
    static uint32_t __fastcall Release(void *face, void *);                                     // 0xb49fe0
    static bool __fastcall DoMessage(void *face, void *, cGZMessage *message);                  // 0xb46fa0
    // The behaviour face (+0x44c).
    static bool __fastcall OnQuery(void *face, void *, uint32_t type, uint32_t arg1, void *data); // 0xb48110
    static uint32_t __fastcall GetEventCount(void *face, void *);                             // 0xb49a90
    static nGZEvent::cAttributeIDRange *__fastcall GetEventIds(void *face, void *, nGZEvent::cAttributeIDRange *out); // 0xb46990
    static nGZEvent::cEventAttribute *__fastcall GetEventAttribute(void *face, void *, nGZEvent::cEventAttribute *out,
                                                                   uint32_t event);            // 0xb46cf0
    // The message face (+0x460).
    static bool __fastcall DoMessage2(void *face, void *, void *message);                       // 0xb46fd0
    // The generic face (+0x454).
    static bool __fastcall Init(void *face, void *);                                            // 0xb48cc0
    static bool __fastcall Shutdown(void *face, void *);                                        // 0xb4bbe0
    static void __fastcall CopyParams(void *face, void *, const void *source);                  // 0xb4aef0
    static void __fastcall EnableMessages(void *face, void *, bool enable, void *context);      // 0xb4ac70
    static void __fastcall RegisterBindings(void *face, void *, cITSCameraBindingTable *table); // 0xb475b0
    static void __fastcall UnidentifiedSlot6(void *face, void *, uint32_t a);                               // 0xb4b730
    static void __fastcall Update(void *face, void *, uint32_t ms, nGZSceneGraph::cIViewerRefNode *viewer); // 0xb4c1b0
    static void __fastcall Reset(void *face, void *);                                           // 0xb4a000
    static void __fastcall PlaceOnScene(void *face, void *, nGZSceneGraph::cICompositionTreeNode *node); // 0xb49af0
    static bool __fastcall SaveState(void *face, void *, ifaces::cIGZOStream *stream);          // 0xb4aa40
    static bool __fastcall LoadState(void *face, void *, ifaces::cIGZIStream *stream);          // 0xb48f30
    static float __fastcall FieldOfView(void *face, void *);                                         // 0xb475a0
    // The settings face (+0x474).
    static void __fastcall SetFollowEnabled(void *face, void *, bool enable);                   // 0xb4bb20
    static void __fastcall SetInterpolationEnabled(void *face, void *, bool enable);            // 0xb4aea0
    static void __fastcall SetFollowTarget(void *face, void *, cIGZUnknown *object, const char *part, uint32_t id); // 0xb4b960
    static void __fastcall SetFollowOffset(void *face, void *, const nGZCompGeom::Vec3 *offset); // 0xb4bb00
    static void __fastcall SetZoomLevels(void *face, void *, const cTSCameraFloatVector *a, const cTSCameraFloatVector *b); // 0xb4bbb0
    static void __fastcall SetZoomLevel(void *face, void *, int32_t index);                     // 0xb4b600
    static void __fastcall SetZoomCurves(void *face, void *, const cTSCameraFloatVector *a, const cTSCameraFloatVector *b); // 0xb4b580
    static void __fastcall SetZoomPitches(void *face, void *, const cTSCameraFloatVector *a, const cTSCameraFloatVector *b); // 0xb4b810
    static void __fastcall SetPitchSlope(void *face, void *, float value);                        // 0xb4bb50
    static void __fastcall SetZoomScale(void *face, void *, float value);                         // 0xb4bb70
    static void __fastcall SetHeadings(void *face, void *, const cTSCameraFloatVector *headings); // 0xb4b800 (eax-ignored: no direct caller reads it)
    static void __fastcall SetHeadingIndex(void *face, void *, int32_t index);                  // 0xb4b5b0
    static void __fastcall SetSmoothing(void *face, void *, int32_t steps);                     // 0xb4bb90
    static void __fastcall SetMoveSmoothing(void *face, void *, int32_t steps);                 // 0xb4b950
    static void __fastcall SetZoomRamp(void *face, void *, float a, float b, float c, float d); // 0xb4b640
    static void __fastcall PlaceFromViewer(void *face, void *, nGZSceneGraph::cIViewerRefNode *viewer); // 0xb495b0
    static bool __fastcall GetFollowEnabled(void *face, void *);                                // 0xb4bcd0
    static bool __fastcall GetInterpolationEnabled(void *face, void *);                         // 0xb46710
    static float __fastcall GetZoomFraction(void *face, void *);                                // 0xb4d140
    static bool __fastcall GetZoomRange(void *face, void *, float *nearest, float *farthest);   // 0xb4d250
    static uint32_t __fastcall GetZoomLevelCount(void *face, void *);                           // 0xb49ae0
    static nGZCompGeom::Vec3 *__fastcall GetTargetPoint(void *face, void *, nGZCompGeom::Vec3 *out);  // 0xb46f30
    static nGZCompGeom::Vec3 *__fastcall GetCurrentPoint(void *face, void *, nGZCompGeom::Vec3 *out); // 0xb46f00
    static float __fastcall GetMoveTarget(void *face, void *);                                  // 0xb46f20
    static float __fastcall GetMoveCurrent(void *face, void *);                                 // 0xb46ee0
    static float __fastcall GetZoomCurrent(void *face, void *);                                 // 0xb46ec0
    static float __fastcall GetNearClip(void *face, void *);                                    // 0xb46ef0
    static float __fastcall GetFarClip(void *face, void *);                                     // 0xb46ed0
    static const cTSCameraSims1Bookmark *__fastcall CaptureCurrentBookmark(void *face, void *); // 0xb48090
    static void __fastcall RestoreBookmarkFrom(void *face, void *, const cTSCameraSims1Bookmark *bookmark); // 0xb4b900
    static void __fastcall SetPose(void *face, void *, nGZSceneGraph::cITransformNode *viewer,
                                   const nGZCompGeom::Vec3 *position, const math::Quaternion *orientation); // 0xb4bce0
    // 0xb460e0: the shared cAbstractBehaviorTypeT<cGenericControllerV, cRefSingleThreaded> base-part destructor.
    static void __fastcall DestroyTemplatePart(void *self, void *);
};

// 0xb45b70's hook: our constructor (`??0cTSCameraSmoothSims1Controller@@QAE@XZ`, thiscall with the most-derived flag on
// the stack), named for the linker by /alternatename in cTSCameraSmoothSims1Controller.cpp.
extern "C" const uint8_t L261123q_cTSCameraSmoothSims1Controller_Constructor;
inline const void *CameraSmoothSims1ControllerConstructor() { return &L261123q_cTSCameraSmoothSims1Controller_Constructor; }
