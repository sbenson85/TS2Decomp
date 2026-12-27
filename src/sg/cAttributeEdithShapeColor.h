#pragma once
// cAttributeEdithShapeColor (lane 261213z): the shader pass part behind the material command `tsEdithShapeColor`. When
// the drawn item names a material, the rug manager's object of that name gives its colour attributes, which go to the
// device as the constant colour (render state 0x1a, as cApplyUserLightState's shade lights send theirs). No parameters
// of its own (the template's 0x10 bytes); the 20th instantiation of the shader controller template
// (sg/SGShaderControllers.h). The original sits in an anonymous namespace of the TSSG code; ours is in nTSSG.
//
// Made only by nTSSG::cEdithShapeColorCommand's slot 4 (0x24a140), which is ours: the image's constructors (0x2460f0,
// 0x2460d0, 0x2460b0), destructors and slot bodies are in effect through it (db/status/cTSSGSystem.jsonl).
#include "sg/SGShaderControllers.h"

#include <bit>
#include <cstdint>

namespace ifaces {
class cTSObject;
}

namespace nTSSG {

// The part's interface (iid 0x8f8de075, the controller's 0x8f8de076): cIShaderComponent's slots, nothing of its own.
class cIAttributeEdithShapeColor : public nGZSceneGraph::cIShaderComponent {
public:
    static constexpr uint32_t kIid = 0x8f8de075;
    static constexpr int kSlots = 14;
};

// vtable 0xdaed20, 0x10 bytes.
class cAttributeEdithShapeColor : public nGZSceneGraph::cShaderControllerT<cIAttributeEdithShapeColor> {
public:
    cAttributeEdithShapeColor() {}                   // 0x2460f0 (the templates' 0x2460d0, 0x2460b0)
    ~cAttributeEdithShapeColor() override = default; // the templates' 0x246cb0, 0x246ca0; deleting 0x247a40 (slot 14)

    // The object's colour as the device's constant colour (D3DCOLOR: blue in the low byte): red, green and blue from
    // its attributes 0x49, 0x4a and 0x4b, alpha from the lesser (signed) of 0x39 and 0x48, as cObjectBones colours.
    // 0x248080: stdcall, the colour written through `out`.
    static void __stdcall ObjectColour(uint32_t *out, ifaces::cTSObject *object);

    uint32_t GetDynamicStateFlags() override { return 1; } // 10 (shared ReturnOne 0x15e510)
    // 11 (0x247b30): the item's material name (its word 0), when it has one, looked up in the TSSG system's rug
    // manager; a found object's colour is sent.
    void Apply(nGZSceneGraph::cGeometryRenderContext *ctx, nGZSceneGraph::ShaderFrame *item) override;
    // 15 (shared ReturnThis 0x1413e0) and 16 (shared_vf_24b2c0): the address is the hash, so every part is its own and
    // none is equivalent to another.
    uint32_t HashParams() override { return std::bit_cast<uint32_t>(this); }
    bool EqualParams(cIAttributeEdithShapeColor *other) override { return other == this; }
};
static_assert(sizeof(cAttributeEdithShapeColor) == 0x10);

} // namespace nTSSG
