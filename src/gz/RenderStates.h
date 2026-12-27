#pragma once
#include <cstddef>
#include <cstdint>
#include <new>

class cIGZUnknown;

// nGZGraphic4 render states (RVAs 1.18.0.187): small value objects the renderer, the scene graph and the material
// commands build on the stack or in state blocks, each a cStateBase<T> over cStateHeader. Two slots each:
//   slot 0  deleting destructor: stores the cStateHeader vtable (the destructors are otherwise trivial), frees
//           sizeof(T) when bit 0 of the flags is set, returns this. The compiler folded the bodies by size, so one RVA
//           serves every state of that size (0x14c620 is all the 0xc-byte states).
//   slot 1  CloneInto(dest): copy-constructs the state into the memory at dest (placement new of T's implicit copy
//           constructor: cStateHeader part with its vtable, then T's vtable, then T's fields). The three large states
//           call their out-of-line copy constructor instead.
//
// The states are real classes: cStateHeader declares the two slots, the compiler emits the vtables and the deleting
// destructors, and CloneInto is placement-new of the copy constructor. kVTable is the image's table of each state
// (what the game's inline constructors store); the hooks at the slots' RVAs are RenderStateAdapters (gz/RenderStateAdapters.h).
//
// Field names follow each state's role (Direct3D render and sampler states); the meaning of a byte is tentative where
// the comment says so. Only the copies define the layouts here: byte, word, dword, 8-, 12- and 16-byte groups.

namespace nGZGraphic4 {

struct Float3 {
    float x, y, z;
};
static_assert(sizeof(Float3) == 12, "layout");

struct Float4 {
    float r, g, b, a;
};
static_assert(sizeof(Float4) == 16, "layout");

// A colour stored alpha first (cFFMaterial's colours).
struct ArgbColor {
    float a, r, g, b;
};
static_assert(sizeof(ArgbColor) == 16, "layout");

// The common head: vtable, a state id byte and a 16-bit size (the padding byte at +5 is never copied).
class cStateHeader {
public:
    static constexpr uint32_t kVTable = 0xd9c594;

    // Slot 0 (0x14c870 for cStateHeader's own 8 bytes; one folded deleting destructor per state size). Out of line: it
    // leaves the cStateHeader vtable in a state that is destroyed but not freed.
    virtual ~cStateHeader();
    virtual void CloneInto(void *dest) const = 0; // slot 1: a copy of the state, built at dest

    // A state of type State made on the stack, as the senders build them: `id` and its size, the fields zero.
    template <class State> static State Make(uint8_t id)
    {
        State state{};
        state.mId = id;
        state.mSize = static_cast<uint16_t>(sizeof(State));
        return state;
    }

