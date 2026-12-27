#pragma once
// cTSAudioAmbienceLayer: one ambient sound of the ambience system, as a property set describes it: a freshness score (a
// sound the ambience manager plays), a loop (a sound the sound manager plays), or both. RVAs are 1.18.0.187; the
// original's module is built for size.
//
// The layer is on while the product of its "EnabledPrimitiveIds" is not 0. In a pass it gathers points from the scene
// partitions that have all of its AND primitives and none of its NOT primitives. At the pass's end it starts or stops its
// sounds (a positional sound needs a point) and sends itself the new volumes, filter levels and loop position in an event;
// the sound renderer hands the event back on its thread, where the values are targets the layer moves towards on each
// update.
//
// Only cTSAudioAmbienceSystem::LoadLayers makes layers, so each carries our tables.
#include "audio/AudioInterfaces.h"
#include "audio/cITSAudioAmbienceLayer.h"
#include "audio/cITSAudioAmbiencePrimitive.h"
#include "audio/cTSAudioAmbiencePrimitiveAggregate.h"
#include "audio/cTSAudioAmbienceProperties.h"
#include "compgeom/CompGeom.h"
#include "game/owned.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/cRZString.h"
#include "sg/cTSCameraSmoothValue.h"

#include <bitset>
#include <cstddef>
#include <cstdint>
#include <vector>

class cITSAudioEvent;

TS2_OWNED_STATIC(audioambience::NameHash, 10cc690); // "defaultlayer", hashed by a static initialiser

class cTSAudioAmbienceLayer : public cITSAudioAmbienceLayer, public cIGZSndUpdateTarget, public cIGZSndEventHandler {
public:
    static constexpr uint32_t kSize = 0x2d8;

    // How a sound is placed. A layer's own property set may leave it to the default layer's.
    enum SpatialMode : uint32_t {
        kFlat = 1,       // "2d" or "none": heard everywhere alike
        kPositional = 2, // "3d" or "dynamic": heard from the points gathered
    };

    explicit cTSAudioAmbienceLayer(const cGZPersistResourceKey &key); // 0x23b70c
    ~cTSAudioAmbienceLayer() noexcept override;                       // 0x23ba0a / deleting 0x23baf1 (slot 10)
    cTSAudioAmbienceLayer(const cTSAudioAmbienceLayer &) = delete;
    cTSAudioAmbienceLayer &operator=(const cTSAudioAmbienceLayer &) = delete;

    // ---- cIGZUnknown (every face) ----
    bool QueryInterface(uint32_t riid, void **out) override; // 0x23c565; thunks 0x23c59e / 0x23c5a6
    uint32_t AddRef() override;                              // folded 0x15e520; thunks 0x1f4daf / 0x1f4db7
    uint32_t Release() override;                             // 0x23d140; thunks 0x23d155 / 0x23d15d

    // ---- cITSAudioAmbienceLayer ----
    bool Init() override;                                                       // 0x23c0c1
    bool Shutdown() override;                                                   // 0x23d830
    void OnSeconds(uint32_t seconds) override;                                  // folded 0x300a0
    void BeginPass(const AudioAmbienceState *state) override;                   // 0x23bb13
    void VisitPartition(cITSAudioAmbienceScenePartition *partition) override;   // 0x23e094
    void EndPass() override;                                                    // 0x23be6d
    void SetActive(bool active) override;                                       // 0x23d447

    // ---- on the sound renderer's thread ----
    void Update(uint32_t elapsed) override;       // +4 slot 3, 0x23ded1
    bool HandleEvent(cIGZUnknown *event) override; // +8 slot 3, 0x23bd8a

    // ---- loading ----
    bool Load(const cGZPersistResourceKey &key); // 0x23c5ae: false without the property set; keeps what the set leaves out
    // 0x23c155: fills `aggregate` with the primitives of a list of names. A primitive's name may be followed by the name
    // of a property holding its response curve.
    void LoadGlobalPrimitives(const cIGZString &names, cTSAudioAmbiencePrimitiveAggregate &aggregate);
    using PartitionPrimitives = std::vector<cRZAutoRefCount<cITSAudioAmbiencePartitionPrimitive>>;
    void LoadPartitionPrimitives(const cIGZString &names, PartitionPrimitives &primitives); // 0x23bb81
    SpatialMode ParseSpatialMode(const cIGZString &name);                                   // 0x23dd36: 0 when unknown

    // ---- the sounds ----
    void StartScore(); // 0x23d959
    void StopScore();  // 0x23dc3b
    void StartLoop();  // 0x23da9f
    void StopLoop();   // 0x23dcc0
    void SendScorePoints();     // 0x23e271, 0x23e19b: at most nine of a positional score's points
    void AverageLoopPosition(); // 0x23e51e, 0x23e287: where a positional loop is heard from
    void SetTargets(cITSAudioEvent &event); // 0x23d165

    // Each tells the manager of a new value of a playing sound.
    void ApplyScoreVolume(float volume);                      // 0x23d555
    void ApplyScoreLowPass(float level);                      // 0x23d4d9
    void ApplyScoreHighPass(float level);                     // 0x23d45d
    void ApplyLoopVolume(float volume);                       // 0x23d7d3
    void ApplyLoopPosition(const nGZCompGeom::Vec3 &position); // 0x23d699
    void ApplyLoopLowPass(float level);                       // 0x23d632
    void ApplyLoopHighPass(float level);                      // 0x23d5cb

