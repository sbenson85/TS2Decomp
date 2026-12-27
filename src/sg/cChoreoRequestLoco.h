#pragma once
#include "sg/SGNodeInterfaces.h" // cICompositionTreeNode
#include "sg/cChoreoRequest.h"
#include "sg/cIChoreoRequestLoco.h"

#include <cstddef>
#include <cstdint>

// nGZSceneDBAnim::cChoreoRequestLoco (lane 261125a): the request a walk runs on (kind 2, slot 27): the locomotion helpers
// make one for each walk along a path (class 0x9c1d008c, the factory 0xa21150) and set its path, headings, speed and
// the gait's keys and slot weights; the locomotion handler plays it (cChoreoHandlerLoco) and the locomotion animation
// (cActiveAnimLoco) reads it as it runs. Its time is the distance walked along the path (the speed, or the integral of
// its speed blend, times the rate); its progress the share of the path walked; each update also sets the point on the
// path and the heading there. A request that follows another (its source, a walk too) takes the source's progress,
// speed and rate instead. RVAs are 1.18.0.187.
//
// The RTTI's bases: cChoreoRequest, and virtual cIChoreoRequestLoco (on virtual cIChoreoRequest). MSVC 14.40 lays it
// out as the game's compiler did:
//   +0x00 the primary vtable (0xe67040: the deleting destructor 0xa202b0, then the base's two)
//   +0x04 vbptr (0xe67200): words 1..3 the cIGZUnknown (+0x170), the cIChoreoRequest (+0x178), the
//         cIChoreoRequestLoco (+0x184), relative to +4
//   +0x08 .. +0xc8 cChoreoRequest's members, +0xc8 .. +0x16c ours (below)
//   +0x16c vtordisp, +0x170 the cIGZUnknown face (0xe67050)
//   +0x174 vtordisp, +0x178 the cIChoreoRequest face (0xe67060), +0x17c its vbptr (0xe67210)
//   +0x180 vtordisp, +0x184 the cIChoreoRequestLoco face (0xe67164, 39 slots), +0x188 its vbptr (0xe67218)
// Every face slot is a vtordisp thunk: a body's `this` is the face's place in this layout, so the hook rows take the
// adapters below.
namespace nGZSceneDBAnim {

#pragma warning(push)
#pragma warning(disable : 4250) // the base's overrides inherited via dominance (the intent)
class cChoreoRequestLoco : public cChoreoRequest, public virtual cIChoreoRequestLoco {
public:
    static constexpr uint32_t kSize = 0x18c;
    static constexpr int32_t kUnknown = 0x170, kFace = 0x178, kLocoFace = 0x184;
    static constexpr uint32_t kKind = 2;
    static constexpr uint32_t kClassId = 0x9c1d008c; // the factory's class, and the stream's magic
    static constexpr int32_t kSlotWeights = 20;

    // 0xa21150: a new request (counted 0), its cIGZUnknown (the allocator throws when out of memory).
    static void *Create();

    // 0xa1ff20 (ret 4: the most-derived flag): cChoreoRequest's, then the defaults below.
    cChoreoRequestLoco();
    // 0xa20140: the object dropped, the display node taken out (SetDisplayNode(0)), the speed blend and the path
    // dropped, then cChoreoRequest's (primary slot 0: the deleting destructor 0xa202b0).
    ~cChoreoRequestLoco() override;

    // cIGZUnknown (this = object + 0x170). 0xa216d0 (behind the vtordisp thunk 0xa216bb): 0xdc1d0085, else
    // cChoreoRequest's.
    bool QueryInterface(uint32_t riid, void **ppv) override;

    // cIChoreoRequest (this = object + 0x178); the rest are the base's.
    bool Read(ifaces::cIGZIStream *stream) override;  // 0, 0xa214e0 (thunk 0xa214d6)
    bool Write(ifaces::cIGZOStream *stream) override; // 1, 0xa22010 (thunk 0xa22001)
    void Update(int32_t now) override;                // 2, 0xa20330 (thunk 0xa20327)
    void Cancel() override;                           // 6, 0xa21520 (thunk 0xa21513)
    void SetMirrored(bool value) override;              // 17, 0xa221e0 (thunk 0xa221d1)
    uint32_t Kind() override;                         // 27, thunk 0x9dc7e4 into 0x15e570 (folded; not hooked)
    int32_t EndTickEstimate(bool forever) override;   // 36, 0xa20fa0 (thunk 0xa20f95)
    int32_t TicksToTime(float time) override;         // 37, 0xa21750 (thunk 0xa2173e)
    int32_t DurationTicks(bool forever) override;     // 38, 0xa21b60 (thunk 0xa21746)
    bool IsDone() override;                           // 60, 0xa21220 (thunk 0xa2120e)