    uint8_t mId;    // +4
    uint16_t mSize; // +6
};
static_assert(sizeof(cStateHeader) == 8, "layout: the size 0x14c870 frees");

// States of one texture stage (fixed-function texture stage states).
class cTextureStageStateHeader : public cStateHeader {
public:
    static constexpr uint32_t kVTable = 0xd9c5a0;
    uint32_t mStage; // +8
};
static_assert(sizeof(cTextureStageStateHeader) == 0xc, "layout");

// States of one sampler.
class cSamplerStateHeader : public cStateHeader {
public:
    static constexpr uint32_t kVTable = 0xd9c5ac;
    uint32_t mSampler; // +8
};
static_assert(sizeof(cSamplerStateHeader) == 0xc, "layout");

// --- 0xc-byte states (deleting destructor 0x14c620) ---

struct cAlphaBlendState : public cStateHeader { // vtable 0xd9c5f4, CloneInto 0x14e880
    static constexpr uint32_t kVTable = 0xd9c5f4;
    void CloneInto(void *dest) const override;
    uint8_t mEnabled;   // +8
    uint8_t mSource;    // +9  (blend factors and op: tentative)
    uint8_t mDest;      // +0xa
    uint8_t mOperation; // +0xb
};
static_assert(sizeof(cAlphaBlendState) == 0xc, "layout");

struct cAlphaTestFunction : public cStateHeader { // vtable 0xd9c60c, CloneInto 0x14e8c0
    static constexpr uint32_t kVTable = 0xd9c60c;
    void CloneInto(void *dest) const override;
    uint8_t mFunction; // +8
};
static_assert(sizeof(cAlphaTestFunction) == 0xc, "layout");

struct cAlphaTestState : public cStateHeader { // vtable 0xd9c600, CloneInto 0x14e8f0
    static constexpr uint32_t kVTable = 0xd9c600;
    void CloneInto(void *dest) const override;
    uint8_t mEnabled;   // +8
    uint8_t mReference; // +9 (tentative)
};
static_assert(sizeof(cAlphaTestState) == 0xc, "layout");

struct cClippingState : public cStateHeader { // vtable 0xd9c5e8, CloneInto 0x14e920
    static constexpr uint32_t kVTable = 0xd9c5e8;
    void CloneInto(void *dest) const override;
    uint8_t mEnabled; // +8
};
static_assert(sizeof(cClippingState) == 0xc, "layout");

struct cColorScalarState : public cStateHeader { // vtable 0xd9c624, CloneInto 0x14e950
    static constexpr uint32_t kVTable = 0xd9c624;
    void CloneInto(void *dest) const override;
    uint32_t mColor; // +8
};
static_assert(sizeof(cColorScalarState) == 0xc, "layout");

struct cColorWriteEnableState : public cStateHeader { // vtable 0xda00dc, CloneInto 0x186a10
    static constexpr uint32_t kVTable = 0xda00dc;
    void CloneInto(void *dest) const override;
    // The colour write masks of render targets 0-3 (bit 1 red, 2 green, 4 blue, 8 alpha), copied as one word.
    struct Masks {
        uint8_t target[4];
    } mMasks; // +8
};
static_assert(offsetof(cColorWriteEnableState, mMasks) == 8, "layout");
static_assert(sizeof(cColorWriteEnableState) == 0xc, "layout");

struct cCullModeState : public cStateHeader { // vtable 0xd9c5c4, CloneInto 0x14e980
    static constexpr uint32_t kVTable = 0xd9c5c4;
    void CloneInto(void *dest) const override;
    uint8_t mMode; // +8
};
static_assert(sizeof(cCullModeState) == 0xc, "layout");

struct cDepthTestFunction : public cStateHeader { // vtable 0xda0504, CloneInto 0x1884c0
    static constexpr uint32_t kVTable = 0xda0504;
    void CloneInto(void *dest) const override;
    uint8_t mFunction; // +8
};
static_assert(sizeof(cDepthTestFunction) == 0xc, "layout");

struct cDepthTestState : public cStateHeader { // vtable 0xd9c5b8, CloneInto 0x14e9e0
    static constexpr uint32_t kVTable = 0xd9c5b8;
    void CloneInto(void *dest) const override;
    uint8_t mTestEnabled;  // +8
    uint8_t mWriteEnabled; // +9 (tentative)
};
static_assert(sizeof(cDepthTestState) == 0xc, "layout");

struct cFFLightingState : public cStateHeader { // vtable 0xda0224, CloneInto 0x187180
    static constexpr uint32_t kVTable = 0xda0224;
    void CloneInto(void *dest) const override;
    uint8_t mEnabled;          // +8
    uint8_t mLocalViewer;      // +9 (the ffLighting command's -localViewer switch)
    uint8_t mNormalizeNormals; // +0xa (its -normalizeNormals switch)
};
static_assert(sizeof(cFFLightingState) == 0xc, "layout");

struct cFillModeState : public cStateHeader { // vtable 0xda00c4, CloneInto 0x186a40
    static constexpr uint32_t kVTable = 0xda00c4;
    void CloneInto(void *dest) const override;
    uint8_t mMode; // +8
};
static_assert(sizeof(cFillModeState) == 0xc, "layout");

struct cShadingState : public cStateHeader { // vtable 0xda00d0, CloneInto 0x186a80
    static constexpr uint32_t kVTable = 0xda00d0;
    void CloneInto(void *dest) const override;
    uint8_t mMode; // +8
};
static_assert(sizeof(cShadingState) == 0xc, "layout");

struct cSpecularAddState : public cStateHeader { // vtable 0xda0704, CloneInto 0x188bd0
    static constexpr uint32_t kVTable = 0xda0704;
    void CloneInto(void *dest) const override;
    uint8_t mEnabled; // +8
};
static_assert(sizeof(cSpecularAddState) == 0xc, "layout");

struct cStencilOperationState : public cStateHeader { // vtable 0xda05d4, CloneInto 0x188700
    static constexpr uint32_t kVTable = 0xda05d4;
    void CloneInto(void *dest) const override;
    uint8_t mFailOp;      // +8
    uint8_t mDepthFailOp; // +9
    uint8_t mPassOp;      // +0xa
};
static_assert(sizeof(cStencilOperationState) == 0xc, "layout");

struct cTexCoordInterpolationState : public cStateHeader { // vtable 0xda092c, CloneInto 0x189170
    static constexpr uint32_t kVTable = 0xda092c;
    void CloneInto(void *dest) const override;
    // Which texture coordinate set the state is for, the script's first argument: the device sets mInterpolation as the
    // wrap state of that set (its render-state index mTexCoordSet + 1; resetting the state clears indices 1..16, WRAP0
    // to WRAP15).
    uint8_t mTexCoordSet;
    uint8_t mInterpolation; // +9: the OR of up to four InterpolationNames values (0x10f6ad4)
};
static_assert(sizeof(cTexCoordInterpolationState) == 0xc, "layout");

// --- 0x10-byte states (deleting destructor 0x14c650) ---

struct cDepthRangeState : public cStateHeader { // vtable 0xd9c5dc, CloneInto 0x14e9b0
    static constexpr uint32_t kVTable = 0xd9c5dc;
    void CloneInto(void *dest) const override;
    float mMin; // +8
    float mMax; // +0xc
};
static_assert(sizeof(cDepthRangeState) == 0x10, "layout");

struct cFFPerVertexColorState : public cStateHeader { // vtable 0xda0254, CloneInto 0x187210
    static constexpr uint32_t kVTable = 0xda0254;
    void CloneInto(void *dest) const override;
    // The colour sources of the ffPerVertexColor command's -amb, -diff, -spec and -emit switches (its defaults 0, 1, 2,
    // 0 are D3D's: material, vertex colour 1, vertex colour 2, material).
    uint8_t mEnabled;        // +8
    uint8_t mAmbientSource;  // +9
    uint8_t mDiffuseSource;  // +0xa
    uint8_t mSpecularSource; // +0xb
    uint8_t mEmissiveSource; // +0xc
};
static_assert(offsetof(cFFPerVertexColorState, mEmissiveSource) == 0xc, "layout");
static_assert(sizeof(cFFPerVertexColorState) == 0x10, "layout");

struct cFFTextureCoordsSourceState : public cTextureStageStateHeader { // vtable 0xda0260, CloneInto 0x187260
    static constexpr uint32_t kVTable = 0xda0260;
    void CloneInto(void *dest) const override;
    uint32_t mSource; // +0xc
};
static_assert(offsetof(cFFTextureCoordsSourceState, mSource) == 0xc, "layout");
static_assert(sizeof(cFFTextureCoordsSourceState) == 0x10, "layout");

struct cFFTextureTransformTypeState : public cTextureStageStateHeader { // vtable 0xda0278, CloneInto 0x1872f0
    static constexpr uint32_t kVTable = 0xda0278;
    void CloneInto(void *dest) const override;
    uint8_t mCount;     // +0xc: D3DTTFF_COUNTn
    uint8_t mProjected; // +0xd: 1 adds D3DTTFF_PROJECTED
};
static_assert(offsetof(cFFTextureTransformTypeState, mProjected) == 0xd, "layout");
static_assert(sizeof(cFFTextureTransformTypeState) == 0x10, "layout");

struct cStencilState : public cStateHeader { // vtable 0xda05bc, CloneInto 0x188740
    static constexpr uint32_t kVTable = 0xda05bc;
    void CloneInto(void *dest) const override;
    uint8_t mEnabled;    // +8
    uint32_t mWriteMask; // +0xc
};
static_assert(offsetof(cStencilState, mWriteMask) == 0xc, "layout");
static_assert(sizeof(cStencilState) == 0x10, "layout");

struct cTextureAddressingState : public cSamplerStateHeader { // vtable 0xd9c630, CloneInto 0x14e7a0
    static constexpr uint32_t kVTable = 0xd9c630;
    void CloneInto(void *dest) const override;
    uint8_t mAddressU; // +0xc
    uint8_t mAddressV; // +0xd
    uint8_t mAddressW; // +0xe
};
static_assert(offsetof(cTextureAddressingState, mAddressU) == 0xc, "layout");
static_assert(sizeof(cTextureAddressingState) == 0x10, "layout");

// --- 0x14-byte states (deleting destructor 0x14c8d0) ---

struct cStencilFunctionState : public cStateHeader { // vtable 0xda05c8, CloneInto 0x1886c0
    static constexpr uint32_t kVTable = 0xda05c8;
    void CloneInto(void *dest) const override;
    uint8_t mFunction;   // +8
    uint32_t mReference; // +0xc
    uint32_t mMask;      // +0x10
};
static_assert(offsetof(cStencilFunctionState, mReference) == 0xc && offsetof(cStencilFunctionState, mMask) == 0x10, "layout");
static_assert(sizeof(cStencilFunctionState) == 0x14, "layout");

struct cTextureFilterState : public cSamplerStateHeader { // vtable 0xd9c63c, CloneInto 0x14e7f0
    static constexpr uint32_t kVTable = 0xd9c63c;
    void CloneInto(void *dest) const override;
    uint8_t mMinFilter;      // +0xc
    uint8_t mMagFilter;      // +0xd
    uint32_t mMaxAnisotropy; // +0x10 (tentative)
};
static_assert(offsetof(cTextureFilterState, mMaxAnisotropy) == 0x10, "layout");
static_assert(sizeof(cTextureFilterState) == 0x14, "layout");

struct cTextureMipFilterState : public cSamplerStateHeader { // vtable 0xd9c648, CloneInto 0x14e840
    static constexpr uint32_t kVTable = 0xd9c648;
    void CloneInto(void *dest) const override;
    uint8_t mMipFilter;  // +0xc
    float mLodBias;      // +0x10: D3DSAMP_MIPMAPLODBIAS
};
static_assert(offsetof(cTextureMipFilterState, mLodBias) == 0x10, "layout");
static_assert(sizeof(cTextureMipFilterState) == 0x14, "layout");

// --- 0x18-byte states (deleting destructor 0x14c8a0) ---

struct cFFEnabledLights : public cStateHeader { // vtable 0xda023c, CloneInto 0x187130
    static constexpr uint32_t kVTable = 0xda023c;
    void CloneInto(void *dest) const override;
    uint32_t mCount; // +8: the number of lights enabled (cDeviceStateDX command 11)
    Float3 mAmbient; // +0xc: the ambient colour, which the device scales by a quarter
};
static_assert(offsetof(cFFEnabledLights, mAmbient) == 0xc, "layout");
static_assert(sizeof(cFFEnabledLights) == 0x18, "layout");

// The stage's blend setup: the result register, then the colour operation and its three arguments, then the alpha
// operation and its three (the arguments in the textureBlend command's order: 1, 2, 0). The device (cDeviceStateDX's
// command 25) sends them as RESULTARG, COLOROP, COLORARG0..2, ALPHAOP, ALPHAARG0..2: arguments keep modifier bits in
// their high nibble. Its copy is out of line (0x14bd50) and CloneInto (0x14ea60) calls it.
struct cTextureBlendState : public cTextureStageStateHeader { // vtable 0xd9c618
    static constexpr uint32_t kVTable = 0xd9c618;
    void CloneInto(void *dest) const override;
    cTextureBlendState() = default;
    __declspec(noinline) cTextureBlendState(const cTextureBlendState &other);
    uint8_t mResultArg; // +0xc 0 current, 1 temp
    uint8_t mColorOp;   // +0xd
    uint8_t mColorArg1; // +0xe
    uint8_t mColorArg2; // +0xf
    uint8_t mColorArg0; // +0x10
    uint8_t mAlphaOp;   // +0x11
    uint8_t mAlphaArg1; // +0x12
    uint8_t mAlphaArg2; // +0x13
    uint8_t mAlphaArg0; // +0x14
};
static_assert(offsetof(cTextureBlendState, mResultArg) == 0xc && offsetof(cTextureBlendState, mAlphaArg0) == 0x14, "layout");
static_assert(sizeof(cTextureBlendState) == 0x18, "layout");

// --- 0x1c-byte states (deleting destructor 0x186480) ---

struct cRenderTargetsState : public cStateHeader { // vtable 0xd9ff54, CloneInto 0x1864b0
    static constexpr uint32_t kVTable = 0xd9ff54;
    void CloneInto(void *dest) const override;
    struct Targets {
        cIGZUnknown *surface[4];
    } mTargets;                // +8: the colour targets 0-3 (copied as one 16-byte group)
    cIGZUnknown *mDepthTarget; // +0x18: the depth-stencil surface
};
static_assert(offsetof(cRenderTargetsState, mDepthTarget) == 0x18, "layout");
static_assert(sizeof(cRenderTargetsState) == 0x1c, "layout");

struct cScissorTestState : public cStateHeader { // vtable 0xd9ff60, CloneInto 0x1864e0
    static constexpr uint32_t kVTable = 0xd9ff60;
    void CloneInto(void *dest) const override;
    // The rectangle as fractions of the target's size (cDeviceStateDX::SetScissor).
    float mLeft;      // +8
    float mTop;       // +0xc
    float mRight;     // +0x10
    float mBottom;    // +0x14
    uint8_t mEnabled; // +0x18
};
static_assert(offsetof(cScissorTestState, mLeft) == 8 && offsetof(cScissorTestState, mBottom) == 0x14, "layout");
static_assert(offsetof(cScissorTestState, mEnabled) == 0x18, "layout");
static_assert(sizeof(cScissorTestState) == 0x1c, "layout");

// --- 0x20-byte state (deleting destructor 0x14c900) ---

struct cViewportState : public cStateHeader { // vtable 0xd9c5d0, CloneInto 0x14ea10
    static constexpr uint32_t kVTable = 0xd9c5d0;
    void CloneInto(void *dest) const override;
    // The rectangle as fractions of the target's size (cDeviceStateDX::SetViewportFractions: left, top, right,
    // bottom; mWidth and mHeight are the right and bottom edges, not sizes), then the depth range.
    float mX;      // +8
    float mY;      // +0xc
    float mWidth;  // +0x10
    float mHeight; // +0x14
    float mMinZ;   // +0x18
    float mMaxZ;   // +0x1c
};
static_assert(offsetof(cViewportState, mX) == 8 && offsetof(cViewportState, mHeight) == 0x14, "layout");
static_assert(offsetof(cViewportState, mMinZ) == 0x18 && offsetof(cViewportState, mMaxZ) == 0x1c, "layout");
static_assert(sizeof(cViewportState) == 0x20, "layout");

// --- 0x24-byte state (deleting destructor 0x186890) ---

// Fog: four mode bytes, the colour and three parameters. Copy constructor out of line (0x186820), CloneInto 0x186a70.
struct cFogState : public cStateHeader { // vtable 0xda00e8
    static constexpr uint32_t kVTable = 0xda00e8;
    void CloneInto(void *dest) const override;
    cFogState() = default;
    __declspec(noinline) cFogState(const cFogState &other);
    uint8_t mEnabled; // +8
    // +9: range-based fog (the material script's second argument, default 1); the validator wants
    // D3DPRASTERCAPS_FOGRANGE for it (Fog validator 0x186ed0)
    uint8_t mRangeFog;
    // +0xa: table (per-pixel) fog rather than vertex fog (the script's third argument, default 0): the device puts mMode
    // in its table-mode slot and zeroes the vertex one, or the other way round; the validator checks FOGTABLE or
    // FOGVERTEX caps by it
    uint8_t mTableFog;
    uint8_t mMode; // +0xb: a FogModeNames value (0x10f6abc)
    Float3 mColor;       // +0xc
    float mStart;        // +0x18 (tentative)
    float mEnd;          // +0x1c (tentative)
    float mDensity;      // +0x20 (tentative)
};
static_assert(offsetof(cFogState, mRangeFog) == 9 && offsetof(cFogState, mTableFog) == 0xa && offsetof(cFogState, mColor) == 0xc && offsetof(cFogState, mStart) == 0x18, "layout");
static_assert(sizeof(cFogState) == 0x24, "layout");

// --- 0x4c-byte states (deleting destructor 0x187100) ---

struct cFFMaterial : public cStateHeader { // vtable 0xda0248, CloneInto 0x1871c0
    static constexpr uint32_t kVTable = 0xda0248;
    void CloneInto(void *dest) const override;
    ArgbColor mAmbient;  // +8 (the device scales it by 4)
    ArgbColor mDiffuse;  // +0x18
    ArgbColor mSpecular; // +0x28
    ArgbColor mEmissive; // +0x38
    float mPower;        // +0x48
};
static_assert(offsetof(cFFMaterial, mAmbient) == 8 && offsetof(cFFMaterial, mDiffuse) == 0x18, "layout");
static_assert(offsetof(cFFMaterial, mSpecular) == 0x28 && offsetof(cFFMaterial, mEmissive) == 0x38, "layout");
static_assert(offsetof(cFFMaterial, mPower) == 0x48, "layout");
static_assert(sizeof(cFFMaterial) == 0x4c, "layout");

struct cFFTextureMatrixState : public cTextureStageStateHeader { // vtable 0xda026c, CloneInto 0x1872a0
    static constexpr uint32_t kVTable = 0xda026c;
    void CloneInto(void *dest) const override;
    Float4 mRows[4]; // +0xc
};
static_assert(offsetof(cFFTextureMatrixState, mRows) == 0xc, "layout");
static_assert(sizeof(cFFTextureMatrixState) == 0x4c, "layout");

// --- 0x58-byte state (deleting destructor 0x1870d0) ---

// One fixed-function light, as the device makes a D3DLIGHT9 of it (cDeviceStateDX command 10): its index, its kind,
// position, direction, colours, attenuations, cone and range. Copy out of line (0x187030), CloneInto 0x187170.
struct cFFLight : public cStateHeader { // vtable 0xda0230
    static constexpr uint32_t kVTable = 0xda0230;
    void CloneInto(void *dest) const override;
    cFFLight() = default;
    __declspec(noinline) cFFLight(const cFFLight &other);
    uint32_t mIndex;      // +8: the device's light index
    uint32_t mKind;       // +0xc: 0 directional, 1 point, 2 spot
    Float3 mPosition;     // +0x10
    Float3 mDirection;    // +0x1c
    Float3 mDiffuse;      // +0x28
    Float3 mSpecular;     // +0x34
    float mAttenuation0;  // +0x40
    float mAttenuation1;  // +0x44
    float mAttenuation2;  // +0x48
    float mTheta;         // +0x4c: the spot's inner cone
    float mPhi;           // +0x50: its outer cone
    float mRange;         // +0x54
};
static_assert(offsetof(cFFLight, mIndex) == 8 && offsetof(cFFLight, mPosition) == 0x10, "layout");
static_assert(offsetof(cFFLight, mDirection) == 0x1c && offsetof(cFFLight, mDiffuse) == 0x28, "layout");
static_assert(offsetof(cFFLight, mSpecular) == 0x34 && offsetof(cFFLight, mAttenuation0) == 0x40, "layout");
static_assert(offsetof(cFFLight, mTheta) == 0x4c && offsetof(cFFLight, mRange) == 0x54, "layout");
static_assert(sizeof(cFFLight) == 0x58, "layout");

} // namespace nGZGraphic4
