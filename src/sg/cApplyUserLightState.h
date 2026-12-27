#pragma once
// nTSSG::cApplyUserLightState (lane 261124l, scenegraph SG-LIGHT): the shader pass part that hands one of the drawn
// item's TSSG lights to the device: the n-th light (mIndex) of light type mKind in the item's light table. Kinds 7 and
// 9 (nTSSG::cUserLight) send the light's own state command when it has one; 8 (cShadeLight) a constant colour from its
// four values; 10 (cProjectiveTextureLight) its texture on stage 0 and two projective texture matrices (stages 0 and
// 1) built from the item's frame and the node's world transform; 11 (cTerrainShadeLight) a constant colour from the
// lighting manager's ambient image under the node. The 19th instantiation of the shader controller template
// (sg/SGShaderControllers.h), in nTSSG.
//
// Made only by nTSSG::cUserLightCommand's slot 4 (0x3a5460, new 0x18 then the constructor 0x3a4060), which is ours (and
// the constructor hooked to ours as well): the image's constructors, destructors and slot bodies are in effect through
// them (db/status/cApplyUserLightState.jsonl).
#include "sg/SGShaderControllers.h"

#include <cstdint>

namespace nTSSG {

// The part's interface (iid 0x6d59b799, the controller's 0x6d59b79a): cIShaderComponent's slots, nothing of its own.
class cIApplyUserLightState : public nGZSceneGraph::cIShaderComponent {
public:
    static constexpr uint32_t kIid = 0x6d59b799;
    static constexpr int kSlots = 14;
};

// vtable 0xdbd61c, 0x18 bytes.
class cApplyUserLightState : public nGZSceneGraph::cShaderControllerT<cIApplyUserLightState> {
public:
    // The light types this part handles (cILight's GetLightType).
    enum : uint32_t {
        kUserLight = 7,        // nTSSG::cUserLight
        kShadeLight = 8,       // nTSSG::cShadeLight
        kUserLight9 = 9,       // nTSSG::cUserLight (the second user light type)
        kProjectiveLight = 10, // nTSSG::cProjectiveTextureLight
        kTerrainShadeLight = 11,
        kLastKind = 12,        // Init accepts it; Apply does nothing for it
    };

    // 0x3a4060 (hooked, ret 8): the templates' constructors (0x3a4040, 0x3a4020), then the kind and the index.
    cApplyUserLightState(uint32_t kind, uint32_t index);
    ~cApplyUserLightState() override = default; // 0x3a4440 (the template's 0x3a4430); deleting 0x3a4610 (slot 14)

    // 8 (0x3a5810, ret 0x10): for kinds 7 to 12, the key word's runs (`key`, nibble n the end of type n's run) must
    // hold more than mIndex lights of the kind (unsigned); then the template's hash (0x3a57d0). Otherwise (and for any
    // other kind) false.
    bool Init(nGZGraphic4::cIDeviceEnum *caps, const nGZSceneGraph::ShaderKey *key, bool hardware, bool report) override;
    uint32_t GetDynamicStateFlags() override { return 1; }    // 10 (shared ReturnOne 0x15e510)
    void Apply(nGZSceneGraph::cGeometryRenderContext *ctx, nGZSceneGraph::ShaderFrame *item) override; // 11 (0x3a46f0)
    // 12 (0x3a4d20): a projective light's default state: the white texture "DefaultWhiteA1Texture" (restored first) on
    // stage 0, both stages projected from the camera space position, one fixed matrix.
    void PrepareDevice(nGZGraphic4::cIDeviceState *state, const nGZSceneGraph::ShaderKey *key) override;
    uint32_t HashParams() override;                      // 15 (shared_vf_3a5770)
    bool EqualParams(cIApplyUserLightState *) override; // 16 (shared_vf_3a5930)

    uint32_t mKind;  // +0x10
    uint32_t mIndex; // +0x14
};
static_assert(sizeof(cApplyUserLightState) == 0x18);

} // namespace nTSSG

// Our compiler's constructor as the hook target (thiscall, ret 8). The /alternatename is in cApplyUserLightState.cpp,
// which the anchor pulls in from the library (nothing else of ours references the class yet).
extern "C" const uint8_t cApplyUserLightState_Constructor;
extern "C" const int cApplyUserLightState_Anchor;
#pragma comment(linker, "/include:_cApplyUserLightState_Anchor")
