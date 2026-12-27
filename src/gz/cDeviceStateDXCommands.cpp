// nGZGraphic4::cDeviceStateDX::ApplyStateCommand (slot 12, 0x17fd40) and the 33 per-command apply functions it
// dispatches to (RVAs 0x186530..0x18a180, called only from the slot). A render state command (src/gz/RenderStates.h:
// vtable at +0, id byte at +4, size at +6, the fields from +8) turns into one call on the cache: a state, a group of
// states (the lists of engine indices are the original's tables, 0xda0194..0xda0a7c, written out here), a light, the
// material, a texture transform, the viewport and so on; each case reads its command as the state of its id.
#include <bit>
#include <cstring>

#include "gz/RenderStates.h"
#include "gz/cDeviceDX.h"
#include "gz/cDeviceStateDX.h"

namespace nGZGraphic4 {

namespace {

// The engine's render state indices of each group (the original's tables).
constexpr uint32_t kColorWrite[] = {0x12, 0x13, 0x14, 0x15};
constexpr uint32_t kFog[] = {0x22, 0x29, 0x23, 0x24, 0x25, 0x28, 0x26, 0x27};
constexpr uint32_t kLighting[] = {0x17, 0x18, 0x19};
constexpr uint32_t kPerVertexColor[] = {0x1b, 0x1c, 0x1d, 0x1e, 0x1f};
constexpr uint32_t kAlphaBlend[] = {0x33, 0x38, 0x3a, 0x36};
constexpr uint32_t kAlphaTest[] = {0x30, 0x31};
constexpr uint32_t kDepthTest[] = {0x2d, 0x2e};
constexpr uint32_t kStencil[] = {0x3d, 0x3f};
constexpr uint32_t kStencilFunction[] = {0x48, 0x40, 0x41};
constexpr uint32_t kStencilOperation[] = {0x42, 0x44, 0x46};
// Texture stage state indices of the blend (the first is the engine's index 8; then 0..7).
constexpr uint32_t kTextureBlend[] = {8, 0, 1, 2, 3, 4, 5, 6, 7};
// Sampler state indices.
constexpr uint32_t kAddressing[] = {0, 1, 2};
constexpr uint32_t kFilter[] = {4, 5, 9};
constexpr uint32_t kMipFilter[] = {6, 7};
// Light types by the command's kind (directional, point, spot).
constexpr uint32_t kLightType[] = {3, 1, 2};
// The blend's argument and operation maps (the argument's high nibble, the modifier bits, passes through).
constexpr uint32_t kBlendArgument[] = {1, 5, 2, 0, 4, 3};
// 24 operations (0xda06a0): the last four are D3DTOP 0x17..0x1a (bump map with luminance, dot product,
// multiply-add, lerp). Leaving them out sent operation 0 and drew snow-covered lots in the game's red.
constexpr uint32_t kBlendOperation[] = {1,   2,   3,   4,    5,    6,    7,    8,    9,    0xb,  0xa,  0x10,
                                        0xc, 0xd, 0xe, 0x12, 0x14, 0x13, 0x15, 0x16, 0x17, 0x18, 0x19, 0x1a};

// A colour channel as 0..255: the float plus 49152.0f puts it in the mantissa (1/256 steps), the bits less those of
// 49152.0f are the value times 256, clamped to a byte by the sign masks.
uint32_t Channel(float f, float scale)
{
    const float shifted = f * scale + 49152.0f;
    const uint32_t bits = std::bit_cast<uint32_t>(shifted) + 0xb8c00000u;
    auto sign = [](uint32_t x) { return static_cast<uint32_t>(static_cast<int32_t>(x) >> 31); };
    return ((bits & ~sign(bits)) | sign(255u - bits)) & 0xff;
}
uint32_t Color(const Float3 &color, bool scaled)
{
    // The fog colour is taken as it is, the ambient colour of the enabled lights scaled by a quarter.
    const float scale = scaled ? 0.25f : 1.0f;
    return 0xff000000u | Channel(color.x, scale) << 16 | Channel(color.y, scale) << 8 | Channel(color.z, scale);
}

// A float state value as the device's dword.
uint32_t Bits(float value) { return std::bit_cast<uint32_t>(value); }

// A table entry; the engine's enumerations stay inside their tables (the original reads past the end for a larger
// byte, which no command carries).
template <size_t N> uint32_t Entry(const uint32_t (&table)[N], uint32_t index) { return index < N ? table[index] : 0; }

} // namespace

void cDeviceStateDX::ApplyStateCommand(const void *command)
{
    const cStateHeader &header = *static_cast<const cStateHeader *>(command);
    switch (header.mId) {
    case 0: { // the four targets and the depth surface
        const auto &state = static_cast<const cRenderTargetsState &>(header);
        SetRenderTargets(state.mTargets.surface, state.mDepthTarget);
        break;
    }
    case 1: { // the four fractions
        const auto &state = static_cast<const cViewportState &>(header);
        SetViewportFractions(state.mX, state.mY, state.mWidth, state.mHeight);
        break;
    }
    case 2: {
        const auto &state = static_cast<const cDepthRangeState &>(header);
        SetDepthRange(state.mMin, state.mMax);
        break;
    }
    case 3: SetClipping(static_cast<const cClippingState &>(header).mEnabled); break;
    case 4: SetRenderState(0x2c, static_cast<const cCullModeState &>(header).mMode + 1u); break;
    case 5: SetRenderState(0x2a, static_cast<const cFillModeState &>(header).mMode + 2u); break;
    case 6: SetRenderState(0x2b, static_cast<const cShadingState &>(header).mMode != 0 ? 2 : 1); break;
    case 7: { // one mask per render target
        const auto &masks = static_cast<const cColorWriteEnableState &>(header).mMasks.target;
        const uint32_t values[] = {masks[0], masks[1], masks[2], masks[3]};
        SetRenderStates(4, kColorWrite, values);
        break;
    }
    case 8: { // two bytes, the colour, the mode in one of two slots, three floats
        const auto &state = static_cast<const cFogState &>(header);
        uint32_t values[8];
        values[0] = state.mEnabled;
        values[1] = state.mRangeFog;
        values[2] = Color(state.mColor, false);
        if (state.mTableFog != 0) {
            values[3] = state.mMode;
            values[4] = 0;
        } else {
            values[3] = 0;
            values[4] = state.mMode;
        }
        values[5] = Bits(state.mStart);
        values[6] = Bits(state.mEnd);
        values[7] = Bits(state.mDensity);
        SetRenderStates(8, kFog, values);
        break;
    }
    case 9: {
        const auto &state = static_cast<const cFFLightingState &>(header);
        const uint32_t values[] = {state.mEnabled, state.mLocalViewer, state.mNormalizeNormals};
        SetRenderStates(3, kLighting, values);
        break;
    }
    case 10: {
        const auto &state = static_cast<const cFFLight &>(header);
        D3DLIGHT9 light;
        std::memset(&light, 0, sizeof(light));
        light.Type = static_cast<D3DLIGHTTYPE>(Entry(kLightType, state.mKind));
        light.Diffuse.r = state.mDiffuse.x;
        light.Diffuse.g = state.mDiffuse.y;
        light.Diffuse.b = state.mDiffuse.z;
        light.Specular.r = state.mSpecular.x;
        light.Specular.g = state.mSpecular.y;
        light.Specular.b = state.mSpecular.z;
        light.Position = {state.mPosition.x, state.mPosition.y, state.mPosition.z};
        light.Direction = {state.mDirection.x, state.mDirection.y, state.mDirection.z};
        light.Range = state.mRange;
        light.Falloff = 1.0f;
        light.Attenuation0 = state.mAttenuation0;
        light.Attenuation1 = state.mAttenuation1;
        light.Attenuation2 = state.mAttenuation2;
        light.Theta = state.mTheta;
        light.Phi = state.mPhi;
        SetLight(state.mIndex, &light);
        break;
    }
    case 11: { // the count and the ambient colour
        const auto &state = static_cast<const cFFEnabledLights &>(header);
        SetLightCount(state.mCount, Color(state.mAmbient, true));
        break;
    }
    case 12: {
        const auto &state = static_cast<const cFFMaterial &>(header);
        auto color = [](const ArgbColor &c, float scale) -> D3DCOLORVALUE {
            return {c.r * scale, c.g * scale, c.b * scale, c.a * scale};
        };
        D3DMATERIAL9 m;
        m.Diffuse = color(state.mDiffuse, 1.0f);
        m.Ambient = color(state.mAmbient, 4.0f);
        m.Specular = color(state.mSpecular, 1.0f);
        m.Emissive = color(state.mEmissive, 1.0f);
        m.Power = state.mPower;
        SetMaterial(&m);
        break;
    }
    case 13: {
        const auto &state = static_cast<const cFFPerVertexColorState &>(header);
        const uint32_t values[] = {state.mEnabled, state.mAmbientSource, state.mDiffuseSource, state.mSpecularSource,
                                   state.mEmissiveSource};
        SetRenderStates(5, kPerVertexColor, values);
        break;
    }
    case 14: { // the three generated sources are mapped, others pass through
        const auto &state = static_cast<const cFFTextureCoordsSourceState &>(header);
        uint32_t value = state.mSource;
        if (value == 0x100) value = 0x10000;
        else if (value == 0x101) value = 0x20000;
        else if (value == 0x102) value = 0x30000;
        SetTextureStageState(state.mStage, 10, value);
        break;
    }
    case 15: {
        const auto &state = static_cast<const cFFTextureMatrixState &>(header);
        D3DMATRIX matrix;
        static_assert(sizeof(matrix) == sizeof(state.mRows));
        std::memcpy(&matrix, state.mRows, sizeof(matrix));
        SetTextureTransform(state.mStage, &matrix);
        break;
    }
    case 16: {
        const auto &state = static_cast<const cFFTextureTransformTypeState &>(header);
        SetTextureStageState(state.mStage, 11, (state.mProjected == 1 ? 0x100u : 0u) | state.mCount);
        break;
    }
    case 17: {
        const auto &state = static_cast<const cAlphaBlendState &>(header);
        const uint32_t values[] = {state.mEnabled, state.mSource + 1u, state.mDest + 1u, state.mOperation + 1u};
        SetRenderStates(4, kAlphaBlend, values);
        break;
    }
    case 18: {
        const auto &state = static_cast<const cAlphaTestState &>(header);
        const uint32_t values[] = {state.mEnabled, state.mReference};
        SetRenderStates(2, kAlphaTest, values);
        break;
    }
    case 19: SetRenderState(0x32, static_cast<const cAlphaTestFunction &>(header).mFunction + 1u); break;
    case 20: {
        const auto &state = static_cast<const cDepthTestState &>(header);
        const uint32_t values[] = {state.mTestEnabled, state.mWriteEnabled};
        SetRenderStates(2, kDepthTest, values);
        break;
    }
    case 21: SetRenderState(0x2f, static_cast<const cDepthTestFunction &>(header).mFunction + 1u); break;
    case 22: {
        const auto &state = static_cast<const cStencilState &>(header);
        const uint32_t values[] = {state.mEnabled, state.mWriteMask};
        SetRenderStates(2, kStencil, values);
        break;
    }
    case 23: {
        const auto &state = static_cast<const cStencilFunctionState &>(header);
        const uint32_t values[] = {state.mFunction + 1u, state.mReference, state.mMask};
        SetRenderStates(3, kStencilFunction, values);
        break;
    }
    case 24: {
        const auto &state = static_cast<const cStencilOperationState &>(header);
        const uint32_t values[] = {state.mFailOp + 1u, state.mDepthFailOp + 1u, state.mPassOp + 1u};
        SetRenderStates(3, kStencilOperation, values);
        break;
    }
    case 25: { // arguments carry modifier bits in their high nibble, operations are mapped whole
        const auto &state = static_cast<const cTextureBlendState &>(header);
        auto argument = [](uint8_t v) { return (v & 0xf0u) | Entry(kBlendArgument, v & 0x0fu); };
        auto operation = [](uint8_t v) { return Entry(kBlendOperation, v); };
        const uint32_t values[] = {argument(state.mResultArg), operation(state.mColorOp), argument(state.mColorArg0),
                                   argument(state.mColorArg1), argument(state.mColorArg2), operation(state.mAlphaOp),
                                   argument(state.mAlphaArg0), argument(state.mAlphaArg1), argument(state.mAlphaArg2)};
        SetTextureStageStates(state.mStage, 9, kTextureBlend, values);
        break;
    }
    case 26: SetRenderState(0x3c, static_cast<const cColorScalarState &>(header).mColor); break;
    case 27: SetRenderState(0x1a, static_cast<const cSpecularAddState &>(header).mEnabled); break;
    case 28: {
        const auto &state = static_cast<const cTextureAddressingState &>(header);
        const uint32_t values[] = {state.mAddressU + 1u, state.mAddressV + 1u, state.mAddressW + 1u};
        SetSamplerStates(state.mSampler, 3, kAddressing, values);
        break;
    }
    case 29: {
        const auto &state = static_cast<const cTexCoordInterpolationState &>(header);
        SetRenderState(state.mTexCoordSet + 1u, state.mInterpolation);
        break;
    }
    case 30: {
        const auto &state = static_cast<const cTextureFilterState &>(header);
        const uint32_t values[] = {state.mMinFilter + 1u, state.mMagFilter + 1u, state.mMaxAnisotropy};
        SetSamplerStates(state.mSampler, 3, kFilter, values);
        break;
    }
    case 31: {
        const auto &state = static_cast<const cTextureMipFilterState &>(header);
        const uint32_t values[] = {state.mMipFilter, Bits(state.mLodBias)};
        SetSamplerStates(state.mSampler, 2, kMipFilter, values);
        break;
    }
    case 32: {
        const auto &state = static_cast<const cScissorTestState &>(header);
        SetScissor(state.mLeft, state.mTop, state.mRight, state.mBottom, state.mEnabled);
        break;
    }
    default: break;
    }
}

// The default commands (0x186550..0x18a1a0): each builds the state command of its id holding the engine's default and
// applies it as above; the values here are what those commands come to. The colours they read (the fog colour, the
// lights' diffuse and specular) are globals nothing writes, so black.
void cDeviceStateDX::ApplyDefaultCommand(uint32_t id, const D3DCAPS9 *caps)
{
    static const D3DMATRIX kIdentity = {{1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1}};
    switch (id) {
    case 0: { // 0x186550: the device's first back buffer and its target provider's surface (asked in that order: depth first)
        cDeviceDX *device = GetDeviceConst();
        cIGZUnknown *depth = device->GetTargetProviderSurface();
        cIGZUnknown *const targets[4] = {device->GetBackBuffer(0), nullptr, nullptr, nullptr};
        SetRenderTargets(targets, depth);
        break;
    }
    case 1: SetViewportFractions(0.0f, 0.0f, 1.0f, 1.0f); break; // 0x18a1a0
    case 2: SetDepthRange(0.0f, 1.0f); break;                    // 0x18a110
    case 3: SetClipping(1); break;                               // 0x18a080
    case 4: SetRenderState(0x2c, 2); break;                      // 0x186ad0: cull mode
    case 5: SetRenderState(0x2a, 3); break;                      // 0x186bd0: fill mode
    case 6: SetRenderState(0x2b, 2); break;                      // 0x186f80: shading
    case 7: { // 0x186900
        const uint32_t values[] = {0xf, 0xf, 0xf, 0xf};
        SetRenderStates(4, kColorWrite, values);
        break;
    }
    case 8: { // 0x186d60: fog off, the colour black, density 0, start 1, end 2
        const uint32_t values[] = {0, 1, 0xff000000u, 0, 0, 0, 0x3f800000u, 0x40000000u};
        SetRenderStates(8, kFog, values);
        break;
    }
    case 9: { // 0x187820
        const uint32_t values[] = {1, 1, 0};
        SetRenderStates(3, kLighting, values);
        break;
    }
    case 10: { // 0x187660: every light the device has, black and directional along -z
        D3DLIGHT9 light;
        std::memset(&light, 0, sizeof(light));
        light.Type = D3DLIGHT_DIRECTIONAL;
        light.Direction.z = -1.0f;
        light.Range = 1.0f;
        light.Falloff = 1.0f;
        // The caps are read without a check (the enumeration has them once a device exists).
        for (uint32_t i = 0; i < caps->MaxActiveLights; ++i) SetLight(i, &light);
        break;
    }
    case 11: SetLightCount(0, 0xff000000u); break; // 0x187410: no lights, black ambient
    case 12: { // 0x1879f0: white, the ambient colour scaled by 4 as the command does
        D3DMATERIAL9 m;
        m.Diffuse = {1.0f, 1.0f, 1.0f, 1.0f};
        m.Ambient = {4.0f, 4.0f, 4.0f, 4.0f};
        m.Specular = {0.0f, 0.0f, 0.0f, 1.0f};
        m.Emissive = {0.0f, 0.0f, 0.0f, 1.0f};
        m.Power = 0.0f;
        SetMaterial(&m);
        break;
    }
    case 13: { // 0x187b80
        const uint32_t values[] = {1, 0, 1, 2, 0};
        SetRenderStates(5, kPerVertexColor, values);
        break;
    }
    case 14: // 0x187c70: each stage its own texture coordinates
        for (uint32_t stage = 0; stage < 8; ++stage) SetTextureStageState(stage, 10, stage);
        break;
    case 15: // 0x187db0
        for (uint32_t stage = 0; stage < 8; ++stage) SetTextureTransform(stage, &kIdentity);
        break;
    case 16: // 0x187ec0
        for (uint32_t stage = 0; stage < 8; ++stage) SetTextureStageState(stage, 11, 0);
        break;
    case 17: { // 0x188060
        const uint32_t values[] = {0, 2, 1, 1};
        SetRenderStates(4, kAlphaBlend, values);
        break;
    }
    case 18: { // 0x1883f0
        const uint32_t values[] = {0, 0};
        SetRenderStates(2, kAlphaTest, values);
        break;
    }
    case 19: SetRenderState(0x32, 8); break; // 0x1882b0: alpha function always
    case 20: { // 0x188650
        const uint32_t values[] = {1, 1};
        SetRenderStates(2, kDepthTest, values);
        break;
    }
    case 21: SetRenderState(0x2f, 4); break; // 0x188510: depth function less-equal
    case 22: { // 0x188ae0
        const uint32_t values[] = {0, 0xffffffffu};
        SetRenderStates(2, kStencil, values);
        break;
    }
    case 23: { // 0x1887b0
        const uint32_t values[] = {8, 0, 0xffffffffu};
        SetRenderStates(3, kStencilFunction, values);
        break;
    }
    case 24: { // 0x188870
        const uint32_t values[] = {1, 1, 1};
        SetRenderStates(3, kStencilOperation, values);
        break;
    }
    case 25: { // 0x188df0
        const uint32_t values[] = {1, 1, 1, 1, 1, 1, 1, 1, 1};
        for (uint32_t stage = 0; stage < 8; ++stage) SetTextureStageStates(stage, 9, kTextureBlend, values);
        break;
    }
    case 26: SetRenderState(0x3c, 0); break; // 0x188b70
    case 27: SetRenderState(0x1a, 0); break; // 0x188c20
    case 28: { // 0x1893d0
        const uint32_t values[] = {1, 1, 1};
        for (uint32_t sampler = 0; sampler < 16; ++sampler) SetSamplerStates(sampler, 3, kAddressing, values);
        break;
    }
    case 29: // 0x1891c0: the texture coordinates' interpolation states
        for (uint32_t i = 0; i < 16; ++i) SetRenderState(i + 1, 0);
        break;
    case 30: { // 0x1898f0
        const uint32_t values[] = {1, 1, 1};
        for (uint32_t sampler = 0; sampler < 16; ++sampler) SetSamplerStates(sampler, 3, kFilter, values);
        break;
    }
    case 31: { // 0x189cd0
        const uint32_t values[] = {0, 0};
        for (uint32_t sampler = 0; sampler < 16; ++sampler) SetSamplerStates(sampler, 2, kMipFilter, values);
        break;
    }
    case 32: SetScissor(0.0f, 0.0f, 1.0f, 1.0f, 0); break; // 0x186740
    default: break;
    }
}

} // namespace nGZGraphic4