    enum Flag : uint32_t {
        kHasLoop,
        kHasScore, // and the ambience manager has loaded it
        kLoopPlaying,
        kScorePlaying,
        kScoreLowPass, // the layer drives the filter
        kScoreHighPass,
        kLoopLowPass,
        kLoopHighPass,
        kFlagCount
    };

    uint32_t mRefCount = 0;                               // +0x0c
    cRZString mName{"undefined"};                         // +0x10
    std::bitset<kFlagCount> mFlags;                       // +0x30
    cGZPersistResourceKey mKey;                           // +0x34
    audioambience::PropertySetRef mProperties;            // +0x44
    PartitionPrimitives mRequired;                        // +0x48 a partition must have all of these ...
    PartitionPrimitives mExcluded;                        // +0x54 ... and none of these
    AudioAmbiencePointList mPoints;                       // +0x60 this pass's
    uint32_t mPointCount = 0;                             // +0x68
    cTSAudioAmbiencePrimitiveAggregate mEnabled{0.0f};    // +0x6c
    cTSAudioAmbiencePrimitiveAggregate mScoreVolume{1.0f};   // +0x8c
    cTSAudioAmbiencePrimitiveAggregate mLoopVolume{1.0f};    // +0xac
    cTSAudioAmbiencePrimitiveAggregate mScoreLowPass{0.0f};  // +0xcc
    cTSAudioAmbiencePrimitiveAggregate mScoreHighPass{0.0f}; // +0xec
    cTSAudioAmbiencePrimitiveAggregate mLoopLowPass{0.0f};   // +0x10c
    cTSAudioAmbiencePrimitiveAggregate mLoopHighPass{0.0f};  // +0x12c
    uint32_t mScoreGroup = 0;                             // +0x14c
    cRZString mScoreName;                                 // +0x150
    uint64_t mScoreId = 0;                                // +0x170 the hashed name
    cRZString mLoopName;                                  // +0x178
    float mScoreMinDistance = 2.0f;                       // +0x198
    float mLoopMinDistance = 2.0f;                        // +0x19c
    uint64_t mLoopId = 0;                                 // +0x1a0
    uint32_t mLoopInstance = 0;                           // +0x1a8 the sound manager's id for the playing loop: the layer's address
    float mLoopMaxLagDistance = 0.0f;                     // +0x1ac the loop's position is never further from its target
    // The values heard, moving towards the last pass's; and what the managers were last told.
    cTSCameraSmoothVec3 mLoopPosition;                    // +0x1b0
    nGZCompGeom::Vec3 mLastLoopPosition;                  // +0x1dc (not initialised)
    nGZCompGeom::Vec3 mLoopCentre;                        // +0x1e8 AverageLoopPosition's answer (not initialised)
    cTSCameraSmoothFloat mLoopVolumeSmooth;               // +0x1f4
    float mLastLoopVolume = -1.0f;                        // +0x210
    cTSCameraSmoothFloat mScoreVolumeSmooth;              // +0x214
    float mLastScoreVolume = -1.0f;                       // +0x230
    cTSCameraSmoothFloat mScoreLowPassSmooth;             // +0x234
    cTSCameraSmoothFloat mScoreHighPassSmooth;            // +0x250
    cTSCameraSmoothFloat mLoopHighPassSmooth;             // +0x26c
    cTSCameraSmoothFloat mLoopLowPassSmooth;              // +0x288
    float mLastScoreLowPass = -1.0f;                      // +0x2a4
    float mLastScoreHighPass = -1.0f;                     // +0x2a8
    float mLastLoopHighPass = -1.0f;                      // +0x2ac
    float mLastLoopLowPass = -1.0f;                       // +0x2b0
    SpatialMode mScoreSpatialMode{};                      // +0x2b4
    SpatialMode mLoopSpatialMode{};                       // +0x2b8
    nGZCompGeom::Vec3 mListenerPosition;                  // +0x2bc the pass's (not initialised)
    float mScoreMasterVolume = 1.0f;                      // +0x2c8
    float mAverageWeightInfluence = kMinWeightInfluence;  // +0x2cc
    bool mActive = false;                                 // +0x2d0

    // Just over 1, to spare AverageLoopPosition a division by 0 for a point straight ahead.
    static constexpr float kMinWeightInfluence = 1.00000095f; // 0x3f800008

private:
    bool IsHeard(SpatialMode mode); // whether a sound of this mode should play after this pass
};

static_assert(sizeof(cTSAudioAmbienceLayer) == cTSAudioAmbienceLayer::kSize, "cTSAudioAmbienceLayer size");
static_assert(offsetof(cTSAudioAmbienceLayer, mFlags) == 0x30, "mFlags");
static_assert(offsetof(cTSAudioAmbienceLayer, mPoints) == 0x60, "mPoints");
static_assert(offsetof(cTSAudioAmbienceLayer, mLoopHighPass) == 0x12c, "mLoopHighPass");
static_assert(offsetof(cTSAudioAmbienceLayer, mScoreId) == 0x170, "mScoreId");
static_assert(offsetof(cTSAudioAmbienceLayer, mLoopInstance) == 0x1a8, "mLoopInstance");
static_assert(offsetof(cTSAudioAmbienceLayer, mLoopCentre) == 0x1e8, "mLoopCentre");
static_assert(offsetof(cTSAudioAmbienceLayer, mLoopLowPassSmooth) == 0x288, "mLoopLowPassSmooth");
static_assert(offsetof(cTSAudioAmbienceLayer, mScoreSpatialMode) == 0x2b4, "mScoreSpatialMode");
static_assert(offsetof(cTSAudioAmbienceLayer, mActive) == 0x2d0, "mActive");