    // cIChoreoRequestLoco (this = object + 0x184). The slots without an RVA are folded with other classes' bodies (the
    // base's setters and getters at the same distance from their face, among others; not hooked).
    void SetPath(void *path) override;                       // 0
    void SetStartHeading(float heading) override;            // 1, 0xa22260 (thunk 0xa22255)
    void SetEndHeading(float heading) override;              // 2
    void SetTurn(float turn) override;                       // 3
    void SetLocoState(uint32_t state) override;              // 4
    void SetDurationMs(float ms) override;                   // 5, 0xa222e0 (thunk 0xa222d7)
    void SetSpeed(float speed) override;                     // 6, 0xa22320 (thunk 0xa2230b)
    void SetSpeedBlend(cIBlendFunction2 *blend) override;    // 7, 0xa22290 (thunk 0xa2227f)
    void SetStartKey(float key) override;                    // 8, 0xa220a0 (thunk 0xa2208d)
    void SetStartPhase(float phase) override;                // 9
    void SetEndKey(float key) override;                      // 10
    void SetStartWeight(float weight) override;              // 11
    void SetTurnTicks(int32_t ticks) override;               // 12, 0xa22080 (thunk 0xa22076)
    void SetEndPhase(float phase) override;                  // 13
    void SetSlotWeight(int32_t index, float weight) override; // 14, 0xa221b0 (thunk 0xa2219f)
    void SetObjectCC(cIGZUnknown *object) override;          // 15, 0xa22140 (thunk 0xa22137)
    void SetDisplayNode(nGZSceneGraph::cICompositionTreeNode *node) override; // 16, 0xa220c0 (thunk 0xa220b1)
    void EndWalk(int32_t tick, bool toEndPose, bool addStill) override;      // 17, 0xa223b0 (thunk 0xa223a3)
    void *Path() override;                                   // 18
    float StartHeading() override;                           // 19, 0xa22380 (thunk 0xa22372)
    float EndHeading() override;                             // 20
    float Turn() override;                                   // 21
    uint32_t LocoState() override;                           // 22
    double DurationMs() override;                            // 23, 0xa22640 (thunk 0xa22634)
    float Speed() override;                                  // 24, thunk 0xa2264d into 0xa22660 (shared; not hooked)
    cIBlendFunction2 *SpeedBlend() override;                 // 25
    float StartKey() override;                               // 26, 0xa20f80 (thunk 0xa20f72)
    float StartPhase() override;                             // 27
    float StartWeight() override;                            // 28
    int32_t TurnTicks() override;                            // 29
    float EndKey() override;                                 // 30
    float EndPhase() override;                               // 31
    float SlotWeight(int32_t index) override;                // 32, 0xa21140 (thunk 0xa21137)
    cIGZUnknown *ObjectCC() override;                        // 33
    nGZSceneGraph::cICompositionTreeNode *DisplayNode() override; // 34
    float *Position() override;                              // 35
    float Heading() override;                                // 36
    float FinalHeading() override;                           // 37
    float PathTurn(bool smooth, float limit) override;       // 38, 0xa20e40 (thunk 0xa20e2c)

