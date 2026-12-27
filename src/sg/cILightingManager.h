#pragma once
#include "gz/cIGZUnknown.h"

#include <cstdint>

// nTSSG::cILightingManager, the scene graph lighting manager's pure interface, split out of cLightingManager.h so
// callers that only call its virtuals need not pull in the concrete manager. cLightingManager.h includes this header.
namespace nTSSG {

class cILightSettings; // sg/cLightSettings.h
class cISceneManager;  // sg/cSceneManager.h

// A direction or colour triple, returned by value from the interface's shade slots.
struct cLightVector {
    float x, y, z;
};

// nTSSG::cILightingManager (vtable 0xdb5e90, 46 slots; the manager's face at +0). The slots in the original's order;
// the RVAs are the manager's.
class cILightingManager : public cIGZUnknown {
public:
    virtual bool Init() = 0;                                                       // 3 0x2d98c0
    virtual bool Shutdown() = 0;                                                   // 4 0x2e2b60
    virtual void LoadLightingFiles() = 0;                                          // 5 0x2df8a0
    virtual void SetupLot(cISceneManager *sceneManager) = 0;                       // 6 0x2d10b0
    // ReleaseWorld and ReleaseLot accept the scene manager but neither body reads it.
    virtual void ReleaseWorld(cISceneManager *sceneManager) = 0;                                // 7 0x2d3820
    virtual void SetupNeighborhood(cISceneManager *sceneManager) = 0;              // 8 0x2d1300
    virtual void ReleaseLot(cISceneManager *sceneManager) = 0;                                  // 9 0x2d3910
    virtual void Update() = 0;                                                     // 10 0x2df430
    virtual void PrepareObjectLighting(void *object) = 0;                          // 11 0x2d14b0
    virtual void ResetObjectLighting(void *object) = 0;                            // 12 0x2d39f0
    virtual void ApplyObjectLighting(void *object, const char *name) = 0;          // 13 0x2e4c40
    virtual void SetObjectStrength(void *object, uint32_t unused, float strength, uint32_t unused2) = 0; // 14 0x2d2610
    virtual void UpdateObjectStrength(void *object, void *source, float strength, uint32_t unused) = 0;  // 15 0x2d2720
    virtual void AmbientAt(float x, float y, float *out) = 0;                      // 16 0x2d7980
    virtual void AmbientForNormal(uint32_t unused, const float *normal, float *out) = 0; // 17 0x2d7930
    virtual void SetSkyLightEnabled(uint8_t enabled) = 0;                          // 18 0x2e1010
    virtual void SelectLightSet(const char *name) = 0;                             // 19 0x2e1020
    virtual void Refresh() = 0;                                                    // 20 0x2d8370
    virtual void AddSample(const float *values, float weight) = 0;                 // 21 0x2cbd40
    virtual bool FindLightingFile(const char *name) = 0;                           // 22 0x2d0db0
    virtual const char *Name() = 0;                                                // 23 0x2ded30
    virtual uint32_t SkyMode() = 0;                                                // 24 shared 0x145520
    virtual cILightSettings *LightSettings() = 0;                                  // 25 0x2db060
    virtual uint8_t SkyLightEnabled() = 0;                                         // 26 shared 0x2296b0
    virtual cLightVector UIShade() = 0;                                            // 27 0x2e3690
    virtual cLightVector FlatShade() = 0;                                          // 28 0x2d8310
    virtual cLightVector Environment() = 0;                                        // 29 0x2d4e20
    virtual cLightVector NegatedDirection() = 0;                                   // 30 0x2df7e0
    virtual cLightVector ShadowTint() = 0;                                         // 31 0x2df860
    virtual float SunVisibility(const float *p) = 0;                               // 32 0x2e31d0
    virtual bool AmbientImageAt(const float *xy, float *out) = 0;                  // 33 0x2df290
    virtual float Luminance(uint32_t key) = 0;                                     // 34 0x2ded50
    virtual float SampleLuminance(int16_t index) = 0;                              // 35 0x2e0320
    virtual uint32_t LotValue(uint32_t id) = 0;                                    // 36 0x2d9480
    virtual uint32_t SetLotValue(uint32_t id, uint32_t value) = 0;                 // 37 0x2e29b0
    virtual ~cILightingManager() = default;                                        // 38 0x2cbc40 (deleting)
    virtual void LightOutdoorTiles() = 0;                                          // 39 0x2cbd90
    virtual void LightWalls() = 0;                                                 // 40 0x2cc660
    virtual void LightTiles() = 0;                                                 // 41 0x2cc370
    virtual void LightListedWalls() = 0;                                           // 42 0x2ccb80
    virtual void LightRoomsBySky(const uint8_t *lights, int32_t count) = 0;        // 43 0x2d1720
    virtual void LightListedBySky(const uint8_t *lights, int32_t count) = 0;       // 44 0x2d1ec0
    virtual void SendSkyLight(const uint8_t *lights, int32_t count) = 0;           // 45 0x2d2420
};

} // namespace nTSSG
