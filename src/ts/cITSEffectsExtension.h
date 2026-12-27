#pragma once
#include "sg/SGNodeInterfaces.h"

#include <cstdint>
#include <vector>

namespace nGZSceneGraph {

// The effect extension's own 23-slot face. Signatures are represented at their x86 ABI width; including the state arguments.
class cITSEffectsExtension : public virtual cIExtension {
public:
    static constexpr uint32_t kIid = 0x0bb263d5;
    // 0 (0xcc5e80): the owner node's tag (or its address) kept as the status text's name; always 1.
    virtual uint8_t CaptureOwnerName() = 0;
    // 1 (0xcc5ef0, ret 0x18): operation 0-4 on the effect named `name` at node `nodeName`; 1 on success, 0 otherwise.
    virtual uint8_t Dispatch(uint32_t operation, const char *name, const char *nodeName, uint32_t kind, uint32_t discriminator, uint32_t flag) = 0;
    // 2 (0xcc5480, ret 0x14): a new effect instance of the effects manager, registered; the instance, or null.
    virtual void *CreateEffect(uint32_t kind, const char *name, const char *nodeName, uint32_t discriminator, uint8_t flag) = 0;
    virtual bool CollectDiscriminators(const uint16_t *, std::vector<uint16_t> *) = 0;
    virtual bool RemoveByInstance(void *) = 0;
    virtual uint32_t RemoveEffect(const char *, const char *, uint32_t) = 0;
    virtual void *FindEffect(const char *, const char *, uint32_t) = 0;
    virtual void StopByKind(uint8_t, int32_t) = 0;
    virtual void RemoveByKind(uint32_t) = 0;
    virtual void ReleaseUnused(uint8_t) = 0;
    virtual void SetHidden(uint32_t) = 0;
    virtual void SetSuspended(uint32_t) = 0;
    virtual void SendEvent(uint32_t event, const float *values, uint32_t count) = 0;
    virtual void SetResource(uint32_t kind, cIGZUnknown *resource) = 0;
    virtual void Unbind() = 0;
    virtual void Bind() = 0;
    virtual uint8_t IsBound() = 0;
    virtual uint8_t HasRunningEffects() = 0;
    virtual void ReadRecords(void *stream) = 0; // 18 (0xcc61c0, ret 4)
    virtual void WriteRecords(void *) = 0;
    virtual void SetDebugEffect(uint8_t) = 0;
    virtual void SetUnidentified44(uint32_t) = 0;
    virtual void BuildStatusText() = 0;         // 22 (0xcc5810)
};

} // namespace nGZSceneGraph