    FaceRef mPath;                                   // +0xc8 a cIPath face, counted through its vbptr word 1
    fx::CountedRef<cIGZUnknown> mObjectCC;           // +0xcc
    fx::CountedRef<nGZSceneGraph::cICompositionTreeNode> mDisplayNode; // +0xd0 the debug display's node
    fx::CountedRef<cIBlendFunction2> mSpeedBlend;    // +0xd4 the speed over the time since the start tick
    float mStartHeading = 0.0f;                      // +0xd8
    float mEndHeading = 0.0f;                        // +0xdc
    float mTurn = 0.0f;                              // +0xe0
    uint32_t mLocoState = 0;                         // +0xe4
    float mSpeed = 0.0f;                             // +0xe8 the distance along the path per tick
    float mAbsSpeed = 0.0f;                          // +0xec its size
    float mStartKey = -1.0f;                         // +0xf0
    float mStartPhase = 0.0f;                        // +0xf4
    float mStartWeight = 0.0f;                       // +0xf8
    int32_t mTurnTicks = kNoEnd;                     // +0xfc a turn in place's length
    float mEndKey = -1.0f;                           // +0x100
    float mEndPhase = 0.5f;                          // +0x104
    float mSlotWeights[kSlotWeights] = {1.0f};       // +0x108
    float mPosition[3] = {0.0f, 0.0f, 0.0f};         // +0x158 Update's point on the path
    float mHeading = 0.0f;                           // +0x164 Update's heading
    float mFinalHeading = 0.0f;                      // +0x168 the heading at the end
};
#pragma warning(pop)
static_assert(sizeof(cChoreoRequestLoco) == cChoreoRequestLoco::kSize && offsetof(cChoreoRequestLoco, mPath) == 0xc8 &&
                  offsetof(cChoreoRequestLoco, mObjectCC) == 0xcc &&
                  offsetof(cChoreoRequestLoco, mDisplayNode) == 0xd0 &&
                  offsetof(cChoreoRequestLoco, mSpeedBlend) == 0xd4 &&
                  offsetof(cChoreoRequestLoco, mStartHeading) == 0xd8 &&
                  offsetof(cChoreoRequestLoco, mLocoState) == 0xe4 && offsetof(cChoreoRequestLoco, mSpeed) == 0xe8 &&
                  offsetof(cChoreoRequestLoco, mStartKey) == 0xf0 &&
                  offsetof(cChoreoRequestLoco, mTurnTicks) == 0xfc &&
                  offsetof(cChoreoRequestLoco, mEndPhase) == 0x104 &&
                  offsetof(cChoreoRequestLoco, mSlotWeights) == 0x108 &&
                  offsetof(cChoreoRequestLoco, mPosition) == 0x158 &&
                  offsetof(cChoreoRequestLoco, mFinalHeading) == 0x168,
              "cChoreoRequestLoco layout");

// The hook entries' targets: the image's entry points (the bodies behind the image's vtordisp thunks), each the class's
// member called qualified (no dispatch).
struct cChoreoRequestLocoAdapters {
    static void __fastcall Destruct(cChoreoRequestLoco *self, void *);
    static cChoreoRequestLoco *__fastcall DeletingDestructor(cChoreoRequestLoco *self, void *, uint32_t flags);
    static bool __fastcall QueryInterface(void *unknown, void *, uint32_t riid, void **ppv);
    static bool __fastcall Read(void *face, void *, ifaces::cIGZIStream *stream);
    static bool __fastcall Write(void *face, void *, ifaces::cIGZOStream *stream);
    static void __fastcall Update(void *face, void *, int32_t now);
    static void __fastcall Cancel(void *face, void *);
    static void __fastcall SetMirrored(void *face, void *, bool value);
    static int32_t __fastcall EndTickEstimate(void *face, void *, bool forever);
    static int32_t __fastcall TicksToTime(void *face, void *, float time);
    static int32_t __fastcall DurationTicks(void *face, void *, bool forever);
    static bool __fastcall IsDone(void *face, void *);
    static void __fastcall SetStartHeading(void *loco, void *, float heading);
    static void __fastcall SetDurationMs(void *loco, void *, float ms);
    static void __fastcall SetSpeed(void *loco, void *, float speed);
    static void __fastcall SetSpeedBlend(void *loco, void *, cIBlendFunction2 *blend);
    static void __fastcall SetStartKey(void *loco, void *, float key);
    static void __fastcall SetTurnTicks(void *loco, void *, int32_t ticks);
    static void __fastcall SetSlotWeight(void *loco, void *, int32_t index, float weight);
    static void __fastcall SetObjectCC(void *loco, void *, cIGZUnknown *object);
    static void __fastcall SetDisplayNode(void *loco, void *, nGZSceneGraph::cICompositionTreeNode *node);
    static void __fastcall EndWalk(void *loco, void *, int32_t tick, bool toEndPose, bool addStill);
    static float __fastcall StartHeading(void *loco, void *);
    static double __fastcall DurationMs(void *loco, void *);
    static float __fastcall StartKey(void *loco, void *);
    static float __fastcall SlotWeight(void *loco, void *, int32_t index);
    static float __fastcall PathTurn(void *loco, void *, bool smooth, float limit);
};

// The compiler's constructor (`??0cChoreoRequestLoco@nGZSceneDBAnim@@QAE@XZ`): the hook on 0xa1ff20.
extern "C" const uint8_t AN_cChoreoRequestLoco_Constructor;

} // namespace nGZSceneDBAnim
