#pragma once
// The base of everything a shader's pass keeps counted: the part interface (cIShaderComponent) and the template level
// cShaderComponentT<I> under the parts and under cShader itself. See src/sg/SGShaderControllers.h for the slot lists.
#include "gz/cIGZUnknown.h"

#include <cstdint>

namespace nGZGraphic4 {
class cIDeviceEnum;
class cIDeviceState;
} // namespace nGZGraphic4

namespace nGZSceneGraph {

struct ShaderKey;
struct ShaderFrame;
struct cGeometryRenderContext;

// The part interface (iid 0x9c544810): slots 3-13, which every shader part has.
class cIShaderComponent : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0x9c544810;

    virtual void Reset() = 0;                       // 3
    virtual void SetRegistered(bool on) = 0;        // 4: the byte Release checks
    virtual bool IsRegistered() = 0;                // 5
    virtual uint32_t GetHash() = 0;                 // 6
    virtual bool IsEquivalent(cIShaderComponent *other) = 0;       // 7
    // 8 (ret 0x10): can the device run the part for `key` (a pass's setup); computes the hash.
    virtual bool Init(nGZGraphic4::cIDeviceEnum *caps, const ShaderKey *key, bool hardware, bool report) = 0;
    virtual void RecordState(nGZGraphic4::cIDeviceState *state, const ShaderKey *key) = 0; // 9: into the pass's state block
    virtual uint32_t GetDynamicStateFlags() = 0;    // 10
    virtual void Apply(cGeometryRenderContext *ctx, ShaderFrame *frame) = 0; // 11
    virtual void PrepareDevice(nGZGraphic4::cIDeviceState *device, const ShaderKey *key) = 0; // 12: set the part up for a key
    virtual void EndState(cGeometryRenderContext *ctx) = 0;           // 13
};

// The material manager's unregister (slot 27 of what GetCachedQueriedObject answers), Release's call.
void UnregisterShaderPart(cIGZUnknown *part);

template <class I> class cShaderComponentT : public I {
public:
    // One copy per I of each body here: cIAttributeEdithShapeColor's are 0x2460b0 (this), 0x246ca0 (the destructor) and
    // 0x253cf0 (QueryInterface).
    cShaderComponentT() : mRefCount(0), mRegistered(false) {}
    virtual ~cShaderComponentT() {} // slot I::kSlots

    // 0 (0x253cf0): 1, cIShaderComponent's iid and I's give this, counted.
    bool QueryInterface(uint32_t iid, void **out) override
    {
        if (out == nullptr) return false;
        if (iid != 1 && iid != cIShaderComponent::kIid && iid != I::kIid) return false;
        *out = this;
        this->AddRef();
        return true;
    }
    uint32_t AddRef() override { return ++mRefCount; }
    // 2 (one body per I::kSlots): the count; at zero a registered part leaves the material manager, then the deleting
    // destructor (slot I::kSlots) with 1, and 0.
    uint32_t Release() override
    {
        if (--mRefCount != 0) return mRefCount;
        if (mRegistered) UnregisterShaderPart(this);
        delete this;
        return 0;
    }
    void Reset() override {}
    void SetRegistered(bool on) override { mRegistered = on; }
    bool IsRegistered() override { return mRegistered; }

    uint32_t mRefCount; // +4
    bool mRegistered;   // +8
};

} // namespace nGZSceneGraph
