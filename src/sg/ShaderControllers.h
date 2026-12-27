#pragma once
// The scene graph's small shader parts (lane 261226h): five leaf classes over nGZSceneGraph::cShaderControllerT
// (sg/SGShaderControllers.h), each made only by the COM director's factory for its class. A material's shader keeps
// them in its passes; the material script commands (gz/Material*Commands.cpp) make and set them up:
//   cApplyColorScalarRadiance                   the drawn item's n-th standard light as the constant colour
//   cApplyForceDepthTestFailCondition           the depth test made to fail for all but the viewer's bound node
//   cApplyNonStandardLightState                 the drawn item's n-th fog or draw-state light as device state
//   cApplyStencilStateForOverlappingReflections the stencil marking the viewer's bound node (a mirror's own surface)
//   cShaderControllerNotify                     a message with a text whenever a draw applies the shader
//
// Standalone shape (docs/standalone-shape.md): the factories are hooked to Create; every other body is reached only
// through our objects.
#include "gz/cIGZString.h"
#include "gz/cRZAutoRefCount.h"
#include "sg/SGLightInterfaces.h" // cILight::Type
#include "sg/SGShaderControllers.h"

#include <cstdint>

class cIGZMessageServer2;

namespace nGZSceneGraph {

// No light type: what the two light parts have until they are set up.
constexpr uint32_t kNoLightType = 13;

// vtable 0xe76f78, 0x24 bytes. The colour is the light's radiance for the item (cIStandardLight::GetParams) times
// mScale, its alpha 0.
class cApplyColorScalarRadiance : public cShaderControllerT<cIApplyColorScalarRadiance> {
public:
    static constexpr uint32_t kClassId = 0x0ba655e3;
    static cIGZUnknown *__cdecl Create(); // 0xac3120

    cApplyColorScalarRadiance() = default;           // 0xabd750
    ~cApplyColorScalarRadiance() override = default; // 0xabe1f0; deleting 0xabe8d0 (slot 15)

    uint32_t GetDynamicStateFlags() override;                                                   // 10: 0xac2af0
    void Apply(cGeometryRenderContext *ctx, ShaderFrame *item) override;                        // 11: 0xabecd0
    void SetLightRadiance(int32_t lightType, uint32_t index, const float *scale) override;      // 14: 0xac62d0
    uint32_t HashParams() override;                                                             // 16: 0xac3510
    bool EqualParams(cIApplyColorScalarRadiance *other) override;                               // 17: 0xac5230

private:
    uint32_t mLightType = kNoLightType; // +0x10: a cILight::Type of a standard light
    uint32_t mIndex = 0;                // +0x14: which of the item's lights of the type
    float mScale[3] = {};               // +0x18
};
static_assert(sizeof(cApplyColorScalarRadiance) == 0x24, "the size the factory allocates");

// vtable 0xe76cf8, 0x18 bytes.
class cApplyForceDepthTestFailCondition : public cShaderControllerT<cIApplyForceDepthTestFailCondition> {
public:
    static constexpr uint32_t kClassId = 0xad081810;
    static cIGZUnknown *__cdecl Create(); // 0xac3160

    enum Condition : int32_t {
        kNever = 0,
        kNotViewersBound = 1, // the item's node is not the viewer's bound node (cIViewerRefNodeBase::GetBound)
    };
    static constexpr int32_t kNoElse = -1; // the depth function is left as it is when the condition does not hold

    cApplyForceDepthTestFailCondition() = default;           // 0xabd7b0
    ~cApplyForceDepthTestFailCondition() override = default; // 0xabe210; deleting 0xabe910 (slot 16)

    // 8 (0xac3c40): false, with a report, when the device cannot do one of the depth functions Apply may send.
    bool Init(nGZGraphic4::cIDeviceEnum *caps, const ShaderKey *key, bool hardware, bool report) override;
    uint32_t GetDynamicStateFlags() override { return 1; } // 10 (shared ReturnOne 0x15e510)
    void Apply(cGeometryRenderContext *ctx, ShaderFrame *item) override;     // 11: 0xabf280
    void SetCondition(int32_t condition) override { mCondition = condition; } // 14 (folded 0x1eeb80)
    void SetElse(int32_t function) override { mElse = function; }             // 15 (folded 0x20daf0)
    uint32_t HashParams() override;                                          // 17: 0x3a5770 (folded)
    bool EqualParams(cIApplyForceDepthTestFailCondition *other) override;     // 18: 0x3a5930 (folded)

private:
    int32_t mCondition = kNever; // +0x10
    int32_t mElse = kNoElse;     // +0x14: a depth test function
};
static_assert(sizeof(cApplyForceDepthTestFailCondition) == 0x18, "the size the factory allocates");

// vtable 0xe77054, 0x18 bytes. Handles the linear fog and the draw-state light (cILight::kLinearFog, kDrawState).
class cApplyNonStandardLightState : public cShaderControllerT<cIApplyNonStandardLightState> {
public:
    static constexpr uint32_t kClassId = 0x4c168c03;
    static cIGZUnknown *__cdecl Create(); // 0xac3180

