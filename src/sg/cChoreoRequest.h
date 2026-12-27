#pragma once
#include "compgeom/CompGeom.h" // RigidTransform3
#include "gz/cIGZUnknown.h"
#include "sg/cBlendFunction2.h" // cIBlendFunction2
#include "sg/cChoreoHandler.h"  // ChoreoFace
#include "sg/cIChoreoRequest.h"
#include "ts/CountedRef.h"

#include <cstddef>
#include <cstdint>

// nGZSceneDBAnim::cChoreoRequest (lane 261124s): the base of every choreography request (cChoreoRequestAnim, ...Loco,
// ...LookAt, nTSSG::cChoreoRequestAnimFromCamera). A request says what a scene node should play (an animation, a walk
// along a path, a look at a target), from when, how strongly, and when it ends; the node's choreography queue
// (cChoreoQueue) holds it and its handlers (sg/cChoreoHandler.h) make the active animations that play it. The base keeps
// the times, the state and the settings every kind shares, saves and loads them, and decides when the request is done.
// RVAs are 1.18.0.187.
//
// The RTTI's bases: cChoreoRequest on virtual cIChoreoRequest, on virtual cIGZUnknown. MSVC 14.40 lays it out as the
// game's compiler did:
//   +0x00 the primary vtable (0xe620bc: the deleting destructor 0x9d61f0, SetStateWord, SetEndTickWord)
//   +0x04 vbptr: word 1 the cIGZUnknown (+0xcc), word 2 the cIChoreoRequest (+0xd4), relative to +4
//   +0x08 .. +0xc8 the members (below)
//   +0xc8 vtordisp, +0xcc the cIGZUnknown face (0xe620cc: QI 0x9d6c50, AddRef 0x9d62a0, Release 0x9d6cd0)
//   +0xd0 vtordisp, +0xd4 the cIChoreoRequest face (0xe620dc, 64 slots), +0xd8 its vbptr
// The image's face slots are vtordisp thunks, so a body's `this` is the face's place in the base layout: the hook rows
// take the adapters below.
namespace nGZSceneDBAnim {

class cChoreoRequest : public virtual cIChoreoRequest {
public:
    static constexpr uint32_t kSize = 0xdc;
    static constexpr int32_t kUnknown = 0xcc, kFace = 0xd4; // the virtual bases' places in the base layout

    // 0x9d5e80 (ret 4: the most-derived flag, which the body never reads): the defaults below. Abstract (Kind and slots
    // 36..38 are each subclass's), so only ever a base part.
    cChoreoRequest();
    // 0x9d6070: the counted members dropped (+0x70, then the source, the animation, the event handler, the blend).
    virtual ~cChoreoRequest();                    // primary slot 0 (the deleting destructor 0x9d61f0)
    virtual void SetStateWord(int32_t state);     // primary slot 1, shared 0x1eeb80: the state, nothing else
    virtual void SetEndTickWord(int32_t tick);    // primary slot 2, shared 0x1f9ac0: EndTick

    // cIGZUnknown (this = object + 0xcc).
    bool QueryInterface(uint32_t riid, void **ppv) override; // 0x9d6c50: 1 and 0x5aff30d6, counted
    uint32_t AddRef() override;                              // 0x9d62a0
    uint32_t Release() override;                             // 0x9d6cd0: the deleting destructor at 0

