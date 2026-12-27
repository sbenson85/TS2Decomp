#pragma once
#include "gz/cIGZUnknown.h"
#include "ts/EffectsTransform.h"
#include "ts/cTSEffectsManager.h" // cITSVisualEffect

#include <cstdint>

namespace nTSSG {

// cTSVisualEffect's slots past cITSVisualEffect's (src/ts/cTSVisualEffect.h, slots 11-19).
class cITSVisualEffectFull : public cITSVisualEffect {
public:
    virtual void SetParameters(uint32_t a, uint32_t b) = 0;                           // 11
    virtual bool EventAlias(uint32_t kind, const float *values, uint32_t count) = 0;  // 12
    virtual bool Event(uint32_t kind, const float *values, uint32_t count) = 0;       // 13
    virtual bool SetResource(uint32_t kind, cIGZUnknown *resource) = 0;               // 14
    virtual uint32_t *Values(uint32_t kind, void *unused, uint32_t *count) = 0;       // 15
    virtual uint32_t *ValuesRaw(uint32_t kind, void *unused, uint32_t *count) = 0;    // 16
    virtual cIGZUnknown *Resource(uint32_t kind) = 0;                                 // 17
    virtual fx::EffectsTransform *GetBlockA(fx::EffectsTransform *out) = 0;           // 18
    virtual fx::EffectsTransform *GetBlockB(fx::EffectsTransform *out) = 0;           // 19
};

} // namespace nTSSG