    cApplyNonStandardLightState() = default;           // 0xabd7e0
    ~cApplyNonStandardLightState() override = default; // 0xabe220; deleting 0xabe930 (slot 15)

    // 8 (0xac3d80): false for a light type it does not handle, a device without the fog, or an index past the key's
    // lights of the type.
    bool Init(nGZGraphic4::cIDeviceEnum *caps, const ShaderKey *key, bool hardware, bool report) override;
    uint32_t GetDynamicStateFlags() override { return 1; } // 10 (shared ReturnOne 0x15e510)
    void Apply(cGeometryRenderContext *ctx, ShaderFrame *item) override;                    // 11: 0xabf340
    void PrepareDevice(nGZGraphic4::cIDeviceState *state, const ShaderKey *key) override;   // 12: 0xac18a0
    void SetLightState(int32_t lightType, uint32_t index) override;                         // 14: 0xac6300 (folded)
    uint32_t HashParams() override;                                                         // 16: 0x3a5770 (folded)
    bool EqualParams(cIApplyNonStandardLightState *other) override;                         // 17: 0x3a5930 (folded)

private:
    uint32_t mLightType = kNoLightType; // +0x10: a cILight::Type
    uint32_t mIndex = 0;                // +0x14: which of the item's lights of the type
};
static_assert(sizeof(cApplyNonStandardLightState) == 0x18, "the size the factory allocates");

// vtable 0xe76dd0, 0x10 bytes. The stencil always passes and is replaced: 1 where the viewer's bound node is drawn, 0
// where another node is.
class cApplyStencilStateForOverlappingReflections
    : public cShaderControllerT<cIApplyStencilStateForOverlappingReflections> {
public:
    static constexpr uint32_t kClassId = 0x6df17b6f;
    static cIGZUnknown *__cdecl Create(); // 0xac3220

    cApplyStencilStateForOverlappingReflections() = default;           // 0xabd950
    ~cApplyStencilStateForOverlappingReflections() override = default; // 0xabe2b0; deleting 0xabe990 (slot 14)

    // 8 (0xac45c0): false when the device cannot do one of the states Apply sends (all are tried).
    bool Init(nGZGraphic4::cIDeviceEnum *caps, const ShaderKey *key, bool hardware, bool report) override;
    uint32_t GetDynamicStateFlags() override { return 1; } // 10 (shared ReturnOne 0x15e510)
    void Apply(cGeometryRenderContext *ctx, ShaderFrame *item) override;                        // 11: 0xabf690
    uint32_t HashParams() override { return 0; }                                                // 15 (folded)
    bool EqualParams(cIApplyStencilStateForOverlappingReflections *) override { return true; } // 16 (folded)
};
static_assert(sizeof(cApplyStencilStateForOverlappingReflections) == 0x10, "the size the factory allocates");

// vtable 0xe77960, 0x18 bytes. The message is cVideoBroadcastManager's timer message: a surface that shows a video
// channel ticks the channel its text names whenever it is drawn.
class cShaderControllerNotify : public cShaderControllerT<cIShaderControllerNotify> {
public:
    static constexpr uint32_t kClassId = 0x2c4cc940;
    static cIGZUnknown *__cdecl Create(); // 0xac3310

    cShaderControllerNotify();           // 0xabde30: holds the cached message server
    ~cShaderControllerNotify() noexcept override; // 0xabe320 (the string, then the server); deleting 0xabea80 (slot 15).
        // noexcept: ~cRZAutoRefCount is noexcept(false), the base's destructor is not

    uint32_t GetDynamicStateFlags() override;                            // 10: 0xac2bb0
    void Apply(cGeometryRenderContext *ctx, ShaderFrame *item) override; // 11: 0xac15d0
    void SetNotifyString(const char *text) override;                     // 14: 0xac6320
    uint32_t HashParams() override;                                      // 16: 0xac3620
    bool EqualParams(cIShaderControllerNotify *other) override;          // 17: 0xac54b0

private:
    cRZAutoRefCount<cIGZMessageServer2> mMessageServer; // +0x10
    cRZAutoRefCount<cIGZString> mText;                  // +0x14: null until SetNotifyString
};
static_assert(sizeof(cShaderControllerNotify) == 0x18, "the size the factory allocates");

} // namespace nGZSceneGraph