    // cIChoreoRequest (this = object + 0xd4). Kind, EndTickEstimate, TicksToTime and DurationTicks stay pure.
    bool Read(ifaces::cIGZIStream *stream) override;         // 0, 0x9d68a0
    bool Write(ifaces::cIGZOStream *stream) override;        // 1, 0x9d6d20
    void Update(int32_t now) override;                       // 2, 0x9d62c0
    void UpdateEvents(int32_t now) override;                 // 3, 0x9d7320
    void ShiftTimes(int32_t delta) override;                 // 4, 0x9d72c0
    void SetNode(void *node) override;                       // 5, 0x9d6f70
    void Cancel() override;                                  // 6, 0x9d6be0
    void SetState(int32_t tick, int32_t state, uint32_t notify) override; // 7, 0x9d6220
    void SetSource(void *source) override;                   // 8, 0x9d6f90
    void SetAnimation(void *animation) override;             // 9, 0x9d6f20
    void SetStartTick(int32_t tick) override;                // 10, 0x9d7210
    void SetProgress(float value) override;                  // 11, 0x9d7170
    void SetProgressEnd(float value) override;               // 12, 0x9d7000
    void SetEndMode(int32_t mode) override;                  // 13, shared 0x9d7070
    void SetRank(uint32_t value) override;                 // 14, shared 0x9d7190
    void SetWeight(float weight) override;                   // 15, 0x9d7230
    void SetBlend(cIBlendFunction2 *blend) override;         // 16, shared 0x9d7250
    void SetMirrored(bool value) override;                     // 17, 0x9d70d0
    void SetLoopCount(int32_t count) override;               // 18, shared 0x9d70f0
    void SetRate(float rate) override;                       // 19, shared 0x2b6ba0
    void SetAngle(float value) override;                   // 20, shared 0x9d70b0
    void SetAttachment(const nGZCompGeom::RigidTransform3 *transform, cIGZUnknown *object) override; // 21, 0x9d7110
    void SetPlacedTransform(const nGZCompGeom::RigidTransform3 *transform) override; // 22, 0x9d71e0
    void SetSkeletonLocalTransform(const nGZCompGeom::RigidTransform3 *transform) override; // 23, 0x9d71b0
    void SetEventHandler(void *handler) override;            // 24, 0x9d7020
    void SetTopLevel(bool value) override;                     // 25, 0x9d7090
    void SetAnimTime(float time) override;                   // 26, shared 0x9d6fe0
    void *Node() override;                                   // 28, shared 0x9d6630
    bool IsCancelled() override;                             // 29, shared 0x9d6880
    int32_t State() override;                                // 30, 0x9d72b0
    bool StateWasSet() override;                             // 31, 0x9d66a0
    bool IsRunning() override;                               // 32, 0x9d6830
    void *Source() override;                                 // 33, shared 0x2675e0
    void *Animation() override;                              // 34, shared 0x266bc0
    int32_t StartTick() override;                            // 35, 0x9d72a0
    int32_t CurrentTick() override;                          // 39, shared 0x2b6360
    float Progress() override;                               // 40, 0x9d6c40
    double ProgressEnd() override;                           // 41, 0x9d6650
    int32_t EndMode() override;                              // 42, shared 0x2b6330
    uint32_t Rank() override;                              // 43, shared 0x2b6310
    float Weight() override;                                 // 44, 0x9d7480
    cIBlendFunction2 *Blend() override;                      // 45, shared 0x9d7490
    bool IsMirrored() override;                                  // 46, 0x9d6890
    int32_t LoopCount() override;                            // 47, shared 0x9d6c20
    bool Repeats() override;                                 // 48, 0x9d6850
    float Rate() override;                                   // 49, shared 0x2b6350
    float Angle() override;                                // 50, shared 0x9d6690
    const nGZCompGeom::RigidTransform3 *AttachTransform() override; // 51, 0x9d6c30 (4 bytes)
    cIGZUnknown *AttachNode() override;                        // 52, shared 0x262570
    const nGZCompGeom::RigidTransform3 *PlacedTransform() override; // 53, 0x9d6d10 (4 bytes)
    const nGZCompGeom::RigidTransform3 *SkeletonLocalTransform() override; // 54, 0x9d6d00 (4 bytes)
    void *EventHandler() override;                           // 55, 0x9d6660
    bool HasStarted() override;                              // 56, 0x9d6680 (4 bytes)
    bool IsSynced() override;                                // 57, 0x9d6670 (4 bytes)
    int32_t SyncTick() override;                             // 58, shared 0x9d6290
    float SyncedStartTime() override;                        // 59, shared 0x9d6280
    bool IsDone() override;                                  // 60, 0x9d66b0
    bool IsTopLevel() override;                                  // 61, 0x9d6820 (4 bytes)
    float AnimTime() override;                               // 62, shared 0x9d6640
    int32_t EndTick() override;                              // 63, shared 0x9d6270

    using FaceRef = fx::CountedRef<ChoreoFace>; // counted through the face's vbptr word 1

