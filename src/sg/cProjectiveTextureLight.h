#pragma once
// nTSSG::cProjectiveTextureLight (lane 261124r, scenegraph SG-LIGHT): the light that projects a texture onto what it lights,
// the static shadows' light (cShadowManager::MakeStaticShadow makes one per shadow: its texture is the shadow image, its
// transform the shadow camera's). cApplyUserLightState reads its texture and its two stage matrices when it draws.
//
//   class cProjectiveTextureLight : public cLightT<cILight, 3000>    0x3a40d0, 0xe4 bytes, type 0xa
//
// The game's level is cLightT<cILight, 3000> (constructor 0x3a3f20, destructor 0x3a4380, shared with nTSSG::cUserLight):
// the template of the shade lights' cLightT<cILight, 4000> with strength 3000. Our template carries no strength (the
// level's only use of it is slots 38 / 39), so the class stands on the same nGZSceneGraph::cShadeLightLevel and overrides
// 38 / 39 itself. Its layout is the shade lights' to +0x4c, then its fields, the vtordisp at +0xdc and the virtual base
// cISGResource at +0xe0 (static_asserts in the .cpp).
//
// Three virtuals of its own come after the cSGResource part's twelve (13-15 of the primary vtable 0xdbdb7c): the
// transform, the texture (an id), and the render target the texture comes from (a key pair of the common system's
// render-target texture manager). A light with a render target remaps its first stage to the target's rectangle in its
// texture, and lets the target go when it dies.
//
// The switch: the constructor is hooked to our compiler's own (thiscall, the most-derived flag last, as the game's; the
// /alternatename name in the .cpp), and its other caller, Clone, is ours: so the game's four vtables of the class are
// stored by nothing that runs, and its destructor, deleting destructors, slots 13-15, Clone, the three matrix helpers and
// the virtual base's class-specific thunks are in effect through those callers.
#include "gz/cIGZUnknown.h"
#include "sg/cLightLevels.h"
#include "sg/cTextureManager.h"

#include <cstddef>
#include <cstdint>

namespace nTSSG {

using nGZSceneGraph::cINodeCloneContext;

// The three remaps of a 4x4 projection (row-major, rows 0 and 1 the projected x and y, row 3 the w), from clip space
// ([-1, 1], y up) into texture space (y down), each in place; cdecl, as the game's.
// 0x3acb00: onto the whole texture ([0, 1]).
void __cdecl ClipToTexture(float *m);
// 0x3acbe0: onto the rectangle (u0, v0) - (u1, v1).
void __cdecl ClipToTextureRect(float *m, float u0, float v0, float u1, float v1);
// 0x3aca30: onto the middle half of the texture ([0.25, 0.75]).
void __cdecl ClipToTextureMiddle(float *m);

class cProjectiveTextureLight : public nGZSceneGraph::cShadeLightLevel {
public:
    static constexpr size_t kSize = 0xe4;
    static constexpr uint32_t kType = 0xa;
    static constexpr float kStrength = 3000.0f; // the level's template argument (0xdbdd40)

    cProjectiveTextureLight(); // 0x3a40d0 (hooked, ret 4): no texture, identity stages, no render target
    // 0x3a4450: the render target let go (when it has one), the texture handle, the level. Deleting 0x3a4630 (part 12),
    // 0x3a4537 (node face 40).
    ~cProjectiveTextureLight() override;

    // ---- the primary's own slots ----
    // 13 (0x3a6250, ret 8): the transform into both stages, the first remapped onto the render target's rectangle (when
    // it has one and the manager answers it) or the whole texture, the second onto the texture's middle half; and whether
    // the projection uses four coordinates (else three).
    virtual void SetTransform(const float *matrix, bool fourCoordinates);
    // 14 (0x3a6360, ret 4): the texture, by id (counted by the handle).
    virtual void SetTexture(uint32_t id);
    // 15 (0x3a63c0, ret 4): the render target ({key0, key1}) and its texture.
    virtual void SetRenderTarget(const int32_t *key);

    // ---- cILight (the node face) ----
    uint32_t GetLightType() override { return kType; }                               // 36 (0x3a64c0)
    nGZSceneGraph::cIStandardLight *GetStandardLightConst() override { return nullptr; } // 34 (shared 0x6c6b0)
    nGZSceneGraph::cIStandardLight *GetStandardLight() override { return nullptr; }      // 35 (shared 0x6c6b0)
    void *GetBoundShape() override { return nullptr; }                                   // 37 (shared 0x6c6b0)
    float StrengthOverBox(const float *, AffineTransform3 *) override { return kStrength; } // 38 (0x3a5f40)
    float StrengthAt(const float *) override { return kStrength; }                    // 39 (0x3a5f50)
    // 15 (0x3a52c0, ret 0x10): a new light, and the light's copy (0x3a57a0); its own fields are not copied.
    void Clone(uint32_t mode, uint32_t iid, void **out, cINodeCloneContext *context) override;
    const void *GetRecord19() override { return ""; } // resource 19 (shared 0x3a5990: the image's empty text 0xd9b9d0)

    nGZSceneGraph::cTextureHandle mTexture; // +0x4c
    float mStage0[16];                      // +0x50: the projection onto the texture (or the render target's part of it)
    float mStage1[16];                      // +0x90: the projection onto the texture's middle half
    bool mFourCoordinates;                  // +0xd0
    bool mHasRenderTarget;                  // +0xd1
    int32_t mRenderTarget[2];               // +0xd4: the render target's keys (-1, -1 for none)
};

} // namespace nTSSG

// Our compiler's constructor as the hook target (thiscall, the most-derived flag last). The /alternatename name is in
// cProjectiveTextureLight.cpp; the anchor pulls that object in.
extern "C" const uint8_t cProjectiveTextureLight_Constructor;
extern "C" const int cProjectiveTextureLight_Anchor;
#pragma comment(linker, "/include:_cProjectiveTextureLight_Anchor")
