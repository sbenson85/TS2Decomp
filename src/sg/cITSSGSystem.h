#pragma once
#include "gz/cGZEventReflector.h" // nGZEvent::cIAbstractBehavior

#include <cstdint>
#include <vector>

// nTSSG::cITSSGSystem, the scene-graph system service's pure interface, split out of cTSSGSystem.h so callers that only
// call the system's virtuals need not pull in the concrete class. cTSSGSystem.h includes this header.
struct tagRECT; // RECT (windows.h)

namespace nTSSG {

// nTSSG::cITSSGSystem: the system's interface (slots 15-88 of the primary face, after cIAbstractBehavior's 0-14). The
// manager getters (slots 32-66) hand out the held reference uncounted.
class cITSSGSystem : public nGZEvent::cIAbstractBehavior {
public:
    struct Color4 {
        float v[4];
    };

    virtual void SetUnidentifiedC0(void *object) = 0;     // 15: the object module (cIObjectModule)
    virtual void AdvanceCounters(int32_t delta) = 0;      // 16
    virtual void Update() = 0;                            // 17
    virtual void SetMinFrameTime(uint32_t value) = 0;     // 18
    virtual void SetParserValue(uint32_t value) = 0;      // 19
    virtual void PostLoadLot(uint32_t lotId) = 0;         // 20
    virtual void PreloadAnimations() = 0;                 // 21
    virtual bool HasModel(const char *name, const uint32_t *group) = 0; // 22
    virtual void FindModel(const char *name, const uint32_t *group, const char *fallback, uint32_t iid, void **out,
                           const char *unused) = 0;       // 23
    virtual bool FindShape(const char *name, void **out) = 0; // 24
    virtual bool FindAnimResource(const uint32_t *key, const char *name, uint32_t arg3, void **out,
                                  uint8_t force) = 0;     // 25
    virtual bool FindAnimation(const char *name, void **out, uint8_t force) = 0; // 26
    virtual uint8_t SetUpCinematic(const char *name, const std::vector<int16_t> *ids, uint8_t mirrored,
                                   uint8_t playNow, uint8_t objectHiding, uint8_t cinematicHiding,
                                   int32_t *error) = 0; // 27
    virtual uint8_t PlayCinematic(int32_t start, int32_t *error) = 0; // 28
    virtual void EndCinematic(uint8_t abort) = 0;         // 29
    virtual void SetPrerenderFramesLeft(uint32_t value) = 0;  // 30
    virtual void RequestNhoodRefresh() = 0;               // 31
    virtual void *GetUnidentifiedC0() = 0;                // 32: the object module (cIObjectModule)
    virtual void *GetSceneManager() = 0;                  // 33
    virtual void *GetWallManager() = 0;                   // 34
    virtual void *GetFenceManager() = 0;                  // 35
    virtual void *GetPoolManager() = 0;                   // 36
    virtual void *GetLotSkirt() = 0;                      // 37
    virtual void *GetFloorManager() = 0;                  // 38
    virtual void *GetTerrain() = 0;                       // 39
    virtual void *GetNHoodTerrain() = 0;                  // 40
    virtual void *GetNHoodOccupants() = 0;                // 41
    virtual void *GetVideoBroadcastManager() = 0;         // 42
    virtual void *GetLotImposterDisplay() = 0;            // 43
    virtual void *GetNHoodAutomata() = 0;                 // 44
    virtual void *GetOverlayManager(int32_t index) = 0;   // 45
    virtual void *GetQueryStrategyManager() = 0;          // 46
    virtual void *GetLightRigManager() = 0;               // 47
    virtual void *GetLightMapManager() = 0;               // 48
    virtual void *GetLightingManager() = 0;               // 49
    virtual void *GetShadowManager() = 0;                 // 50
    virtual void *GetAnimManager() = 0;                   // 51
    virtual void *GetAnimTimer() = 0;                     // 52
    virtual void *GetViewService() = 0;                   // 53
    virtual void *GetCinematicController() = 0;           // 54
    virtual uint8_t IsCinematicHeld() = 0;                // 55
    virtual bool IsCinematicPlaying() = 0;                // 56
    virtual uint32_t GetPrerenderFramesLeft() = 0;            // 57
    virtual void *GetRoofManager() = 0;                   // 58
    virtual void *GetLotImposterManager() = 0;            // 59
    virtual void *Get3DUIManager() = 0;                   // 60
    virtual void *GetRugManager() = 0;                    // 61
    virtual void *GetCurvedPoolManager() = 0;             // 62
    virtual void *GetTerrainCutoutManager() = 0;          // 63
    virtual void *GetTerrainSnowManager() = 0;            // 64
    virtual void *GetAwningManager() = 0;                 // 65
    virtual void *GetSeasonManager() = 0;                 // 66
    virtual void *GetRenderStrategy() = 0;      // 67
    virtual uint8_t DisplayPaths() = 0;                   // 68
    virtual uint8_t DisplayLookAtBoxes() = 0;             // 69
    virtual uint8_t DisplayMissingAnimations() = 0;       // 70
    virtual uint8_t AnimationPrediction() = 0;            // 71
    virtual bool BackgroundPrediction() = 0;              // 72
    virtual float GetLotTunable(int32_t which) = 0;       // 73
    virtual bool UnidentifiedConfigSlot25(uint32_t first, uint32_t second, uint32_t third) = 0;      // 74
    virtual uint8_t CapturePostEffects(const tagRECT *rect, void *target, const tagRECT *targetRect) = 0; // 75
    virtual bool LoadEntry(uint32_t group, const char *name) = 0; // 76
    virtual bool SaveEntry(uint32_t group, const char *name) = 0; // 77
    virtual Color4 GetColor(uint32_t index) = 0;          // 78
    virtual bool GetLotBounds(void *out) = 0;             // 79
    virtual float *GetCameraPosition() = 0;               // 80
    virtual float *GetCameraDirection() = 0;              // 81
    virtual float *GetActorBounds() = 0;                  // 82
    virtual void FillTarget(void *target) = 0;            // 83
    virtual void LoadDataFile(const char *path) = 0;      // 84
    virtual int32_t CheckDataFile(const char *path) = 0;  // 85
    virtual uint32_t GetRenderInsideVisibleObjects() = 0; // 86
    virtual void RefreshDetailFloat() = 0;                // 87
    virtual ~cITSSGSystem() = default;                    // 88
};

} // namespace nTSSG
