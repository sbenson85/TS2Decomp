#pragma once
// nTSSG::cUserLight (lane 261125d, scenegraph SG-LIGHT): the light that carries an alpha blend render state for the
// shaders that draw with it. cTSSGSystem::SetupShaders makes three, one per kind its shaders ask for (cTSSGSystemShaders:
// kind 9 "Additive" with a one/one blend, kind 7 "ShapeColor" and kind 0xc "WeatherLight" without one), and
// cApplyUserLightState sends a light's blend state (when it has one) when it draws.
//
//   class cUserLight : public cLightT<cILight, 3000>    0x3a42f0, 0x68 bytes, its kind the light type
//
// The game's level is cLightT<cILight, 3000> (constructor 0x3a3f20, destructor 0x3a4380, shared with
// nTSSG::cProjectiveTextureLight). Our template carries no strength (the level's only use of it is slots 38 / 39), so the
// class stands on nGZSceneGraph::cShadeLightLevel and overrides 38 / 39 itself, as cProjectiveTextureLight does. Its
// layout is the shade lights' to +0x4c, then its fields, the vtordisp at +0x60 and the virtual base cISGResource at +0x64
// (static_asserts in the .cpp).
//
// Two virtuals of its own come after the cSGResource part's twelve (13 and 14 of the primary vtable 0xdbda04): the kind
// (slot 13 is the folded body 0x3a6450, one store at +0x4c, shared with unrelated classes), and the blend state.
//
// The blend state is hook-shaped (gz/RenderStates.h): the light holds the game's cAlphaBlendState in place, its vtable
// word the image's, as the original does.
//
// The switch: the constructor is hooked to our compiler's own (thiscall, the most-derived flag last, as the game's; the
// /alternatename name in the .cpp), and its other callers, our Clone and cTSSGSystemShaders' NewUserLight, call ours: so
// the game's four vtables of the class are stored by nothing that runs, and its destructor, deleting destructors, slot
// 14, Clone and the virtual base's class-specific thunks are in effect through those callers.
#include "gz/RenderStates.h"
#include "sg/cLightLevels.h"

#include <cstddef>
#include <cstdint>

namespace nTSSG {

using nGZSceneGraph::cINodeCloneContext;

class cUserLight : public nGZSceneGraph::cShadeLightLevel {
public:
    static constexpr size_t kSize = 0x68;
    static constexpr uint32_t kDefaultKind = 7;          // ShapeColor
    static constexpr float kStrength = 3000.0f;          // the level's template argument (0xdbdd40)
    static constexpr uint8_t kAlphaBlendId = 0x11;       // the alpha blend state's id (cTSSGSystemShaders builds the same)

    cUserLight(); // 0x3a42f0 (hooked, ret 4): kind 7, no blend state (a default one: disabled, source 1)
    // 0x3a44f0: the blend state's own destructor (the cStateHeader vtable stored), then the level. Deleting 0x3a4660
    // (part 12), 0x3a453f (node face 40).
    ~cUserLight() override;

    // ---- the primary's own slots ----
    // 13 (shared 0x3a6450, ret 4): the kind, which is the light's type (slot 36).
    virtual void SetKind(uint32_t kind);
    // 14 (0x3a6180, ret 4): the blend state, copied field by field (its vtable word stays the light's); the light has one
    // from then on.
    virtual void SetBlendState(const nGZGraphic4::cAlphaBlendState *state);

    // ---- cILight (the node face) ----
    uint32_t GetLightType() override { return mKind; }                                   // 36 (shared 0x15e550)
    nGZSceneGraph::cIStandardLight *GetStandardLightConst() override { return nullptr; } // 34 (shared 0x6c6b0)
    nGZSceneGraph::cIStandardLight *GetStandardLight() override { return nullptr; }      // 35 (shared 0x6c6b0)
    void *GetBoundShape() override { return nullptr; }                                   // 37 (shared 0x6c6b0)
    float StrengthOverBox(const float *, AffineTransform3 *) override { return kStrength; } // 38 (0x3a5f40)
    float StrengthAt(const float *) override { return kStrength; }                    // 39 (0x3a5f50)
    // 15 (0x3a5330, ret 0x10): a new light with this one's kind, and the light's copy (0x3a57a0); its blend state is
    // not copied.
    void Clone(uint32_t mode, uint32_t iid, void **out, cINodeCloneContext *context) override;
    const void *GetRecord19() override { return ""; } // resource 19 (shared 0x3a5990: the image's empty text 0xd9b9d0)

    uint32_t mKind;                         // +0x4c: the light type (cApplyUserLightState's kinds 7, 9 and 0xc)
    bool mHasBlend;                         // +0x50: SetBlendState has been called
    nGZGraphic4::cAlphaBlendState mBlend;   // +0x54
};

} // namespace nTSSG

// Our compiler's constructor as the hook target (thiscall, the most-derived flag last). The /alternatename name is in
// cUserLight.cpp; the anchor pulls that object in.
extern "C" const uint8_t cUserLight_Constructor;
extern "C" const int cUserLight_Anchor;
#pragma comment(linker, "/include:_cUserLight_Anchor")