    uint32_t mRefCount = 0;            // +0x08
    void *mNode = nullptr;             // +0x0c the scene node's choreography queue face (uncounted)
    int32_t mState = kNew;             // +0x10 only rises (SetState)
    bool mStateWasSet = false;         // +0x14
    FaceRef mSource;                   // +0x18
    FaceRef mAnimation;                // +0x1c a cIAnimResource face
    FaceRef mEventHandler;             // +0x20
    int32_t mStartTick = kNoTick;      // +0x24
    int32_t mEndTick = kNoEnd;         // +0x28
    float mProgress = 0.0f;            // +0x2c
    float mProgressEnd = 1.0f;         // +0x30
    int32_t mEndMode = 5;              // +0x34 how IsDone decides
    uint32_t mRank = 0;              // +0x38
    float mWeight = 1.0f;              // +0x3c
    fx::CountedRef<cIBlendFunction2> mBlend; // +0x40
    bool mMirrored = false;              // +0x44
    int32_t mLoopCount = 1;            // +0x48
    float mRate = 1.0f;                // +0x4c
    float mAngle = 0.0f;             // +0x50
    nGZCompGeom::RigidTransform3 mAttachTransform = kIdentity; // +0x54
    fx::CountedRef<cIGZUnknown> mAttachNode; // +0x70 counted through its own vtable
    nGZCompGeom::RigidTransform3 mPlacedTransform = kIdentity; // +0x74
    nGZCompGeom::RigidTransform3 mSkeletonLocalTransform = kIdentity; // +0x90
    int32_t mCurrentTick = kNoTick;    // +0xac
    bool mStarted = false;             // +0xb0
    bool mSynced = false;              // +0xb1
    int32_t mSyncTick = kNoEnd;        // +0xb4
    float mSyncedStartTime = 2147483392.0f; // +0xb8 (0x4efffffe)
    bool mIsTopLevel = true; // +0xbc (cIChoreoRequest::SetTopLevel)
    float mAnimTime = 0.0f;            // +0xc0
    bool mCancelled = false;           // +0xc4

private:
    static constexpr nGZCompGeom::RigidTransform3 kIdentity = {{0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f, 1.0f}};
};
static_assert(sizeof(cChoreoRequest) == cChoreoRequest::kSize && offsetof(cChoreoRequest, mRefCount) == 0x08 &&
                  offsetof(cChoreoRequest, mSource) == 0x18 && offsetof(cChoreoRequest, mBlend) == 0x40 &&
                  offsetof(cChoreoRequest, mAttachTransform) == 0x54 && offsetof(cChoreoRequest, mAttachNode) == 0x70 &&
                  offsetof(cChoreoRequest, mCurrentTick) == 0xac && offsetof(cChoreoRequest, mSyncTick) == 0xb4 &&
                  offsetof(cChoreoRequest, mCancelled) == 0xc4,
              "cChoreoRequest layout");

// The hook entries' targets: the image's entry points (direct calls from the subclasses, and the bodies behind the
// image's vtordisp thunks), each the class's member called qualified (no dispatch).
struct cChoreoRequestAdapters {
    static void __fastcall Destruct(cChoreoRequest *self, void *);
    static cChoreoRequest *__fastcall DeletingDestructor(cChoreoRequest *self, void *, uint32_t flags);
    static bool __fastcall QueryInterface(void *unknown, void *, uint32_t riid, void **ppv);
    static uint32_t __fastcall AddRef(void *unknown, void *);
    static uint32_t __fastcall Release(void *unknown, void *);
    static bool __fastcall Read(void *face, void *, ifaces::cIGZIStream *stream);
    static bool __fastcall Write(void *face, void *, ifaces::cIGZOStream *stream);
    static void __fastcall Update(void *face, void *, int32_t now);
    static void __fastcall UpdateEvents(void *face, void *, int32_t now);
    static void __fastcall ShiftTimes(void *face, void *, int32_t delta);
    static void __fastcall SetNode(void *face, void *, void *node);
    static void __fastcall Cancel(void *face, void *);
    static void __fastcall SetState(void *face, void *, int32_t tick, int32_t state, uint32_t notify);
    static void __fastcall SetSource(void *face, void *, void *source);
    static void __fastcall SetAnimation(void *face, void *, void *animation);
    static void __fastcall SetStartTick(void *face, void *, int32_t tick);
    static void __fastcall SetProgress(void *face, void *, float value);
    static void __fastcall SetProgressEnd(void *face, void *, float value);
    static void __fastcall SetWeight(void *face, void *, float weight);
    static void __fastcall SetMirrored(void *face, void *, bool value);
    static void __fastcall SetAttachment(void *face, void *, const nGZCompGeom::RigidTransform3 *t, cIGZUnknown *o);
    static void __fastcall SetPlacedTransform(void *face, void *, const nGZCompGeom::RigidTransform3 *t);
    static void __fastcall SetSkeletonLocalTransform(void *face, void *, const nGZCompGeom::RigidTransform3 *t);
    static void __fastcall SetEventHandler(void *face, void *, void *handler);
    static void __fastcall SetTopLevel(void *face, void *, bool value);
    static int32_t __fastcall State(void *face, void *);
    static bool __fastcall StateWasSet(void *face, void *);
    static bool __fastcall IsRunning(void *face, void *);
    static int32_t __fastcall StartTick(void *face, void *);
    static float __fastcall Progress(void *face, void *);
    static double __fastcall ProgressEnd(void *face, void *);
    static float __fastcall Weight(void *face, void *);
    static bool __fastcall IsMirrored(void *face, void *);
    static bool __fastcall Repeats(void *face, void *);
    static void *__fastcall EventHandler(void *face, void *);
    static bool __fastcall IsDone(void *face, void *);
};

// The compiler's constructor (`??0cChoreoRequest@nGZSceneDBAnim@@QAE@XZ`): the hook on 0x9d5e80.
extern "C" const uint8_t AN_cChoreoRequest_Constructor;

} // namespace nGZSceneDBAnim
